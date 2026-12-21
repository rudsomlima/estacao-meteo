#include <Arduino.h>
#include <Preferences.h>
#include <esp_partition.h>
#include <esp_random.h>

#include "datalog.h"
#include "datalog_core.h"
#include "log.h"
#include "state.h"
#include "uptime.h"

// ---------------- partição como memória bruta ----------------
struct PartFlash : LogFlash {
  const esp_partition_t *p;
  explicit PartFlash(const esp_partition_t *part) : p(part) {}
  uint32_t sectors() const override { return p->size / LOG_SECTOR; }
  bool read(uint32_t off, void *buf, uint32_t n) override { return esp_partition_read(p, off, buf, n) == ESP_OK; }
  bool write(uint32_t off, const void *buf, uint32_t n) override { return esp_partition_write(p, off, buf, n) == ESP_OK; }
  bool eraseSector(uint32_t s) override { return esp_partition_erase_range(p, s * LOG_SECTOR, LOG_SECTOR) == ESP_OK; }
};

static PartFlash *flash = nullptr;
static LogRing ring;
static bool ringOpen = false;

// ---------------- estado que atravessa o deep sleep ----------------
RTC_DATA_ATTR static uint32_t rtcLogId = 0;
RTC_DATA_ATTR static uint32_t rtcSeq = 0;       // seq da leitura mais recente
RTC_DATA_ATTR static uint32_t rtcFlashed = 0;   // seq da última leitura já gravada na flash
RTC_DATA_ATTR static uint32_t rtcAck = 0;       // seq da última leitura confirmada pelo servidor
RTC_DATA_ATTR static uint32_t rtcAckSaved = 0;  // o `ack` que já está na NVS
RTC_DATA_ATTR static uint32_t rtcAckSavedAt = 0;  // uptimeS() da última gravação do `ack` na NVS
RTC_DATA_ATTR static uint8_t rtcPid = 0;

constexpr uint32_t ACK_SAVE_EVERY = 100;          // grava o `ack` na NVS a cada 100 leituras confirmadas...
constexpr uint32_t ACK_SAVE_EVERY_S = 6 * 3600;   // ...ou a cada 6 h, o que vier primeiro

uint32_t logId() { return rtcLogId; }
uint32_t logSeq() { return rtcSeq; }
uint32_t logAck() { return rtcAck; }
uint8_t logPid() { return rtcPid; }
bool logHasFlash() { return flash != nullptr || esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_SPIFFS, nullptr) != nullptr; }

/** Abre o anel (uma vez por acordada). Falso se não há partição ou a flash não responde. */
static bool ensureOpen() {
  if (ringOpen) return true;
  if (!flash) {
    const esp_partition_t *p = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_SPIFFS, nullptr);
    if (!p) return false;
    flash = new PartFlash(p);
  }
  if (!ring.open(*flash, rtcLogId)) { LOG("diario: a flash nao respondeu\n"); return false; }
  ringOpen = true;
  return true;
}

static uint32_t randomId() {
  uint32_t v = esp_random();
  return v ? v : 1;
}

// ---------------- conversões entre a leitura e o registro ----------------
static LogRecord toRecord(const Sample &s) {
  LogRecord r;
  r.seq = s.seq;
  if (s.ts) r.ts = s.ts; else { r.ts = s.t; r.flags |= LOGF_NOCLOCK; }
  r.temp = logI16(s.temp, 10); r.tmin = logI16(s.tmin, 10); r.tmax = logI16(s.tmax, 10);
  r.hum = logU16(s.hum, 10); r.pres = logU16(s.pres, 10);
  r.wind = logU16(s.wind, 10); r.gust = logU16(s.gust, 10);
  r.dir = logU16(s.dir, 10); r.gdir = logU16(s.gustDir, 10);
  r.dsd = logU8(s.dirSd);
  r.gat = logU16(s.gustAt, 1);
  r.rain = logU16(s.rain, 100); r.rr = logU16(s.rainRate, 10);
  r.vbat = logU16(s.vbat, 1000);
  r.n = s.n; r.pid = s.pid;
  return r;
}

static void fillClock(Sample &s) {
  if (s.ts || !clockOk() || s.pid != rtcPid) return;
  const uint32_t up = uptimeS();
  s.ts = (uint32_t)time(nullptr) - (up > s.t ? up - s.t : 0);   // feita antes do NTP desta energização: pelo uptime
}

static Sample fromRecord(const LogRecord &r) {
  Sample s;
  s.seq = r.seq; s.pid = r.pid; s.n = r.n;
  if (r.flags & LOGF_NOCLOCK) { s.ts = 0; s.t = r.ts; } else { s.ts = r.ts; s.t = 0; }
  s.temp = logF(r.temp, 10.0f); s.tmin = logF(r.tmin, 10.0f); s.tmax = logF(r.tmax, 10.0f);
  s.hum = logF(r.hum, 10.0f); s.pres = logF(r.pres, 10.0f);
  s.wind = logF(r.wind, 10.0f); s.gust = logF(r.gust, 10.0f);
  s.dir = logF(r.dir, 10.0f); s.gustDir = logF(r.gdir, 10.0f);
  s.dirSd = logF(r.dsd);
  s.gustAt = logF(r.gat, 1.0f);
  s.rain = logF(r.rain, 100.0f); s.rainRate = logF(r.rr, 10.0f);
  s.vbat = logF(r.vbat, 1000.0f);
  fillClock(s);
  return s;
}

// ---------------- ponto de envio guardado na NVS ----------------
static void saveAck() {
  Preferences p;
  p.begin("meteo", false);
  p.putUInt("alog", rtcLogId);
  p.putUInt("ack", rtcAck);
  p.end();
  rtcAckSaved = rtcAck;
  rtcAckSavedAt = uptimeS();
}

// ---------------- API ----------------
void logInit() {
  rtcCount = 0;
  rtcPid = (uint8_t)(esp_random() & 0xFF);
  if (!rtcPid) rtcPid = 1;
  ringOpen = false;
  rtcLogId = randomId();   // vale só se a flash não tiver diário: ring.open() mantém o que já existe
  if (!ensureOpen()) {      // sem partição: só o lote da RTC; um id novo a cada energização
    rtcSeq = rtcFlashed = rtcAck = 0;
    return;
  }
  rtcLogId = ring.logId();
  rtcSeq = rtcFlashed = ring.nextSeq() - 1;
  const uint32_t lo = ring.firstSeq();
  Preferences p;
  p.begin("meteo", true);
  const bool same = p.getUInt("alog", 0) == rtcLogId;
  const uint32_t saved = same ? p.getUInt("ack", 0) : 0;
  p.end();
  rtcAck = saved;
  if (rtcAck > rtcSeq) rtcAck = rtcSeq;
  if (rtcAck + 1 < lo) rtcAck = lo - 1;   // o que o anel já apagou não volta
  rtcAckSaved = rtcAck;
  rtcAckSavedAt = uptimeS();
  LOG("diario: %u leituras na flash (seq %u a %u), id %08x, %u sem confirmacao\n", (unsigned)(rtcSeq - lo + 1), (unsigned)lo, (unsigned)rtcSeq,
      (unsigned)rtcLogId, (unsigned)(rtcSeq - rtcAck));
}

bool logFlush() {
  if (!rtcCount) return true;
  if (!ensureOpen()) return false;
  if (ring.nextSeq() != rtcBuf[0].seq) { LOG("diario: seq fora de ordem (anel %u, lote %u)\n", (unsigned)ring.nextSeq(), (unsigned)rtcBuf[0].seq); return false; }
  LogRecord recs[MAX_BATCH];
  for (uint8_t i = 0; i < rtcCount; i++) recs[i] = toRecord(rtcBuf[i]);
  const uint32_t done = ring.append(recs, rtcCount);
  if (done) {
    rtcFlashed = rtcBuf[done - 1].seq;
    memmove(&rtcBuf[0], &rtcBuf[done], sizeof(Sample) * (rtcCount - done));
    rtcCount -= done;
  }
  if (rtcCount) LOG("diario: gravou %u de %u leituras\n", (unsigned)done, (unsigned)(done + rtcCount));
  return rtcCount == 0;
}

void logAdd(Sample &s) {
  if (rtcCount >= MAX_BATCH) {
    // o lote está cheio e a flash não aceita (sem partição ou com defeito): descarta a mais antiga, somando a chuva dela na seguinte
    rtcBuf[1].rain = isnan(rtcBuf[0].rain) ? rtcBuf[1].rain : (isnan(rtcBuf[1].rain) ? rtcBuf[0].rain : rtcBuf[1].rain + rtcBuf[0].rain);
    memmove(&rtcBuf[0], &rtcBuf[1], sizeof(Sample) * (MAX_BATCH - 1));
    rtcCount--;
    if (rtcAck < rtcBuf[0].seq - 1) rtcAck = rtcBuf[0].seq - 1;
  }
  s.seq = ++rtcSeq;
  s.pid = rtcPid;
  s.ts = clockOk() ? (uint32_t)time(nullptr) : 0;
  rtcBuf[rtcCount++] = s;
  if (rtcCount >= MAX_BATCH) logFlush();
}

uint32_t logUnsent() { return rtcSeq > rtcAck ? rtcSeq - rtcAck : 0; }

uint32_t logLo() {
  if (rtcFlashed && ensureOpen()) return ring.firstSeq();
  return rtcCount ? rtcBuf[0].seq : rtcSeq + 1;
}

uint8_t logPeek(Sample *out, uint8_t max) { return logPeekFrom(rtcAck + 1, out, max); }

uint8_t logPeekNewest(Sample *out) { return rtcSeq ? logPeekFrom(rtcSeq, out, 1) : 0; }

uint8_t logPeekFrom(uint32_t from, Sample *out, uint8_t max) {
  uint8_t n = 0;
  if (from <= rtcFlashed && ensureOpen()) {
    LogRecord recs[SEND_BLOCK];
    const uint32_t want = min<uint32_t>(min<uint32_t>(max, SEND_BLOCK), rtcFlashed - from + 1);
    const uint32_t got = ring.read(from, recs, want);
    for (uint32_t i = 0; i < got; i++) out[n++] = fromRecord(recs[i]);
    if (got && recs[0].seq > from && from == rtcAck + 1) rtcAck = recs[0].seq - 1;   // o anel já apagou as mais antigas
    if (got) from = recs[got - 1].seq + 1;
  }
  if (from > rtcFlashed) {   // o resto está no lote da RTC
    for (uint8_t i = 0; i < rtcCount && n < max; i++) {
      if (rtcBuf[i].seq < from) continue;
      fillClock(rtcBuf[i]);
      out[n++] = rtcBuf[i];
    }
  }
  return n;
}

void logSetAck(uint32_t seq) {
  if (seq > rtcSeq) seq = rtcSeq;
  rtcAck = seq;
  if (rtcAck - rtcAckSaved >= ACK_SAVE_EVERY || (rtcAck != rtcAckSaved && uptimeS() - rtcAckSavedAt >= ACK_SAVE_EVERY_S)) saveAck();
}
