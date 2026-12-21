#pragma once
#include <Arduino.h>

/**
 * Contabilidade de energia: quanto tempo a placa passou em cada estado desde o último envio bom. Fica na RAM RTC e vai no envio (`en`),
 * para o site calcular os mAh/dia reais com as correntes de web/src/lib/energy.ts e compará-los com a estimativa.
 * Os tempos vêm do contador do RTC (seguem no deep sleep). O Wi-Fi está contido no tempo acordado.
 */
struct AcctSnap {
  uint32_t spanS;       // segundos desde o último envio bom (inclui o deep sleep)
  uint32_t awakeMs;     // com a CPU ativa (fora do light sleep e do deep sleep)
  uint32_t wifiMs;      // rádio ligado
  uint32_t lightMs;     // em light sleep
  uint16_t pulseWakes;  // despertos do light sleep por pulso do anemômetro
  uint16_t rainWakes;   // despertos por basculada (light ou deep sleep)
  uint16_t sends, fails;
};

/** Começo de cada acordada: marca o instante e, no boot a frio, zera tudo. */
void acctBoot(bool cold);
/** Soma o tempo acordado desde a última marca. Chame antes de dormir e antes de montar o envio. */
void acctTick();
void acctLight(uint32_t ms);
void acctPulseWake(bool rain);
void acctRainWake();
void acctWifi(uint32_t ms);
void acctSend(bool ok);
/** O que se acumulou até agora (chama acctTick()). */
AcctSnap acctSnapshot();
/** Zera depois de um envio bom que levou o `en`. */
void acctReset();
