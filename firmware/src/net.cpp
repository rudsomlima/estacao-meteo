#include "net.h"
#include <ArduinoJson.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <WiFiManager.h>
#include <Preferences.h>
#include <sys/time.h>
#include <esp_system.h>
#include <esp_wifi.h>
#include "account.h"
#include "auth.h"
#include "blackbox.h"
#include "config.h"
#include "clock.h"
#include "datalog.h"
#include "events.h"
#include "guard.h"
#include "led.h"
#include "log.h"
#include "sensors.h"
#include "uptime.h"
#include "settings.h"
#include "state.h"

#include "roots.h"  // autoridades raiz para validar o HTTPS (gerado por tools/make_roots.py)

// Conexão rápida e nonce do modo assinado: guardados na memória RTC entre os ciclos.
RTC_DATA_ATTR static uint8_t rtcBssid[6];
RTC_DATA_ATTR static int32_t rtcChannel = 0;
RTC_DATA_ATTR static uint32_t rtcIp = 0, rtcGw = 0, rtcMask = 0, rtcDns = 0;
RTC_DATA_ATTR static char rtcNonce[24] = "";
RTC_DATA_ATTR static int8_t rtcRssi = 0;        // sinal da última conexão (0 = desconhecido)
RTC_DATA_ATTR static uint8_t rtcTxHold = 0;     // conexões seguintes na potência máxima, depois de uma falha com potência reduzida

// motivo da última queda informado pelo rádio (wifi_err_reason_t): 201 rede não encontrada, 202 senha recusada, 15/204 falha
// na troca de chaves (senha ou sinal), 2/8 o roteador encerrou a sessão
static volatile uint8_t lastWifiReason = 0;

RTC_DATA_ATTR static bool rtcLowTx = false;  // só a potência baixa conectou: começa por ela nos próximos envios

static bool sawNoAp = false;   // o driver disse que o roteador não está no ar (sem rede com esse nome)

/** Espera a conexão, mas desiste na hora se o driver informar que não há roteador ou que ele recusou: não vale esperar o prazo inteiro. */
static bool waitConnected(uint32_t ms) {
  const uint32_t t = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t < ms) {
    const wl_status_t st = WiFi.status();
    if (st == WL_NO_SSID_AVAIL || st == WL_CONNECT_FAILED) { sawNoAp = st == WL_NO_SSID_AVAIL; return false; }
    delay(20);
  }
  return WiFi.status() == WL_CONNECTED;
}

/**
 * Potência de transmissão. Com `wifiTxSave` ligado escolhe pelo sinal da última conexão: quanto mais forte, menos potência.
 * Sem histórico, com sinal fraco ou logo depois de uma falha, usa a máxima. O RSSI é o que a estação ouve do roteador, e o
 * caminho de volta tende a ser parecido; por isso as faixas têm folga.
 */
static wifi_power_t pickTxPower() {
  // depois de uma queda de tensão a fonte é suspeita: começa fraco, que puxa bem menos corrente
  if (rtcLowTx || esp_reset_reason() == ESP_RST_BROWNOUT) return WIFI_POWER_8_5dBm;
  if (!cfg.wifiTxSave || rtcRssi == 0 || rtcTxHold > 0) return WIFI_POWER_19_5dBm;
  if (rtcRssi >= -50) return WIFI_POWER_8_5dBm;
  if (rtcRssi >= -60) return WIFI_POWER_11dBm;
  if (rtcRssi >= -70) return WIFI_POWER_15dBm;
  return WIFI_POWER_19_5dBm;
}

/**
 * Último ponto de acesso que conectou, guardado na FLASH (a memória RTC se perde ao religar e ao reiniciar). Num boot a frio a
 * conexão vai direto a ele, sem a varredura de canais. Medido na bancada, a varredura é onde a conexão a frio falhava (1 em 4 não
 * conectava, outras levavam 11 a 13 s): a rede da casa existe em 2,4 e 5 GHz com o mesmo nome (band steering), e o roteador
 * demora ou ignora a primeira sondagem de quem só fala 2,4 GHz. Com canal e BSSID a conexão leva ~0,5 s.
 */
struct KnownAp { char ssid[33]; uint8_t bssid[6]; uint8_t channel; };

static bool loadKnownAp(KnownAp &k) {
  Preferences p;
  p.begin("meteo", true);
  const bool ok = p.getBytesLength("ap") == sizeof(k) && p.getBytes("ap", &k, sizeof(k)) == sizeof(k);
  p.end();
  if (!ok) return false;
  k.ssid[sizeof(k.ssid) - 1] = 0;
  return k.channel > 0 && wifiSsid == k.ssid;  // outra rede salva no portal: o guardado não vale
}

static void saveKnownAp(const uint8_t *bssid, uint8_t channel) {
  KnownAp k{}, old{};
  strlcpy(k.ssid, wifiSsid.c_str(), sizeof(k.ssid));
  memcpy(k.bssid, bssid, 6);
  k.channel = channel;
  Preferences p;
  p.begin("meteo", false);
  const bool same = p.getBytesLength("ap") == sizeof(old) && p.getBytes("ap", &old, sizeof(old)) == sizeof(old) && !memcmp(&old, &k, sizeof(k));
  if (!same) p.putBytes("ap", &k, sizeof(k));  // só grava se mudou: poupa a flash
  p.end();
}

static uint32_t wifiOnAt = 0;   // quando o rádio ligou (contabilidade de energia, account.h)

bool wifiConnect(uint32_t timeoutMs) {
  wifiOnAt = millis();
  static bool watching = false;
  if (!watching) {
    watching = true;
    WiFi.onEvent([](WiFiEvent_t, WiFiEventInfo_t info) { lastWifiReason = info.wifi_sta_disconnected.reason; }, ARDUINO_EVENT_WIFI_STA_DISCONNECTED);
  }
  lastWifiReason = 0;
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  esp_wifi_set_bandwidth(WIFI_IF_STA, WIFI_BW_HT20);  // 20 MHz: mais estável no 2,4 GHz lotado, e o roteador também usa isso com quem só tem 2,4
  WiFi.setScanMethod(WIFI_ALL_CHANNEL_SCAN);          // com vários roteadores da mesma rede, escolhe o de sinal mais forte, não o primeiro que responde
  WiFi.setSortMethod(WIFI_CONNECT_AP_BY_SIGNAL);
  const wifi_power_t tx = pickTxPower();
  WiFi.setTxPower(tx);
  if (rtcTxHold > 0) rtcTxHold--;
  LOG("wifi: potencia %d (x0,25 dBm)\n", (int)WiFi.getTxPower());
  const bool fast = rtcChannel > 0 && rtcIp != 0;
  KnownAp known{};
  const bool direct = !fast && loadKnownAp(known);  // boot a frio: canal e BSSID da flash, IP por DHCP
  // varredura completa, com a segunda tentativa logo em seguida: o silêncio do roteador na primeira costuma passar na segunda
  auto scanAttempt = [&](uint32_t ms) {
    WiFi.disconnect();
    WiFi.config(IPAddress((uint32_t)0), IPAddress((uint32_t)0), IPAddress((uint32_t)0));
    WiFi.begin(wifiSsid.c_str(), wifiPass.c_str());
    return waitConnected(ms);
  };
  bool ok;
  if (fast) {
    // pula a varredura de canais e o DHCP: poupa ~1,5 s de rádio ligado
    WiFi.config(IPAddress(rtcIp), IPAddress(rtcGw), IPAddress(rtcMask), IPAddress(rtcDns));
    WiFi.begin(wifiSsid.c_str(), wifiPass.c_str(), rtcChannel, rtcBssid);
    ok = waitConnected(4000);
  } else if (direct) {
    WiFi.begin(wifiSsid.c_str(), wifiPass.c_str(), known.channel, known.bssid);
    ok = waitConnected(timeoutMs * 8 / 10);  // o DHCP deste roteador leva ~2,5 s: cortar antes derrubava conexões boas
    if (!ok) LOG("wifi: conexao direta ao ultimo ponto de acesso falhou, varrendo canais\n");
  } else {
    WiFi.begin(wifiSsid.c_str(), wifiPass.c_str());
    ok = waitConnected(timeoutMs * 6 / 10);
  }
  if (!ok) {  // roteador mudou de canal ou de IP, ou ficou calado: refaz do zero (duas tentativas curtas)
    rtcChannel = 0; rtcIp = 0;
    sawNoAp = false;
    ok = scanAttempt(timeoutMs * 6 / 10);
    if (!ok && !sawNoAp) ok = scanAttempt(timeoutMs * 6 / 10);   // roteador ausente (varredura completa não o viu): a segunda tentativa só gastaria rádio
  }
  const bool absent = !ok && sawNoAp;
  if (!ok && !absent && tx != WIFI_POWER_19_5dBm && esp_reset_reason() != ESP_RST_BROWNOUT) {  // a potência reduzida não bastou: volta à máxima e só tenta reduzir depois de alguns envios
    rtcTxHold = 6;
    WiFi.setTxPower(WIFI_POWER_19_5dBm);
    ok = scanAttempt(timeoutMs);
    LOG("wifi: potencia reduzida falhou, tentando na maxima: %s\n", ok ? "ok" : "falhou");
  }
  if (!ok && !absent) {  // última tentativa com o rádio reiniciado e potência baixa: há placas C3 compactas que só conectam assim
    LOG("wifi: falhou (estado %d, motivo %u), reiniciando o radio em potencia baixa\n", (int)WiFi.status(), (unsigned)lastWifiReason);
    WiFi.disconnect(true);
    WiFi.mode(WIFI_OFF);
    delay(200);
    WiFi.mode(WIFI_STA);
    esp_wifi_set_bandwidth(WIFI_IF_STA, WIFI_BW_HT20);
    WiFi.config(IPAddress((uint32_t)0), IPAddress((uint32_t)0), IPAddress((uint32_t)0));
    WiFi.setTxPower(WIFI_POWER_8_5dBm);
    WiFi.begin(wifiSsid.c_str(), wifiPass.c_str());
    ok = waitConnected(timeoutMs);
    rtcLowTx = ok;
    LOG("wifi: potencia baixa: %s (motivo %u)\n", ok ? "ok" : "falhou", (unsigned)lastWifiReason);
  }
  if (!ok) bbWifiFail(lastWifiReason);
  if (ok) {
    rtcRssi = (int8_t)WiFi.RSSI();
    memcpy(rtcBssid, WiFi.BSSID(), 6);
    rtcChannel = WiFi.channel();
    rtcIp = (uint32_t)WiFi.localIP(); rtcGw = (uint32_t)WiFi.gatewayIP();
    rtcMask = (uint32_t)WiFi.subnetMask(); rtcDns = (uint32_t)WiFi.dnsIP();
    saveKnownAp(rtcBssid, (uint8_t)rtcChannel);
  }
  return ok;
}

RTC_DATA_ATTR static bool rtcTimeSynced = false;  // sobrevive ao deep sleep; zera só numa queda de energia

void ensureTimeSynced() {
  if (rtcTimeSynced || clockOk()) return;   // o relógio também é acertado pelo servidor (clock.h)
  configTime(0, 0, "pool.ntp.org", "time.google.com");
  const uint32_t t0 = millis();
  while (millis() - t0 < 4000) {
    if (time(nullptr) > 1700000000) { rtcTimeSynced = true; return; }  // depois de 2023: o NTP respondeu
    delay(100);
  }
  LOG("NTP: relogio nao ajustou a tempo (rede sem Internet ou bloqueando UDP/123); o certificado HTTPS nao vai validar\n");
}

bool runPortal() {
  guardArm(PORTAL_TIMEOUT_S + 60);  // o portal tem prazo próprio; o vigia só cobre um travamento dele
  GuardResume resume;
  WiFiManager wm;
  char benchBuf[6];
  snprintf(benchBuf, sizeof(benchBuf), "%u", cfg.benchMin);
  WiFiManagerParameter pCode("code", "Codigo de pareamento (gerado no site, ex.: K7F-29Q)", claimCode.c_str(), 8);
  WiFiManagerParameter pServer("server", "Endereco do site (https://...)", serverUrl.c_str(), 120);
  WiFiManagerParameter pId("sid", "Avancado: ID da estacao (so sem codigo)", stationId.c_str(), 32);
  WiFiManagerParameter pKey("key", "Avancado: chave do dispositivo (so sem codigo)", deviceKey.c_str(), 64);
  WiFiManagerParameter pBench("bench", "Modo bancada ao ligar, em minutos (0 desliga)", benchBuf, 4);
  // no topo do formulário: qual estação é esta e qual firmware ela roda
  char infoBuf[200];
  snprintf(infoBuf, sizeof(infoBuf), "<p style='margin:0 0 12px'><b>Esta&ccedil;&atilde;o %s</b> &middot; firmware %s<br><small>Escolha a rede e informe o c&oacute;digo de pareamento (gerado no site) ou, no avan&ccedil;ado, o ID e a chave.</small></p>",
           stationId.isEmpty() ? "nova" : stationId.c_str(), FW_VERSION);
  WiFiManagerParameter pInfo(infoBuf);
  wm.addParameter(&pInfo);
  wm.addParameter(&pCode);
  wm.addParameter(&pServer);
  wm.addParameter(&pId);
  wm.addParameter(&pKey);
  wm.addParameter(&pBench);
  wm.setConfigPortalTimeout(PORTAL_TIMEOUT_S);
  wm.setClass("invert");
  wm.setTitle("Esta&ccedil;&atilde;o Meteo");
  std::vector<const char *> menu = {"wifi", "info", "exit"};  // só o que interessa a quem está configurando
  wm.setMenu(menu);
  uint8_t mac[6];
  WiFi.macAddress(mac);
  char ap[32];
  snprintf(ap, sizeof(ap), "EstacaoMeteo-%02X%02X", mac[4], mac[5]);
  ledMode(LED_PORTAL);  // pisca devagar enquanto o portal está aberto
  const bool ok = wm.startConfigPortal(ap);
  ledMode(LED_OFF);
  if (ok) {
    wifiSsid = WiFi.SSID(); wifiPass = WiFi.psk();
    serverUrl = pServer.getValue(); deviceKey = pKey.getValue(); stationId = pId.getValue();
    serverUrl.trim(); stationId.trim(); deviceKey.trim();
    claimCode = pCode.getValue();
    claimCode.trim(); claimCode.toUpperCase(); claimCode.replace("-", ""); claimCode.replace(" ", "");
    if (!deviceKey.isEmpty()) claimCode = "";  // chave digitada à mão vale mais que o código
    while (serverUrl.endsWith("/")) serverUrl.remove(serverUrl.length() - 1);
    cfg.benchMin = constrain(atoi(pBench.getValue()), 0, 30);
    saveSettings();
    saveNetwork();
  }
  return ok;
}

// ---------------- HTTPS: valida o certificado, e a conexão é reaproveitada dentro da mesma acordada ----------------
// Os clientes ficam vivos entre os pedidos de um envio (lote, confirmação da configuração): o aperto de mão TLS, que é o
// trecho mais longo com o rádio ligado, acontece uma vez só. netOff() os fecha.
const char *rootCAs() { return ROOT_CAS; }

static WiFiClientSecure tlsClient;
static WiFiClient plainClient;
static bool tlsReady = false;
static bool tlsStrict = true;      // valida o certificado; cai para sem validação só se a validação falhar (veja tlsFallback)
static bool tlsWarned = false;     // o evento "tls" vai uma vez por boot

static void tlsSetup(bool strict) {
  if (tlsReady && strict == tlsStrict) return;
  tlsClient.stop();
  if (strict) tlsClient.setCACert(ROOT_CAS); else tlsClient.setInsecure();
  tlsStrict = strict;
  tlsReady = true;
}

/**
 * A validação falhou (a Cloudflare trocou de autoridade, ou a rede intercepta o HTTPS). Os envios seguem sem validar porque
 * vão assinados (a chave não viaja e a resposta é conferida pela assinatura), e o site fica sabendo pelo evento "tls".
 */
static bool tlsFallback(int code) {
  if (!tlsStrict || code >= 0) return false;
  char why[64] = "";
  tlsClient.lastError(why, sizeof(why));
  LOG("HTTPS: certificado nao validado (%s): seguindo sem validar, com os pedidos assinados\n", why);
  if (!tlsWarned) { pushEvent(EV_TLS, code, 0, "sem_validacao"); tlsWarned = true; }
  tlsSetup(false);
  return true;
}

bool claimKey() {
  if (claimCode.isEmpty()) return true;
  if (!serverUrl.startsWith("https://")) { LOG("pareamento exige https:// (a chave viaja na resposta)\n"); return false; }
  // a chave volta na resposta: aqui o certificado TEM de ser válido (sem plano B)
  WiFiClientSecure tls;
  tls.setCACert(ROOT_CAS);
  HTTPClient http;
  http.setTimeout(cfg.wifiTimeoutS * 1000);
  if (!http.begin(tls, serverUrl + "/api/claim")) return false;
  http.addHeader("Content-Type", "application/json");
  JsonDocument req;
  req["code"] = claimCode;
  String body;
  serializeJson(req, body);
  const int code = http.POST(body);
  const String text = code > 0 ? http.getString() : String("");
  http.end();
  LOG("pareamento: http %d\n", code);
  if (code == 200) {
    JsonDocument d;
    if (deserializeJson(d, text) || !d["key"].is<const char *>()) return false;
    deviceKey = d["key"].as<String>();
    stationId = d["id"].as<String>();
    claimCode = "";
    saveNetwork();
    return true;
  }
  if (code == 403) { claimCode = ""; saveNetwork(); LOG("codigo recusado: gere outro no site e refaca o portal\n"); }
  return false;  // 429 e falhas de rede: tenta no próximo ciclo
}

// (wifiOnAt: quando o rádio ligou, para a contabilidade de energia)

void netOff() {
  if (wifiOnAt) { acctWifi(millis() - wifiOnAt); wifiOnAt = 0; }
  tlsClient.stop();
  plainClient.stop();
  WiFi.disconnect(true);
  WiFi.mode(WIFI_OFF);
}

int netRssi() { return WiFi.RSSI(); }

/**
 * Pedidos assinados (HMAC com nonce): a chave nunca viaja. É o modo sempre que a estação sabe o próprio ID (pela USB ou
 * pelo pareamento); sem ID só em http:// não dá, e em https:// sem ID a chave vai no cabeçalho, como nas placas antigas.
 */
RTC_DATA_ATTR static uint8_t rtcPlainBad = 0;  // o servidor redirecionou o HTTP para HTTPS: volta ao HTTPS até faltar energia

/** Endereço base dos pedidos. Com `httpPlain` (e a estação vinculada, com ID) troca https:// por http://: o pedido é assinado, então só o sigilo se perde. */
String apiBase() {
  if (cfg.httpPlain && !rtcPlainBad && !stationId.isEmpty() && serverUrl.startsWith("https://")) return "http://" + serverUrl.substring(8);
  return serverUrl;
}

bool signedMode() { return !stationId.isEmpty() || serverUrl.startsWith("http://"); }

void authHeaders(HTTPClient &http, const String &body) {
  if (!signedMode()) {
    http.addHeader("X-Device-Key", deviceKey);
    return;
  }
  const String secret = sha256Hex(deviceKey);  // o servidor guarda só este hash, e é ele a chave do HMAC
  http.addHeader("X-Station", stationId);
  http.addHeader("X-Nonce", String(rtcNonce));
  http.addHeader("X-Sig", hmacSha256Hex(secret, stationId + "|" + String(rtcNonce) + "|" + body));
}

static const char *eventName(uint8_t k) {
  switch (k) {
    case EV_BOOT: return "boot";
    case EV_OTA_FAIL: return "ota_fail";
    case EV_OTA_OK: return "ota_ok";
    case EV_BENCH: return "bench";
    case EV_TLS: return "tls";
    case EV_NORTH: return "north";
    case EV_WIND_CAL: return "wind_cal";
  }
  return "info";
}

/** Idade da leitura em segundos, para o `t` de quem ainda não tem hora UTC. -1 = não dá para saber. */
static int32_t ageOf(const Sample &s, uint32_t nowUp) {
  if (s.ts && clockOk()) { const uint32_t now = (uint32_t)time(nullptr); return now > s.ts ? (int32_t)(now - s.ts) : 0; }
  if (s.pid == logPid()) return nowUp > s.t ? (int32_t)(nowUp - s.t) : 0;
  return -1;
}

/**
 * Corpo do envio (formato 3, o único que o servidor aceita desde a 0.8): cada medida é uma lista, uma posição por leitura; bateria e
 * sinal vão uma vez (o sinal é o mesmo para o lote inteiro); medida que não existe vai como null (umidade sem o sensor, direção sem a
 * biruta). Junto vão `log` (id do diário), `lo` (a leitura mais antiga que a placa ainda guarda), `seq`, `ts` (UTC; 0 = sem hora),
 * `t` (idade, só para quem tem ts = 0) e as medidas do padrão OMM.
 */
static String buildBody(const Sample *s, uint8_t n) {
  const uint32_t now = uptimeS();
  JsonDocument doc;
  doc["v"] = 3;
  doc["cfg"] = cfg.version;
  doc["fw"] = FW_VERSION;
  // bateria e sinal vão sempre, mesmo sem leitura de sensor: o site mostra a placa viva
  doc["vbat"] = roundf(batteryVolts() * 100.0f) / 100.0f;
  doc["rssi"] = WiFi.RSSI();
  {  // energia: tempos acumulados desde o último envio bom (account.h); o site calcula os mAh/dia
    const AcctSnap a = acctSnapshot();
    JsonObject en = doc["en"].to<JsonObject>();
    en["s"] = a.spanS; en["a"] = a.awakeMs; en["w"] = a.wifiMs; en["l"] = a.lightMs;
    en["p"] = a.pulseWakes; en["r"] = a.rainWakes; en["o"] = a.sends; en["f"] = a.fails;
  }
  if (rtcBkSkipped) doc["bk"] = rtcBkSkipped;   // envios pulados pelo recuo desde o último bom
  auto col = [&](const char *k, int digits, float Sample::*f) {
    JsonArray a = doc[k].to<JsonArray>();
    const float m = digits == 0 ? 1 : digits == 1 ? 10 : 100;
    for (uint8_t i = 0; i < n; i++) {
      const float v = s[i].*f;
      if (isnan(v)) a.add(nullptr);
      else a.add(roundf(v * m) / m);
    }
  };
  JsonArray age = doc["t"].to<JsonArray>();
  doc["log"] = logId();
  doc["lo"] = logLo();
  JsonArray seq = doc["seq"].to<JsonArray>();
  JsonArray ts = doc["ts"].to<JsonArray>();
  for (uint8_t i = 0; i < n; i++) {
    seq.add(s[i].seq);
    ts.add(s[i].ts && clockOk() ? s[i].ts : 0);
    const int32_t a = ageOf(s[i], now);
    if (s[i].ts && clockOk()) age.add(0);   // a hora vale: a idade só serve a quem não tem hora
    else if (a < 0) age.add(nullptr);       // nem hora nem idade (de uma energização anterior): o servidor estima
    else age.add(a);
  }
  col("temp", 1, &Sample::temp);
  col("hum", 0, &Sample::hum);
  col("pres", 1, &Sample::pres);
  col("wind", 1, &Sample::wind);
  col("gust", 1, &Sample::gust);
  col("dir", 0, &Sample::dir);
  col("rain", 2, &Sample::rain);
  col("vb", 2, &Sample::vbat);
  col("tmin", 1, &Sample::tmin);
  col("tmax", 1, &Sample::tmax);
  col("dsd", 0, &Sample::dirSd);
  col("gdir", 0, &Sample::gustDir);
  col("gat", 0, &Sample::gustAt);
  col("rr", 1, &Sample::rainRate);
  JsonArray cnt = doc["n"].to<JsonArray>();
  for (uint8_t i = 0; i < n; i++) { if (s[i].n == 255) cnt.add(nullptr); else cnt.add(s[i].n); }
  JsonArray ev = doc["events"].to<JsonArray>();
  if (eventCount()) {
    const Event *list = eventList();
    for (uint8_t i = 0; i < eventCount(); i++) {
      JsonObject o = ev.add<JsonObject>();
      o["kind"] = eventName(list[i].kind);
      o["age"] = now > list[i].t ? now - list[i].t : 0;
      switch (list[i].kind) {
        case EV_BOOT: o["reason"] = list[i].a; o["count"] = list[i].b; o["wake"] = list[i].s; break;
        case EV_OTA_FAIL: o["stage"] = list[i].s; o["http"] = list[i].a; break;
        case EV_OTA_OK: o["version"] = list[i].s; break;
        case EV_BENCH: o["minutes"] = list[i].a; o["ip"] = list[i].s; break;
        case EV_TLS: o["stage"] = list[i].s; o["code"] = list[i].a; break;
        case EV_NORTH: o["deg"] = list[i].a; break;
        case EV_WIND_CAL: o["k"] = list[i].a / 1000.0f; o["offset"] = list[i].b / 1000.0f; break;  // milésimos: o evento só guarda inteiros
      }
    }
  }
  bbAddEvents(ev);
  if (!ev.size()) doc.remove("events");
  String body;
  serializeJson(doc, body);
  return body;
}

String previewBody(const Sample *s, uint8_t n) { return buildBody(s, n); }

PostResult postBatch(const Sample *s, uint8_t n) {
  PostResult res{false, false, {false, "", 0, ""}, "", false, false, 0, 0, 0};
  if (signedMode() && stationId.isEmpty()) { LOG("modo assinado precisa do ID da estacao\n"); return res; }
  const String body = buildBody(s, n);
  const String secret = sha256Hex(deviceKey);
  const char *want[] = {"X-Sig"};

  for (int attempt = 0; attempt < 3; attempt++) {
    const String url = apiBase() + "/api/ingest";
    const bool secure = url.startsWith("https://");
    if (secure) tlsSetup(tlsStrict);
    HTTPClient http;
    http.setReuse(true);  // a mesma conexão serve ao lote e à confirmação que vem logo depois
    http.setTimeout(cfg.wifiTimeoutS * 1000);
    const bool begun = secure ? http.begin(tlsClient, url) : http.begin(plainClient, url);
    if (!begun) return res;
    http.collectHeaders(want, 1);
    http.addHeader("Content-Type", "application/json");
    const String usedNonce = signedMode() ? String(rtcNonce) : String("");
    authHeaders(http, body);
    const uint32_t postMs = millis();
    const int code = http.POST(body);
    const uint32_t rttMs = millis() - postMs;
    const String text = code > 0 ? http.getString() : String("");
    const String sig = http.header("X-Sig");
    http.end();
    LOG("POST %d (%u leituras, %u bytes)\n", code, n, body.length());

    if (!secure && code >= 300 && code < 400 && serverUrl.startsWith("https://")) {
      rtcPlainBad = 1;  // o servidor (ou o domínio) obriga HTTPS: tenta de novo já por HTTPS e não insiste nos próximos ciclos
      LOG("servidor redirecionou o HTTP para HTTPS: volto ao HTTPS\n");
      continue;
    }
    if (secure && tlsFallback(code)) continue;  // certificado não validado: tenta de novo sem validar (o pedido é assinado)
    if (code == 401 && signedMode()) {
      // nonce velho (primeiro envio, ou a resposta anterior se perdeu): o servidor diz o atual
      JsonDocument d;
      if (!deserializeJson(d, text) && d["nonce"].is<const char *>() && strcmp(rtcNonce, d["nonce"].as<const char *>()) != 0) {
        strlcpy(rtcNonce, d["nonce"].as<const char *>(), sizeof(rtcNonce));
        continue;
      }
    }
    if (code != 200) return res;

    // a resposta precisa vir assinada pelo servidor, senão não se confia na configuração nem na atualização
    if (!equalsConst(sig, hmacSha256Hex(secret, usedNonce + "|" + text))) {
      LOG("resposta sem assinatura valida: ignorada\n");
      return res;
    }
    JsonDocument reply;
    if (deserializeJson(reply, text)) return res;
    res.ok = true;
    res.sent = n;
    if (reply["now"].is<uint32_t>()) clockServerSync(reply["now"].as<uint32_t>(), rttMs);   // a resposta é assinada: a hora é confiável
    if (reply["ack"].is<uint32_t>() && reply["log"].is<uint32_t>()) {
      res.hasAck = true;
      res.ack = reply["ack"].as<uint32_t>();
      res.log = reply["log"].as<uint32_t>();
    }
    if (signedMode() && reply["nonce"].is<const char *>()) strlcpy(rtcNonce, reply["nonce"].as<const char *>(), sizeof(rtcNonce));
    if (reply["config"].is<JsonObject>()) { res.modeChanged = applyRemoteConfig(reply["config"].as<JsonObjectConst>()); res.cfgApplied = true; }
    if (reply["cmd"].is<const char *>()) res.cmd = reply["cmd"].as<String>();
    if (reply["ota"].is<JsonObject>()) {
      res.ota.offered = true;
      res.ota.version = reply["ota"]["version"].as<String>();
      res.ota.size = reply["ota"]["size"] | 0;
      res.ota.sha256 = reply["ota"]["sha256"].as<String>();
    }
    return res;
  }
  return res;
}
