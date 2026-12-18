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
  o ESP32-C3 entra em modo de gravação e o firmware nem roda): um toque abre o modo calibração e teste pela rede própria da
  estação (EstacaoCalib-XXXX); segurado por 1,5 s abre o portal Wi-Fi. Pelo cabo, o site manda {"cmd":"portal"}.
  Modo calibração e teste (bench.cpp): página local com as leituras ao vivo, o ângulo do norte da biruta e a varredura I²C.
  Abre por quatro caminhos: BOOT (acima), ao ligar por `bench_min` minutos (depois do primeiro envio), pedido do site
  (comando "bench" na resposta do envio) e, se o Wi-Fi falhar, pela rede própria da estação.

  USB: o mesmo firmware serve para a bancada e para o campo. Sem computador do outro lado do cabo (bateria, painel solar,
  carregador) a porta USB nunca é aberta e o ciclo é o de baixo consumo. Com um computador plugado, ao ligar a placa
  atende o site por alguns segundos (configura Wi-Fi, endereço e chave) e a ferramenta 'n'
  (ângulo do norte da biruta); depois não dorme enquanto o cabo estiver ali, para a porta continuar disponível para gravar.
*/
#include <Arduino.h>
#include <Wire.h>
#include <esp_sleep.h>

#include "bench.h"
#include "blackbox.h"
#include "config.h"
#include "console.h"
#include "cycle.h"
#include "events.h"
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

  if (cause == ESP_SLEEP_WAKEUP_GPIO) {  // basculada do pluviômetro acordou o deep sleep
    rainWoke();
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
  if (reason != ESP_RST_DEEPSLEEP) {  // acordar do sono é rotina; os outros motivos (queda de tensão, watchdog...) interessam
    pushEvent(EV_BOOT, (int32_t)reason, (int32_t)rtcBootCount, coldBoot ? "power-on" : "timer");
    bbBegin((uint8_t)reason);
  }

  i2cPower(true);  // liga os módulos I²C antes do barramento
  Wire.begin(PIN_SDA, PIN_SCL);
  Wire.setClock(400000);  // os três sensores aceitam o modo rápido: menos tempo acordada
  if (coldBoot) {
    // BOOT é o GPIO9: segurá-lo ao ligar coloca o ESP32-C3 em modo de gravação. Por isso o botão se usa DEPOIS que a placa
    // liga, numa janela de 6 s: um toque abre o modo calibração (rede própria da estação); segurado por 1,5 s abre o portal Wi-Fi.
    const uint32_t tb = millis();
    while (millis() - tb < BOOT_WINDOW_MS && !bootPortal && !bootBench) {
      if (digitalRead(PIN_BOOT) == LOW) {
        delay(40);  // repique
        if (digitalRead(PIN_BOOT) == LOW) {
          const uint32_t t1 = millis();
          while (digitalRead(PIN_BOOT) == LOW && millis() - t1 < BOOT_HOLD_PORTAL_MS) delay(10);
          if (digitalRead(PIN_BOOT) == LOW) bootPortal = true;
          else bootBench = true;
        }
      }
      delay(20);
    }
    rtcRainTips = 0;
    rtcCount = 0;
    if (bootBench) {
      // pela rede da própria estação: funciona sem roteador e sem Wi-Fi salvo, e antes de qualquer envio
      const uint8_t mins = max<uint8_t>(cfg.benchMin, BENCH_MANUAL_MIN);
      if (benchAllowed()) {
        pushEvent(EV_BENCH, mins, 1);  // b = 1: só pela rede da estação (sem o endereço na rede da casa)
        if (benchRun(mins, true)) bootPortal = true;  // pediu o portal pela página: o envio a seguir o abre
      } else {
        pushEvent(EV_BENCH, 0, 1, "bateria");  // o site fica sabendo que o pedido foi recusado
      }
    }
    if (usbPlugged()) {  // sem computador do outro lado do cabo não se espera nada
      usbOpen();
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
