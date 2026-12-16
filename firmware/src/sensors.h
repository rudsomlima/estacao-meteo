#pragma once
#include "types.h"

/** Tensão da bateria em volts (média de 16 leituras do ADC, já com o divisor). */
float batteryVolts();
extern float simVbat;

/** Lê o sensor de ambiente escolhido na configuração (BME280, MS5611 ou os dois). Média de `samples` leituras. */
Env readEnv(uint8_t samples);

/** AS5600 (ângulo magnético, I²C): confere que responde e deixa no modo de baixo consumo LPM3. */
bool vaneStart();
/** Registrador STATUS do AS5600 (bit 5 = ímã presente, 4 = fraco, 3 = forte). -1 se o chip não respondeu. */
int vaneStatus();
/** Frase curta sobre o ímã, para o diagnóstico. */
const char *vaneMagnetText();
/** Vetor unitário do ângulo da biruta. false se o chip não respondeu ou não há ímã. */
bool vaneVector(double &ux, double &uy);

/** Janela de ferramentas pela USB no boot a frio, com o cabo plugado: o site configura a placa; 'n' mostra o ângulo do norte. */
void serialTools(uint32_t windowMs = 10000);
