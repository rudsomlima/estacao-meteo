#include "sensors.h"
#include "console.h"
#include "usblink.h"
#include <Adafruit_BME280.h>
#include <Wire.h>
#include <driver/gpio.h>
#include "config.h"
#include "settings.h"

static Adafruit_BME280 bme;

// ---------------- bateria ----------------
float simVbat = -1;  // >= 0: tensão simulada pelo comando USB "simvbat" (testes); a placa volta ao normal ao reiniciar

static bool sensorsHeld = false;  // modo calibração e teste: tudo ligado direto

/** Liga a chave (MOSFET) do divisor da bateria. Sem o pino (255) o divisor está sempre ligado e nada acontece. */
static void vbatPower(bool on) {
  if (PIN_VBAT_EN == PIN_NONE) return;
  pinMode(PIN_VBAT_EN, OUTPUT);
  digitalWrite(PIN_VBAT_EN, on ? HIGH : LOW);
}

float batteryVolts() {
  if (simVbat >= 0) return simVbat;
  if (PIN_VBAT == PIN_NONE) return 0;  // sem bateria: um pino solto daria tensão falsa e a placa dormiria como "crítica"
  analogSetPinAttenuation(PIN_VBAT, ADC_11db);
  if (!sensorsHeld && PIN_VBAT_EN != PIN_NONE) { vbatPower(true); delay(VBAT_SETTLE_MS); }
  uint32_t mv = 0;
  for (int i = 0; i < 16; i++) { mv += analogReadMilliVolts(PIN_VBAT); delayMicroseconds(200); }
  if (!sensorsHeld) vbatPower(false);
  return (mv / 16.0f) / 1000.0f * VBAT_DIV;
}

void sensorsHold(bool on) {
  sensorsHeld = on;
  if (on) { i2cPower(true); vanePower(true); vbatPower(true); delay(VANE_START_MS); }
  else { vanePower(false); vbatPower(false); }
}

// ---------------- BME280 ----------------
static bool readBme(uint8_t n, Env &e) {
  if (!(bme.begin(0x76, &Wire) || bme.begin(0x77, &Wire))) return false;
  bme.setSampling(Adafruit_BME280::MODE_FORCED, Adafruit_BME280::SAMPLING_X1, Adafruit_BME280::SAMPLING_X1,
                  Adafruit_BME280::SAMPLING_X1, Adafruit_BME280::FILTER_OFF);
  e.t = e.h = e.p = 0;
  for (uint8_t i = 0; i < n; i++) {
    bme.takeForcedMeasurement();
    e.t += bme.readTemperature();
    e.h += bme.readHumidity();
    e.p += bme.readPressure() / 100.0f;
    delay(15);
  }
  e.t /= n; e.h = constrain(e.h / n, 0.0f, 100.0f); e.p /= n;
  return true;
}

static void applyCal(Env &e) {
  e.t += cfg.tempOffset;
  if (!isnan(e.h)) e.h = constrain(e.h + cfg.humOffset, 0.0f, 100.0f);
  if (!isnan(e.p)) e.p += cfg.presOffset;
}

// ---- leitura de 1 min (modo contínuo): inicia o sensor uma vez por período e depois só dispara a medição
static bool qTried = false, qBme = false;

void envQuickReset() { qTried = false; qBme = false; }

Env readEnvQuick() {
  Env e{false, NAN, NAN, NAN};
  if (!cfg.envSensor) return e;
  if (!qTried) {
    qTried = true;
    qBme = bme.begin(0x76, &Wire) || bme.begin(0x77, &Wire);
    if (qBme) bme.setSampling(Adafruit_BME280::MODE_FORCED, Adafruit_BME280::SAMPLING_X1, Adafruit_BME280::SAMPLING_X1,
                              Adafruit_BME280::SAMPLING_X1, Adafruit_BME280::FILTER_OFF);
  }
  if (!qBme || !bme.takeForcedMeasurement()) return e;
  e.t = bme.readTemperature();
  e.h = constrain(bme.readHumidity(), 0.0f, 100.0f);
  e.p = bme.readPressure() / 100.0f;
  e.ok = true;
  applyCal(e);
  return e;
}

Env readEnv(uint8_t samples) {
  Env e{false, NAN, NAN, NAN};
  const uint8_t n = constrain(samples, 1, 32);
  if (cfg.envSensor) e.ok = readBme(n, e);   // 0: sem sensor, só o sinal de vida
  if (e.ok) applyCal(e);   // calibração contra uma referência (Configurações > Calibração)
  return e;
}

// ---------------- alimentação dos módulos I²C ----------------
void i2cPower(bool on) {
  if (PIN_I2C_PWR == PIN_NONE) return;
  const gpio_num_t p = (gpio_num_t)PIN_I2C_PWR;
  gpio_hold_dis(p);
  pinMode(PIN_I2C_PWR, OUTPUT);
  digitalWrite(PIN_I2C_PWR, on ? HIGH : LOW);
  if (on) { delay(10); return; }  // o AS5600 leva até ~10 ms para ligar; o BME280, ~2 ms
  gpio_hold_en(p);                // mantém baixo no deep sleep (pino digital: precisa do hold geral)
  gpio_deep_sleep_hold_en();
}

// ---------------- AS5600 (biruta) ----------------
static bool vaneWrite(uint8_t reg, uint8_t val) {
  Wire.beginTransmission(AS5600_ADDR); Wire.write(reg); Wire.write(val);
  return Wire.endTransmission() == 0;
}

static bool vaneRead(uint8_t reg, uint8_t *out, uint8_t n) {
  Wire.beginTransmission(AS5600_ADDR); Wire.write(reg);
  if (Wire.endTransmission(false) != 0 || Wire.requestFrom((int)AS5600_ADDR, (int)n) != n) return false;
  for (uint8_t i = 0; i < n; i++) out[i] = Wire.read();
  return true;
}

// CONF (byte baixo, 0x08), bits PM: 3 = LPM3 (~1,5 mA em vez de ~6,5 mA; atualiza o angulo a cada 100 ms).
// A biruta e lida no maximo 4 vezes por segundo, entao o chip fica sempre em LPM3. Ele continua alimentado no deep sleep.
/** Liga ou desliga o VCC do AS5600 pelo pino `pin_vane_pwr`. Sem o pino (255) não faz nada: o chip fica no 3V3. */
void vanePower(bool on) {
  if (PIN_VANE_PWR == PIN_NONE) return;
  const gpio_num_t p = (gpio_num_t)PIN_VANE_PWR;
  gpio_hold_dis(p);   // solta a retenção do deep sleep, senão o pino não muda
  pinMode(PIN_VANE_PWR, OUTPUT);
  digitalWrite(PIN_VANE_PWR, on ? HIGH : LOW);
}

/** Antes do deep sleep: desliga a biruta e prende o pino em nível baixo (o chip não pode ficar flutuando a ~1,5 mA). */
void vanePowerHold() {
  if (PIN_VANE_PWR == PIN_NONE) return;
  vanePower(false);
  gpio_hold_en((gpio_num_t)PIN_VANE_PWR);
  gpio_deep_sleep_hold_en();
}

bool vaneSample(double &ux, double &uy) {
  if (PIN_VANE_PWR == PIN_NONE || sensorsHeld) return vaneVector(ux, uy);
  vanePower(true);
  delay(VANE_START_MS);
  bool ok = vaneVector(ux, uy);
  if (!ok) { delay(5); ok = vaneVector(ux, uy); }   // a primeira leitura depois de ligar pode vir antes do ângulo ficar válido
  vanePower(false);
  return ok;
}

bool vaneStart() {
  if (PIN_VANE_PWR != PIN_NONE) {   // bancada: liga e deixa ligada até o próximo vanePower(false)
    vanePower(true);
    delay(VANE_START_MS);
    uint8_t st;
    return vaneRead(0x0B, &st, 1);
  }
  for (int i = 0; i < 5; i++) {  // logo depois de ligado o chip pode ainda não responder
    if (vaneWrite(0x08, 0x03)) { delay(2); return true; }
    delay(4);
  }
  return false;
}

int vaneStatus() {
  uint8_t s;
  return vaneRead(0x0B, &s, 1) ? s : -1;
}

const char *vaneMagnetText() {
  const int s = vaneStatus();
  if (s < 0) return "AS5600 nao respondeu";
  if (!(s & 0x20)) return "sem ima";
  if (s & 0x10) return "ima fraco (aproxime)";
  if (s & 0x08) return "ima forte (afaste)";
  return "ima ok";
}

bool vaneGain(uint8_t &agc, uint16_t &magnitude) {
  uint8_t g, m[2];  // AGC (0x1A) e MAGNITUDE (0x1B-0x1C) em leituras separadas
  if (!vaneRead(0x1A, &g, 1) || !vaneRead(0x1B, m, 2)) return false;
  agc = g;
  magnitude = ((m[0] & 0x0F) << 8) | m[1];
  return true;
}

bool vaneVector(double &ux, double &uy) {
  uint8_t b[3];  // STATUS (0x0B) e RAW ANGLE (0x0C-0x0D) são vizinhos: uma transação só
  if (!vaneRead(0x0B, b, 3) || !(b[0] & 0x20)) return false;
  const float a = (((b[1] & 0x0F) << 8) | b[2]) * (2.0f * PI / 4096.0f);
  ux = cosf(a); uy = sinf(a);
  return true;
}

// ---------------- ferramentas pela porta USB ----------------
void serialTools(uint32_t windowMs) {
  Console.printf("\nEstacao Meteo. 'n' = ler angulo do norte. (%u s)\n", (unsigned)(windowMs / 1000));
  uint32_t t0 = millis();
  while (millis() - t0 < windowMs) {
    if (usbPoll()) { t0 = millis(); continue; }  // o site (Web Serial) fala em JSON, uma linha por comando; cada comando renova a janela
    if (!Console.available()) { delay(20); continue; }
    if (Console.read() != 'n') continue;
    if (!vaneStart()) { Console.println("AS5600 nao respondeu (0x36)."); return; }
    Console.printf("Ima: %s\n", vaneMagnetText());
    uint8_t agc; uint16_t mag;
    if (vaneGain(agc, mag)) Console.printf("Ganho: %u de 128 (ideal ~64) | magnitude: %u\n", agc, mag);
    Console.println("Aponte a biruta para o NORTE. Lendo 3 s...");
    double sx = 0, sy = 0; int n = 0;
    const uint32_t s = millis();
    while (millis() - s < 3000) {
      double ux, uy;
      if (vaneVector(ux, uy)) { sx += ux; sy += uy; n++; }
      delay(50);
    }
    if (n < 3) { Console.println("Sem leitura."); return; }
    const float a = fmodf(DIR_SIGN * atan2f((float)sy, (float)sx) * 180.0f / PI + 360.0f, 360.0f);
    Console.printf("Digite no site, em Ajuste do norte da biruta: %.0f\n", a);
    return;
  }
}
