// Testes das contas do padrão OMM (src/windmath.h e a parte de relógio de src/logic.h). Rodam no computador: pio test -e native
#include <unity.h>
#include <cmath>
#include "logic.h"
#include "windmath.h"

void setUp() {}
void tearDown() {}

constexpr double D2R = 3.14159265358979323846 / 180.0;
static void addDeg(VecAcc &a, double deg) { a.add(std::cos(deg * D2R), std::sin(deg * D2R)); }
/** Distância angular entre duas direções, em graus (0 a 180). */
static double angDiff(double a, double b) { double d = std::fabs(a - b); d = std::fmod(d, 360.0); return d > 180 ? 360 - d : d; }

// ---------- rajada ----------
static void rajada_vento_constante() {
  GustTracker g; g.reset(3000000);
  for (int i = 1; i <= 20; i++) g.add((int64_t)i * 500000);   // 2 voltas por segundo
  TEST_ASSERT_FLOAT_WITHIN(0.05f, 2.0f, g.hz);
}

static void rajada_isolada() {
  GustTracker g; g.reset(3000000);
  int64_t t = 0;
  for (int i = 0; i < 12; i++) { t += 1000000; g.add(t); }    // 1 volta por segundo durante 12 s
  const float base = g.hz;
  TEST_ASSERT_FLOAT_WITHIN(0.05f, 1.0f, base);
  const int64_t burstStart = t;
  for (int i = 0; i < 8; i++) { t += 250000; g.add(t); }       // 4 voltas por segundo por 2 s
  for (int i = 0; i < 6; i++) { t += 1000000; g.add(t); }      // volta ao normal
  TEST_ASSERT_TRUE(g.hz > 2.5f);
  TEST_ASSERT_TRUE(g.hz <= 4.0f);
  TEST_ASSERT_TRUE(g.atUs > burstStart && g.atUs <= burstStart + 2000000);   // a janela da rajada termina dentro da rajada
}

static void rajada_com_aceleracao_na_janela() {
  // uma volta lenta (2 s) e depois voltas rápidas (0,5 s): a janela de 3 s termina no último pulso e vale a largura exata
  GustTracker g; g.reset(3000000);
  g.add(1000000); g.add(3000000);                       // intervalo de 2 s
  for (int i = 1; i <= 6; i++) g.add(3000000 + (int64_t)i * 500000);   // até 6 s
  // a janela (3 s, 6 s] tem 6 pulsos: 6 voltas em 3 s = 2 Hz
  TEST_ASSERT_FLOAT_WITHIN(0.05f, 2.0f, g.hz);
}

static void rajada_sem_pulsos_suficientes() {
  GustTracker g; g.reset(3000000);
  TEST_ASSERT_FALSE(g.add(1000000));
  TEST_ASSERT_EQUAL_FLOAT(0.0f, g.hz);
}

// ---------- direção ----------
static void direcao_fixa_tem_sigma_zero() {
  VecAcc a;
  for (int i = 0; i < 100; i++) addDeg(a, 123.0);
  double m; float sd;
  TEST_ASSERT_TRUE(a.meanDeg(m)); TEST_ASSERT_TRUE(a.sdDeg(sd));
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 123.0f, (float)m);
  TEST_ASSERT_FLOAT_WITHIN(0.5f, 0.0f, sd);
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 1.0f, a.steady());
}

static void direcoes_espalhadas_dao_sigma_alto() {
  VecAcc a;
  for (int d = 0; d < 360; d += 45) addDeg(a, d);
  float sd;
  TEST_ASSERT_TRUE(a.sdDeg(sd));
  TEST_ASSERT_TRUE(sd > 90.0f);
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 0.0f, a.steady());
}

static void media_atravessa_o_norte() {
  VecAcc a;
  addDeg(a, 350); addDeg(a, 10);
  double m;
  TEST_ASSERT_TRUE(a.meanDeg(m));
  TEST_ASSERT_TRUE(angDiff(m, 0.0) < 0.01);
  float sd;
  TEST_ASSERT_TRUE(a.sdDeg(sd));
  TEST_ASSERT_FLOAT_WITHIN(0.5f, 10.0f, sd);   // dois valores a ±10° da média: σ próximo de 10°
}

static void sigma_precisa_de_duas_amostras() {
  VecAcc a; float sd;
  TEST_ASSERT_FALSE(a.sdDeg(sd));
  addDeg(a, 40);
  TEST_ASSERT_FALSE(a.sdDeg(sd));
}

static void direcao_da_rajada_so_da_janela() {
  DirRing r;
  // 0..4 s: direção 90°; depois 270°. A janela de 3 s que termina em t = 4 s só vê o 90°
  for (int i = 0; i <= 4; i++) r.add((int64_t)i * 1000000, std::cos(90 * D2R), std::sin(90 * D2R));
  for (int i = 5; i <= 8; i++) r.add((int64_t)i * 1000000, std::cos(270 * D2R), std::sin(270 * D2R));
  double d;
  TEST_ASSERT_TRUE(r.meanDeg(4000000, 3000000, d));
  TEST_ASSERT_FLOAT_WITHIN(0.1f, 90.0f, (float)d);
  TEST_ASSERT_TRUE(r.meanDeg(8000000, 3000000, d));
  TEST_ASSERT_FLOAT_WITHIN(0.1f, 270.0f, (float)d);
}

static void direcao_da_rajada_sem_amostra_usa_a_mais_recente() {
  DirRing r;
  r.add(1000000, 1.0, 0.0);   // 0°
  double d;
  TEST_ASSERT_TRUE(r.meanDeg(9000000, 3000000, d));   // nada na janela: usa a última antes do fim
  TEST_ASSERT_TRUE(angDiff(d, 0.0) < 0.1);
  DirRing vazio;
  TEST_ASSERT_FALSE(vazio.meanDeg(9000000, 3000000, d));
}

// ---------- chuva ----------
static void chuva_maximo_por_minuto() {
  RainMin r = {0, 0, 0};
  rainMinTip(r, 10); rainMinTip(r, 10); rainMinTip(r, 10);   // 3 no minuto 10
  rainMinTip(r, 11);                                         // 1 no minuto 11
  rainMinTip(r, 12); rainMinTip(r, 12);                      // 2 no minuto 12
  TEST_ASSERT_EQUAL_UINT16(3, r.max);
  // 0,2 mm por basculada × 3 por minuto × 60 = 36 mm/h
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 36.0f, rainRateMmH(3, 0.2f));
}

static void chuva_take_zera_e_guarda_o_minuto_em_andamento() {
  RainMin r = {0, 0, 0};
  rainMinTip(r, 5); rainMinTip(r, 5);
  TEST_ASSERT_EQUAL_UINT16(2, rainMinTake(r, 5));
  rainMinTip(r, 5);                                           // o minuto continua: 3 no total
  TEST_ASSERT_EQUAL_UINT16(3, rainMinTake(r, 5));
  TEST_ASSERT_EQUAL_UINT16(0, rainMinTake(r, 5));             // mesmo minuto, nada novo: nada a informar
  TEST_ASSERT_EQUAL_UINT16(0, rainMinTake(r, 9));             // minutos depois, sem chuva
  TEST_ASSERT_EQUAL_UINT16(0, rainMinTake(r, 9));
}

static void chuva_sem_basculada() { RainMin r = {0, 0, 0}; TEST_ASSERT_EQUAL_UINT16(0, rainMinTake(r, 3)); TEST_ASSERT_EQUAL_FLOAT(0.0f, rainRateMmH(0, 0.2f)); }

// ---------- ambiente ----------
static void ambiente_media_minimo_maximo() {
  EnvAcc e;
  e.add(20.0f, 60.0f, 1010.0f); e.add(22.0f, 50.0f, 1012.0f); e.add(18.0f, NAN, 1011.0f);
  TEST_ASSERT_EQUAL_UINT16(3, e.n);
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 20.0f, e.t());
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 55.0f, e.h());
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 1011.0f, e.p());
  TEST_ASSERT_EQUAL_FLOAT(18.0f, e.tmin);
  TEST_ASSERT_EQUAL_FLOAT(22.0f, e.tmax);
}

static void ambiente_vazio() { EnvAcc e; TEST_ASSERT_TRUE(std::isnan(e.t())); TEST_ASSERT_TRUE(std::isnan(e.h())); }

static void completude() {
  TEST_ASSERT_EQUAL_UINT8(100, completenessPct(10, 10));
  TEST_ASSERT_EQUAL_UINT8(100, completenessPct(12, 10));
  TEST_ASSERT_EQUAL_UINT8(50, completenessPct(5, 10));
  TEST_ASSERT_EQUAL_UINT8(0, completenessPct(0, 10));
  TEST_ASSERT_EQUAL_UINT8(100, completenessPct(0, 0));
}

// ---------- relógio ----------
static void deriva_em_ppm() {
  TEST_ASSERT_EQUAL_INT32(0, driftPpm(3600, 3600));
  TEST_ASSERT_EQUAL_INT32(10000, driftPpm(3636, 3600));    // adianta 1 %
  TEST_ASSERT_EQUAL_INT32(-10000, driftPpm(3564, 3600));   // atrasa 1 %
  TEST_ASSERT_EQUAL_INT32(CLOCK_MAX_PPM, driftPpm(8000, 3600));    // limitada
  TEST_ASSERT_EQUAL_INT32(-CLOCK_MAX_PPM, driftPpm(1000, 3600));
  TEST_ASSERT_EQUAL_INT32(0, driftPpm(5, 0));
}

static void deriva_mistura() {
  TEST_ASSERT_EQUAL_INT32(8000, driftBlend(0, 8000));       // primeira estimativa
  TEST_ASSERT_EQUAL_INT32(6000, driftBlend(8000, 4000));
}

static void sono_corrigido_pela_deriva() {
  TEST_ASSERT_EQUAL_UINT32(600, sleepWithDrift(600, 0));
  TEST_ASSERT_EQUAL_UINT32(606, sleepWithDrift(600, 10000));   // o relógio adianta 1 %: programa 1 % a mais
  TEST_ASSERT_EQUAL_UINT32(594, sleepWithDrift(600, -10000));
  TEST_ASSERT_EQUAL_UINT32(1, sleepWithDrift(0, 0));
}

static void alinha_na_fronteira() {
  // 10 min: de 10:03:20 (36200 s do dia) faltam 400 s para 10:10
  TEST_ASSERT_EQUAL_UINT32(400, secondsToBoundary(36200, 600, 60));
  TEST_ASSERT_EQUAL_UINT32(600, secondsToBoundary(36000, 600, 60));      // exatamente na fronteira: o período inteiro
  TEST_ASSERT_EQUAL_UINT32(630, secondsToBoundary(36570, 600, 60));      // faltam 30 s: pula para a seguinte (30 + 600)
  TEST_ASSERT_EQUAL_UINT32(600, secondsToBoundary(0, 600, 60));          // relógio não acertado
  TEST_ASSERT_EQUAL_UINT32(5, secondsToBoundary(36595, 600, 1));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(rajada_vento_constante);
  RUN_TEST(rajada_isolada);
  RUN_TEST(rajada_com_aceleracao_na_janela);
  RUN_TEST(rajada_sem_pulsos_suficientes);
  RUN_TEST(direcao_fixa_tem_sigma_zero);
  RUN_TEST(direcoes_espalhadas_dao_sigma_alto);
  RUN_TEST(media_atravessa_o_norte);
  RUN_TEST(sigma_precisa_de_duas_amostras);
  RUN_TEST(direcao_da_rajada_so_da_janela);
  RUN_TEST(direcao_da_rajada_sem_amostra_usa_a_mais_recente);
  RUN_TEST(chuva_maximo_por_minuto);
  RUN_TEST(chuva_take_zera_e_guarda_o_minuto_em_andamento);
  RUN_TEST(chuva_sem_basculada);
  RUN_TEST(ambiente_media_minimo_maximo);
  RUN_TEST(ambiente_vazio);
  RUN_TEST(completude);
  RUN_TEST(deriva_em_ppm);
  RUN_TEST(deriva_mistura);
  RUN_TEST(sono_corrigido_pela_deriva);
  RUN_TEST(alinha_na_fronteira);
  return UNITY_END();
}
