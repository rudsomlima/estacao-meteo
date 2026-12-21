#include "ota.h"
#include "datalog.h"
#include <Preferences.h>
#include <Update.h>
#include <esp_ota_ops.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <mbedtls/sha256.h>
#include "config.h"
#include "events.h"
#include "guard.h"
#include "log.h"
#include "logic.h"
#include "settings.h"
#include "state.h"

RTC_DATA_ATTR static uint8_t rtcOtaFails = 0;
RTC_DATA_ATTR static char rtcOtaFailVersion[24] = "";

// ---------------- prova da versão nova e volta automática ----------------
// NVS "ota": pend = versão em prova, prev = partição da versão anterior, bad = versão recusada, boots/sends = falhas na prova
static String pending() { Preferences p; p.begin("ota", true); String v = p.getString("pend", ""); p.end(); return v; }

String otaRefused() { Preferences p; p.begin("ota", true); String v = p.getString("bad", ""); p.end(); return v; }

static void rollback(const char *why) {
  Preferences p;
  p.begin("ota", false);
  const String prev = p.getString("prev", "");
  const String ver = p.getString("pend", "");
  const esp_partition_t *part = prev.isEmpty() ? nullptr : esp_partition_find_first(ESP_PARTITION_TYPE_APP, ESP_PARTITION_SUBTYPE_ANY, prev.c_str());
  p.remove("pend"); p.remove("boots"); p.remove("sends");
  if (!part || esp_ota_set_boot_partition(part) != ESP_OK) { p.end(); LOG("OTA: volta automatica impossivel (%s)\n", prev.c_str()); return; }
  p.putString("bad", ver);
  p.end();
  pushEvent(EV_OTA_FAIL, 0, 0, "rollback");  // os eventos sobrevivem ao reinício (events.cpp)
  LOG("OTA: versao %s falhou na prova (%s): voltando a anterior\n", ver.c_str(), why);
  delay(100);
  ESP.restart();
}

void otaBootCheck() {
  const String ver = pending();
  if (ver.isEmpty()) return;
  if (ver != FW_VERSION) { Preferences p; p.begin("ota", false); p.remove("pend"); p.end(); return; }  // não é a versão em prova
  const esp_reset_reason_t r = esp_reset_reason();
  const bool fault = r == ESP_RST_PANIC || r == ESP_RST_INT_WDT || r == ESP_RST_TASK_WDT || r == ESP_RST_WDT || guardFiredBefore();
  if (!fault) return;
  Preferences p;
  p.begin("ota", false);
  const uint8_t n = p.getUChar("boots", 0) + 1;
  p.putUChar("boots", n);
  p.end();
  LOG("OTA: versao em prova reiniciou por falha (%u de 3)\n", n);
  if (n >= 3) rollback("reinicios");
}

void otaConfirm() {
  if (pending().isEmpty()) return;
  Preferences p;
  p.begin("ota", false);
  p.remove("pend"); p.remove("boots"); p.remove("sends"); p.remove("prev");
  p.end();
  LOG("OTA: versao %s confirmada\n", FW_VERSION);
}

void otaNoteSendFail() {
  if (pending().isEmpty()) return;
  Preferences p;
  p.begin("ota", false);
  const uint8_t n = p.getUChar("sends", 0) + 1;
  p.putUChar("sends", n);
  p.end();
  if (n >= 6) rollback("envios");
}

static void fail(const char *stage, int http) {
  pushEvent(EV_OTA_FAIL, http, 0, stage);
  rtcOtaFails++;
  LOG("OTA falhou em %s (http %d)\n", stage, http);
}

void otaMaybeUpdate(const OtaOffer &offer, float vbat) {
  if (!offer.offered || offer.version.isEmpty() || offer.version == FW_VERSION) return;
  // bateria baixa (sem bateria ligada, abaixo de 2 V, não conta): adia, e o site fica sabendo uma vez por versão
  if (vbat >= 2.0f && vbat < cfg.criticalV + 0.1f) {
    LOG("OTA adiada: bateria baixa\n");
    if (offer.version != rtcOtaFailVersion) { strlcpy(rtcOtaFailVersion, offer.version.c_str(), sizeof(rtcOtaFailVersion)); rtcOtaFails = 0; pushEvent(EV_OTA_FAIL, 0, 0, "bateria"); }
    return;
  }
  // a atualização gasta minutos de rádio: só com sinal bom, bateria normal ou carregando e os últimos envios bons
  if (WiFi.RSSI() <= WEAK_RSSI || (rtcLevel >= 1 && !rtcCharging) || rtcSendStreak < 3) {
    LOG("OTA adiada: sinal %d dBm, nivel %u, %u envios bons seguidos\n", (int)WiFi.RSSI(), rtcLevel, rtcSendStreak);
    return;
  }
  if (offer.size < 100000 || offer.size > 1600000 || offer.sha256.length() != 64) return;
  if (offer.version == otaRefused()) {  // já voltou desta versão uma vez: espera o servidor oferecer outra
    if (offer.version != rtcOtaFailVersion) { strlcpy(rtcOtaFailVersion, offer.version.c_str(), sizeof(rtcOtaFailVersion)); pushEvent(EV_OTA_FAIL, 0, 0, "recusada"); }
    rtcOtaFails = 3;
    return;
  }

  // nova versão publicada: zera o contador de falhas
  if (offer.version != rtcOtaFailVersion) { rtcOtaFails = 0; strlcpy(rtcOtaFailVersion, offer.version.c_str(), sizeof(rtcOtaFailVersion)); }
  if (rtcOtaFails >= 3) { LOG("OTA desistiu da versao %s apos 3 falhas\n", offer.version.c_str()); return; }

  setCpuFrequencyMhz(160);
  guardArm(900);  // ~1,2 MB num Wi-Fi fraco leva minutos
  GuardResume resume;
  const String url = apiBase() + "/api/ota/firmware.bin";
  // a integridade vem do SHA-256 que chegou na resposta assinada do envio: o download em si não precisa validar o certificado
  const bool secure = url.startsWith("https://");
  WiFiClient plain;
  WiFiClientSecure tls;
  if (secure) tls.setInsecure();

  mbedtls_sha256_context ctx;
  mbedtls_sha256_init(&ctx);
  mbedtls_sha256_starts_ret(&ctx, 0);
  uint8_t buf[1024];
  int left = (int)offer.size;
  bool opened = false;
  // Se a conexão cair no meio, continua de onde parou (cabeçalho Range), até 6 tentativas, com a mesma gravação em andamento.
  for (int attempt = 0; attempt < 6 && left > 0; attempt++) {
    const int have = (int)offer.size - left;
    HTTPClient http;
    const bool begun = secure ? http.begin(tls, url) : http.begin(plain, url);
    if (!begun) { if (opened) Update.abort(); mbedtls_sha256_free(&ctx); fail("begin", 0); return; }
    http.setConnectTimeout(5000);
    http.setTimeout(30000);  // por leitura; o download inteiro leva mais
    authHeaders(http, "");
    if (have > 0) http.addHeader("Range", "bytes=" + String(have) + "-");
    const int code = http.GET();
    const int len = http.getSize();
    const bool good = have == 0 ? (code == 200 && len == (int)offer.size) : (code == 206 && len == left);
    if (!good) {
      http.end();
      if (code > 0 || attempt == 5) { if (opened) Update.abort(); mbedtls_sha256_free(&ctx); fail(have ? "range" : "get", code); return; }
      delay(500 + random(1500));   // falha de rede: tenta de novo
      continue;
    }
    if (!opened) {
      if (!Update.begin(offer.size)) { http.end(); mbedtls_sha256_free(&ctx); fail("begin_update", 0); return; }
      opened = true;
    }
    WiFiClient *stream = http.getStreamPtr();
    uint32_t lastData = millis();
    while (left > 0 && http.connected()) {
      const size_t avail = stream->available();
      if (!avail) {
        if (millis() - lastData > 20000) break;
        delay(5);
        continue;
      }
      const int n = stream->readBytes(buf, min(avail, sizeof(buf)));
      if (n <= 0) break;
      lastData = millis();
      if (Update.write(buf, n) != (size_t)n) { Update.abort(); mbedtls_sha256_free(&ctx); http.end(); fail("write", 0); return; }
      mbedtls_sha256_update_ret(&ctx, buf, n);
      left -= n;
    }
    http.end();
    if (left > 0) LOG("OTA: conexao caiu com %d bytes por baixar, retomando\n", left);
  }

  uint8_t digest[32];
  mbedtls_sha256_finish_ret(&ctx, digest);
  mbedtls_sha256_free(&ctx);
  char hex[65];
  for (int i = 0; i < 32; i++) sprintf(hex + i * 2, "%02x", digest[i]);

  if (left != 0) { Update.abort(); fail("incompleto", 0); return; }
  if (!offer.sha256.equalsIgnoreCase(hex)) { Update.abort(); fail("sha256", 0); return; }
  const esp_partition_t *running = esp_ota_get_running_partition();
  if (!Update.end(true)) { fail("end", 0); return; }
  {  // a versão nova entra em prova; a anterior continua na partição em que roda agora
    Preferences p;
    p.begin("ota", false);
    p.putString("pend", offer.version);
    p.putString("prev", running ? running->label : "");
    p.putUChar("boots", 0); p.putUChar("sends", 0);
    p.remove("bad");
    p.end();
  }

  pushEvent(EV_OTA_OK, 0, 0, offer.version.c_str());
  rtcOtaFails = 0;
  LOG("OTA ok: %s. Reiniciando\n", offer.version.c_str());
  logFlush();  // a memória RTC não sobrevive ao reinício: o que está só nela iria embora
  delay(200);
  ESP.restart();
}
