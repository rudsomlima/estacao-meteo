// Testes das regras puras do firmware (src/logic.h). Rodam no computador: pio test -e native
#include <unity.h>
#include "logic.h"

void setUp() {}
void tearDown() {}

static void pinos_padrao_valem() { TEST_ASSERT_TRUE(pinsValid(SCH_DEF_pin_sda, SCH_DEF_pin_scl, SCH_DEF_pin_wind, SCH_DEF_pin_rain, SCH_DEF_pin_vbat, SCH_DEF_pin_i2c_pwr, SCH_DEF_pin_vane_pwr, SCH_DEF_pin_vbat_en)); }
static void chave_do_divisor() {
  TEST_ASSERT_TRUE(pinsValid(6, 7, 4, 3, 0, 10, 5, 1));          // os pinos da placa impressa (pcb/)
  TEST_ASSERT_FALSE(pinsValid(6, 7, 4, 3, 0, 10, 5, 0));         // repete a bateria
  TEST_ASSERT_FALSE(pinsValid(6, 7, 4, 3, 0, 10, 5, 8));         // pino de boot
}
static void pino_repetido_e_recusado() { TEST_ASSERT_FALSE(pinsValid(6, 7, 4, 4, 0, PIN_NONE, PIN_NONE)); }
static void pino_de_boot_e_recusado() { TEST_ASSERT_FALSE(pinsValid(6, 7, 9, 3, 0, PIN_NONE, PIN_NONE)); }
static void chuva_precisa_acordar() { TEST_ASSERT_FALSE(pinsValid(6, 7, 4, 10, 0, PIN_NONE, PIN_NONE)); }
static void bateria_precisa_ser_adc1() { TEST_ASSERT_FALSE(pinsValid(6, 7, 4, 3, 5, PIN_NONE, PIN_NONE)); }
static void opcionais_sem_uso() { TEST_ASSERT_TRUE(pinsValid(6, 7, 4, 3, PIN_NONE, PIN_NONE, PIN_NONE)); }
static void pino_da_biruta() {
  TEST_ASSERT_TRUE(pinsValid(6, 7, 4, 3, 0, PIN_NONE, 5));       // GPIO5 livre
  TEST_ASSERT_FALSE(pinsValid(6, 7, 4, 3, 0, PIN_NONE, 4));      // repete o anemômetro
  TEST_ASSERT_FALSE(pinsValid(6, 7, 4, 3, 0, 1, 1));             // repete a alimentação I²C
  TEST_ASSERT_FALSE(pinsValid(6, 7, 4, 3, 0, PIN_NONE, 9));      // pino de boot
}
static void sda_nao_pode_ficar_sem_uso() { TEST_ASSERT_FALSE(pinsValid(PIN_NONE, 7, 4, 3, 0, PIN_NONE, PIN_NONE)); }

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

static void orcamento_de_blocos() {
  TEST_ASSERT_EQUAL_UINT8(10, blockBudget(0, false, -60));   // normal, sinal bom
  TEST_ASSERT_EQUAL_UINT8(10, blockBudget(1, true, -70));    // economia mas carregando
  TEST_ASSERT_EQUAL_UINT8(1, blockBudget(1, false, -60));    // economia
  TEST_ASSERT_EQUAL_UINT8(1, blockBudget(0, false, -80));    // sinal fraco
  TEST_ASSERT_EQUAL_UINT8(1, blockBudget(2, true, -50));     // crítico
}

static void recuo_progressivo() {
  TEST_ASSERT_EQUAL_UINT8(0, backoffSkips(0, 600));
  TEST_ASSERT_EQUAL_UINT8(1, backoffSkips(1, 600));
  TEST_ASSERT_EQUAL_UINT8(2, backoffSkips(2, 600));
  TEST_ASSERT_EQUAL_UINT8(4, backoffSkips(3, 600));
  TEST_ASSERT_EQUAL_UINT8(5, backoffSkips(4, 600));          // limitado: 6 ciclos de 10 min = 60 min
  TEST_ASSERT_EQUAL_UINT8(5, backoffSkips(200, 600));
  TEST_ASSERT_EQUAL_UINT8(0, backoffSkips(5, 3600));         // intervalo de 1 h: sem recuo
  TEST_ASSERT_EQUAL_UINT8(59, backoffSkips(200, 60));        // intervalo de 1 min: até 60 min
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(pinos_padrao_valem);
  RUN_TEST(pino_repetido_e_recusado);
  RUN_TEST(pino_de_boot_e_recusado);
  RUN_TEST(chuva_precisa_acordar);
  RUN_TEST(bateria_precisa_ser_adc1);
  RUN_TEST(opcionais_sem_uso);
  RUN_TEST(chave_do_divisor);
  RUN_TEST(pino_da_biruta);
  RUN_TEST(sda_nao_pode_ficar_sem_uso);
  RUN_TEST(bateria_histerese);
  RUN_TEST(sem_bateria_nao_e_critico);
  RUN_TEST(carregando_com_folga);
  RUN_TEST(intervalos);
  RUN_TEST(vento);
  RUN_TEST(orcamento_de_blocos);
  RUN_TEST(recuo_progressivo);
  return UNITY_END();
}
