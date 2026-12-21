#include <Arduino.h>

#include "blackbox.h"
#include "clock.h"
#include "config.h"
#include "guard.h"
#include "logic.h"
#include "cycle.h"
#include "datalog.h"
#include "log.h"
#include "power.h"
#include "sensors.h"
#include "settings.h"
#include "state.h"
#include "uplink.h"
#include "uptime.h"
#include "wind.h"

/** Mede o vento, lê o ambiente e guarda a leitura. Devolve true se a rajada passou do limite de urgência. */
static bool measureAndStore(float vbat, uint16_t windSeconds) {
  setCpuFrequencyMhz(80);  // a janela só espera pulsos
  // sem anemômetro nem biruta instalados, não mede: pino solto vira ruído, não "vento" de verdade. Com só um dos dois,
  // a medição roda do mesmo jeito (pulso e bússola saem da mesma janela) e cada campo vai para a leitura conforme o que existe.
  // modo contínuo: o ambiente é lido a cada minuto dentro da medição (média, mínimo e máximo do período)
  EnvAcc acc;
  const WindResult w = (cfg.hasWind || cfg.hasVane) ? windMeasure(windSeconds, cfg.continuousWind ? &acc : nullptr) : WindResult{};
  Env e{false, NAN, NAN, NAN};
  float tmin = NAN, tmax = NAN;
  if (acc.n) {
    e = Env{true, acc.t(), acc.h(), acc.p()};
    tmin = acc.tmin; tmax = acc.tmax;
  } else {
    e = readEnv(cfg.samples);   // modo janela (ou período curto): uma leitura
  }
  bbStage(BB_MEASURED);
  if (!e.ok) e.t = e.h = e.p = NAN;
  LOG("T=%.1f H=%.0f P=%.1f | vento %.1f m/s, rajada %.1f, dir %.0f%s, estabilidade %.2f (%u pulsos em %u s)\n", e.t, e.h, e.p,
      w.avg, w.gust, w.dir, w.dirOk ? "" : (cfg.hasWind && w.avg < CALM_MS ? " (calmo)" : " (sem biruta)"), w.dirSteady,
      (unsigned)w.pulses, w.seconds);
  if (!e.ok && cfg.envSensor) LOG("sensor de ambiente nao respondeu: temperatura e pressao vao vazias\n");
  // sem nenhuma medida (nem ambiente, nem vento, nem chuva) não há leitura: só o sinal de vida
  if (!e.ok && !(cfg.hasWind || cfg.hasVane || cfg.hasRain)) { rtcSkipped = min<uint8_t>(rtcSkipped + 1, 250); return false; }

  // sem leitura da biruta a direção vai vazia (o site mostra "—"), e não a última conhecida como se fosse nova
  const uint32_t rainTips = takeRainTips(); // sempre lê (zera o contador), mas só conta como chuva se o sensor existir
  const float rainRate = takeRainRate();
  // completude do período: a pior entre a biruta (leituras que responderam) e o ambiente (leituras de 1 min, ou a única do modo janela)
  uint8_t pct = 100;
  if (cfg.hasVane && w.dirTry) pct = min(pct, completenessPct(w.dirRead, w.dirTry));
  if (cfg.envSensor) pct = min(pct, w.envWant ? completenessPct(acc.n, w.envWant) : (e.ok ? (uint8_t)100 : (uint8_t)0));
  Sample s{
    uptimeS(), e.t, e.h, e.p,
    cfg.hasWind ? w.avg : NAN, cfg.hasWind ? w.gust : NAN, (cfg.hasVane && w.dirOk) ? w.dir : NAN,
    cfg.hasRain ? rainTips * cfg.mmPerTip : NAN, vbat,
    0, 0, 0, pct,                  // seq, ts e pid: o diário os preenche (datalog.h)
    tmin, tmax,                    // °C, mínima e máxima dos valores de 1 min (modo contínuo)
    cfg.hasVane ? w.dirSd : NAN, cfg.hasVane ? w.gustDir : NAN, cfg.hasWind ? w.gustAt : NAN,
    cfg.hasRain ? rainRate : NAN,
  };
  logAdd(s);
  if (rtcLevel >= 1) logFlush();   // bateria em economia: o que está só na RTC iria embora numa queda de tensão
  return cfg.urgentGustKmh > 0 && w.gust * 3.6f >= cfg.urgentGustKmh;
}

// ---------------- modo janela: deep sleep entre ciclos ----------------
/** millis() em que o ciclo atual começou. Zero no primeiro (conta desde o boot). Com o cabo no computador a placa não dorme e o
 *  millis() não zera entre os ciclos: sem esta referência o intervalo encurtava para 5 s depois do primeiro minuto. */
static uint32_t cycleBase = 0;

void windowCycle() {
  guardArm(guardBudgetS());
  const uint32_t t0 = cycleBase;
  const float vbat = batteryVolts();
  updateLevel(vbat);
  LOG("bateria %.2f V (nivel %u%s)\n", vbat, rtcLevel, rtcCharging ? ", carregando" : "");
  if (vbat >= NO_BATTERY_V && rtcLevel == 2) { sleepFor(3600, false); cycleBase = millis(); return; }  // protege a célula

  const bool urgent = measureAndStore(vbat, cfg.windWindowS);
  sendIfDue(urgent);

  const uint32_t interval = nextInterval();
  const uint32_t used = (millis() - t0) / 1000;
  // com a hora certa, acorda na próxima fronteira (:00, :10, :20...); sem ela, conta o intervalo desde o início do ciclo
  const uint32_t rest = clockOk() ? secondsToBoundary((uint32_t)time(nullptr), interval, 5)
                                  : (interval > used + 5 ? interval - used : 5);
  rtcNextDue = time(nullptr) + rest;
  sleepFor(rest, true);  // sem computador plugado não volta daqui: o próximo ciclo começa no setup
  cycleBase = millis();   // com o cabo ela volta: o próximo ciclo conta daqui
}

// ---------------- modo contínuo: light sleep o tempo todo ----------------
void continuousCycle() {
  const float vbat = batteryVolts();
  updateLevel(vbat);
  LOG("bateria %.2f V (nivel %u%s)\n", vbat, rtcLevel, rtcCharging ? ", carregando" : "");
  if (vbat >= NO_BATTERY_V && rtcLevel == 2) { sleepFor(3600, false); return; }

  // com a hora certa, o período termina na fronteira do intervalo em UTC (:00, :10, :20...); o primeiro pode sair mais curto
  const uint32_t base = nextInterval();
  const uint32_t aligned = clockOk() ? secondsToBoundary((uint32_t)time(nullptr), base, min<uint32_t>(60, base / 2)) : base;
  const uint32_t interval = min<uint32_t>(aligned, MAX_WIND_SECONDS);
  guardArm(interval + guardBudgetS());  // o vento é contado pelo intervalo inteiro antes do envio
  const bool urgent = measureAndStore(vbat, (uint16_t)interval);  // o vento é medido pelo intervalo inteiro
  sendIfDue(urgent);
}
