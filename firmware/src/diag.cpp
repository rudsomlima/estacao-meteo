// Estado do ciclo para os comandos USB "diag" e "body".
#include <ArduinoJson.h>

#include "datalog.h"
#include "power.h"
#include "state.h"
#include "net.h"
#include "usblink.h"

/** As leituras que o próximo envio levaria, as mais antigas sem confirmação (comando USB "body"). */
uint8_t batchView(const Sample **out) {
  static Sample view[SEND_BLOCK];
  *out = view;
  return logPeek(view, SEND_BLOCK);
}

/** Estado do ciclo para o comando USB "diag". */
void diagFill(JsonObject o) {
  o["level"] = rtcLevel;
  o["charging"] = rtcCharging;
  o["batch"] = rtcCount;      // ainda só na memória RTC (não gravadas no diário)
  o["unsent"] = logUnsent();  // sem confirmação do servidor
  o["log_id"] = logId();
  o["log_seq"] = logSeq();
  o["log_ack"] = logAck();
  o["log_lo"] = logLo();
  o["skipped"] = rtcSkipped;
  o["fails"] = rtcFails;
  o["boots"] = rtcBootCount;
  o["interval_s"] = nextInterval();
  o["next_due_in"] = (long)(rtcNextDue - time(nullptr));
}
