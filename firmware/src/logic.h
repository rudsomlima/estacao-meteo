#pragma once
// Regras puras do firmware, sem Arduino: compilam no computador e têm testes (firmware/test, `pio test -e native`).
#include <cstdint>
#include "schema_gen.h"

constexpr int PIN_NONE = 255;

/**
 * Pinos aceitáveis no ESP32-C3: o da chuva precisa acordar do deep sleep e o da bateria ser ADC1. Sem repetir pino.
 * Bateria e alimentação I²C são opcionais (255 = não usado). As mesmas regras do site e do servidor.
 */
inline bool pinsValid(int sda, int scl, int wind, int rain, int vbat, int pwr) {
  const int p[6] = {sda, scl, wind, rain, vbat, pwr};
  for (int i = 0; i < 6; i++) {
    if (i >= 4 && p[i] == PIN_NONE) continue;
    bool ok = false;
    for (uint8_t u : SCH_USABLE_PINS) if (u == p[i]) ok = true;
    if (!ok) return false;
    for (int j = i + 1; j < 6; j++) if (p[i] == p[j]) return false;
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
