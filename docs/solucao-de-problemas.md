# Solução de problemas

## A estação não aparece no site

| Sintoma | O que verificar |
|---|---|
| Nunca enviou leitura | Chave do dispositivo errada ou digitada com espaço. Gere outra em *Configurações → Instalação → Gerar chave nova* e refaça o portal (segure BOOT por 2 s nos primeiros 6 s depois de ligar). |
| Reconfigurei uma placa e outra parou de enviar (`POST 401`) | Reconfigurar uma estação existente gera uma chave nova e invalida a anterior para todas as placas dessa estação. Atualize o vínculo das outras placas pelo aviso USB ou pelo portal com um novo código de pareamento. |
| O portal `EstacaoMeteo-XXXX` não aparece | A estação já tem Wi-Fi salvo. Ligue a placa e, nos primeiros 6 s, **segure o BOOT** por 2 s para forçar o portal (um toque rápido abre o modo calibração). Segurar o BOOT *ao ligar* não funciona: o ESP32-C3 entra em modo de gravação. Com a placa no computador, use o comando USB `portal`. |
| Conecta ao Wi-Fi mas não envia | Endereço do site errado (precisa de `https://` e sem barra no final) ou o Worker fora do ar. Veja o log serial: `POST 401` é chave errada, `POST 422` é campo fora da faixa, `POST -1` é falha de conexão ou de TLS. |
| Aparece como "atrasada" | Já passou de 2,5 intervalos sem leitura. Com envio em lote, o intervalo efetivo é `intervalo × enviar a cada`. Ajuste ou aguarde o próximo envio. |
| Aparece como "sem sinal" no mapa | Mesmo critério acima. Cheque Wi-Fi e bateria. |
| Configuração fica **pendente** | A estação ainda não enviou depois de você salvar. Ela informa a versão que tem a cada envio; com envio em lote pode levar `intervalo × enviar a cada` minutos. |
| O site diz **aplicada**, mas a placa se comporta com os valores antigos (por exemplo, envia menos vezes) | A placa veio de outra estação ou servidor com o mesmo número de versão ([problema conhecido](pendencias-de-teste.md#problemas-conhecidos)). Salve qualquer mudança nas configurações da estação e confira com o comando USB `diag`. |
| Código de pareamento recusado | Vale 24 h e uma vez, e gerar outro cancela o anterior. Gere um novo e refaça o portal (segure BOOT por 2 s nos primeiros 6 s depois de ligar). Depois de 20 erros em 10 min, o servidor bloqueia novas tentativas por um tempo. |
| Pareamento não conclui | Só funciona com endereço `https://`. Veja o log serial: `pareamento: http 403` é código errado, `http -1` é falha de conexão. |
| `POST 401` em modo HTTP | Assinatura inválida: ID da estação ou chave errados no portal, ou o relógio do navegador/servidor muito fora (só vale para o token de administrador). Se a resposta for `nonce`, a estação tenta de novo sozinha. |

## Leituras estranhas

| Sintoma | Causa provável |
|---|---|
| Temperatura 5 °C acima do real | Sensor perto da caixa ou no sol. Mova para o abrigo. |
| Umidade sempre 0% ou sem BME280 | O módulo é BMP280 (sem umidade) ou o endereço não é 0x76/0x77. |
| Módulo **AHT20 + BMP280**: "Sensor de ambiente não respondeu" | O site precisa estar em **AHT20 + BMP280** (sensor 4); com BME280 escolhido, o chip BMP280 é recusado. Confira na varredura I²C do modo calibração os endereços **0x38** (AHT20) e **0x76 ou 0x77** (BMP280): se um faltar, é fio ou solda. A leitura só vale se os dois chips respondem. |
| "Sensor de ambiente não respondeu" | Confira SDA e SCL nos pinos configurados, VCC em 3,3 V (ou no pino de **Alimentação I²C**), CSB do módulo em 3V3 e o endereço (0x76 ou 0x77) na varredura I²C do modo calibração. |
| Bateria aparece como "sem bateria" com a bateria ligada | Com a chave de MOSFET, escolha o pino em **Chave do divisor da bateria** (*Sensores e pinos*) e confira os MOSFETs ([hardware.md](hardware.md#divisor-da-bateria)). No modo calibração a chave fica ligada: meça o GPIO0 (metade da tensão da bateria). |
| Mudei os pinos e a estação parou de medir | A fiação precisa estar igual ao que o site mostra. No assistente da placa (*Sensores e pinos*), use **Voltar aos pinos padrão**, ou corrija os fios. O servidor e a placa recusam pino repetido, de boot, da USB ou da flash. |
| Direção vazia ("—") | O AS5600 não respondeu, ou o vento ficou abaixo de 0,5 m/s (calmaria não tem direção). Confira SDA/SCL (0x36) e o VCC do chip e, no modo calibração e teste, o estado do ímã da biruta. |
| Direção sempre igual | O ímã da biruta não gira com o eixo ou está longe demais. Confira o estado do ímã e o ângulo bruto no modo calibração e teste. |
| Direção espelhada | `DIR_SIGN` precisa ser `-1`. |
| O site diz "em recuo" ou "dados atrasados chegando" | A internet da estação falhou e a placa está esperando mais entre as tentativas (até 60 min) enquanto guarda as leituras no diário. Quando voltar, ela envia o atraso em blocos. Para recolher na hora, abra o modo calibração (um toque no BOOT) e use **Baixar CSV do diário**. |
| Direção errada em 90° | Falta o ajuste do norte. Veja [calibracao.md](calibracao.md). |
| Vento com o ar parado | Pulso falso: sensor perto demais dos ímãs ou entrada solta. Veja [calibracao.md](calibracao.md#2-velocidade-do-vento). |
| Vento sempre 0 | DRV5032 sem alimentação, fio solto ou sensor longe dos ímãs. |
| Chuva sem chover | Repique do Hall ou vibração da báscula. O firmware filtra 80 ms. Se continuar, aumente o filtro em [wind.cpp](../firmware/src/wind.cpp). |
| Chuva a menos | Funil entupido, `mm_per_tip` errado ou, no pluviômetro do projeto, a opção **Contar as duas viradas** desligada. |
| Bateria com % errada | O tipo ou o divisor estão errados. Confira o tipo em *Configurações → Medição, envio e energia → Bateria e economia* e compare a tensão mostrada com a de um multímetro. |
| Pressão muito diferente da previsão | A estação mede a pressão no **nível dela**, não no do mar. |

## Diagnóstico e alertas

| Sintoma | O que verificar |
|---|---|
| Vários eventos `boot` fora do horário | Queda de tensão (bateria ou regulador), travamento ou watchdog. Veja *Configurações → Diagnóstico e firmware* e a tensão ao redor desses horários. |
| Atualização pelo ar não acontece | A estação só atualiza depois de um envio bem-sucedido, com a versão publicada **diferente** da instalada, e com bateria acima da crítica. Veja os eventos `ota_fail` e se `FW_VERSION` mudou antes de compilar. |
| Telegram não avisa | Token do bot ou ID da conversa errados (use *Detectar*; mande antes uma mensagem ao bot), alertas desligados, ou a estação fora da lista monitorada. Use *Testar*. |
| Telegram avisa de novo e de novo | Não deveria: ele avisa na mudança de nível. Se acontecer com bateria, confira se a tensão oscila no limite; a histerese é de 5 pontos percentuais. |
| Modo calibração não abre | Com a placa no cabo, use *Modo calibração e teste agora* no assistente da placa (abre em poucos segundos). Ou peça pelo site (*Diagnóstico e firmware*; só vale no próximo envio) ou, na placa, aperte RESET e dê **um toque rápido** no BOOT nos primeiros 6 s (o LED dá três piscadas). Pelo BOOT, abre assim que a placa conecta ao Wi-Fi; o que abre sozinho ao ligar (`bench_min`) só depois da primeira leitura enviada (até ~1 min). Sem Wi-Fi, abre na rede aberta `EstacaoCalib-XXXX`. LED piscando rápido = aberto. Não abra a porta serial no computador durante o teste: no Windows isso reinicia a placa. |
| A placa demora a conectar ou só conecta na segunda tentativa | Rede com o mesmo nome em 2,4 e 5 GHz e 2,4 GHz lotado: separe os nomes das bandas no roteador ou fixe um canal livre (1, 6 ou 11). Desde a 0.6.8 a placa guarda o último canal e roteador e conecta direto (veja [firmware.md](firmware.md#conexão-wi-fi-desde-a-068)). |

## Consumo alto

1. Meça. Veja [energia.md](energia.md#como-medir-de-verdade).
2. Placa de desenvolvimento com LED e regulador comum: **centenas de µA em sono**.
3. AS5600 da biruta, sempre alimentado: **1,5 mA**. Corte com `pin_vane_pwr` (modo contínuo) ou `pin_i2c_pwr` (modo janela); veja [energia.md](energia.md#de-onde-vem-o-consumo).
4. Divisor de bateria de 10 kΩ ligado direto, ou chave do divisor sempre conduzindo (Q1 invertido ou em curto).
5. Cabo USB ligado a um computador: a placa não dorme enquanto ele estiver ali. Tire o cabo (ou use só um carregador).

## Dados incompletos ou suspeitos

| Sintoma | O que verificar |
|---|---|
| O dia aparece como "incompleto" em Análises | Faltaram horas válidas (uma hora precisa de 75 % das leituras). Veja se houve queda de internet ou de energia: as leituras guardadas na placa chegam depois e completam o dia sozinhas. |
| Faltam algumas leituras depois de a placa reiniciar sozinha ou ficar sem energia | As que ainda estavam só na memória RTC se perdem e, por um [problema conhecido](pendencias-de-teste.md#problemas-conhecidos), o servidor pode descartar como repetidas até ~31 das seguintes. |
| Uma leitura aparece como "suspeita" | Salto grande ou incoerência (rajada menor que o vento médio; mínima acima da média). A leitura é guardada. Se repetir, confira o sensor e o cabo; se a temperatura ou a pressão ficarem idênticas por uma hora, o sensor travou. |
| O site diz "vento por amostra de N s, fora do padrão OMM" | A estação está no perfil Econômico. Troque para **Padrão OMM (contínuo)** em *Configurações → Medição, envio e energia*, se o hardware tem Hall de baixa corrente. |
| A rajada nunca passa de uns 14 m/s | É o limite do DRV5032 (veja [padroes-de-medicao.md](padroes-de-medicao.md#limites-conhecidos)). |

## Firmware

| Sintoma | O que fazer |
|---|---|
| Reinicia em loop | Queda de tensão no Wi-Fi: adicione 470 µF e confira o regulador (pico de ~350 mA). |
| Não entra no monitor serial | Com o cabo num computador a placa fica acordada e a porta aparece. Se a porta sumiu, a placa estava dormindo sem cabo: plugue-o e aperte RESET. "Acesso negado" é outro programa com a porta (outra aba do site, monitor serial, IDE). |
| `pio run -t upload` diz "port doesn't exist" | O PlatformIO escolheu uma COM de Bluetooth. O `platformio.ini` já escolhe a placa pelo VID; se ainda errar, use `--upload-port COMx`. |
| `pio run` falha ao baixar pacotes | Primeira compilação baixa ~500 MB de toolchain. Tente de novo com boa conexão. |
| A placa envia ao servidor mas a porta USB (COM) fica muda depois de ela reiniciar | Aconteceu no Windows quando um programa estava com a porta aberta durante o reinício da placa (a USB se reconecta e o driver fica com uma porta morta). Feche o programa que usa a porta, ou tire e recoloque o cabo, ou aperte RESET. Em scripts, solte a porta antes do reinício e reabra depois que ela reaparecer. |
| A gravação pelo site falha ao conectar | Troque o cabo (precisa ser de dados), feche o monitor serial, a IDE e outras abas do site, e aperte RESET na placa (a gravação recomeça sozinha). Com ponte CH340/CP210x: segure BOOT, aperte RESET, solte o RESET e depois o BOOT. Só Chrome, Edge e Opera têm Web Serial. |
| Gravei o firmware, mas a placa não aparece no site | Gravar firmware na área avançada não configura Wi-Fi nem vincula estação. Use **Preparar placa (USB)** para concluir esses passos. Ao atualizar só o aplicativo de uma placa existente, grave o `.bin` de aplicativo em `0x10000`; a imagem completa em `0x0` pode redefinir dados salvos. |
| Gravei só o aplicativo e a versão continua a antiga | A placa já tinha recebido uma atualização pelo ar e roda a segunda partição. Veja [firmware.md](firmware.md#gravar-só-o-aplicativo-em-placa-atualizada-pelo-ar). |
| Gravou pelo site e a placa não liga | Aperte RESET uma vez. As versões antigas do site não reiniciavam a placa ao terminar. |
| Mudei o modo de vento no site e nada mudou | A estação só aplica a configuração quando envia. Com envio em lote isso pode levar `intervalo × enviar a cada` minutos. Para testar, ponha *Enviar a cada* em 1. |

## Site e API

| Sintoma | O que fazer |
|---|---|
| Etiqueta "demonstração" | A API não respondeu. Em desenvolvimento, rode o Worker (`npm run dev` na pasta `worker`). |
| Mapa sem fundo | O provedor de tiles bloqueou ou exige chave. Veja [implantacao.md](implantacao.md#mapa). |
| `Token de administrador incorreto` | Só aparece quando o site não tem login com Google e usa o token. O segredo `ADMIN_TOKEN` do Worker é outro, ou o relógio do computador está com mais de 2 minutos de diferença (o pedido é assinado com a hora). Redefina com `wrangler secret put ADMIN_TOKEN`. |
| `wrangler dev` trava ou fica sem resposta (Windows) | Há processos antigos presos. Feche todos os `workerd`/`node` do wrangler, apague `worker/.wrangler` e suba de novo. Pastas do OneDrive podem prender arquivos do banco local. |

Não achou? Abra uma issue com o log serial (se for do firmware) e o que você já tentou.
