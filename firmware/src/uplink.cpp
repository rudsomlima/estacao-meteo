#include <Arduino.h>
#include <WiFi.h>

#include "bench.h"
#include "blackbox.h"
#include "config.h"
#include "events.h"
#include "log.h"
#include "net.h"
#include "ota.h"
#include "power.h"
#include "settings.h"
#include "state.h"
#include "uplink.h"
#include "usblink.h"

/** Quantas falhas seguidas de Wi-Fi já se passaram para abrir o portal de novo: 3, 9, 27, 81, 243. */
static bool portalDue(uint8_t fails) { return fails == 3 || fails == 9 || fails == 27 || fails == 81 || fails == 243; }

void sendIfDue(bool urgent) {
  const bool missing = wifiSsid.isEmpty() || serverUrl.isEmpty() || (deviceKey.isEmpty() && claimCode.isEmpty()) || (signedMode() && stationId.isEmpty());
  const bool forcePortal = coldBoot && (bootPortal || digitalRead(PIN_BOOT) == LOW);
  // modo calibração: o toque no BOOT o pede na hora (10 min) e abre logo após o Wi-Fi conectar; `bench_min` o abre ao ligar, depois
  // do primeiro envio, para o site receber o endereço. Sem Wi-Fi, abre pela rede própria da estação.
  const bool benchWanted = coldBoot && (bootBench || cfg.benchMin > 0);
  const uint8_t benchMinutes = bootBench ? max<uint8_t>(cfg.benchMin, BENCH_MANUAL_MIN) : cfg.benchMin;
  // sem leitura de sensor não há o que juntar: o sinal de vida (bateria e Wi-Fi) sai a cada `idle_every` ciclos
  const bool due = usbSendNow || urgent || coldBoot || rtcCount >= cfg.sendEvery || rtcCount >= MAX_BATCH || rtcSkipped >= max<uint8_t>(1, cfg.idleEvery);
  const bool wasCold = coldBoot;
  usbSendNow = false;
  coldBoot = false;  // só o primeiro ciclo envia por ser boot a frio
  if (!due || (missing && !wasCold)) return;

  // Com o cabo num computador, o site configura a placa pela USB: o portal Wi-Fi (180 s sem atender a USB) só atrapalharia.
  // Sem o cabo ele abre normalmente; com o cabo, apertar BOOT nos primeiros 6 s depois de ligar também o abre.
  if (missing && !forcePortal && usbPlugged()) {
    if (bootBench && benchAllowed()) { pushEvent(EV_BENCH, benchMinutes, 1); benchRun(benchMinutes); }  // sem Wi-Fi salvo: rede própria
    LOG("sem configuracao: configure pelo site (USB). O portal abre sem o cabo, ou apertando BOOT nos primeiros 6 s depois de ligar\n");
    return;
  }
  setCpuFrequencyMhz(160);
  // Wi-Fi que não conecta há vários envios (a estação foi levada para outro lugar, a senha mudou): abre o portal para o celular
  // escolher outra rede. Só sem cabo no computador, e cada vez mais raro (após 3, 9, 27, 81 falhas) para não gastar a bateria.
  const bool portalAfterFails = !missing && !forcePortal && portalDue(rtcFails) && !usbPlugged();
  if (portalAfterFails) LOG("%u falhas seguidas de Wi-Fi: abrindo o portal EstacaoMeteo para escolher outra rede\n", (unsigned)rtcFails);
  const bool viaPortal = missing || forcePortal || portalAfterFails;
  // `bench_min` ao ligar não abre se o BOOT está apertado (quem aperta quer o portal); o toque no BOOT sempre abre
  const bool benchWish = wasCold && benchWanted && (bootBench || viaPortal || digitalRead(PIN_BOOT) == HIGH);
  const bool bench = benchWish && benchAllowed();
  if (benchWish && !bench) pushEvent(EV_BENCH, 0, 0, "bateria");  // recusado para proteger a bateria; o site vê
  bbStage(BB_WIFI);
  const bool connected = viaPortal ? runPortal() : wifiConnect(cfg.wifiTimeoutS * 1000UL);
  if (!connected) {
    rtcFails = min<uint8_t>(rtcFails + 1, 250);
    LOG("sem Wi-Fi (%u falhas seguidas), %u leituras aguardam\n", rtcFails, rtcCount);
    netOff();
    // sem Wi-Fi é quando mais se precisa do diagnóstico: o modo calibração abre pela rede da própria estação
    if (bench && (!viaPortal || bootBench)) {
      pushEvent(EV_BENCH, benchMinutes, 1);  // b = 1: só pela rede da estação
      if (benchRun(benchMinutes)) { runPortal(); netOff(); }
    }
    return;
  }
  bbStage(BB_CONNECTED);
  // toque no BOOT: a página abre assim que o Wi-Fi conecta, antes do relógio e do envio (que ficam para quando ela fechar).
  // O custo é o site só receber o endereço da página depois; a leitura e o evento seguem guardados e vão no envio logo após.
  bool benchEarly = false, portalAfter = false;
  if (bench && bootBench && !viaPortal) {
    benchEarly = true;
    pushEvent(EV_BENCH, benchMinutes, 0, WiFi.localIP().toString().c_str());
    portalAfter = benchRun(benchMinutes);
  }
  ensureTimeSynced();  // antes do primeiro HTTPS: sem isto o certificado nunca valida (relógio em 1970)
  if (!claimKey()) {  // ainda sem chave: o código não foi trocado
    bbSendFail();
    rtcFails = min<uint8_t>(rtcFails + 1, 250);
    netOff();
    return;
  }

  // o endereço vai neste envio, antes de abrir a página: o site mostra o link enquanto ela está no ar
  if (bench && !benchEarly) pushEvent(EV_BENCH, benchMinutes, 0, WiFi.localIP().toString().c_str());
  const float vbat = rtcCount ? rtcBuf[rtcCount - 1].vbat : 0;
  const PostResult r = postBatch(rtcBuf, rtcCount);
  bool benchCmd = false;  // o administrador pediu o modo calibração pelo site
  if (r.ok) {
    rtcCount = 0;
    rtcSkipped = 0;
    rtcFails = 0;
    clearEvents();
    bbDelivered();
    otaConfirm();  // versão nova em prova: este envio a confirma
    if (r.modeChanged) { netOff(); LOG("modo de vento mudou: reiniciando\n"); ESP.restart(); }
    otaMaybeUpdate(r.ota, vbat);  // reinicia sozinha se atualizar
    // configuração nova aplicada: confirma agora, na mesma conexão (um envio sem leituras), em vez de esperar o próximo lote
    if (r.cfgApplied && r.cmd != "restart") { LOG("configuracao nova aplicada: confirmando ao servidor\n"); postBatch(rtcBuf, 0); }
    if (r.cmd == "restart") { LOG("reinicio pedido pelo administrador\n"); netOff(); delay(200); ESP.restart(); }  // o reinício que chega no envio seguinte confirma o comando
    benchCmd = r.cmd == "bench";
  } else {
    bbSendFail();
    otaNoteSendFail();
    rtcFails = min<uint8_t>(rtcFails + 1, 250);  // as leituras e os eventos ficam guardados e vão no próximo envio
  }
  // ainda conectada: aproveita para calibrar sem cabo
  uint8_t benchMins = bench && !benchEarly ? benchMinutes : 0;
  if (benchCmd) {
    LOG("modo calibracao pedido pelo administrador\n");
    if (benchAllowed()) {
      benchMins = max<uint8_t>(cfg.benchMin, BENCH_MANUAL_MIN);
      pushEvent(EV_BENCH, benchMins, 0, WiFi.localIP().toString().c_str());
    } else {
      benchMins = 0;
      pushEvent(EV_BENCH, 0, 0, "bateria");  // recusado para proteger a bateria; o site vê e dá o pedido por encerrado
    }
    // avisa já, antes de abrir a página: o site mostra o endereço e confirma o pedido enquanto ela está no ar
    if (postBatch(rtcBuf, 0).ok) clearEvents();
  }
  if (benchMins && benchRun(benchMins)) {  // pediu o portal pela página
    netOff();
    runPortal();
  }
  netOff();
  if (portalAfter) runPortal();  // a página de calibração, aberta antes do envio, pediu o portal
}
