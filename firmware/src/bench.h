#pragma once
#include <Arduino.h>

/** Minutos do modo calibração quando pedido à mão (botão BOOT ou comando do site); `bench_min` vale só para o modo ao ligar. */
constexpr uint8_t BENCH_MANUAL_MIN = 10;

/** A bateria aguenta o Wi-Fi ligado por vários minutos? Falso no nível crítico (a célula é protegida). */
bool benchAllowed();

/**
 * Modo calibração e teste: abre uma página local com as leituras ao vivo, o ângulo do norte da biruta, a varredura I²C e o
 * estado da rede. Dura `minutes` minutos (a página estende de 10 em 10, até 60 no total) ou até o botão "Terminar" da página,
 * um toque no BOOT ou a bateria chegar ao nível crítico. A estação segue a rotina normal depois.
 *
 * Dois caminhos, nesta ordem de prioridade:
 *  1. Wi-Fi da casa: se a estação está conectada (chame depois do envio), a página abre nele (http://estacao-xxxx.local ou o IP).
 *  2. Sem Wi-Fi conectado, a estação cria a rede aberta (sem senha) "EstacaoCalib-XXXX" e a página abre em http://192.168.4.1.
 *     Não depende de roteador nem de internet.
 * O LED da placa pisca rápido enquanto o modo está aberto.
 *
 * Devolve true se a pessoa pediu o portal de configuração Wi-Fi pela página (o chamador o abre).
 */
bool benchRun(uint8_t minutes);
