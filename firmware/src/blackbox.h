#pragma once
#include <Arduino.h>
#include <ArduinoJson.h>

/**
 * Caixa-preta: o que aconteceu em cada vez que a placa ligou, guardado na flash (NVS). Sobrevive a tirar da tomada, ao contrário
 * dos eventos na memória RTC. Vai ao site no primeiro envio que der certo e sai no log da USB. Para não gastar a flash, depois
 * que a sessão consegue enviar nada mais é gravado.
 */
enum BbStage : uint8_t { BB_BOOT = 1, BB_MEASURED = 2, BB_WIFI = 3, BB_CONNECTED = 4 };

void bbBegin(uint8_t resetReason);     // chame uma vez por energização ou reinício (não ao acordar do deep sleep)
void bbStage(BbStage stage);           // até onde a sessão chegou
void bbWifiFail(uint8_t wifiReason);   // tentativa completa de conexão que falhou
void bbSendFail();                     // conectou, mas o servidor não recebeu
void bbAddEvents(JsonArray events);    // acrescenta as sessões com problema ao corpo do envio
void bbDelivered();                    // o envio deu certo: apaga o que foi contado
void bbPrint();                        // mostra no log
