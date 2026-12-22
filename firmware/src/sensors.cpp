#include "sensors.h"
#include "console.h"
#include "usblink.h"
#include <Adafruit_BME280.h>
#include "env_math.h"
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

// ---------------- módulo AHT20 + BMP280 ----------------
// Sem biblioteca: o BMP280 usa a mesma conta do BME280 (a Adafruit recusa o chip pelo ID 0x58), e o AHT20 são três comandos.
// A temperatura vem do AHT20 (±0,3 °C, contra ±1 °C do BMP280), junto com a umidade; a pressão vem do BMP280.
static uint8_t bmpAddr = 0;
static Bmp280Cal bmpCal;

static bool i2cReadReg(uint8_t addr, uint8_t reg, uint8_t *buf, uint8_t n) {
  Wire.beginTransmission(addr); Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom(addr, n) != n) return false;
  for (uint8_t i = 0; i < n; i++) buf[i] = Wire.read();
  return true;
}
static bool i2cWriteReg(uint8_t addr, uint8_t reg, uint8_t val) {
  Wire.beginTransmission(addr); Wire.write(reg); Wire.write(val);
  return Wire.endTransmission() == 0;
}

/** Inicia os dois chips: o AHT20 (calibração de fábrica carregada) e o BMP280 (ID, calibração e filtro desligado). */
static bool ahtBmpInit() {
  delay(40);  // o AHT20 pede 40 ms depois de ligar até aceitar comandos
  uint8_t st;
  if (Wire.requestFrom(AHT20_ADDR, (uint8_t)1) != 1) return false;
  st = Wire.read();
  if (!(st & 0x08)) {  // calibração ainda não carregada: comando de inicialização
    Wire.beginTransmission(AHT20_ADDR); Wire.write(0xBE); Wire.write(0x08); Wire.write(0x00);
    if (Wire.endTransmission() != 0) return false;
    delay(10);
  }
  bmpAddr = 0;
  for (uint8_t a : {(uint8_t)0x76, (uint8_t)0x77}) {
    uint8_t id;
    if (!i2cReadReg(a, 0xD0, &id, 1) || (id != 0x58 && id != 0x57 && id != 0x56)) continue;  // 0x58 é o de série
    uint8_t c[24];
    if (!i2cReadReg(a, 0x88, c, 24)) continue;
    bmpCal = bmp280ParseCal(c);
    if (bmpCal.T1 == 0 || bmpCal.P1 == 0) continue;   // calibração vazia: chip ou fiação com problema
    bmpAddr = a;
    break;
  }
  if (!bmpAddr) return false;
  return i2cWriteReg(bmpAddr, 0xF5, 0x00);   // sem filtro nem espera entre medidas
}

/** Uma medida: dispara o AHT20 (~80 ms) e o BMP280 em modo forçado (x1, ~7 ms) e lê os dois. */
static bool ahtBmpMeasure(float &t, float &h, float &p) {
  Wire.beginTransmission(AHT20_ADDR); Wire.write(0xAC); Wire.write(0x33); Wire.write(0x00);
  if (Wire.endTransmission() != 0) return false;
  if (!i2cWriteReg(bmpAddr, 0xF4, 0x25)) return false;   // temperatura x1, pressão x1, forçado
  delay(80);
  uint8_t d[7];
  bool ok = false;
  for (int i = 0; i < 6 && !ok; i++) {
    if (Wire.requestFrom(AHT20_ADDR, (uint8_t)7) == 7) {
      for (auto &b : d) b = Wire.read();
      ok = aht20Convert(d, t, h);
      if (!ok && (d[0] & 0x80)) delay(10);   // ainda medindo: espera mais um pouco
      else if (!ok) return false;            // CRC errado
    } else delay(10);
  }
  if (!ok) return false;
  uint8_t r[6];
  if (!i2cReadReg(bmpAddr, 0xF7, r, 6)) return false;
  const int32_t adcP = ((int32_t)r[0] << 12) | ((int32_t)r[1] << 4) | (r[2] >> 4);
  const int32_t adcT = ((int32_t)r[3] << 12) | ((int32_t)r[4] << 4) | (r[5] >> 4);
  if (adcP == 0x80000 || adcT == 0x80000) return false;  // 0x80000 = medida ainda não feita (valor de reset)
  double tFine;
  bmp280Temp(bmpCal, adcT, tFine);
  const double pa = bmp280Pres(bmpCal, adcP, tFine);
  if (pa < 30000.0 || pa > 110000.0) return false;       // fora da faixa do chip (300 a 1100 hPa): leitura inválida
  p = (float)(pa / 100.0);
  return true;
}

// ---------------- sensor de ambiente configurado (BME280, ou AHT20 + BMP280) ----------------
static bool envInit() {
  if (cfg.envSensor == ENV_AHT20_BMP280) return ahtBmpInit();
  if (!(bme.begin(0x76, &Wire) || bme.begin(0x77, &Wire))) return false;
  bme.setSampling(Adafruit_BME280::MODE_FORCED, Adafruit_BME280::SAMPLING_X1, Adafruit_BME280::SAMPLING_X1,
                  Adafruit_BME280::SAMPLING_X1, Adafruit_BME280::FILTER_OFF);
  return true;
}

static bool envMeasure(float &t, float &h, float &p) {
  if (cfg.envSensor == ENV_AHT20_BMP280) return ahtBmpMeasure(t, h, p);
  if (!bme.takeForcedMeasurement()) return false;
  t = bme.readTemperature();
  h = bme.readHumidity();
  p = bme.readPressure() / 100.0f;
  return true;
}

static bool readEnvSensor(uint8_t n, Env &e) {
  if (!envInit()) return false;
  if (cfg.envSensor == ENV_AHT20_BMP280) n = min<uint8_t>(n, 4);   // cada medida do AHT20 leva ~80 ms
  float st = 0, sh = 0, sp = 0;
  uint8_t good = 0;
  for (uint8_t i = 0; i < n; i++) {
    float t, h, p;
    if (envMeasure(t, h, p)) { st += t; sh += h; sp += p; good++; }
    if (cfg.envSensor != ENV_AHT20_BMP280) delay(15);
  }
  if (!good) return false;
  e.t = st / good; e.h = constrain(sh / good, 0.0f, 100.0f); e.p = sp / good;
  return true;
}

static void applyCal(Env &e) {
  e.t += cfg.tempOffset;
  if (!isnan(e.h)) e.h = constrain(e.h + cfg.humOffset, 0.0f, 100.0f);
  if (!isnan(e.p)) e.p += cfg.presOffset;
}

// ---- leitura de 1 min (modo contínuo): inicia o sensor uma vez por período e depois só dispara a medição
static bool qTried = false, qOk = false;

void envQuickReset() { qTried = false; qOk = false; }

Env readEnvQuick() {
  Env e{false, NAN, NAN, NAN};
  if (!cfg.envSensor) return e;
  if (!qTried) {
    qTried = true;
    qOk = envInit();
  }
  float t, h, p;
  if (!qOk || !envMeasure(t, h, p)) return e;
  e.t = t;
  e.h = constrain(h, 0.0f, 100.0f);
  e.p = p;
  e.ok = true;
  applyCal(e);
  return e;
}

Env readEnv(uint8_t samples) {
  Env e{false, NAN, NAN, NAN};
  const uint8_t n = constrain(samples, 1, 32);
  if (cfg.envSensor) e.ok = readEnvSensor(n, e);   // 0: sem sensor, só o sinal de vida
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
  if (on) { delay(10); return; }  // o AS5600 leva até ~10 ms para ligar; o BME280, ~2 ms; o AHT20 espera os 40 ms dele na partida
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
