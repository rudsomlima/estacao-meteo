// Testes das contas do módulo AHT20 + BMP280 (src/env_math.h). Rodam no computador: pio test -e native
#include <unity.h>
#include "env_math.h"

void setUp() {}
void tearDown() {}

/** Exemplo da folha de dados do BMP280 (Bosch, seção 3.12): calibração e leituras brutas de referência. */
static Bmp280Cal calExemplo() {
  Bmp280Cal c;
  c.T1 = 27504; c.T2 = 26435; c.T3 = -1000;
  c.P1 = 36477; c.P2 = -10685; c.P3 = 3024; c.P4 = 2855; c.P5 = 140; c.P6 = -7; c.P7 = 15500; c.P8 = -14600; c.P9 = 6000;
  return c;
}

static void bmp_temperatura_do_exemplo() {
  double tf;
  const double t = bmp280Temp(calExemplo(), 519888, tf);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 25.08f, (float)t);
}
static void bmp_pressao_do_exemplo() {
  double tf;
  bmp280Temp(calExemplo(), 519888, tf);
  const double p = bmp280Pres(calExemplo(), 415148, tf);
  TEST_ASSERT_FLOAT_WITHIN(1.0f, 100653.0f, (float)p);           // 1006,53 hPa
}
static void bmp_calibracao_little_endian() {
  uint8_t b[24];
  const int16_t v[12] = {27504, 26435, -1000, (int16_t)36477, -10685, 3024, 2855, 140, -7, 15500, -14600, 6000};
  for (int i = 0; i < 12; i++) { b[2 * i] = (uint8_t)(v[i] & 0xFF); b[2 * i + 1] = (uint8_t)((v[i] >> 8) & 0xFF); }
  const Bmp280Cal c = bmp280ParseCal(b);
  TEST_ASSERT_EQUAL_UINT16(27504, c.T1);
  TEST_ASSERT_EQUAL_INT16(-1000, c.T3);
  TEST_ASSERT_EQUAL_UINT16(36477, c.P1);                  // sem sinal: passa de 32767
  TEST_ASSERT_EQUAL_INT16(-14600, c.P8);
  TEST_ASSERT_EQUAL_INT16(6000, c.P9);
}
static void bmp_calibracao_zerada_nao_divide_por_zero() {
  Bmp280Cal c = {};
  TEST_ASSERT_TRUE(bmp280Pres(c, 415148, 128000.0) == 0.0);
}

/** Monta a resposta de 7 bytes do AHT20 para uma umidade e uma temperatura brutas, com o CRC certo. */
static void monta(uint8_t *d, uint32_t rawH, uint32_t rawT, uint8_t estado = 0x1C) {
  d[0] = estado;
  d[1] = (uint8_t)(rawH >> 12); d[2] = (uint8_t)(rawH >> 4);
  d[3] = (uint8_t)(((rawH & 0x0F) << 4) | (rawT >> 16));
  d[4] = (uint8_t)(rawT >> 8); d[5] = (uint8_t)rawT;
  d[6] = aht20Crc(d, 6);
}
static void aht_converte() {
  uint8_t d[7]; float t, h;
  monta(d, 524288, 393216);                               // 50 % e 25 °C
  TEST_ASSERT_TRUE(aht20Convert(d, t, h));
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 50.0f, h);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 25.0f, t);
}
static void aht_extremos() {
  uint8_t d[7]; float t, h;
  monta(d, 0, 0);
  TEST_ASSERT_TRUE(aht20Convert(d, t, h));
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 0.0f, h);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, -50.0f, t);
  monta(d, 1048575, 1048575);
  TEST_ASSERT_TRUE(aht20Convert(d, t, h));
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 100.0f, h);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 150.0f, t);
}
static void aht_crc_errado_e_recusado() {
  uint8_t d[7]; float t, h;
  monta(d, 524288, 393216);
  d[6] ^= 0x01;
  TEST_ASSERT_FALSE(aht20Convert(d, t, h));
}
static void aht_ocupado_e_recusado() {
  uint8_t d[7]; float t, h;
  monta(d, 524288, 393216, 0x9C);                         // bit 7 do estado: medindo
  TEST_ASSERT_FALSE(aht20Convert(d, t, h));
}
static void aht_crc_dos_dados_com_o_crc_da_zero() {
  uint8_t d[7];
  monta(d, 123456, 654321);
  TEST_ASSERT_EQUAL_UINT8(0, aht20Crc(d, 7));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(bmp_temperatura_do_exemplo);
  RUN_TEST(bmp_pressao_do_exemplo);
  RUN_TEST(bmp_calibracao_little_endian);
  RUN_TEST(bmp_calibracao_zerada_nao_divide_por_zero);
  RUN_TEST(aht_converte);
  RUN_TEST(aht_extremos);
  RUN_TEST(aht_crc_errado_e_recusado);
  RUN_TEST(aht_ocupado_e_recusado);
  RUN_TEST(aht_crc_dos_dados_com_o_crc_da_zero);
  return UNITY_END();
}
