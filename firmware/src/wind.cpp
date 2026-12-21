#include "wind.h"
#include <driver/gpio.h>
#include <esp_sleep.h>
#include <esp_timer.h>
#include <soc/gpio_reg.h>
#include "config.h"
#include "console.h"
#include "log.h"
#include "sensors.h"
#include "settings.h"
#include "account.h"
#include "uptime.h"
#include "usblink.h"
#include "windmath.h"

RTC_DATA_ATTR volatile uint32_t rtcRainTips = 0;
RTC_DATA_ATTR volatile bool rtcRainLow = false;  // último nível visto no pino da chuva
RTC_DATA_ATTR float rtcLastDir = 0;
RTC_DATA_ATTR static RainMin rtcRainMin = {0, 0, 0};  // basculadas por minuto, para a intensidade máxima do período

static uint16_t bucket[MAX_WIND_SECONDS];  // pulsos por segundo, para achar a rajada

static uint32_t windCount = 0;
static bool windLow = false;
static int64_t lastWindUs = 0;

// ---- tempo entre pulsos: com 1 pulso por volta, contar pulsos por segundo dá degraus de 1,4 m/s na rajada.
// Medindo o período, a brisa e a rajada saem contínuas. As contas ficam em windmath.h (com testes no computador).
static int64_t firstPulseUs = 0, lastPulseUs = 0, periodUs = 0;
static GustTracker gust;
static DirRing dirRing;        // amostras válidas de direção, para a direção da rajada
static double gustDirDeg = -1; // direção (graus, bruta) quando a rajada máxima foi atualizada; < 0 = sem amostra
static bool gustDirSet = false;
static double lastDirUx = 0, lastDirUy = 0;

static void pulseAt(int64_t t) {
  if (lastPulseUs) periodUs = t - lastPulseUs;
  if (!firstPulseUs) firstPulseUs = t;
  lastPulseUs = t;
  if (gust.add(t)) {
    double d;
    gustDirSet = dirRing.meanDeg(t, gust.spanUs, d);
    gustDirDeg = gustDirSet ? d : -1;
  }
}

/** Voltas por segundo agora: o último período, ou o tempo desde o último pulso se o rotor está desacelerando. */
static float instantHz(int64_t now) {
  if (!lastPulseUs) return 0;
  const int64_t p = max(periodUs, now - lastPulseUs);
  return p > 0 ? 1e6f / (float)p : 0;
}

/** m/s a partir de voltas por segundo: v = a + k·f (com o rotor parado, 0). */
static float speedOf(float hz) { return windSpeed(hz, cfg.kWind, cfg.windOffset, WIND_PULSES_PER_REV); }
constexpr int64_t RAIN_DEBOUNCE_US = 80000;
static volatile int64_t lastRainUs = -RAIN_DEBOUNCE_US;

/**
 * Acompanha o NÍVEL do pino da chuva. Conta a descida (ímã chegando ao sensor) e, com `rain_both_edges`, também a subida:
 * é o caso do pluviômetro em que o ímã para sobre o sensor num dos lados, e cada virada é uma basculada.
 * O nível é sempre atualizado; o filtro anti-repique vale só para a contagem.
 */
static void IRAM_ATTR rainEdge(bool low) {
  if (low == rtcRainLow) return;
  rtcRainLow = low;
  const int64_t now = esp_timer_get_time();
  if ((low || cfg.rainBoth) && now - lastRainUs > RAIN_DEBOUNCE_US) { rtcRainTips = rtcRainTips + 1; lastRainUs = now; rainMinTip(rtcRainMin, uptimeS() / 60); }
}

// lê o registrador direto: digitalRead fica na flash e não serve dentro da interrupção
void IRAM_ATTR rainCheck() { rainEdge(((REG_READ(GPIO_IN_REG) >> PIN_RAIN) & 1) == 0); }
void rainInit() { rtcRainLow = digitalRead(PIN_RAIN) == LOW; }
void rainWoke() { rainEdge(!rtcRainLow); }  // o despertar é armado no nível oposto: acordar já é a mudança

void rainAttach() {
  rainCheck();
  attachInterrupt(digitalPinToInterrupt(PIN_RAIN), rainCheck, CHANGE);
}
void rainDetach() { detachInterrupt(digitalPinToInterrupt(PIN_RAIN)); }

uint32_t takeRainTips() {
  noInterrupts();
  const uint32_t t = rtcRainTips;
  rtcRainTips = 0;
  interrupts();
  return t;
}

float takeRainRate() {
  noInterrupts();
  const uint16_t m = rainMinTake(rtcRainMin, uptimeS() / 60);
  interrupts();
  return rainRateMmH(m, cfg.mmPerTip);
}

/** Vê o nível dos pinos (Hall ativo em nível baixo) e conta os pulsos, com filtro anti-repique. */
static inline void pollPins(int64_t nowUs) {
  const bool w = digitalRead(PIN_WIND) == LOW;
  if (w && !windLow && nowUs - lastWindUs > 2000) { windCount++; lastWindUs = nowUs; pulseAt(nowUs); }
  windLow = w;
  rainCheck();
}

/** Direção final (de onde vem): sinal e ajuste do norte da configuração. `rawDeg` é o ângulo bruto do ímã. */
static float vaneDeg(double rawDeg) { return fmodf(DIR_SIGN * (float)rawDeg - cfg.dirOffset + 720.0f, 360.0f); }

WindResult windMeasure(uint16_t seconds, EnvAcc *env) {
  seconds = constrain(seconds, 2, MAX_WIND_SECONDS);
  const uint8_t gustW = constrain(cfg.gustWindowS, 1, (int)min<uint16_t>(seconds, 10));
  // em janelas curtas amostra a biruta 4 vezes por segundo; em janelas longas, 1 vez
  const int64_t dirPeriod = seconds <= 30 ? 250000 : 1000000;
  // temperatura e umidade: uma leitura por minuto, no meio de cada minuto (só com o acumulador, no modo contínuo)
  const bool envOn = env && seconds >= 30;
  const int64_t envPeriod = 60000000;

  rainDetach();
  // com o VCC da biruta num pino, ela fica desligada e cada leitura (vaneSample) a liga só pelo tempo da partida
  const bool vaneOk = PIN_VANE_PWR != PIN_NONE ? true : vaneStart();
  if (envOn) envQuickReset();
  windLow = digitalRead(PIN_WIND) == LOW;  // um pulso em andamento não conta
  rainCheck();
  if (logOn) Console.flush();

  firstPulseUs = lastPulseUs = periodUs = 0;
  gust.reset((int64_t)gustW * 1000000);
  dirRing.reset();
  gustDirSet = false;
  gustDirDeg = -1;
  VecAcc dirAcc;   // só as amostras válidas: com anemômetro, as de velocidade instantânea >= CALM_MS
  uint16_t dirTry = 0, dirRead = 0;
  uint16_t sec = 0;
  const uint32_t startCount = windCount;
  uint32_t lastCount = windCount;
  const int64_t t0 = esp_timer_get_time();
  int64_t nextSec = t0 + 1000000, nextDir = t0 + dirPeriod, nextEnv = t0 + envPeriod / 2;

  // Cabo no computador: uma vez visto, só se considera removido depois de 1,5 s SEM sinal da USB com a placa ACORDADA. O light
  // sleep corta o clock da USB e a placa deixaria de "ver" o cabo por conta própria (ficava presa em light sleep, sem porta).
  static bool wasPlugged = false;
  static uint32_t goneMs = 0;
  auto cablePlugged = []() {
    if (usbPlugged()) { wasPlugged = true; goneMs = 0; return true; }
    if (!wasPlugged) return false;
    if (!goneMs) goneMs = millis();
    if (millis() - goneMs > 1500) { wasPlugged = false; goneMs = 0; return false; }
    return true;
  };
  bool plugged = cablePlugged();
  while (sec < seconds) {
    const int64_t now = esp_timer_get_time();
    pollPins(now);
    if (now >= nextDir) {
      dirTry++;
      double ux, uy;
      if (vaneOk && vaneSample(ux, uy)) {
        dirRead++;
        // amostra de calmaria não entra: com o vento parado a biruta aponta para qualquer lado
        if (!cfg.hasWind || speedOf(instantHz(now)) >= CALM_MS) {
          dirAcc.add(ux, uy);
          dirRing.add(now, ux, uy);
        }
      }
      nextDir += dirPeriod;
      continue;
    }
    if (envOn && now >= nextEnv) {
      const Env e = readEnvQuick();
      if (e.ok) env->add(e.t, e.h, e.p);
      nextEnv += envPeriod;
      continue;
    }
    if (now >= nextSec) {
      bucket[sec++] = (uint16_t)min<uint32_t>(windCount - lastCount, 65535);
      lastCount = windCount;
      nextSec += 1000000;
      plugged = cablePlugged();  // o cabo pode ter sido plugado ou tirado durante uma medição longa
      continue;
    }
    // Com um computador plugado não há light sleep: ele derrubaria a porta USB no meio da medição.
    if (plugged) { usbOpen(); usbPoll(); delayMicroseconds(300); continue; }  // e continua atendendo o site
    // Light sleep: acorda quando um pino muda de nível (os dois lados do pulso) ou no próximo tick.
    gpio_wakeup_enable((gpio_num_t)PIN_WIND, windLow ? GPIO_INTR_HIGH_LEVEL : GPIO_INTR_LOW_LEVEL);
    gpio_wakeup_enable((gpio_num_t)PIN_RAIN, rtcRainLow ? GPIO_INTR_HIGH_LEVEL : GPIO_INTR_LOW_LEVEL);
    esp_sleep_enable_gpio_wakeup();
    int64_t next = min(nextSec, nextDir);
    if (envOn) next = min(next, nextEnv);
    const int64_t until = next - now;
    if (until < 500) continue;
    esp_sleep_enable_timer_wakeup((uint64_t)until);
    const uint32_t l0 = (uint32_t)(esp_rtc_get_time_us() / 1000ULL);
    esp_light_sleep_start();
    acctLight((uint32_t)(esp_rtc_get_time_us() / 1000ULL) - l0);
    if (esp_sleep_get_wakeup_cause() == ESP_SLEEP_WAKEUP_GPIO) acctPulseWake((digitalRead(PIN_RAIN) == LOW) != rtcRainLow);
  }
  gpio_wakeup_disable((gpio_num_t)PIN_WIND);
  gpio_wakeup_disable((gpio_num_t)PIN_RAIN);
  vanePower(false);
  rainAttach();

  WindResult w{};
  w.seconds = seconds;
  w.pulses = windCount - startCount;
  w.dirTry = dirTry;
  w.dirRead = dirRead;
  w.envWant = envOn ? (uint16_t)((seconds - 30) / 60 + 1) : 0;
  w.gustAt = NAN;
  w.gustDir = NAN;
  w.dirSd = NAN;
  // média: pelo período entre o primeiro e o último pulso, se eles cobrem ao menos meia janela; senão, pulsos / tempo
  const float avgHz = (w.pulses >= 2 && lastPulseUs - firstPulseUs >= (int64_t)seconds * 500000)
                        ? (w.pulses - 1) * 1e6f / (float)(lastPulseUs - firstPulseUs)
                        : (float)w.pulses / seconds;
  w.avg = speedOf(avgHz);
  // rajada: pelo tempo entre pulsos; sem pulsos suficientes, pela contagem por segundo
  float best = gust.hz;
  if (best > 0) {
    w.gustAt = (float)(gust.atUs - t0) / 1e6f;
  } else {
    for (uint16_t i = 0; i + gustW <= seconds; i++) {
      uint32_t sum = 0;
      for (uint8_t j = 0; j < gustW; j++) sum += bucket[i + j];
      best = max(best, (float)sum / gustW);
    }
  }
  w.gust = max(w.avg, speedOf(best));

  const bool calm = cfg.hasWind && w.avg < CALM_MS;
  w.dirSteady = dirAcc.steady();
  double raw;
  if (dirAcc.n >= 2 && !calm && dirAcc.meanDeg(raw)) {
    w.dir = vaneDeg(raw);
    rtcLastDir = w.dir;
    w.dirOk = true;
    float sd;
    if (dirAcc.sdDeg(sd)) w.dirSd = sd;
    if (gustDirSet && gust.hz > 0) w.gustDir = vaneDeg(gustDirDeg);
  } else {
    w.dir = rtcLastDir;  // sem leitura da biruta ou vento calmo: não informa direção (o log repete a última)
    w.dirOk = false;
  }
  return w;
}
