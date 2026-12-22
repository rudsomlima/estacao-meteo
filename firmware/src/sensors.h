#pragma once
#include "types.h"

/**
 * Tensão da bateria em volts (média de 16 leituras do ADC, já com o divisor). Com o pino `pin_vbat_en`, liga a chave de MOSFET do
 * divisor, espera o nó assentar, lê e desliga.
 */
float batteryVolts();
extern float simVbat;

/**
 * Modo calibração e teste: liga e deixa ligados direto os módulos I²C, a biruta e o divisor da bateria, até `sensorsHold(false)`.
 */
void sensorsHold(bool on);

/** Lê o sensor de ambiente da configuração (BME280, ou AHT20 + BMP280), se houver. Média de `samples` leituras. */
Env readEnv(uint8_t samples);
/** Uma leitura rápida (modo contínuo, a cada minuto): inicia o sensor na primeira chamada depois de `envQuickReset()` e só dispara a medição. */
Env readEnvQuick();
void envQuickReset();

/** AS5600 (ângulo magnético, I²C): confere que responde e deixa no modo de baixo consumo LPM3. */
/**
 * Liga ou desliga o VCC dos módulos I²C pelo pino `pin_i2c_pwr`. Desligado, o pino fica preso em nível baixo no deep sleep.
 * Com o pino em 255 (padrão: VCC dos módulos direto no 3V3) não faz nada.
 */
void i2cPower(bool on);
bool vaneStart();
/** VCC só do AS5600 (`pin_vane_pwr`). Sem o pino, não fazem nada. */
void vanePower(bool on);
void vanePowerHold();
/** Uma leitura do ângulo: com o pino de alimentação, liga o chip, espera a partida, lê e desliga. Sem ele, só lê. */
bool vaneSample(double &ux, double &uy);
/** Registrador STATUS do AS5600 (bit 5 = ímã presente, 4 = fraco, 3 = forte). -1 se o chip não respondeu. */
int vaneStatus();
/** Frase curta sobre o ímã, para o diagnóstico. */
const char *vaneMagnetText();
/** Ganho automático (AGC: 0 a 128 em 3,3 V; alto = campo fraco, ~64 é o ideal) e módulo do campo medido. */
bool vaneGain(uint8_t &agc, uint16_t &magnitude);
/** Vetor unitário do ângulo da biruta. false se o chip não respondeu ou não há ímã. */
bool vaneVector(double &ux, double &uy);

/** Janela de ferramentas pela USB no boot a frio, com o cabo plugado: o site configura a placa; 'n' mostra o ângulo do norte. */
void serialTools(uint32_t windowMs = 10000);
