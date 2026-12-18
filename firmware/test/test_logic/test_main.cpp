// Testes das regras puras do firmware (src/logic.h). Rodam no computador: pio test -e native
#include <unity.h>
#include "logic.h"

void setUp() {}
void tearDown() {}

static void pinos_padrao_valem() { TEST_ASSERT_TRUE(pinsValid(SCH_DEF_pin_sda, SCH_DEF_pin_scl, SCH_DEF_pin_wind, SCH_DEF_pin_rain, SCH_DEF_pin_vbat, SCH_DEF_pin_i2c_pwr)); }
static void pino_repetido_e_recusado() { TEST_ASSERT_FALSE(pinsValid(6, 7, 4, 4, 0, PIN_NONE)); }
static void pino_de_boot_e_recusado() { TEST_ASSERT_FALSE(pinsValid(6, 7, 9, 3, 0, PIN_NONE)); }
static void chuva_precisa_acordar() { TEST_ASSERT_FALSE(pinsValid(6, 7, 4, 10, 0, PIN_NONE)); }
static void bateria_precisa_ser_adc1() { TEST_ASSERT_FALSE(pinsValid(6, 7, 4, 3, 5, PIN_NONE)); }
static void opcionais_sem_uso() { TEST_ASSERT_TRUE(pinsValid(6, 7, 4, 3, PIN_NONE, PIN_NONE)); }
static void sda_nao_pode_ficar_sem_uso() { TEST_ASSERT_FALSE(pinsValid(PIN_NONE, 7, 4, 3, 0, PIN_NONE)); }

static void bateria_histerese() {
  uint8_t lvl = 0; bool chg = false;
  batteryStep(lvl, chg, 3.54f, 3.55f, 3.2f, 0); TEST_ASSERT_EQUAL_UINT8(1, lvl);   // entra em economia
  batteryStep(lvl, chg, 3.58f, 3.55f, 3.2f, 0); TEST_ASSERT_EQUAL_UINT8(1, lvl);   // dentro da folga: continua
  batteryStep(lvl, chg, 3.61f, 3.55f, 3.2f, 0); TEST_ASSERT_EQUAL_UINT8(0, lvl);   // passou da folga: volta
  batteryStep(lvl, chg, 3.1f, 3.55f, 3.2f, 0);  TEST_ASSERT_EQUAL_UINT8(2, lvl);   // crítico
  batteryStep(lvl, chg, 3.22f, 3.55f, 3.2f, 0); TEST_ASSERT_EQUAL_UINT8(2, lvl);
  batteryStep(lvl, chg, 3.3f, 3.55f, 3.2f, 0);  TEST_ASSERT_EQUAL_UINT8(1, lvl);   // sai do crítico para a economia
}

static void sem_bateria_nao_e_critico() {
  uint8_t lvl = 2; bool chg = true;
  batteryStep(lvl, chg, 1.1f, 3.55f, 3.2f, 4.0f);
  TEST_ASSERT_EQUAL_UINT8(0, lvl);
  TEST_ASSERT_FALSE(chg);
  lvl = 2;
  batteryStep(lvl, chg, 0.0f / 0.0f, 3.55f, 3.2f, 0);  // leitura inválida (NaN)
  TEST_ASSERT_EQUAL_UINT8(0, lvl);
}

static void carregando_com_folga() {
  uint8_t lvl = 0; bool chg = false;
  batteryStep(lvl, chg, 4.10f, 3.55f, 3.2f, 4.1f); TEST_ASSERT_TRUE(chg);
  batteryStep(lvl, chg, 4.07f, 3.55f, 3.2f, 4.1f); TEST_ASSERT_TRUE(chg);
  batteryStep(lvl, chg, 4.04f, 3.55f, 3.2f, 4.1f); TEST_ASSERT_FALSE(chg);
}

static void intervalos() {
  TEST_ASSERT_EQUAL_UINT32(600, intervalFor(10, 0, false, 5, 3));
  TEST_ASSERT_EQUAL_UINT32(1800, intervalFor(10, 1, false, 5, 3));
  TEST_ASSERT_EQUAL_UINT32(300, intervalFor(10, 0, true, 5, 3));
  TEST_ASSERT_EQUAL_UINT32(120, intervalFor(2, 0, true, 5, 3));   // carregando nunca alonga o intervalo
  TEST_ASSERT_EQUAL_UINT32(600, intervalFor(10, 1, false, 5, 0)); // fator 0 vale como 1
}

static void vento() {
  TEST_ASSERT_EQUAL_FLOAT(0, windSpeed(0, 1.4f, 0.3f, 1));       // rotor parado: zero, sem o vento de partida
  TEST_ASSERT_FLOAT_WITHIN(1e-5, 3.1f, windSpeed(2, 1.4f, 0.3f, 1));
  TEST_ASSERT_FLOAT_WITHIN(1e-5, 1.4f, windSpeed(2, 1.4f, 0, 2));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(pinos_padrao_valem);
  RUN_TEST(pino_repetido_e_recusado);
  RUN_TEST(pino_de_boot_e_recusado);
  RUN_TEST(chuva_precisa_acordar);
  RUN_TEST(bateria_precisa_ser_adc1);
  RUN_TEST(opcionais_sem_uso);
  RUN_TEST(sda_nao_pode_ficar_sem_uso);
  RUN_TEST(bateria_histerese);
  RUN_TEST(sem_bateria_nao_e_critico);
  RUN_TEST(carregando_com_folga);
  RUN_TEST(intervalos);
  RUN_TEST(vento);
  return UNITY_END();
}
