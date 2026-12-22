#pragma once
/**
 * Contas puras do módulo AHT20 + BMP280 (sem Arduino nem Wire, para testar no computador: pio test -e native).
 * A leitura em si (I²C) fica em sensors.cpp.
 *
 * BMP280: calibração e compensação em ponto flutuante duplo, como na folha de dados da Bosch (seção 3.11.3).
 * AHT20: 20 bits de umidade e 20 bits de temperatura, mais CRC-8 (polinômio 0x31, partida 0xFF).
 */
#include <stdint.h>
#include <math.h>

struct Bmp280Cal {
  uint16_t T1; int16_t T2, T3;
  uint16_t P1; int16_t P2, P3, P4, P5, P6, P7, P8, P9;
};

/** Os 24 bytes lidos a partir do registrador 0x88, na ordem do chip (little-endian). */
inline Bmp280Cal bmp280ParseCal(const uint8_t *b) {
  auto u = [&](int i) { return (uint16_t)(b[i] | (b[i + 1] << 8)); };
  auto s = [&](int i) { return (int16_t)u(i); };
  Bmp280Cal c;
  c.T1 = u(0);  c.T2 = s(2);  c.T3 = s(4);
  c.P1 = u(6);  c.P2 = s(8);  c.P3 = s(10); c.P4 = s(12); c.P5 = s(14);
  c.P6 = s(16); c.P7 = s(18); c.P8 = s(20); c.P9 = s(22);
  return c;
}

/** Temperatura em °C a partir da leitura bruta de 20 bits. `tFine` serve de entrada para a pressão. */
inline double bmp280Temp(const Bmp280Cal &c, int32_t adcT, double &tFine) {
  const double v1 = (adcT / 16384.0 - c.T1 / 1024.0) * c.T2;
  const double d = adcT / 131072.0 - c.T1 / 8192.0;
  const double v2 = d * d * c.T3;
  tFine = v1 + v2;
  return tFine / 5120.0;
}

/** Pressão em Pa a partir da leitura bruta de 20 bits e do `tFine` da temperatura. 0 se a calibração for inválida. */
inline double bmp280Pres(const Bmp280Cal &c, int32_t adcP, double tFine) {
  double v1 = tFine / 2.0 - 64000.0;
  double v2 = v1 * v1 * c.P6 / 32768.0;
  v2 = v2 + v1 * c.P5 * 2.0;
  v2 = v2 / 4.0 + c.P4 * 65536.0;
  v1 = (c.P3 * v1 * v1 / 524288.0 + c.P2 * v1) / 524288.0;
  v1 = (1.0 + v1 / 32768.0) * c.P1;
  if (v1 == 0.0) return 0.0;
  double p = 1048576.0 - adcP;
  p = (p - v2 / 4096.0) * 6250.0 / v1;
  v1 = c.P9 * p * p / 2147483648.0;
  v2 = p * c.P8 / 32768.0;
  return p + (v1 + v2 + c.P7) / 16.0;
}

/** CRC-8 do AHT20 sobre os 6 primeiros bytes da resposta; compare com o sétimo. */
inline uint8_t aht20Crc(const uint8_t *d, int n) {
  uint8_t crc = 0xFF;
  for (int i = 0; i < n; i++) {
    crc ^= d[i];
    for (int b = 0; b < 8; b++) crc = (crc & 0x80) ? (uint8_t)((crc << 1) ^ 0x31) : (uint8_t)(crc << 1);
  }
  return crc;
}

/** Resposta de 7 bytes (estado, 20 bits de umidade, 20 bits de temperatura, CRC). false se o CRC não confere ou o chip está ocupado. */
inline bool aht20Convert(const uint8_t *d, float &tC, float &rh) {
  if (d[0] & 0x80) return false;                       // ainda medindo
  if (aht20Crc(d, 6) != d[6]) return false;
  const uint32_t rawH = ((uint32_t)d[1] << 12) | ((uint32_t)d[2] << 4) | (d[3] >> 4);
  const uint32_t rawT = ((uint32_t)(d[3] & 0x0F) << 16) | ((uint32_t)d[4] << 8) | d[5];
  rh = rawH * 100.0f / 1048576.0f;
  tC = rawT * 200.0f / 1048576.0f - 50.0f;
  return true;
}
