#pragma once
// Núcleo puro do diário de leituras na flash (sem Arduino nem esp_partition): compila no computador e tem testes
// (firmware/test/test_datalog, `pio test -e native`). A parte que fala com a partição é datalog.cpp.
//
// Layout: a partição é um anel de setores de 4 KB. Cada setor começa com um cabeçalho de 16 bytes (marca, id do diário,
// `seq` da primeira leitura, CRC) e guarda 102 registros de 40 bytes. Registro i do setor tem seq = primeira + i. Gravar é
// sempre "apagar o setor, gravar o cabeçalho, gravar os registros em ordem": uma queda de energia no meio deixa no máximo um
// registro ou um setor inválido, que o CRC recusa. Quando o anel enche, o setor mais antigo é apagado e reaproveitado.
#include <cmath>
#include <cstdint>
#include <cstring>

constexpr uint32_t LOG_SECTOR = 4096;
constexpr uint32_t LOG_HDR = 16;
constexpr uint32_t LOG_REC = 40;
constexpr uint32_t LOG_PER_SECTOR = (LOG_SECTOR - LOG_HDR) / LOG_REC;  // 102
constexpr uint32_t LOG_MAGIC = 0x474F4C4D;  // "MLOG"
constexpr uint32_t LOG_MAX_SECTORS = 512;   // teto da tabela em RAM (a partição padrão tem 352)

// valores vazios (sensor ausente) nos campos inteiros do registro
constexpr int16_t LOG_EMPTY_I16 = 0x7FFF;
constexpr uint16_t LOG_EMPTY_U16 = 0xFFFF;
constexpr uint8_t LOG_EMPTY_U8 = 0xFF;
constexpr uint8_t LOGF_NOCLOCK = 1;  // o campo `ts` guarda o uptime (a estação ainda não sabia a hora)

/** A leitura como é gravada: tudo inteiro, na resolução do sensor. */
struct LogRecord {
  uint32_t seq = 0;
  uint32_t ts = 0;              // UTC em segundos; com LOGF_NOCLOCK, uptimeS() da leitura
  int16_t temp = LOG_EMPTY_I16, tmin = LOG_EMPTY_I16, tmax = LOG_EMPTY_I16;  // °C × 10
  uint16_t hum = LOG_EMPTY_U16;   // % × 10
  uint16_t pres = LOG_EMPTY_U16;  // hPa × 10
  uint16_t wind = LOG_EMPTY_U16, gust = LOG_EMPTY_U16;  // m/s × 10
  uint16_t dir = LOG_EMPTY_U16, gdir = LOG_EMPTY_U16;   // graus × 10
  uint8_t dsd = LOG_EMPTY_U8;     // σθ, graus
  uint8_t flags = 0;
  uint16_t gat = LOG_EMPTY_U16;   // segundos desde o início do período até o fim da janela da rajada máxima
  uint16_t rain = LOG_EMPTY_U16;  // mm × 100 desde a leitura anterior
  uint16_t rr = LOG_EMPTY_U16;    // intensidade máxima, mm/h × 10
  uint16_t vbat = LOG_EMPTY_U16;  // mV
  uint8_t n = LOG_EMPTY_U8;       // completude do período, % de amostras válidas (0 a 100)
  uint8_t pid = 0;                // identifica a energização (para converter o uptime em hora depois)
};

inline uint16_t logCrc16(const uint8_t *d, size_t n) {  // CCITT-FALSE
  uint16_t c = 0xFFFF;
  for (size_t i = 0; i < n; i++) {
    c ^= (uint16_t)d[i] << 8;
    for (int b = 0; b < 8; b++) c = (c & 0x8000) ? (uint16_t)((c << 1) ^ 0x1021) : (uint16_t)(c << 1);
  }
  return c;
}

namespace logio {
inline void p16(uint8_t *b, uint16_t v) { b[0] = v & 0xFF; b[1] = v >> 8; }
inline void p32(uint8_t *b, uint32_t v) { for (int i = 0; i < 4; i++) b[i] = (v >> (8 * i)) & 0xFF; }
inline uint16_t g16(const uint8_t *b) { return (uint16_t)(b[0] | (b[1] << 8)); }
inline uint32_t g32(const uint8_t *b) { return (uint32_t)b[0] | ((uint32_t)b[1] << 8) | ((uint32_t)b[2] << 16) | ((uint32_t)b[3] << 24); }
}  // namespace logio

inline void logPack(const LogRecord &r, uint8_t out[LOG_REC]) {
  using namespace logio;
  p32(out + 0, r.seq); p32(out + 4, r.ts);
  p16(out + 8, (uint16_t)r.temp); p16(out + 10, (uint16_t)r.tmin); p16(out + 12, (uint16_t)r.tmax);
  p16(out + 14, r.hum); p16(out + 16, r.pres); p16(out + 18, r.wind); p16(out + 20, r.gust);
  p16(out + 22, r.dir); p16(out + 24, r.gdir);
  out[26] = r.dsd; out[27] = r.flags;
  p16(out + 28, r.gat); p16(out + 30, r.rain); p16(out + 32, r.rr); p16(out + 34, r.vbat);
  out[36] = r.n; out[37] = r.pid;
  p16(out + 38, logCrc16(out, 38));
}

/** Falso se o CRC não confere (registro apagado, incompleto ou corrompido). */
inline bool logUnpack(const uint8_t in[LOG_REC], LogRecord &r) {
  using namespace logio;
  if (g16(in + 38) != logCrc16(in, 38)) return false;
  r.seq = g32(in + 0); r.ts = g32(in + 4);
  r.temp = (int16_t)g16(in + 8); r.tmin = (int16_t)g16(in + 10); r.tmax = (int16_t)g16(in + 12);
  r.hum = g16(in + 14); r.pres = g16(in + 16); r.wind = g16(in + 18); r.gust = g16(in + 20);
  r.dir = g16(in + 22); r.gdir = g16(in + 24);
  r.dsd = in[26]; r.flags = in[27];
  r.gat = g16(in + 28); r.rain = g16(in + 30); r.rr = g16(in + 32); r.vbat = g16(in + 34);
  r.n = in[36]; r.pid = in[37];
  return true;
}

// conversões float <-> inteiro do registro (NAN = vazio; valor fora da faixa também vira vazio)
inline int16_t logI16(float v, float scale) {
  if (std::isnan(v)) return LOG_EMPTY_I16;
  const float x = std::round(v * scale);
  return (x < -32000 || x > 32000) ? LOG_EMPTY_I16 : (int16_t)x;
}
inline uint16_t logU16(float v, float scale) {
  if (std::isnan(v) || v < 0) return LOG_EMPTY_U16;
  const float x = std::round(v * scale);
  return x > 65000 ? LOG_EMPTY_U16 : (uint16_t)x;
}
inline uint8_t logU8(float v) {
  if (std::isnan(v) || v < 0) return LOG_EMPTY_U8;
  const float x = std::round(v);
  return x > 250 ? LOG_EMPTY_U8 : (uint8_t)x;
}
inline float logF(int16_t v, float scale) { return v == LOG_EMPTY_I16 ? NAN : v / scale; }
inline float logF(uint16_t v, float scale) { return v == LOG_EMPTY_U16 ? NAN : v / scale; }
inline float logF(uint8_t v) { return v == LOG_EMPTY_U8 ? NAN : (float)v; }

/** A memória onde o anel mora: a partição `spiffs` no firmware, um vetor nos testes. Gravar só pode virar bits de 1 para 0. */
struct LogFlash {
  virtual ~LogFlash() {}
  virtual uint32_t sectors() const = 0;
  virtual bool read(uint32_t off, void *buf, uint32_t n) = 0;
  virtual bool write(uint32_t off, const void *buf, uint32_t n) = 0;
  virtual bool eraseSector(uint32_t sector) = 0;
};

class LogRing {
 public:
  /**
   * Varre os cabeçalhos e acha o fim do diário. Sem nenhum cabeçalho válido (partição virgem ou apagada) começa um diário
   * novo com `newLogId`. Devolve falso se a memória não responde.
   */
  bool open(LogFlash &f, uint32_t newLogId) {
    f_ = &f;
    n_ = f.sectors();
    if (n_ == 0 || n_ > LOG_MAX_SECTORS) return false;
    head_ = -1; fill_ = 0; blocked_ = false; logId_ = 0;
    uint32_t best = 0;
    for (uint32_t s = 0; s < n_; s++) {
      first_[s] = 0;
      uint8_t h[LOG_HDR];
      if (!f.read(s * LOG_SECTOR, h, LOG_HDR)) return false;
      if (logio::g32(h) != LOG_MAGIC || logio::g16(h + 14) != logCrc16(h, 14)) continue;
      const uint32_t id = logio::g32(h + 4), fs = logio::g32(h + 8);
      if (fs == 0) continue;
      if (fs > best) { best = fs; logId_ = id; head_ = (int32_t)s; }
    }
    if (head_ < 0) { logId_ = newLogId ? newLogId : 1; nextSeq_ = 1; return true; }
    for (uint32_t s = 0; s < n_; s++) {  // só os setores do diário atual contam; os outros são lixo e serão apagados ao reusar
      uint8_t h[LOG_HDR];
      f.read(s * LOG_SECTOR, h, LOG_HDR);
      if (logio::g32(h) == LOG_MAGIC && logio::g16(h + 14) == logCrc16(h, 14) && logio::g32(h + 4) == logId_) first_[s] = logio::g32(h + 8);
    }
    // quantos registros válidos o setor da cabeça tem, e se o próximo espaço está livre
    uint32_t i = 0;
    for (; i < LOG_PER_SECTOR; i++) {
      LogRecord r;
      if (!readSlot((uint32_t)head_, i, r) || r.seq != first_[head_] + i) break;
    }
    fill_ = i;
    if (fill_ < LOG_PER_SECTOR && !slotErased((uint32_t)head_, fill_)) blocked_ = true;  // registro rasgado: segue no próximo setor
    nextSeq_ = first_[head_] + fill_;
    return true;
  }

  uint32_t logId() const { return logId_; }
  /** O seq que a próxima leitura gravada receberá. */
  uint32_t nextSeq() const { return nextSeq_; }
  /** O seq mais antigo que ainda está no anel (igual a nextSeq() com o diário vazio). */
  uint32_t firstSeq() const {
    uint32_t m = 0;
    for (uint32_t s = 0; s < n_; s++) if (first_[s] && (!m || first_[s] < m)) m = first_[s];
    return m ? m : nextSeq_;
  }
  uint32_t capacity() const { return n_ * LOG_PER_SECTOR; }

  /** Acrescenta registros (r[i].seq precisa ser nextSeq() + i). Devolve quantos gravou. */
  uint32_t append(const LogRecord *r, uint32_t count) {
    uint32_t done = 0;
    for (; done < count; done++) {
      if (r[done].seq != nextSeq_) break;
      if (head_ < 0 || blocked_ || fill_ >= LOG_PER_SECTOR) { if (!startSector()) break; }
      uint8_t b[LOG_REC];
      logPack(r[done], b);
      if (!f_->write((uint32_t)head_ * LOG_SECTOR + LOG_HDR + fill_ * LOG_REC, b, LOG_REC)) break;
      fill_++; nextSeq_++;
    }
    return done;
  }

  /** Lê até `max` registros em sequência a partir de `from` (ou do mais antigo, se `from` já foi sobrescrito). */
  uint32_t read(uint32_t from, LogRecord *out, uint32_t max) {
    if (!max || nextSeq_ <= 1) return 0;
    const uint32_t lo = firstSeq();
    uint32_t want = from < lo ? lo : from, got = 0;
    while (got < max && want < nextSeq_) {
      int32_t s = -1;  // o setor com a maior primeira-seq que não passa de `want`
      for (uint32_t k = 0; k < n_; k++) if (first_[k] && first_[k] <= want && (s < 0 || first_[k] > first_[s])) s = (int32_t)k;
      if (s < 0) break;
      const uint32_t i = want - first_[s];
      if (i >= LOG_PER_SECTOR) break;
      LogRecord r;
      if (!readSlot((uint32_t)s, i, r) || r.seq != want) break;
      out[got++] = r; want++;
    }
    return got;
  }

 private:
  LogFlash *f_ = nullptr;
  uint32_t n_ = 0, logId_ = 0, nextSeq_ = 1, fill_ = 0;
  int32_t head_ = -1;
  bool blocked_ = false;
  uint32_t first_[LOG_MAX_SECTORS] = {0};  // primeira seq de cada setor do diário atual (0 = setor sem diário)

  bool readSlot(uint32_t sector, uint32_t i, LogRecord &r) {
    uint8_t b[LOG_REC];
    return f_->read(sector * LOG_SECTOR + LOG_HDR + i * LOG_REC, b, LOG_REC) && logUnpack(b, r);
  }
  bool slotErased(uint32_t sector, uint32_t i) {
    uint8_t b[LOG_REC];
    if (!f_->read(sector * LOG_SECTOR + LOG_HDR + i * LOG_REC, b, LOG_REC)) return false;
    for (uint8_t x : b) if (x != 0xFF) return false;
    return true;
  }
  bool startSector() {
    const uint32_t s = head_ < 0 ? 0 : ((uint32_t)head_ + 1) % n_;
    first_[s] = 0;
    if (!f_->eraseSector(s)) return false;
    uint8_t h[LOG_HDR] = {0};
    logio::p32(h, LOG_MAGIC); logio::p32(h + 4, logId_); logio::p32(h + 8, nextSeq_);
    logio::p16(h + 14, logCrc16(h, 14));
    if (!f_->write(s * LOG_SECTOR, h, LOG_HDR)) return false;
    first_[s] = nextSeq_; head_ = (int32_t)s; fill_ = 0; blocked_ = false;
    return true;
  }
};
