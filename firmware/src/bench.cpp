#include "bench.h"
#include <ArduinoJson.h>
#include <DNSServer.h>
#include <ESPmDNS.h>
#include <WebServer.h>
#include <WiFi.h>
#include <Wire.h>
#include "config.h"
#include "console.h"
#include "events.h"
#include "led.h"
#include "log.h"
#include "net.h"
#include "power.h"
#include "sensors.h"
#include "settings.h"
#include "state.h"
#include "guard.h"
#include "usblink.h"
#include "wind.h"

static const char PAGE[] PROGMEM = R"HTML(<!doctype html><html lang="pt-BR"><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>Calibração e teste</title>
<style>
body{margin:0;font:16px system-ui,sans-serif;background:#0b1012;color:#f4f6f7;padding:16px;max-width:560px}
h1{font-size:22px;margin:0 0 2px}small,p{color:#9ca9b0;font-size:13px}
.g{display:grid;grid-template-columns:1fr 1fr;gap:8px;margin:14px 0}
.c{background:#0e1417;border:1px solid #1d2529;border-radius:12px;padding:10px}
.c b{display:block;font:600 22px ui-monospace,monospace}.c span{color:#9ca9b0;font-size:12px}
button{font:600 15px system-ui;padding:12px;border-radius:10px;border:0;background:#2563eb;color:#fff;width:100%;margin:4px 0}
button.s{background:#1d2529}button.d{background:#7f1d1d}#m{margin:10px 0;min-height:20px;color:#7dd3fc;white-space:pre-line}
#n{font:12px ui-monospace,monospace;color:#9ca9b0;margin:6px 0;white-space:pre-line}
</style>
<h1>Calibração e teste</h1><small id="t">conectando...</small><div id="n"></div>
<div class="g">
<div class="c"><span>Vento</span><b id="w">-</b></div><div class="c"><span>Rajada (máx. 1 s em 10 s)</span><b id="g">-</b></div>
<div class="c"><span>Direção</span><b id="d">-</b><span id="R"></span></div><div class="c"><span>Pulsos do anemômetro</span><b id="p">-</b></div>
<div class="c"><span>Chuva (basculadas)</span><b id="r">-</b></div><div class="c"><span>Bateria</span><b id="V">-</b><span id="B"></span></div>
<div class="c"><span>Temperatura</span><b id="T">-</b></div><div class="c"><span>Umidade</span><b id="H">-</b></div>
<div class="c"><span>Pressão</span><b id="P">-</b></div><div class="c"><span>Ímã da biruta</span><b id="M">-</b><span id="G"></span></div>
</div>
<div id="m"></div>
<button onclick="north()">Mostrar o ângulo do norte</button>
<button id="a" onclick="apply()" hidden></button>
<button class="s" onclick="i2c()">Varredura I²C (quais chips respondem)</button>
<button class="s" onclick="rain0()">Zerar a contagem de chuva desta tela</button>
<button class="s" onclick="more()">Mais 10 minutos</button>
<button class="s" onclick="portal()">Configurar o Wi-Fi (portal)</button>
<button class="d" onclick="fin()">Terminar o modo calibração</button>
<p>Ímã da biruta: deve mostrar "ímã ok", com ganho perto de 64 (mais alto = ímã longe; mais baixo = perto). Norte: aponte a biruta para o norte, toque em mostrar o ângulo e depois em usar como norte; o valor fica salvo na placa e no site.
Anemômetro: gire o rotor e confira que os pulsos sobem (1 por volta). Chuva: incline o pluviômetro à mão e confira as basculadas. O botão BOOT da placa também termina este modo.</p>
<script>
const $=i=>document.getElementById(i);
const f=(v,d,u)=>v==null?'-':v.toFixed(d)+u;
let off=0,live=true;
async function L(){if(!live)return;try{const j=await (await fetch('/api/live')).json();off=0;
$('w').textContent=f(j.wind,1,' m/s');$('g').textContent=f(j.gust,1,' m/s');
$('d').textContent=j.dir_ok?Math.round(j.dir)+'°':'-';$('R').textContent=j.dir_ok?'ângulo bruto '+Math.round(j.raw)+'°':'';
$('p').textContent=j.pulses;$('r').textContent=j.rain;
$('T').textContent=f(j.temp,1,'°C');$('H').textContent=f(j.hum,0,'%');$('P').textContent=f(j.pres,0,' hPa');
$('V').textContent=f(j.vbat,2,' V');$('B').textContent=j.vbat<2?'sem bateria (USB)':'nível '+['normal','economia','crítico'][j.level]+(j.chg?' · carregando':'');
$('t').textContent=j.name+' · faltam '+Math.ceil(j.left_s/60)+' min';
$('M').textContent=j.magnet;$('G').textContent=j.agc===undefined?'':'ganho '+j.agc+'/128 · magnitude '+j.mag;
$('n').textContent=[j.ap?'rede da estação: '+j.ap_ssid+' ('+j.clients+' aparelho'+(j.clients==1?'':'s')+')':'',j.ip?'Wi-Fi '+j.ip+' ('+j.rssi+' dBm)':'sem Wi-Fi da casa','memória livre '+Math.round(j.heap/1024)+' kB','firmware '+j.fw+' · config v'+j.cfgv].filter(Boolean).join('\n');
}catch(e){if(++off>4)$('t').textContent='sem conexão'}}
async function post(u){const r=await fetch(u,{method:'POST'});return r.json()}
let deg=null;
async function north(){$('a').hidden=true;$('m').textContent='lendo por 3 s...';const j=await (await fetch('/api/north')).json();$('m').textContent=j.msg;
if(j.ok){deg=j.deg;$('a').textContent='Usar '+deg+'° como norte';$('a').hidden=false}}
async function apply(){$('a').hidden=true;$('m').textContent='aplicando...';$('m').textContent=(await post('/api/north/apply?deg='+deg)).msg}
async function i2c(){$('m').textContent='varrendo...';const j=await (await fetch('/api/i2c')).json();
$('m').textContent=j.found.length?j.found.map(x=>'0x'+x.addr.toString(16)+' '+x.name).join('\n'):'Nenhum chip respondeu: confira SDA, SCL, o VCC dos módulos e o GND.'}
async function rain0(){await post('/api/rain/zero');$('m').textContent='Contagem de chuva zerada nesta tela (a chuva real da estação não muda).'}
async function more(){$('m').textContent=(await post('/api/extend')).msg}
async function portal(){if(!confirm('Encerrar o modo calibração e abrir o portal Wi-Fi da estação?'))return;live=false;$('m').textContent=(await post('/api/portal')).msg}
async function fin(){live=false;await post('/api/end');$('m').textContent='Encerrado. A estação segue a rotina.'}
const PERIOD=200;/* a tela pede os valores a cada 200 ms; o próximo pedido só sai depois da resposta, então nunca se acumulam */
async function tick(){await L();setTimeout(tick,PERIOD)}tick();
</script></html>)HTML";

static WebServer server(80);
static DNSServer dns;
static volatile uint32_t benchWind = 0;
static volatile int64_t benchLastUs = 0;

// estado da sessão em variáveis estáticas: as rotas do servidor são registradas uma vez só e valem para todas as sessões
static bool endNow = false, wantPortal = false, vaneOk = false, apOk = false, staOk = false;
static const char *endWhy = "";
static uint32_t startMs = 0, durMs = 0, rainBase = 0;
static char apSsid[24] = "";

constexpr uint32_t BENCH_MAX_MS = 60UL * 60000UL;  // somando as extensões, a bateria não fica a vida toda com o rádio ligado
constexpr uint32_t BENCH_STEP_MS = 10UL * 60000UL;

// valores ao vivo
static float liveWind = 0, liveGust = 0, liveDir = 0, liveRaw = 0, liveTemp = 0, liveHum = 0, livePres = 0, liveV = 0;
static bool liveDirOk = false, liveEnvOk = false;
static double ex = 0, ey = 0;  // média móvel dos vetores unitários da biruta
// pulsos do anemômetro em baldes de 200 ms, os últimos 10 s: o vento é a média dos últimos 3 s e a rajada a maior janela de 1 s
constexpr uint32_t BUCKET_MS = 200;
constexpr int BUCKETS = 50;          // 10 s
constexpr int BUCKETS_WIND = 15;     // 3 s
constexpr int BUCKETS_GUST = 5;      // 1 s
static uint32_t buckets[BUCKETS] = {0};
static uint8_t bucketIdx = 0;

static void IRAM_ATTR isrBenchWind() {
  const int64_t now = esp_timer_get_time();
  if (now - benchLastUs > 2000) { benchWind = benchWind + 1; benchLastUs = now; }
}

static uint32_t leftMs() {
  const uint32_t el = millis() - startMs;
  return el >= durMs ? 0 : durMs - el;
}

static float angleFromVector(double x, double y) {
  const float raw = atan2f((float)y, (float)x) * 180.0f / PI;
  return fmodf(DIR_SIGN * raw - cfg.dirOffset + 720.0f, 360.0f);
}

bool benchAllowed() {
  const float v = batteryVolts();
  updateLevel(v);
  return !(v >= NO_BATTERY_V && rtcLevel == 2);
}

static void handleLive() {
  JsonDocument d;
  d["name"] = stationId.isEmpty() ? String("estacao") : stationId;
  d["fw"] = FW_VERSION;
  d["cfgv"] = cfg.version;
  d["ap"] = apOk;
  if (apOk) { d["ap_ssid"] = apSsid; d["clients"] = WiFi.softAPgetStationNum(); }
  if (staOk) { d["ip"] = WiFi.localIP().toString(); d["rssi"] = WiFi.RSSI(); }
  d["heap"] = ESP.getFreeHeap();
  d["wind"] = liveWind; d["gust"] = liveGust; d["dir"] = liveDir; d["raw"] = liveRaw; d["dir_ok"] = liveDirOk;
  d["pulses"] = benchWind;
  d["rain"] = rtcRainTips >= rainBase ? rtcRainTips - rainBase : 0;
  if (liveEnvOk) {
    d["temp"] = liveTemp; d["pres"] = livePres;
    if (liveHum >= 0) d["hum"] = liveHum;
  }
  d["vbat"] = liveV; d["level"] = rtcLevel; d["chg"] = rtcCharging;
  d["magnet"] = vaneMagnetText(); d["left_s"] = leftMs() / 1000;
  uint8_t agc; uint16_t mag;
  if (vaneGain(agc, mag)) { d["agc"] = agc; d["mag"] = mag; }
  String out;
  serializeJson(d, out);
  server.send(200, "application/json", out);
}

static void reply(const String &msg, bool ok = true, int deg = -1) {
  JsonDocument d;
  d["ok"] = ok;
  if (deg >= 0) d["deg"] = deg;
  d["msg"] = msg;
  String out;
  serializeJson(d, out);
  server.send(ok ? 200 : 409, "application/json", out);
}

/** Grava o ajuste do norte na placa e já o manda ao servidor, que passa a ter o mesmo valor na configuração da estação. */
static void handleNorthApply() {
  const int deg = server.hasArg("deg") ? server.arg("deg").toInt() : -1;
  if (deg < 0 || deg > 359) return reply("Ângulo inválido.", false);
  cfg.dirOffset = deg;
  saveSettings();
  pushEvent(EV_NORTH, deg);
  if (!staOk) return reply("Norte aplicado na placa. Vai para o site no próximo envio (não desligue a placa antes).");
  const PostResult r = postBatch(rtcBuf, 0);  // sem leituras: só o evento
  if (!r.ok) return reply("Norte aplicado na placa. Vai para o site no próximo envio (não desligue a placa antes).");
  clearEvents();
  if (r.cfgApplied) postBatch(rtcBuf, 0);  // confirma a configuração nova
  reply("Norte aplicado e salvo no site.");
}

static const char *i2cName(uint8_t a) {
  switch (a) {
    case 0x36: return "AS5600 (direção da biruta)";
    case 0x76: return "BME280 ou BMP280 (ambiente)";
    case 0x77: return "MS5611 (pressão) ou BME280 com SDO no VCC";
    default: return "desconhecido";
  }
}

/** Quais endereços respondem no barramento I²C: separa fio solto ou módulo sem energia de defeito do programa. */
static void handleI2c() {
  JsonDocument d;
  JsonArray a = d["found"].to<JsonArray>();
  for (uint8_t addr = 0x08; addr < 0x78; addr++) {
    Wire.beginTransmission(addr);
    if (Wire.endTransmission() == 0) {
      JsonObject o = a.add<JsonObject>();
      o["addr"] = addr;
      o["name"] = i2cName(addr);
    }
  }
  String out;
  serializeJson(d, out);
  server.send(200, "application/json", out);
}

static void handleNorth() {
  if (!vaneOk) return reply("AS5600 não respondeu (0x36).", false);
  double sx = 0, sy = 0;
  int n = 0;
  const uint32_t t0 = millis();
  while (millis() - t0 < 3000) {
    double ux, uy;
    if (vaneVector(ux, uy)) { sx += ux; sy += uy; n++; }
    delay(40);
  }
  if (n < 3) return reply("Sem leitura da biruta.", false);
  const float a = fmodf(DIR_SIGN * atan2f((float)sy, (float)sx) * 180.0f / PI + 360.0f, 360.0f);
  const int deg = (int)lroundf(a) % 360;
  reply("Norte lido: " + String(deg) + " graus.", true, deg);
}

static void addRoutes() {
  static bool done = false;
  if (done) return;
  done = true;
  server.on("/", HTTP_GET, []() { server.send_P(200, "text/html", PAGE); });
  server.on("/api/live", HTTP_GET, handleLive);
  server.on("/api/i2c", HTTP_GET, handleI2c);
  server.on("/api/north", HTTP_GET, handleNorth);
  server.on("/api/north/apply", HTTP_POST, handleNorthApply);
  server.on("/api/rain/zero", HTTP_POST, []() { rainBase = rtcRainTips; reply("ok"); });
  server.on("/api/extend", HTTP_POST, []() {
    durMs = min<uint32_t>(durMs + BENCH_STEP_MS, BENCH_MAX_MS);  // o total desde a abertura nunca passa de 60 min
    reply("Faltam " + String((leftMs() + 59999) / 60000) + " min" + (durMs >= BENCH_MAX_MS ? " (o máximo são 60 min no total)." : "."));
  });
  server.on("/api/portal", HTTP_POST, []() {
    wantPortal = true;
    endNow = true;
    endWhy = "portal";
    reply("Encerrando. Em instantes a estação abre a rede EstacaoMeteo-XXXX: conecte nela para escolher o Wi-Fi.");
  });
  server.on("/api/end", HTTP_POST, []() { endNow = true; endWhy = "página"; reply("ok"); });
  // celulares e computadores testam a internet com endereços de terceiros: redirecionar tudo para cá abre a página sozinha
  server.onNotFound([]() {
    server.sendHeader("Location", String("http://") + server.client().localIP().toString() + "/", true);
    server.send(302, "text/plain", "");
  });
}

bool benchRun(uint8_t minutes) {
  if (minutes == 0) return false;
  guardArm(60 * 60 + 300);  // a página pode estender o modo até 60 min; o vigia só cobre um travamento
  GuardResume resume;
  // prioridade ao Wi-Fi que a estação já conhece: conectada, a página abre nele. Só sem Wi-Fi ela cria a própria rede (aberta, sem
  // senha, até 3 aparelhos), que não depende de roteador nem de internet.
  staOk = WiFi.status() == WL_CONNECTED;
  setCpuFrequencyMhz(160);
  WiFi.persistent(false);
  if (staOk) {
    // a página precisa de resposta rápida: sem o sono do modem, que perde pacotes. A potência fica a do envio: esta placa só conecta
    // de forma confiável em potência reduzida
    WiFi.setSleep(false);
  } else {
    WiFi.mode(WIFI_AP);
  }
  uint8_t mac[6];
  WiFi.macAddress(mac);
  snprintf(apSsid, sizeof(apSsid), "EstacaoCalib-%02X%02X", mac[4], mac[5]);
  apOk = !staOk && WiFi.softAP(apSsid, nullptr, 1, 0, 3);
  if (!apOk && !staOk) {
    LOG("modo calibracao: nao consegui abrir a rede da estacao\n");
    WiFi.mode(WIFI_OFF);
    return false;
  }
  if (apOk) dns.start(53, "*", WiFi.softAPIP());

  char host[24];
  snprintf(host, sizeof(host), "estacao-%02x%02x", mac[4], mac[5]);
  const bool mdns = staOk && MDNS.begin(host);
  if (apOk) LOG("Modo calibracao por %u min: rede aberta %s, http://%s\n", minutes, apSsid, WiFi.softAPIP().toString().c_str());
  if (staOk) LOG("Modo calibracao: http://%s.local ou http://%s\n", host, WiFi.localIP().toString().c_str());

  ledMode(LED_BENCH);  // pisca rápido enquanto a página está no ar
  vaneOk = vaneStart();
  rainAttach();
  rainBase = rtcRainTips;
  // modo teste: todos os sensores valem, estejam ou não ligados na configuração (a página serve justamente para descobrir o que responde)
  if (PIN_WIND != PIN_NONE) attachInterrupt(digitalPinToInterrupt(PIN_WIND), isrBenchWind, FALLING);
  const uint8_t savedEnv = cfg.envSensor;  // só na memória: o sensor de ambiente é procurado sozinho e a configuração volta ao fim
  benchWind = 0;
  benchLastUs = 0;
  endNow = wantPortal = false;
  endWhy = "tempo";
  ex = ey = 0;
  liveDirOk = liveEnvOk = false;
  liveWind = liveGust = 0;
  memset(buckets, 0, sizeof(buckets));
  bucketIdx = 0;
  startMs = millis();
  durMs = (uint32_t)minutes * 60000UL;

  addRoutes();
  server.begin();

  uint32_t lastBucket = millis(), lastSlow = 0, lastWind = 0;
  // o botão BOOT só encerra depois de visto solto: quem acabou de apertá-lo para abrir este modo ainda pode estar com o dedo nele
  bool bootArmed = digitalRead(PIN_BOOT) == HIGH;
  while (!endNow && leftMs() > 0) {
    server.handleClient();
    if (apOk) dns.processNextRequest();
    if (usbPlugged()) { usbOpen(); usbPoll(); }  // com o cabo no computador, o site continua reconhecendo a placa

    if (digitalRead(PIN_BOOT) == HIGH) bootArmed = true;
    else if (bootArmed) {
      delay(40);  // repique
      if (digitalRead(PIN_BOOT) == LOW) { endNow = true; endWhy = "BOOT"; }
    }

    double ux, uy;
    if (vaneOk && vaneVector(ux, uy)) {
      ex = ex * 0.8 + ux * 0.2;
      ey = ey * 0.8 + uy * 0.2;
      liveDir = angleFromVector(ex, ey);
      liveRaw = fmodf(atan2f((float)ey, (float)ex) * 180.0f / PI + 360.0f, 360.0f);
      liveDirOk = true;
    }

    const uint32_t now = millis();
    if (now - lastBucket >= BUCKET_MS) {  // um balde a cada 200 ms: a tela de vento e rajada se renova nesse ritmo
      lastBucket += BUCKET_MS;
      if (now - lastBucket >= BUCKET_MS) lastBucket = now;  // o laço atrasou (ex.: leitura do norte, 3 s): não recupera aos trancos
      const uint32_t total = benchWind;
      buckets[bucketIdx] = total - lastWind;
      lastWind = total;
      bucketIdx = (bucketIdx + 1) % BUCKETS;  // bucketIdx passa a apontar para o balde mais antigo
      uint32_t three = 0, best = 0;
      for (int i = 1; i <= BUCKETS_WIND; i++) three += buckets[(bucketIdx + BUCKETS - i) % BUCKETS];
      for (int s = 0; s + BUCKETS_GUST <= BUCKETS; s++) {  // janelas de 1 s, da mais antiga à mais nova (sem cruzar a emenda do anel)
        uint32_t w = 0;
        for (int k = 0; k < BUCKETS_GUST; k++) w += buckets[(bucketIdx + s + k) % BUCKETS];
        best = max(best, w);
      }
      auto v = [](float hz) { return hz > 0 ? cfg.windOffset + cfg.kWind / WIND_PULSES_PER_REV * hz : 0.0f; };
      liveWind = v(three * 1000.0f / (BUCKETS_WIND * BUCKET_MS));
      liveGust = v(best * 1000.0f / (BUCKETS_GUST * BUCKET_MS));
    }
    if (now - lastSlow >= 2000) {
      lastSlow = now;
      if (cfg.envSensor == 0) {  // sem sensor de ambiente na configuração: tenta o BME280 e depois o MS5611
        for (uint8_t m = 1; m <= 2 && !liveEnvOk; m++) { cfg.envSensor = m; if (readEnv(1).ok) liveEnvOk = true; else cfg.envSensor = 0; }
      }
      const Env e = readEnv(1);
      liveEnvOk = e.ok;
      if (e.ok) { liveTemp = e.t; liveHum = isnan(e.h) ? -1 : e.h; livePres = e.p; }
      liveV = batteryVolts();
      if (liveV >= NO_BATTERY_V) {
        updateLevel(liveV);
        if (rtcLevel == 2) { endNow = true; endWhy = "bateria"; }  // protege a célula: o rádio ligado a esgotaria
      }
    }
    delay(5);
  }

  server.stop();
  if (apOk) { dns.stop(); WiFi.softAPdisconnect(true); }
  if (mdns) MDNS.end();
  if (PIN_WIND != PIN_NONE) detachInterrupt(digitalPinToInterrupt(PIN_WIND));
  cfg.envSensor = savedEnv;
  WiFi.mode(staOk ? WIFI_STA : WIFI_OFF);
  apOk = false;
  ledMode(LED_OFF);
  // quem encerrou pelo BOOT pode ainda estar com ele apertado: sem esperar soltar, o envio seguinte leria isso como "abrir o portal"
  if (!strcmp(endWhy, "BOOT")) {
    const uint32_t t = millis();
    while (digitalRead(PIN_BOOT) == LOW && millis() - t < 3000) delay(20);
  }
  LOG("Modo calibracao encerrado (%s) apos %lu s.\n", endWhy, (unsigned long)((millis() - startMs) / 1000));
  return wantPortal;
}
