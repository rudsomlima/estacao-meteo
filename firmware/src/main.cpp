/*
  Estação meteorológica ESP32-C3 — firmware de baixo consumo.

  Dois modos de vento, escolhidos no site (Configurações > "Contar o vento o tempo todo"):

    janela      (padrão)  Deep sleep entre ciclos (~10 µA). A cada intervalo acorda, mede o vento por alguns
                          segundos em light sleep, lê o sensor de ambiente e guarda a leitura. A chuva acorda o chip por GPIO.
    contínuo              Nunca entra em deep sleep: fica em light sleep contando cada pulso do anemômetro, e a cada
                          intervalo fecha a média, a rajada e a direção do período inteiro (como os equipamentos
                          profissionais). Exige Hall de baixa corrente.

  Nos dois modos as leituras vão para um lote na memória RTC e são enviadas de N em N ("send_every"), ou na hora
  se houver rajada acima do limite. Cada leitura segue com a idade em segundos.

  Bateria: três estados com histerese de 0,05 V (normal, economia e crítico) e um estado "carregando".
  Eventos (reinício, falha de atualização, modo bancada) vão junto com as leituras para o diagnóstico no site.
  Atualização pelo ar: quando o servidor oferece uma versão diferente, baixa, confere o SHA-256 e reinicia.

  Primeiro uso: sem rede salva a estação abre o ponto de acesso "EstacaoMeteo-XXXX" (portal cativo).
  Botão BOOT, nos primeiros 6 s depois de ligar ou de apertar RESET (NÃO o segure ao ligar: com GPIO9 em nível baixo no reset
  o ESP32-C3 entra em modo de gravação e o firmware nem roda): um toque pede o modo calibração e teste (três piscadas do
  LED confirmam); segurado por 1,5 s abre o portal Wi-Fi. O LED pisca devagar no portal e rápido na calibração (led.cpp). Pelo cabo, o site manda {"cmd":"portal"}.
  Modo calibração e teste (bench.cpp): página local com as leituras ao vivo, o ângulo do norte da biruta e a varredura I²C.
  Abre por três caminhos: BOOT (acima), ao ligar por `bench_min` minutos e pedido do site (comando "bench" na resposta do envio).
  A página sempre abre primeiro no Wi-Fi que a estação já conhece; se ele não conecta, ela cria a rede aberta EstacaoCalib-XXXX.

  USB: o mesmo firmware serve para a bancada e para o campo. Sem computador do outro lado do cabo (bateria, painel solar,
  carregador) a porta USB nunca é aberta e o ciclo é o de baixo consumo. Com um computador plugado, ao ligar a placa
  atende o site por alguns segundos (configura Wi-Fi, endereço e chave) e a ferramenta 'n'
  (ângulo do norte da biruta); depois não dorme enquanto o cabo estiver ali, para a porta continuar disponível para gravar.
*/
#include <Arduino.h>
#include <Wire.h>
#include <esp_sleep.h>

#include "account.h"
#include "bench.h"
#include "blackbox.h"
#include "clock.h"
#include "config.h"
#include "console.h"
#include "cycle.h"
#include "datalog.h"
#include "events.h"
#include "guard.h"
#include "led.h"
#include "ota.h"
#include "log.h"
#include "power.h"
#include "sensors.h"
#include "settings.h"
#include "state.h"
#include "usblink.h"
#include "wind.h"

bool logOn = false;

void setup() {
  pinMode(PIN_RAIN, INPUT);
  pinMode(PIN_WIND, INPUT);
  pinMode(PIN_BOOT, INPUT_PULLUP);
  const esp_sleep_wakeup_cause_t cause = esp_sleep_get_wakeup_cause();
  loadAll();
  acctBoot(cause == ESP_SLEEP_WAKEUP_UNDEFINED);
  guardArm(guardBudgetS());  // vigia da acordada: se algo travar daqui em diante, a placa dorme e tenta de novo (guard.h)

  if (cause == ESP_SLEEP_WAKEUP_GPIO) {  // basculada do pluviômetro acordou o deep sleep
    rainWoke();
    acctRainWake();
    delay(100);    // deixa a báscula assentar
    rainCheck();
    const long remain = (long)(rtcNextDue - time(nullptr));
    if (remain > 3) sleepFor(remain, true);  // ainda não é hora de medir: volta a dormir
  }

  coldBoot = cause == ESP_SLEEP_WAKEUP_UNDEFINED;
  if (coldBoot) rainInit();
  else rainCheck();  // basculada que tenha ocorrido entre o despertar e aqui
  rtcBootCount++;
  const esp_reset_reason_t reason = esp_reset_reason();
  otaBootCheck();  // versão nova em prova que vem falhando: volta à anterior (ota.h)
  if (guardFiredBefore()) pushEvent(EV_BOOT, (int32_t)reason, (int32_t)rtcBootCount, "vigia");  // a acordada anterior travou
  if (reason != ESP_RST_DEEPSLEEP) {  // acordar do sono é rotina; os outros motivos (queda de tensão, watchdog...) interessam
    pushEvent(EV_BOOT, (int32_t)reason, (int32_t)rtcBootCount, coldBoot ? "power-on" : "timer");
    bbBegin((uint8_t)reason);
  }

  i2cPower(true);  // liga os módulos I²C antes do barramento
  Wire.begin(PIN_SDA, PIN_SCL);
  Wire.setClock(400000);  // os três sensores aceitam o modo rápido: menos tempo acordada
  if (coldBoot) {
    // BOOT é o GPIO9: segurá-lo ao ligar coloca o ESP32-C3 em modo de gravação. Por isso o botão se usa DEPOIS que a placa
    // liga, numa janela de 6 s: um toque pede o modo calibração (sendIfDue o abre depois do primeiro envio); segurado por 1,5 s abre o portal Wi-Fi.
    const uint32_t tb = millis();
    while (millis() - tb < BOOT_WINDOW_MS && !bootPortal && !bootBench) {
      if (digitalRead(PIN_BOOT) == LOW) {
        delay(40);  // repique
        if (digitalRead(PIN_BOOT) == LOW) {
          const uint32_t t1 = millis();
          while (digitalRead(PIN_BOOT) == LOW && millis() - t1 < BOOT_HOLD_PORTAL_MS) delay(10);
          if (digitalRead(PIN_BOOT) == LOW) bootPortal = true;
          else bootBench = true;
          ledAck();  // três piscadas: a placa viu o botão (o modo em si começa depois da conexão ao Wi-Fi)
        }
      }
      delay(20);
    }
    rtcRainTips = 0;
    clockInit();  // a deriva do oscilador medida antes (a RTC zera na queda de energia)
    logInit();   // abre o diário na flash e retoma o seq e o ponto de envio (zera o lote da RTC)
    if (usbPlugged()) {  // sem computador do outro lado do cabo não se espera nada
      usbOpen();
      if (bootBench) { bootBench = false; usbBench(); }  // com o cabo, o toque no BOOT abre a calibração já, sem esperar o primeiro envio
      bbPrint();  // o que aconteceu nas vezes anteriores, inclusive na tomada
      // placa sem configuração: espera mais, para o site ter tempo de reconhecê-la e configurá-la antes do portal
      const bool unconfigured = wifiSsid.isEmpty() || serverUrl.isEmpty() || (deviceKey.isEmpty() && claimCode.isEmpty());
      serialTools(unconfigured ? 60000 : 10000);
    }
  }
  rainAttach();
  if (cfg.continuousWind) LOG("modo continuo: light sleep, intervalo %u min, envio a cada %u leituras\n", cfg.intervalMin, cfg.sendEvery);
}

void loop() {
  if (cfg.continuousWind) continuousCycle();
  else windowCycle();  // em campo termina em deep sleep; com computador plugado volta aqui no próximo ciclo
}
