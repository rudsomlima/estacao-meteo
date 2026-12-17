#include "blackbox.h"
#include <Preferences.h>
#include "log.h"

namespace {
constexpr uint8_t SESSIONS = 6;
struct Session {
  uint16_t n;          // número da sessão
  uint8_t reason;      // esp_reset_reason_t
  uint8_t stage;       // BbStage mais adiantado
  uint8_t wifiFails, wifiReason, sendFails;
  uint8_t sent;        // conseguiu enviar
  uint16_t seconds;    // tempo ligada na última gravação
};
struct Box {
  uint16_t total;
  uint8_t count;
  Session s[SESSIONS];  // a última é a sessão atual
};
Box box{};
bool loaded = false;

void load() {
  if (loaded) return;
  Preferences p;
  p.begin("caixa", true);
  if (p.getBytesLength("box") != sizeof(box) || p.getBytes("box", &box, sizeof(box)) != sizeof(box) || box.count > SESSIONS) box = Box{};
  p.end();
  loaded = true;
}

void save() {
  Preferences p;
  p.begin("caixa", false);
  p.putBytes("box", &box, sizeof(box));
  p.end();
}

/** Sessão atual, ou nullptr se não há nada a anotar (já enviou). */
Session *current() {
  load();
  if (!box.count || box.s[box.count - 1].sent) return nullptr;
  return &box.s[box.count - 1];
}

void commit(Session &s) {
  s.seconds = (uint16_t)min<uint32_t>(millis() / 1000, 65535);
  save();
}

bool worthTelling(uint8_t i) {
  const Session &s = box.s[i];
  if (s.wifiFails || s.sendFails) return true;
  return i + 1 < box.count && !s.sent;  // sessão anterior que acabou sem conseguir enviar
}

const char *resetText(uint8_t r) {
  switch (r) {
    case 1: return "ligada";
    case 3: return "reinício";
    case 4: return "travou";
    case 5: case 6: case 7: return "watchdog";
    case 9: return "queda de tensão";
  }
  return "outro";
}

const char *stageText(uint8_t s) {
  switch (s) {
    case BB_BOOT: return "ligou";
    case BB_MEASURED: return "mediu";
    case BB_WIFI: return "tentou Wi-Fi";
    case BB_CONNECTED: return "conectou";
  }
  return "?";
}

String describe(const Session &s) {
  char b[160];
  snprintf(b, sizeof(b), "sessão %u: %s (%u); %s; %u s; falhas wifi %u (motivo %u); falhas envio %u", s.n, resetText(s.reason), s.reason,
           stageText(s.stage), s.seconds, s.wifiFails, s.wifiReason, s.sendFails);
  return String(b);
}
}  // namespace

void bbBegin(uint8_t resetReason) {
  load();
  if (box.count == SESSIONS) {
    memmove(&box.s[0], &box.s[1], sizeof(Session) * (SESSIONS - 1));
    box.count--;
  }
  Session &s = box.s[box.count++];
  s = Session{};
  s.n = ++box.total;
  s.reason = resetReason;
  s.stage = BB_BOOT;
  commit(s);
}

void bbStage(BbStage stage) {
  Session *s = current();
  if (!s || stage <= s->stage) return;
  s->stage = stage;
  commit(*s);
}

void bbWifiFail(uint8_t wifiReason) {
  Session *s = current();
  if (!s) return;
  if (s->wifiFails < 255) s->wifiFails++;
  s->wifiReason = wifiReason;
  if (s->wifiFails < 30 || s->wifiFails % 10 == 0) commit(*s);  // falha que não acaba: grava mais raramente
}

void bbSendFail() {
  Session *s = current();
  if (!s) return;
  if (s->sendFails < 255) s->sendFails++;
  if (s->sendFails < 30 || s->sendFails % 10 == 0) commit(*s);
}

void bbAddEvents(JsonArray events) {
  load();
  for (uint8_t i = 0; i < box.count; i++) {
    if (!worthTelling(i)) continue;
    JsonObject o = events.add<JsonObject>();
    o["kind"] = "info";
    o["age"] = 0;  // sem relógio entre uma energização e outra: vale a ordem (número da sessão)
    o["msg"] = describe(box.s[i]);
  }
}

void bbDelivered() {
  load();
  if (!box.count) return;
  Session cur = box.s[box.count - 1];
  if (cur.sent && box.count == 1) return;  // nada mudou: não grava
  cur.sent = 1;
  cur.wifiFails = cur.sendFails = 0;
  box.s[0] = cur;
  box.count = 1;
  save();
}

void bbPrint() {
  load();
  for (uint8_t i = 0; i < box.count; i++) LOG("caixa-preta: %s%s\n", describe(box.s[i]).c_str(), box.s[i].sent ? "; enviou" : "");
}
