#pragma once
#include "types.h"
#include "windmath.h"

/** Pulsos da chuva ainda não convertidos em leitura. Fica na memória RTC e sobrevive ao deep sleep. */
extern volatile uint32_t rtcRainTips;
/** Último nível visto no pino da chuva (true = baixo). O despertar do sono é armado no nível oposto. */
extern volatile bool rtcRainLow;
extern float rtcLastDir;

/** Liga a interrupção do pluviômetro (para quando a CPU está acordada, por exemplo durante o Wi-Fi). */
void rainAttach();
/** Lê o pino e conta a basculada se o nível mudou. */
void rainCheck();
/** No arranque a frio: adota o nível atual sem contar. */
void rainInit();
/** Ao acordar pelo pino da chuva: registra a mudança, mesmo que o pulso já tenha passado. */
void rainWoke();
void rainDetach();
/** Lê e zera as basculadas acumuladas. */
uint32_t takeRainTips();
/** Intensidade máxima da chuva no período (mm/h, do máximo de basculadas em 1 min) e zera o máximo. Chame junto com takeRainTips(). */
float takeRainRate();

/**
 * Mede o vento por `seconds` segundos em light sleep: a CPU só acorda a cada pulso do Hall e a cada tick de 1 s.
 * Devolve a velocidade média, a rajada (maior média de `cfg.gustWindowS` s dentro da janela) e a direção
 * por média vetorial. Também conta as basculadas de chuva que ocorrerem nesse tempo.
 */
WindResult windMeasure(uint16_t seconds, EnvAcc *env = nullptr);
