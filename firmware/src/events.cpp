#include "events.h"
#include "uptime.h"

// NOINIT: sobrevive também ao ESP.restart() (o "ota_ok" é gravado logo antes de reiniciar). Ao ligar a energia a memória
// vem com lixo; a marca diz se o conteúdo vale.
constexpr uint32_t EVENTS_MAGIC = 0x45564E31;
RTC_NOINIT_ATTR static Event rtcEvents[MAX_EVENTS];
RTC_NOINIT_ATTR static uint8_t rtcEventCount;
RTC_NOINIT_ATTR static uint32_t rtcEventsMagic;

static void ensureValid() {
  if (rtcEventsMagic == EVENTS_MAGIC && rtcEventCount <= MAX_EVENTS) return;
  rtcEventCount = 0;
  rtcEventsMagic = EVENTS_MAGIC;
}

void pushEvent(EventKind kind, int32_t a, int32_t b, const char *s) {
  ensureValid();
  if (rtcEventCount == MAX_EVENTS) {  // cheio: descarta o mais antigo
    memmove(&rtcEvents[0], &rtcEvents[1], sizeof(Event) * (MAX_EVENTS - 1));
    rtcEventCount--;
  }
  Event &e = rtcEvents[rtcEventCount++];
  e.t = uptimeS();
  e.kind = kind;
  e.a = a;
  e.b = b;
  strlcpy(e.s, s ? s : "", sizeof(e.s));
}

uint8_t eventCount() { ensureValid(); return rtcEventCount; }
const Event *eventList() { return rtcEvents; }
void clearEvents() { ensureValid(); rtcEventCount = 0; }
