#include "bench.h"
#include <ArduinoJson.h>
#include <ESPmDNS.h>
#include <WebServer.h>
#include <WiFi.h>
#include "config.h"
#include "console.h"
#include "events.h"
#include "log.h"
#include "net.h"
#include "sensors.h"
#include "settings.h"
#include "state.h"
#include "usblink.h"
#include "wind.h"

static const char PAGE[] PROGMEM = R"HTML(<!doctype html><html lang="pt-BR"><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>Modo bancada</title>
<style>
body{margin:0;font:16px system-ui,sans-serif;background:#0b1012;color:#f4f6f7;padding:16px;max-width:520px}
h1{font-size:22px;margin:0 0 2px}small,p{color:#9ca9b0;font-size:13px}
.g{display:grid;grid-template-columns:1fr 1fr;gap:8px;margin:14px 0}
.c{background:#0e1417;border:1px solid #1d2529;border-radius:12px;padding:10px}
.c b{display:block;font:600 22px ui-monospace,monospace}.c span{color:#9ca9b0;font-size:12px}
button{font:600 15px system-ui;padding:12px;border-radius:10px;border:0;background:#2563eb;color:#fff;width:100%;margin:4px 0}
button.s{background:#1d2529}#m{margin:10px 0;min-height:20px;color:#7dd3fc}
</style>
<h1>Modo bancada</h1><small id="t">conectando...</small>
<div class="g">
<div class="c"><span>Vento</span><b id="w">-</b></div><div class="c"><span>Rajada (10 s)</span><b id="g">-</b></div>
<div class="c"><span>Direcao</span><b id="d">-</b></div><div class="c"><span>Chuva (basculadas)</span><b id="r">-</b></div>
<div class="c"><span>Temperatura</span><b id="T">-</b></div><div class="c"><span>Umidade</span><b id="H">-</b></div>
<div class="c"><span>Pressao</span><b id="P">-</b></div><div class="c"><span>Bateria</span><b id="V">-</b></div>
<div class="c"><span>Ima da biruta</span><b id="M">-</b><span id="G"></span></div>
</div>
<div id="m"></div>
<button onclick="north()">Mostrar o angulo do norte</button>
<button id="a" onclick="apply()" hidden></button>
<button class="s" onclick="fin()">Terminar o modo bancada</button>
<p>Ima da biruta: deve mostrar "ima ok", com ganho perto de 64 (mais alto = ima longe; mais baixo = perto). Norte: aponte a biruta para o norte, toque em mostrar o angulo
e depois em usar como norte. O valor fica salvo na placa e no site.</p>
<script>
const $=i=>document.getElementById(i);
async function L(){try{const j=await (await fetch('/api/live')).json();
$('w').textContent=j.wind.toFixed(1)+' m/s';$('g').textContent=j.gust.toFixed(1)+' m/s';
$('d').textContent=j.dir_ok?Math.round(j.dir)+'°':'-';$('r').textContent=j.rain;
$('T').textContent=j.temp.toFixed(1)+'°C';$('H').textContent=j.hum<0?'-':Math.round(j.hum)+'%';
$('P').textContent=j.pres.toFixed(0)+' hPa';$('V').textContent=j.vbat.toFixed(2)+' V';
$('t').textContent=j.name+' · faltam '+Math.ceil(j.left_s/60)+' min';$('M').textContent=j.magnet;$('G').textContent=j.agc===undefined?'':'ganho '+j.agc+'/128 · magnitude '+j.mag;}catch(e){$('t').textContent='sem conexao'}}
async function post(u){const r=await fetch(u,{method:'POST'});return r.json()}
let deg=null;
async function north(){$('a').hidden=true;$('m').textContent='lendo por 3 s...';const j=await (await fetch('/api/north')).json();$('m').textContent=j.msg;
if(j.ok){deg=j.deg;$('a').textContent='Usar '+deg+'° como norte';$('a').hidden=false}}
async function apply(){$('a').hidden=true;$('m').textContent='aplicando...';$('m').textContent=(await post('/api/north/apply?deg='+deg)).msg}
async function fin(){await post('/api/end');$('m').textContent='Encerrado. A estacao segue a rotina.'}
setInterval(L,1000);L();
</script></html>)HTML";

static WebServer server(80);
static volatile uint32_t benchWind = 0;
static volatile int64_t benchLastUs = 0;
static bool endNow = false;

static void IRAM_ATTR isrBenchWind() {
  const int64_t now = esp_timer_get_time();
  if (now - benchLastUs > 2000) { benchWind = benchWind + 1; benchLastUs = now; }
}

// valores ao vivo
static float liveWind = 0, liveGust = 0, liveDir = 0, liveTemp = 0, liveHum = 0, livePres = 0, liveV = 0;
static bool liveDirOk = false;
static double ex = 0, ey = 0;  // média móvel dos vetores unitários da biruta
static uint32_t secBuckets[10] = {0};
static uint8_t secIdx = 0;

static float angleFromVector(double x, double y) {
  const float raw = atan2f((float)y, (float)x) * 180.0f / PI;
  return fmodf(DIR_SIGN * raw - cfg.dirOffset + 720.0f, 360.0f);
}

static void handleLive(uint32_t leftS) {
  JsonDocument d;
  d["name"] = stationId.isEmpty() ? String("estacao") : stationId;
  d["wind"] = liveWind; d["gust"] = liveGust; d["dir"] = liveDir; d["dir_ok"] = liveDirOk;
  d["rain"] = rtcRainTips; d["temp"] = liveTemp; d["hum"] = liveHum; d["pres"] = livePres; d["vbat"] = liveV;
  d["magnet"] = vaneMagnetText(); d["left_s"] = leftS;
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
  if (deg < 0 || deg > 359) return reply("Angulo invalido.", false);
  cfg.dirOffset = deg;
  saveSettings();
  pushEvent(EV_NORTH, deg);
  const PostResult r = postBatch(rtcBuf, 0);  // sem leituras: só o evento
  if (!r.ok) return reply("Norte aplicado na placa. Vai para o site no proximo envio (nao desligue a placa antes).");
  clearEvents();
  if (r.cfgApplied) postBatch(rtcBuf, 0);  // confirma a configuração nova
  reply("Norte aplicado e salvo no site.");
}

void benchRun(uint8_t minutes) {
  if (minutes == 0 || WiFi.status() != WL_CONNECTED) return;
  setCpuFrequencyMhz(160);

  uint8_t mac[6];
  WiFi.macAddress(mac);
  char host[24];
  snprintf(host, sizeof(host), "estacao-%02x%02x", mac[4], mac[5]);
  const bool mdns = MDNS.begin(host);
  const String ip = WiFi.localIP().toString();
  Console.printf("Modo bancada por %u min: http://%s.local ou http://%s\n", minutes, host, ip.c_str());

  const bool vaneOk = vaneStart();
  rainAttach();
  attachInterrupt(digitalPinToInterrupt(PIN_WIND), isrBenchWind, FALLING);
  benchWind = 0;
  endNow = false;
  ex = ey = 0;
  memset(secBuckets, 0, sizeof(secBuckets));

  const uint32_t endAt = millis() + (uint32_t)minutes * 60000UL;
  auto leftS = [&]() -> uint32_t { return millis() >= endAt ? 0 : (endAt - millis()) / 1000; };

  server.on("/", HTTP_GET, []() { server.send_P(200, "text/html", PAGE); });
  server.on("/api/live", HTTP_GET, [&]() { handleLive(leftS()); });
  server.on("/api/north", HTTP_GET, [&]() {
    if (!vaneOk) return reply("AS5600 nao respondeu (0x36).", false);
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
  });
  server.on("/api/north/apply", HTTP_POST, handleNorthApply);
  server.on("/api/end", HTTP_POST, [&]() { endNow = true; reply("ok"); });
  server.begin();

  uint32_t lastSec = millis(), lastSlow = 0, lastWind = 0;
  while (!endNow && millis() < endAt) {
    server.handleClient();
    if (usbPlugged()) { usbOpen(); usbPoll(); }  // com o cabo no computador, o site continua reconhecendo a placa

    double ux, uy;
    if (vaneOk && vaneVector(ux, uy)) {
      ex = ex * 0.8 + ux * 0.2;
      ey = ey * 0.8 + uy * 0.2;
      liveDir = angleFromVector(ex, ey);
      liveDirOk = true;
    }

    const uint32_t now = millis();
    if (now - lastSec >= 1000) {  // um balde por segundo: velocidade (média de 3 s) e rajada (maior de 10 s)
      lastSec = now;
      const uint32_t total = benchWind;
      secBuckets[secIdx] = total - lastWind;
      lastWind = total;
      secIdx = (secIdx + 1) % 10;
      uint32_t three = 0, best = 0;
      for (int i = 1; i <= 3; i++) three += secBuckets[(secIdx + 10 - i) % 10];
      for (int i = 0; i < 10; i++) best = max(best, secBuckets[i]);
      auto v = [](float hz) { return hz > 0 ? cfg.windOffset + cfg.kWind / WIND_PULSES_PER_REV * hz : 0.0f; };
      liveWind = v(three / 3.0f);
      liveGust = v(best);
    }
    if (now - lastSlow >= 2000) {
      lastSlow = now;
      const Env e = readEnv(1);
      if (e.ok) { liveTemp = e.t; liveHum = isnan(e.h) ? -1 : e.h; livePres = e.p; }
      liveV = batteryVolts();
    }
    delay(5);
  }

  server.stop();
  if (mdns) MDNS.end();
  detachInterrupt(digitalPinToInterrupt(PIN_WIND));
  Console.println("Modo bancada encerrado.");
}
