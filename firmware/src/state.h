#pragma once
// Estado do ciclo de medição. Fica na memória RTC: sobrevive ao deep sleep (não sobrevive a ESP.restart()).
#include <Arduino.h>
#include <sys/time.h>
#include "config.h"
#include "types.h"

extern Sample rtcBuf[MAX_BATCH];   // lote de leituras esperando envio
extern uint8_t rtcCount;
extern time_t rtcNextDue;
extern uint8_t rtcFails;           // envios seguidos sem Wi-Fi
extern uint8_t rtcSendStreak;     // envios bons seguidos (a atualização pelo ar só roda com pelo menos 3)
extern uint8_t rtcBackoff;         // envios devidos que ainda faltam pular (recuo depois de falhas)
extern uint16_t rtcBkSkipped;      // envios já pulados pelo recuo desde o último bom: vai no envio (`bk`)
extern uint32_t rtcUrgentAt;       // uptimeS() da última rajada urgente que furou o recuo (0 = nunca)
extern uint8_t rtcSkipped;         // ciclos sem leitura (sensor ausente) desde o último envio: contam para o sinal de vida
extern uint32_t rtcBootCount;
extern uint8_t rtcLevel;           // 0 normal, 1 economia, 2 crítico
extern bool rtcCharging;

extern bool coldBoot;              // este boot veio de energia ligada (não do deep sleep)
extern bool bootPortal;            // BOOT segurado nos primeiros segundos depois de ligar: abre o portal Wi-Fi
extern bool bootBench;             // BOOT tocado nos primeiros segundos depois de ligar: abre o modo calibração (rede própria da estação)
