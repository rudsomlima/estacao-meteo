#pragma once
#include <Arduino.h>

/**
 * Vigia da acordada. Em campo, uma acordada que trava (Wi-Fi que não volta, HTTPS preso, sensor segurando o I²C) gastaria a
 * bateria até o fim: ninguém aperta RESET numa cerca. Armado no começo de cada ciclo, o vigia põe a placa em deep sleep por
 * 60 s se o prazo passar; o lote na memória RTC fica, e o ciclo seguinte tenta de novo. Com o cabo num computador ele não
 * dorme (a pessoa está ali): só rearma.
 *
 * Corre numa tarefa de alta prioridade (esp_timer), por isso dispara mesmo com o laço principal bloqueado numa chamada de rede.
 */
void guardArm(uint32_t seconds);
/** Prazo de uma acordada normal (medir, conectar, enviar), pela configuração atual. */
uint32_t guardBudgetS();
/** Rearma com o prazo normal ao sair do escopo: para os modos que param o vigia (calibração, portal, OTA). */
struct GuardResume { ~GuardResume() { guardArm(guardBudgetS()); } };
/** Desarma: modos em que alguém está mexendo na placa (calibração, portal) e que têm prazo próprio. */
void guardStop();
/** Este boot veio de um disparo do vigia (conta como falha de uma versão nova de firmware; veja ota.h). */
bool guardFiredBefore();
