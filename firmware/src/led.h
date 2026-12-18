#pragma once
#include <Arduino.h>

/**
 * LED da placa como indicador de modo (a placa não tem outra tela):
 *  - LED_PORTAL: pisca devagar (meio segundo aceso, meio apagado) enquanto o portal Wi-Fi está aberto;
 *  - LED_BENCH:  pisca rápido enquanto o modo calibração e teste está aberto;
 *  - LED_OFF:    apagado, e o pino volta a entrada (sem gastar corrente no sono).
 * O pisca vem de um temporizador, então continua mesmo com o portal bloqueando o programa. O pino e o nível vêm de config.h
 * (`PIN_LED`, `LED_ACTIVE_LOW`; padrão GPIO8, o LED da SuperMini).
 */
enum LedMode : uint8_t { LED_OFF = 0, LED_PORTAL = 1, LED_BENCH = 2 };
void ledMode(LedMode m);
/** Três piscadas rápidas: a placa viu o botão. Bloqueia por ~0,6 s. */
void ledAck();
