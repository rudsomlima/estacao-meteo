// Testes do núcleo do diário na flash (src/datalog_core.h). Rodam no computador: pio test -e native
#include <unity.h>
#include <vector>
#include "datalog_core.h"

void setUp() {}
void tearDown() {}

/** Flash simulada: apagar põe 0xFF, gravar só desliga bits (como a flash de verdade) e gravar em cima de dado é um erro do teste. */
struct RamFlash : LogFlash {
  std::vector<uint8_t> mem;
  uint32_t nsec;
  int failWriteAfter = -1;   // simula queda de energia: depois de N gravações, as seguintes falham
  int erases = 0;
  explicit RamFlash(uint32_t sectors) : mem(sectors * LOG_SECTOR, 0xFF), nsec(sectors) {}
  uint32_t sectors() const override { return nsec; }
  bool read(uint32_t off, void *buf, uint32_t n) override { memcpy(buf, &mem[off], n); return true; }
  bool write(uint32_t off, const void *buf, uint32_t n) override {
    if (failWriteAfter == 0) return false;
    if (failWriteAfter > 0) failWriteAfter--;
    const uint8_t *p = (const uint8_t *)buf;
    for (uint32_t i = 0; i < n; i++) {
      TEST_ASSERT_EQUAL_HEX8_MESSAGE(0xFF, mem[off + i], "gravou em cima de um byte nao apagado");
      mem[off + i] = p[i];
    }
    return true;
  }
  bool eraseSector(uint32_t s) override { memset(&mem[s * LOG_SECTOR], 0xFF, LOG_SECTOR); erases++; return true; }
};

static LogRecord rec(uint32_t seq) {
  LogRecord r;
  r.seq = seq; r.ts = 1800000000u + seq * 600; r.temp = (int16_t)(200 + seq % 50); r.vbat = 3900; r.pid = 7;
  return r;
}
static uint32_t appendRange(LogRing &g, uint32_t from, uint32_t to) {  // grava seq from..to
  std::vector<LogRecord> v;
  for (uint32_t s = from; s <= to; s++) v.push_back(rec(s));
  return g.append(v.data(), (uint32_t)v.size());
}

static void registro_empacota_e_desempacota() {
  LogRecord a = rec(42);
  a.temp = logI16(-12.3f, 10); a.hum = logU16(87.4f, 10); a.pres = logU16(835.1f, 10); a.dir = logU16(359.9f, 10);
  a.dsd = logU8(33.4f); a.flags = LOGF_NOCLOCK; a.gat = 599; a.rain = logU16(0.28f, 100); a.n = 250;
  uint8_t b[LOG_REC];
  logPack(a, b);
  LogRecord c;
  TEST_ASSERT_TRUE(logUnpack(b, c));
  TEST_ASSERT_EQUAL_UINT32(42, c.seq);
  TEST_ASSERT_EQUAL_INT16(-123, c.temp);
  TEST_ASSERT_FLOAT_WITHIN(1e-4, -12.3f, logF(c.temp, 10.0f));
  TEST_ASSERT_FLOAT_WITHIN(1e-4, 87.4f, logF(c.hum, 10.0f));
  TEST_ASSERT_FLOAT_WITHIN(1e-3, 359.9f, logF(c.dir, 10.0f));
  TEST_ASSERT_EQUAL_UINT8(LOGF_NOCLOCK, c.flags);
  TEST_ASSERT_FLOAT_WITHIN(1e-4, 0.28f, logF(c.rain, 100.0f));
  TEST_ASSERT_EQUAL_UINT8(7, c.pid);
}

static void vazio_vira_nan() {
  LogRecord a;  // tudo vazio por padrão
  uint8_t b[LOG_REC];
  logPack(a, b);
  LogRecord c;
  TEST_ASSERT_TRUE(logUnpack(b, c));
  TEST_ASSERT_TRUE(std::isnan(logF(c.temp, 10.0f)));
  TEST_ASSERT_TRUE(std::isnan(logF(c.hum, 10.0f)));
  TEST_ASSERT_TRUE(std::isnan(logF(c.dsd)));
  TEST_ASSERT_EQUAL_UINT16(LOG_EMPTY_U16, logU16(NAN, 10));
  TEST_ASSERT_EQUAL_UINT16(LOG_EMPTY_U16, logU16(-1.0f, 10));   // negativo não cabe em campo sem sinal
  TEST_ASSERT_EQUAL_INT16(LOG_EMPTY_I16, logI16(NAN, 10));
}

static void crc_recusa_registro_corrompido() {
  uint8_t b[LOG_REC];
  logPack(rec(5), b);
  b[9] ^= 0x40;
  LogRecord c;
  TEST_ASSERT_FALSE(logUnpack(b, c));
  memset(b, 0xFF, sizeof(b));  // registro apagado
  TEST_ASSERT_FALSE(logUnpack(b, c));
}

static void particao_virgem_comeca_um_diario() {
  RamFlash f(8);
  LogRing g;
  TEST_ASSERT_TRUE(g.open(f, 1234));
  TEST_ASSERT_EQUAL_UINT32(1234, g.logId());
  TEST_ASSERT_EQUAL_UINT32(1, g.nextSeq());
  TEST_ASSERT_EQUAL_UINT32(1, g.firstSeq());
  LogRecord out[4];
  TEST_ASSERT_EQUAL_UINT32(0, g.read(1, out, 4));
}

static void grava_e_le_de_volta() {
  RamFlash f(8);
  LogRing g;
  g.open(f, 99);
  TEST_ASSERT_EQUAL_UINT32(10, appendRange(g, 1, 10));
  TEST_ASSERT_EQUAL_UINT32(11, g.nextSeq());
  LogRecord out[16];
  TEST_ASSERT_EQUAL_UINT32(10, g.read(1, out, 16));
  TEST_ASSERT_EQUAL_UINT32(1, out[0].seq);
  TEST_ASSERT_EQUAL_UINT32(10, out[9].seq);
  TEST_ASSERT_EQUAL_UINT32(4, g.read(7, out, 16));   // do meio até o fim
  TEST_ASSERT_EQUAL_UINT32(7, out[0].seq);
  TEST_ASSERT_EQUAL_UINT32(3, g.read(1, out, 3));    // limitado pelo tamanho do vetor
  TEST_ASSERT_EQUAL_UINT32(0, g.read(11, out, 16));  // nada além do fim
}

static void recusa_seq_fora_de_ordem() {
  RamFlash f(4);
  LogRing g;
  g.open(f, 1);
  LogRecord r = rec(5);   // o próximo seria 1
  TEST_ASSERT_EQUAL_UINT32(0, g.append(&r, 1));
}

static void reabre_e_continua_de_onde_parou() {
  RamFlash f(8);
  {
    LogRing g;
    g.open(f, 777);
    appendRange(g, 1, 150);  // passa de um setor (102)
  }
  LogRing h;
  TEST_ASSERT_TRUE(h.open(f, 555));   // o id novo é ignorado: já existe um diário
  TEST_ASSERT_EQUAL_UINT32(777, h.logId());
  TEST_ASSERT_EQUAL_UINT32(151, h.nextSeq());
  TEST_ASSERT_EQUAL_UINT32(1, h.firstSeq());
  TEST_ASSERT_EQUAL_UINT32(1, appendRange(h, 151, 151));
  LogRecord out[200];
  TEST_ASSERT_EQUAL_UINT32(151, h.read(1, out, 200));
  TEST_ASSERT_EQUAL_UINT32(151, out[150].seq);
}

static void anel_cheio_apaga_o_mais_antigo() {
  RamFlash f(3);  // 3 setores = 306 registros
  LogRing g;
  g.open(f, 5);
  const uint32_t total = 3 * LOG_PER_SECTOR + 50;   // dá a volta
  appendRange(g, 1, total);
  TEST_ASSERT_EQUAL_UINT32(total + 1, g.nextSeq());
  // o primeiro setor foi reaproveitado: as primeiras 102 leituras sumiram
  TEST_ASSERT_EQUAL_UINT32(LOG_PER_SECTOR + 1, g.firstSeq());
  LogRecord out[400];
  const uint32_t got = g.read(1, out, 400);   // pede do começo: recebe do mais antigo que sobrou
  TEST_ASSERT_EQUAL_UINT32(total - LOG_PER_SECTOR, got);
  TEST_ASSERT_EQUAL_UINT32(LOG_PER_SECTOR + 1, out[0].seq);
  TEST_ASSERT_EQUAL_UINT32(total, out[got - 1].seq);
  // e reabrir acha o mesmo fim
  LogRing h;
  h.open(f, 9);
  TEST_ASSERT_EQUAL_UINT32(total + 1, h.nextSeq());
  TEST_ASSERT_EQUAL_UINT32(LOG_PER_SECTOR + 1, h.firstSeq());
}

static void queda_no_meio_de_um_registro_nao_perde_o_resto() {
  RamFlash f(4);
  LogRing g;
  g.open(f, 3);
  appendRange(g, 1, 5);
  // a gravação do registro 6 morre antes de terminar: simula um registro pela metade escrevendo só alguns bytes
  uint8_t b[LOG_REC];
  logPack(rec(6), b);
  const uint32_t off = LOG_HDR + 5 * LOG_REC;
  memcpy(&f.mem[off], b, 12);
  LogRing h;
  h.open(f, 3);
  TEST_ASSERT_EQUAL_UINT32(6, h.nextSeq());          // o rasgado não conta
  TEST_ASSERT_EQUAL_UINT32(2, appendRange(h, 6, 7)); // continua no setor seguinte, sem gravar em cima do lixo
  LogRecord out[10];
  TEST_ASSERT_EQUAL_UINT32(2, h.read(6, out, 10));
  TEST_ASSERT_EQUAL_UINT32(6, out[0].seq);
  // as cinco primeiras continuam lidas
  TEST_ASSERT_EQUAL_UINT32(5, h.read(1, out, 5));
}

static void queda_no_cabecalho_do_setor_novo() {
  RamFlash f(4);
  LogRing g;
  g.open(f, 8);
  appendRange(g, 1, LOG_PER_SECTOR);        // o primeiro setor fica cheio
  f.failWriteAfter = 0;                      // o cabeçalho do segundo setor não chega a ser gravado
  LogRecord r = rec(LOG_PER_SECTOR + 1);
  TEST_ASSERT_EQUAL_UINT32(0, g.append(&r, 1));
  f.failWriteAfter = -1;
  LogRing h;
  h.open(f, 8);
  TEST_ASSERT_EQUAL_UINT32(LOG_PER_SECTOR + 1, h.nextSeq());   // nada se perdeu do que já estava gravado
  TEST_ASSERT_EQUAL_UINT32(1, appendRange(h, LOG_PER_SECTOR + 1, LOG_PER_SECTOR + 1));
  LogRecord out[3];
  TEST_ASSERT_EQUAL_UINT32(2, h.read(LOG_PER_SECTOR, out, 3));
}

static void lixo_na_particao_e_ignorado() {
  RamFlash f(4);
  for (size_t i = 0; i < f.mem.size(); i++) f.mem[i] = (uint8_t)(i * 31 + 7);   // sobra de outro uso da partição
  LogRing g;
  TEST_ASSERT_TRUE(g.open(f, 4242));
  TEST_ASSERT_EQUAL_UINT32(4242, g.logId());
  TEST_ASSERT_EQUAL_UINT32(1, g.nextSeq());
  TEST_ASSERT_EQUAL_UINT32(3, appendRange(g, 1, 3));    // apaga o setor antes de usar: nada de gravar em cima do lixo
  LogRecord out[4];
  TEST_ASSERT_EQUAL_UINT32(3, g.read(1, out, 4));
}

static void capacidade_da_particao_padrao() {
  RamFlash f(352);   // 1408 KB
  LogRing g;
  g.open(f, 1);
  TEST_ASSERT_EQUAL_UINT32(352 * 102, g.capacity());     // 35 904 leituras
  TEST_ASSERT_TRUE(g.capacity() / 144 >= 249);            // ~250 dias a cada 10 min
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(registro_empacota_e_desempacota);
  RUN_TEST(vazio_vira_nan);
  RUN_TEST(crc_recusa_registro_corrompido);
  RUN_TEST(particao_virgem_comeca_um_diario);
  RUN_TEST(grava_e_le_de_volta);
  RUN_TEST(recusa_seq_fora_de_ordem);
  RUN_TEST(reabre_e_continua_de_onde_parou);
  RUN_TEST(anel_cheio_apaga_o_mais_antigo);
  RUN_TEST(queda_no_meio_de_um_registro_nao_perde_o_resto);
  RUN_TEST(queda_no_cabecalho_do_setor_novo);
  RUN_TEST(lixo_na_particao_e_ignorado);
  RUN_TEST(capacidade_da_particao_padrao);
  return UNITY_END();
}
