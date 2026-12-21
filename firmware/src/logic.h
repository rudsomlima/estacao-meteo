#pragma once
// Regras puras do firmware, sem Arduino: compilam no computador e têm testes (firmware/test, `pio test -e native`).
#include <cstdint>
#include "schema_gen.h"

constexpr int PIN_NONE = 255;

/**
 * Pinos aceitáveis no ESP32-C3: o da chuva precisa acordar do deep sleep e o da bateria ser ADC1. Sem repetir pino.
 * Bateria, as alimentações (I²C e só da biruta) e a chave do divisor são opcionais (255 = não usado). As mesmas regras do site e
 * do servidor.
 */
inline bool pinsValid(int sda, int scl, int wind, int rain, int vbat, int pwr, int vane, int vben = PIN_NONE) {
  const int p[8] = {sda, scl, wind, rain, vbat, pwr, vane, vben};
  for (int i = 0; i < 8; i++) {
    if (i >= 4 && p[i] == PIN_NONE) continue;
    bool ok = false;
    for (uint8_t u : SCH_USABLE_PINS) if (u == p[i]) ok = true;
    if (!ok) return false;
    for (int j = i + 1; j < 8; j++) if (p[i] == p[j]) return false;
  }
  return rain <= SCH_PIN_RAIN_MAX && (vbat == PIN_NONE || vbat <= SCH_PIN_VBAT_MAX);
}

/** Abaixo disto não há célula ligada (placa na USB ou pino solto): o mesmo limite do site e do servidor. */
constexpr float NO_BATTERY_V = 2.0f;
constexpr float BATTERY_HYST_V = 0.05f;

/**
 * Nível da bateria com histerese: 0 normal, 1 economia, 2 crítico. Entra em economia abaixo de `slowBelow` e só volta acima de
 * `slowBelow + 0,05`; o mesmo para o crítico. "Carregando" vale acima de `chargeAbove` (0 = desligado), com a mesma folga.
 */
inline void batteryStep(uint8_t &level, bool &charging, float v, float slowBelow, float critical, float chargeAbove) {
  const float h = BATTERY_HYST_V;
  if (!(v >= NO_BATTERY_V)) { level = 0; charging = false; return; }  // sem bateria (ou leitura inválida): não é bateria fraca
  if (level == 2) { if (v > critical + h) level = 1; }
  else if (v < critical) level = 2;
  if (level == 1) { if (v > slowBelow + h) level = 0; }
  else if (level == 0 && v < slowBelow) level = 1;
  if (chargeAbove > 0) {
    if (charging) { if (v < chargeAbove - h) charging = false; }
    else if (v >= chargeAbove) charging = true;
  } else {
    charging = false;
  }
}

/** Segundos até o próximo ciclo: curto quando carrega, multiplicado na economia. */
inline uint32_t intervalFor(uint16_t intervalMin, uint8_t level, bool charging, uint8_t chargeIntervalMin, uint8_t slowFactor) {
  const uint32_t base = (uint32_t)intervalMin * 60;
  if (charging) { const uint32_t c = (uint32_t)chargeIntervalMin * 60; return c < base ? c : base; }
  if (level >= 1) return base * (slowFactor ? slowFactor : 1);
  return base;
}

/** Velocidade do vento (m/s) por voltas por segundo: v = a + k·f; com o rotor parado, 0. */
inline float windSpeed(float hz, float kWind, float offset, float pulsesPerRev) {
  return hz > 0 ? offset + kWind / pulsesPerRev * hz : 0;
}

// ---------------- relógio ----------------
/** Deriva máxima aceita do oscilador RC interno (±5 %), em partes por milhão. */
constexpr int32_t CLOCK_MAX_PPM = 50000;
/** Só se estima a deriva com pelo menos 1 h entre dois acertos: o servidor informa a hora em segundos inteiros. */
constexpr uint32_t CLOCK_MIN_SPAN_S = 3600;

/**
 * Deriva do relógio da placa em ppm (positivo = adianta). `devElapsed` e `trueElapsed` são o tempo decorrido entre dois acertos,
 * pelo relógio da placa e pela hora do servidor. Limitada a ±CLOCK_MAX_PPM.
 */
inline int32_t driftPpm(uint32_t devElapsed, uint32_t trueElapsed) {
  if (!trueElapsed) return 0;
  const int64_t d = ((int64_t)devElapsed - (int64_t)trueElapsed) * 1000000LL / (int64_t)trueElapsed;
  return d > CLOCK_MAX_PPM ? CLOCK_MAX_PPM : d < -CLOCK_MAX_PPM ? -CLOCK_MAX_PPM : (int32_t)d;
}

/** Mistura a estimativa nova com a anterior (metade e metade), para um acerto ruim não derrubar a correção. 0 = ainda sem estimativa. */
inline int32_t driftBlend(int32_t old, int32_t fresh) { return old ? (old + fresh) / 2 : fresh; }

/** Segundos a programar no sono para que passem `seconds` de verdade num relógio com a deriva `ppm`. */
inline uint32_t sleepWithDrift(uint32_t seconds, int32_t ppm) {
  const int64_t s = (int64_t)seconds * (1000000LL + ppm) / 1000000LL;
  return s < 1 ? 1 : (uint32_t)s;
}

/**
 * Segundos até o próximo múltiplo de `intervalS` em UTC (:00, :10, :20 com 10 min). Se faltar menos que `minS`, vale a fronteira seguinte,
 * para o período não sair curto demais. Com `now` = 0 (relógio não acertado) devolve `intervalS`.
 */
inline uint32_t secondsToBoundary(uint32_t now, uint32_t intervalS, uint32_t minS) {
  if (!intervalS || !now) return intervalS;
  uint32_t left = intervalS - now % intervalS;
  if (left < minS) left += intervalS;
  return left;
}

// ---------------- envio com internet ruim ----------------
/** Sinal abaixo do qual a placa não gasta rádio com o atraso (envio em blocos e atualização pelo ar). */
constexpr int WEAK_RSSI = -75;

/**
 * Quantos envios (blocos) uma conexão pode fazer: 10 com a bateria normal ou carregando e sinal bom; 1 na economia, no crítico ou com sinal
 * fraco. O primeiro envio sempre acontece; o resto só esvazia o atraso.
 */
inline uint8_t blockBudget(uint8_t level, bool charging, int rssi) {
  if (level >= 2) return 1;
  if ((level == 0 || charging) && rssi > WEAK_RSSI) return 10;
  return 1;
}

/**
 * Recuo progressivo: depois de `fails` falhas seguidas, quantos envios devidos pular antes de tentar de novo: 1, 2, 4, 8... limitado ao
 * que cabe em 60 min (`cycleS` é o tempo entre dois envios devidos). Intervalos de 60 min ou mais não recuam.
 */
inline uint8_t backoffSkips(uint8_t fails, uint32_t cycleS) {
  if (!fails || !cycleS || cycleS >= 3600) return 0;
  const uint32_t cap = 3600 / cycleS - 1;
  const uint32_t want = fails >= 9 ? 255u : (1u << (fails - 1));
  return (uint8_t)(want < cap ? want : cap);
}
