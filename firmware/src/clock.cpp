#include "clock.h"
#include <Preferences.h>
#include <sys/time.h>
#include "datalog.h"
#include "logic.h"
#include "log.h"
#include "uptime.h"

RTC_DATA_ATTR static int32_t rtcPpm = 0;             // deriva do oscilador (ppm; positivo = o relógio adianta)
RTC_DATA_ATTR static int64_t rtcStepMs = 0;          // soma dos saltos já dados no relógio: tira-os para medir só a deriva
RTC_DATA_ATTR static int64_t rtcAnchorTrue = 0;      // hora do servidor (ms) no acerto de referência
RTC_DATA_ATTR static int64_t rtcAnchorDev = 0;       // hora da placa (ms, sem os saltos) no mesmo acerto
RTC_DATA_ATTR static int32_t rtcPpmSaved = 0;        // o valor que já está na NVS
RTC_DATA_ATTR static uint32_t rtcPpmSavedAt = 0;     // uptimeS() da última gravação
constexpr uint32_t PPM_SAVE_EVERY_S = 24 * 3600;     // a NVS aguenta poucas gravações: no máximo uma por dia
constexpr int64_t ANCHOR_MAX_MS = 7LL * 24 * 3600 * 1000;  // referência velha demais não serve

void clockInit() {
  Preferences p;
  p.begin("meteo", true);
  rtcPpm = rtcPpmSaved = p.getInt("cppm", 0);
  p.end();
  rtcStepMs = rtcAnchorTrue = rtcAnchorDev = 0;
  rtcPpmSavedAt = uptimeS();
}

int32_t clockDriftPpm() { return rtcPpm; }
uint32_t clockSleepS(uint32_t seconds) { return sleepWithDrift(seconds, rtcPpm); }

void clockServerSync(uint32_t serverNow, uint32_t rttMs) {
  if (serverNow < 1700000000u) return;
  struct timeval tv;
  gettimeofday(&tv, nullptr);
  const int64_t devMs = (int64_t)tv.tv_sec * 1000 + tv.tv_usec / 1000;
  const int64_t trueMs = (int64_t)serverNow * 1000 + rttMs / 2;
  const bool hadClock = clockOk();
  const int64_t err = trueMs - devMs;
  const int64_t devCont = hadClock ? devMs - rtcStepMs : trueMs;   // hora da placa sem os saltos de correção, antes deste
  if (!hadClock || err > 1000 || err < -1000) {
    tv.tv_sec = (time_t)(trueMs / 1000);
    tv.tv_usec = (suseconds_t)((trueMs % 1000) * 1000);
    settimeofday(&tv, nullptr);
    if (hadClock) rtcStepMs += err;   // um salto de correção não é deriva
    LOG("relogio acertado pelo servidor (erro %lld ms)\n", (long long)err);
  }
  if (!hadClock) { rtcStepMs = 0; rtcAnchorTrue = rtcAnchorDev = 0; }
  // deriva: tempo decorrido pela placa (sem os saltos) contra o do servidor, desde a referência
  if (rtcAnchorTrue && trueMs - rtcAnchorTrue > ANCHOR_MAX_MS) rtcAnchorTrue = 0;
  if (!rtcAnchorTrue) { rtcAnchorTrue = trueMs; rtcAnchorDev = devCont; return; }
  const int64_t spanTrue = trueMs - rtcAnchorTrue;
  if (spanTrue < (int64_t)CLOCK_MIN_SPAN_S * 1000) return;
  const int32_t fresh = driftPpm((uint32_t)(devCont - rtcAnchorDev), (uint32_t)spanTrue);
  rtcPpm = driftBlend(rtcPpm, fresh);
  rtcAnchorTrue = trueMs;
  rtcAnchorDev = devCont;
  LOG("deriva do relogio: %d ppm (medida %d)\n", (int)rtcPpm, (int)fresh);
  if (rtcPpm != rtcPpmSaved && uptimeS() - rtcPpmSavedAt >= PPM_SAVE_EVERY_S) {
    Preferences p;
    p.begin("meteo", false);
    p.putInt("cppm", rtcPpm);
    p.end();
    rtcPpmSaved = rtcPpm;
    rtcPpmSavedAt = uptimeS();
  }
}
