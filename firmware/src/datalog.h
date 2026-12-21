#pragma once
#include <Arduino.h>
#include <time.h>
#include "types.h"

/**
 * Diário de leituras. Cada leitura recebe um número de sequência (`seq`, de 1 em diante) e passa por dois lugares:
 *   1. o lote na memória RTC (state.h), que sobrevive ao deep sleep mas não a uma queda de energia;
 *   2. o anel na partição `spiffs` da flash (datalog_core.h), onde o lote é gravado a cada MAX_BATCH leituras, antes de reiniciar
 *      e quando a bateria entra em economia. Cabe ~35 mil leituras (~250 dias a cada 10 min); quando enche, apaga a mais antiga.
 * O servidor confirma (`ack`) até que `seq` recebeu; o que passa disso é "não enviado" e vai de novo no próximo envio.
 */

/** Hora UTC válida? (depois do primeiro NTP, ou do deep sleep que o sucede, o relógio de sistema segue certo.) */
inline bool clockOk() { return time(nullptr) > 1700000000; }

/** Boot a frio (a memória RTC está zerada): abre o diário na flash e retoma o `seq` e o ponto de envio. */
void logInit();
/** Dá `seq`, `ts` e `pid` à leitura e a põe no lote. Grava o lote na flash quando enche. */
void logAdd(Sample &s);
/** Grava o lote da RTC na flash. Chame antes de reiniciar. Devolve falso se não conseguiu (as leituras ficam na RTC). */
bool logFlush();
/** Quantas leituras ainda não foram confirmadas pelo servidor. */
uint32_t logUnsent();
/**
 * As até `max` leituras não confirmadas mais antigas, em ordem, já com a hora UTC quando ela é conhecida (as feitas antes do
 * primeiro NTP desta energização são convertidas pelo uptime). Devolve quantas copiou.
 */
uint8_t logPeek(Sample *out, uint8_t max);
/** As até `max` leituras a partir de `from` (qualquer `seq`, confirmado ou não), no mesmo formato de logPeek. */
uint8_t logPeekFrom(uint32_t from, Sample *out, uint8_t max);
/** Só a leitura mais recente (para o site ficar ao vivo antes de esvaziar o atraso). */
uint8_t logPeekNewest(Sample *out);
/** O servidor confirmou todas as leituras até `seq` (inclusive). */
void logSetAck(uint32_t seq);

uint32_t logId();       // identifica este diário (muda se a flash for apagada)
uint32_t logLo();       // o `seq` mais antigo que a placa ainda guarda
uint32_t logSeq();      // o `seq` da leitura mais recente
uint32_t logAck();      // o último `seq` confirmado
uint8_t logPid();       // identifica a energização atual
/** O diário tem partição na flash? Sem ela (tabela de partições diferente) só vale o lote da RTC. */
bool logHasFlash();
