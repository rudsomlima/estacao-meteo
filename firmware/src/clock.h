#pragma once
#include <Arduino.h>

/** Boot a frio: retoma da NVS a deriva do oscilador medida antes (a RTC zera na queda de energia). */
void clockInit();
/**
 * Acerta o relógio pela hora do servidor, que vem na resposta do envio (já com a assinatura conferida): `serverNow` é o UTC em
 * segundos no instante em que o servidor respondeu e `rttMs` o tempo do pedido (metade dele é o atraso da resposta). Só mexe no
 * relógio se a diferença passar de 1 s. Cada acerto, com pelo menos 1 h desde o anterior, refina a deriva do oscilador.
 */
void clockServerSync(uint32_t serverNow, uint32_t rttMs);
/** Deriva estimada do relógio, em ppm (positivo = adianta). 0 até a primeira estimativa. */
int32_t clockDriftPpm();
/** Segundos a programar no sono para passarem `seconds` de verdade, corrigidos pela deriva. */
uint32_t clockSleepS(uint32_t seconds);
