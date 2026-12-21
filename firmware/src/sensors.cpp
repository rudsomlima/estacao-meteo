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

float batteryVolts() {
  if (simVbat >= 0) return simVbat;
  if (PIN_VBAT == PIN_NONE) return 0;  // sem bateria: um pino solto daria tensão falsa e a placa dormiria como "crítica"
  analogSetPinAttenuation(PIN_VBAT, ADC_11db);
  uint32_t mv = 0;
  for (int i = 0; i < 16; i++) { mv += analogReadMilliVolts(PIN_VBAT); delayMicroseconds(200); }
  return (mv / 16.0f) / 1000.0f * VBAT_DIV;
}

// ---------------- BME280 ----------------
static bool readBme(uint8_t n, bool only76, Env &e) {
  if (!(bme.begin(0x76, &Wire) || (!only76 && bme.begin(0x77, &Wire)))) return false;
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

// ---------------- MS5611 (GY-63): pressão e temperatura, sem umidade ----------------
static uint16_t msC[7];

static bool msCmd(uint8_t a, uint8_t c) { Wire.beginTransmission(a); Wire.write(c); return Wire.endTransmission() == 0; }

static bool msAdc(uint8_t a, uint32_t &v) {
  Wire.beginTransmission(a); Wire.write((uint8_t)0x00);
  if (Wire.endTransmission() != 0 || Wire.requestFrom((int)a, 3) != 3) return false;
  v = (uint32_t)Wire.read() << 16; v |= (uint32_t)Wire.read() << 8; v |= Wire.read();
  return v != 0;
}

static bool msInit(uint8_t a) {
  if (!msCmd(a, 0x1E)) return false;  // reset
  delay(3);
  uint16_t any = 0;
  for (uint8_t i = 0; i < 7; i++) {   // PROM: C1..C6 em 0xA2..0xAC (msC[1..6])
    Wire.beginTransmission(a); Wire.write((uint8_t)(0xA0 + 2 * i));
    if (Wire.endTransmission(false) != 0 || Wire.requestFrom((int)a, 2) != 2) return false;
    msC[i] = (Wire.read() << 8) | Wire.read();
    any |= msC[i];
  }
  return any != 0 && msC[1] != 0;
}

/** Uma conversão com a compensação de segunda ordem do datasheet. t em °C, p em hPa. */
static bool msOnce(uint8_t a, float &t, float &p) {
  uint32_t d1, d2;
  if (!msCmd(a, 0x48)) return false;  // D1 (pressão), OSR 4096
  delay(10);
  if (!msAdc(a, d1)) return false;
  if (!msCmd(a, 0x58)) return false;  // D2 (temperatura)
  delay(10);
  if (!msAdc(a, d2)) return false;
  const int64_t dT = (int64_t)d2 - ((int64_t)msC[5] << 8);
  int64_t temp = 2000 + dT * msC[6] / 8388608LL;
  int64_t off = ((int64_t)msC[2] << 16) + (((int64_t)msC[4] * dT) >> 7);
  int64_t sens = ((int64_t)msC[1] << 15) + (((int64_t)msC[3] * dT) >> 8);
  if (temp < 2000) {
    const int64_t t2 = (dT * dT) >> 31;
    int64_t off2 = 5 * (temp - 2000) * (temp - 2000) / 2, sens2 = off2 / 2;
    if (temp < -1500) { off2 += 7 * (temp + 1500) * (temp + 1500); sens2 += 11 * (temp + 1500) * (temp + 1500) / 2; }
    temp -= t2; off -= off2; sens -= sens2;
  }
  const int64_t pr = ((((int64_t)d1 * sens) >> 21) - off) >> 15;  // centésimos de mbar
  t = temp / 100.0f;
  p = pr / 100.0f;
  return p > 300 && p < 1200;
}

/** addr 0 = tenta 0x77 e depois 0x76. */
static bool readMs(uint8_t n, uint8_t addr, Env &e) {
  uint8_t a = addr;
  if (!a) a = msInit(0x77) ? 0x77 : (msInit(0x76) ? 0x76 : 0);
  else if (!msInit(a)) a = 0;
  if (!a) return false;
  float t = 0, p = 0;
  uint8_t ok = 0;
  for (uint8_t i = 0; i < n; i++) {
    float ti, pi;
    if (msOnce(a, ti, pi)) { t += ti; p += pi; ok++; }
  }
  if (!ok) return false;
  e.t = t / ok; e.p = p / ok; e.h = NAN;
  return true;
}

static void applyCal(Env &e) {
  e.t += cfg.tempOffset;
  if (!isnan(e.h)) e.h = constrain(e.h + cfg.humOffset, 0.0f, 100.0f);
  if (!isnan(e.p)) e.p += cfg.presOffset;
}

// ---- leitura de 1 min (modo contínuo): inicia o sensor uma vez por período e depois só dispara a medição
static bool qTried = false, qBme = false;
static uint8_t qMs = 0;

void envQuickReset() { qTried = false; qBme = false; qMs = 0; }

Env readEnvQuick() {
  Env e{false, NAN, NAN, NAN};
  const uint8_t k = cfg.envSensor;
  if (k < 1 || k > 3) return e;
  if (!qTried) {
    qTried = true;
    if (k == 1 || k == 3) {
      qBme = bme.begin(0x76, &Wire) || (k == 1 && bme.begin(0x77, &Wire));
      if (qBme) bme.setSampling(Adafruit_BME280::MODE_FORCED, Adafruit_BME280::SAMPLING_X1, Adafruit_BME280::SAMPLING_X1,
                                Adafruit_BME280::SAMPLING_X1, Adafruit_BME280::FILTER_OFF);
    }
    if (k == 2) qMs = msInit(0x77) ? 0x77 : (msInit(0x76) ? 0x76 : 0);
    if (k == 3) qMs = msInit(0x77) ? 0x77 : 0;
  }
  if (k != 2 && qBme) {
    if (!bme.takeForcedMeasurement()) return e;
    e.t = bme.readTemperature();
    e.h = constrain(bme.readHumidity(), 0.0f, 100.0f);
    e.p = bme.readPressure() / 100.0f;
    e.ok = true;
  }
  if (k >= 2 && qMs) {
    float t, p;
    if (msOnce(qMs, t, p)) {
      if (k == 2) { e.t = t; e.p = p; e.h = NAN; e.ok = true; }
      else if (e.ok) e.p = p;   // BME280 (T e UR) com a pressão do MS5611
    } else if (k == 2) {
      return e;
    }
  }
  if (e.ok) applyCal(e);
  return e;
}

Env readEnv(uint8_t samples) {
  Env e{false, NAN, NAN, NAN};
  const uint8_t n = constrain(samples, 1, 32);
  switch (cfg.envSensor) {
    case 1: e.ok = readBme(n, false, e); break;
    case 2: e.ok = readMs(min<uint8_t>(n, 8), 0, e); break;
    case 3: {  // temperatura e umidade do BME280 (0x76), pressão do MS5611 (0x77)
      Env ms{false, NAN, NAN, NAN};
      e.ok = readBme(n, true, e);
      if (e.ok && readMs(min<uint8_t>(n, 8), 0x77, ms)) e.p = ms.p;
      break;
    }
    default: break;  // 0: sem sensor, só o sinal de vida
  }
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
  if (PIN_VANE_PWR == PIN_NONE) return vaneVector(ux, uy);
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
