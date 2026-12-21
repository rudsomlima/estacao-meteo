#pragma once
#include <Arduino.h>

/**
 * Uma leitura completa de um ciclo. `t` é o uptimeS() da leitura (a idade no envio). `seq`, `ts` e `pid` são do diário (datalog.h):
 * número de sequência, hora UTC (0 = a estação ainda não sabia a hora) e a energização em que foi feita. Os campos depois de
 * `vbat` são as medidas do padrão OMM (fmt:3); vazios (NAN, `n` = 255) até o firmware medi-las.
 * Sem valores padrão nos campos: o struct continua um agregado no C++11 do core Arduino.
 */
struct Sample {
  uint32_t t;
  float temp, hum, pres;
  float wind, gust, dir;   // m/s, m/s, graus
  float rain;              // mm acumulados desde a leitura anterior
  float vbat;
  uint32_t seq, ts;
  uint8_t pid;
  uint8_t n;               // completude do período: % das amostras esperadas que foram válidas, 0 a 100 (255 = não informado)
  float tmin, tmax;        // °C, valores de 1 min
  float dirSd;             // σθ da direção, graus
  float gustDir;           // direção da rajada máxima
  float gustAt;            // segundos desde o início do período até a rajada máxima
  float rainRate;          // mm/h, máximo em 1 min
};

struct Env {
  bool ok;
  float t, h, p;           // h = NAN quando o sensor não mede umidade
};

struct WindResult {
  float avg, gust, dir;    // m/s, m/s, graus (de onde vem)
  bool dirOk;
  float dirSteady;         // 0 a 1: quanto a direção ficou parada na janela (1 = sempre a mesma)
  uint32_t pulses;
  uint16_t seconds;
  float dirSd;             // σθ (Yamartino), graus; NAN sem direção
  float gustDir;           // direção da rajada máxima; NAN se não houve
  float gustAt;            // segundos desde o início até o fim da rajada máxima; NAN se não houve
  uint16_t dirTry, dirRead;  // leituras da biruta tentadas e que responderam (a completude)
  uint16_t envWant;        // leituras de 1 min do ambiente esperadas no período (0 = modo janela)
};
