#pragma once
#include "net.h"

/**
 * Baixa e grava o firmware que o servidor ofereceu, conferindo o SHA-256 (que veio na resposta assinada) antes de
 * ativar. Só chame com o Wi-Fi conectado e a bateria acima do crítico. Reinicia a estação se der certo.
 *
 * Travas: só atualiza quando a versão oferecida é DIFERENTE da instalada; depois de 3 falhas seguidas para a mesma
 * versão, desiste dela até que o servidor publique outra; e a imagem só é ativada se o hash bater.
 */
void otaMaybeUpdate(const OtaOffer &offer, float vbat);

/**
 * Volta automática. Depois de instalar, a versão nova fica "em prova" até o primeiro envio que der certo (otaConfirm). Em prova,
 * 3 reinícios por falha (pânico, watchdog ou o vigia da acordada) ou 6 envios falhos com o Wi-Fi conectado fazem a placa voltar
 * à versão anterior, que continua na outra partição. A versão que falhou fica recusada até o servidor oferecer outra.
 * O site fica sabendo pelo evento "ota_fail" com a etapa "rollback".
 */
void otaBootCheck();      // no começo do setup
void otaConfirm();        // um envio deu certo
void otaNoteSendFail();   // conectou ao Wi-Fi, mas o envio falhou
/** Versão recusada depois de uma volta automática ("" se nenhuma). */
String otaRefused();
