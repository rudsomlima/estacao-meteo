# Firmware

Firmware do ESP32-C3 em PlatformIO (Arduino). Mede, guarda um lote, envia por HTTPS, baixa a configuração e dorme.

## Compilar e gravar

```bash
cd firmware
pio run -t upload                 # compila e grava pelo cabo USB
pio device monitor                # log e ângulo do norte
```

Há **um só firmware** (ambiente `esp32c3`), igual para a bancada e para o campo. A porta USB nativa do ESP32-C3 só é aberta quando há um computador do outro lado do cabo:

| Situação | O que a placa faz |
|---|---|
| **Sem cabo**, ou cabo só de carga (bateria, painel solar, carregador) | Ciclo de baixo consumo: mede, envia, dorme. A USB não é aberta e não custa nada. |
| **Cabo num computador** | Ao ligar, atende o site por alguns segundos (configura Wi-Fi, endereço e chave) e aceita `n` no monitor serial. Depois **não dorme** enquanto o cabo estiver ali, para a porta continuar disponível para gravar. Mede normalmente, sem light sleep. |

Por isso gravar uma placa que está no computador funciona a qualquer hora, sem apertar RESET nem BOOT. Uma placa **sem cabo** dorme entre as leituras e a porta some do computador: para gravá-la, plugue o cabo e aperte RESET (ela acorda e fica acordada).

O `platformio.ini` escolhe sozinho a porta da placa (`tools/pick_port.py`). O PlatformIO às vezes escolhia uma COM de Bluetooth do Windows e a gravação falhava com "port doesn't exist". Para forçar outra porta: `pio run -t upload --upload-port COM5`.

Instale o PlatformIO com `pip install platformio` ou pela extensão do VS Code.

## Primeiro uso

1. Grave o firmware e ligue a estação.
2. Sem rede salva, ela cria a rede **EstacaoMeteo-XXXX**. Conecte pelo celular.
3. Escolha o Wi-Fi e a senha, o **endereço do site** (`https://...workers.dev`) e a **chave do dispositivo** (mostrada ao criar a estação no site).
4. Salve. A estação mede, envia a primeira leitura e passa a seguir a rotina.

Para reabrir o portal: ligue a placa (ou aperte RESET) e, **nos primeiros 6 segundos**, **segure** o botão **BOOT** (GPIO9) por 2 segundos. Um toque rápido no BOOT abre o [modo calibração e teste](#modo-calibração-e-teste-sem-cabo-serial), não o portal (a página dele tem o botão *Configurar o Wi-Fi*). **Não segure o BOOT ao ligar**: com o GPIO9 em nível baixo no reset o ESP32-C3 entra em modo de gravação e o firmware nem executa (foi o motivo de o portal "não abrir" nas versões antigas). Com o cabo num computador o portal não abre sozinho (a configuração é pelo site, pela USB); para usá-lo mesmo assim, segure o BOOT nessa janela, ou mande `{"cmd":"portal"}` pela USB.

## Como funciona um ciclo

```mermaid
flowchart TD
    A[Acorda] --> B{Modo de vento}
    B -- janela --> C["Conta pulsos por N s<br/>(light sleep entre pulsos)"]
    B -- contínuo --> D["Conta pulsos pelo intervalo inteiro<br/>(light sleep)"]
    C --> E[Lê o BME280]
    D --> E
    E --> F[Guarda a leitura no lote na RTC]
    F --> G{"Lote completo,<br/>rajada urgente<br/>ou primeiro boot?"}
    G -- não --> H{Modo}
    G -- sim --> I["Liga o Wi-Fi e envia o lote<br/>(cada leitura com a idade)"]
    I --> J{Servidor tem<br/>configuração nova?}
    J -- sim --> K[Salva na flash]
    J -- não --> H
    K --> H
    H -- janela --> L[Deep sleep até o próximo ciclo]
    H -- contínuo --> A
```

- **Chuva:** em modo janela cada basculada acorda o chip do deep sleep por GPIO, soma na memória RTC e volta a dormir. Em modo contínuo é contada no próprio light sleep. O valor só é zerado depois que vira leitura.
- **Falha de Wi-Fi:** as leituras ficam no lote (até 12) e vão no próximo envio. Depois de **3 falhas seguidas** (e de novo após 9, 27 e 81) a estação abre o portal **EstacaoMeteo-XXXX** por 3 minutos para o celular escolher outra rede: é o caso de levar a estação para outro lugar ou trocar a senha do roteador. Com o cabo no computador o portal não abre (configure pelo site).
- **Reiniciar pelo site:** o administrador pede o reinício; a estação recebe no próximo envio, reinicia e o envio seguinte confirma. Se o lote enche, a mais antiga é descartada e a chuva dela é somada na seguinte, então nada de chuva se perde.
- **Bateria baixa:** abaixo de *Economizar abaixo de* o intervalo é multiplicado. Abaixo de *Hibernar abaixo de*, dorme 1 h.
- **Sensor de ambiente sem resposta (ou *Nenhum*):** a leitura é enviada com temperatura, umidade e pressão vazias, e o vento e a chuva seguem normalmente. Sem anemômetro, biruta nem pluviômetro, a placa só manda o sinal de vida (bateria e Wi-Fi).

## Potência do Wi-Fi (`wifi_tx_save`)

Se a conexão falhar, a placa reinicia o rádio e tenta a 8,5 dBm (algumas placas C3 compactas só conectam assim). Dando certo, os envios seguintes começam por essa potência, mesmo com `wifi_tx_save` = 0.

O Wi-Fi é o maior consumo da estação. Com `wifi_tx_save` = 1, antes de conectar a estação escolhe a potência de transmissão pelo sinal da **última conexão**:

| Sinal (RSSI) | Potência |
|---|---|
| mais forte que -50 dBm | 8,5 dBm |
| -50 a -60 dBm | 11 dBm |
| -60 a -70 dBm | 15 dBm |
| mais fraco que -70 dBm, ou sem histórico | 19,5 dBm (máxima) |

O RSSI é o que a estação ouve do roteador; o caminho de volta tende a ser parecido, por isso as faixas têm folga. Se a conexão falhar com potência reduzida, a estação tenta de novo na máxima, e só volta a reduzir depois de 6 conexões. A economia estimada no modelo de energia do site é de cerca de 10 % no consumo do Wi-Fi; meça no seu local.

## Sensores e pinos (`env_sensor`, `pin_*`)

Escolhem-se o sensor de ambiente e os GPIOs no **assistente da placa**, com a placa no cabo ([placa-existente.md](placa-existente.md#sensores-e-pinos)); a página da estação só mostra o que está configurado. O assistente salva no servidor e aplica pelo cabo; o servidor também a entrega pela configuração remota.

| `env_sensor` | Sensor | Observação |
|---|---|---|
| 0 | nenhum | só o sinal de vida (bateria e Wi-Fi) a cada intervalo |
| 1 | BME280 | 0x76 ou 0x77; temperatura, umidade e pressão |
| 2 | MS5611 (GY-63) | 0x77 (CSB no GND) ou 0x76; temperatura e pressão, **sem umidade** (o site mostra "—") |
| 3 | BME280 + MS5611 | BME280 em 0x76 (temperatura e umidade) e MS5611 em 0x77 (pressão) |

Pinos (`pin_sda`, `pin_scl`, `pin_wind`, `pin_rain`, `pin_vbat`), padrão 6, 7, 4, 3, 0. `pin_i2c_pwr` é opcional (255 = não usado, o padrão): o GPIO que alimenta os módulos I²C e é desligado no deep sleep ([hardware.md](hardware.md#alimentação-dos-sensores-pelo-gpio)). Em placa alimentada só pela USB, sem bateria nem divisor, marque **Bateria (ADC)** como *Não usado* (`pin_vbat` = 255; firmware 0.6.3 ou mais novo): o pino solto pode indicar tensão falsa, e a estação dorme 1 hora por achar que a bateria está crítica. Regras, iguais no site, no servidor e no firmware: sem repetir pino; GPIO0 a 7, 10, 20 e 21 (ficam de fora 8 e 9 de boot, 11 a 17 da flash, 18 e 19 da USB); o da chuva precisa acordar do deep sleep (0 a 5); o da bateria precisa ser ADC1 (0 a 4) ou 255 (sem bateria). O servidor responde 422 a um conjunto inválido, e o firmware ignora um conjunto inválido. Mudar um pino reinicia a placa ao receber a configuração. A fiação tem de estar igual ao configurado.

## Medição

| Grandeza | Como é medida |
|---|---|
| **Velocidade média** | `wind_offset + k_wind × voltas/s`, com as voltas/s tiradas do tempo entre o primeiro e o último pulso (se cobrem menos de meia janela, pulsos ÷ segundos). 1 pulso por volta (3 ímãs em arco); rotor parado marca 0. |
| **Rajada** | Maior número de voltas por segundo numa janela de `gust_window_s` segundos (padrão 3 s), medido pelo tempo entre pulsos, para sair contínua em vez de em degraus. |
| **Direção** | AS5600 amostrado 4 vezes por segundo (janelas curtas) ou 1 vez por segundo (longas). **Média vetorial** de vetores unitários, para que 350° e 10° deem 0°, e não 180°; cada leitura pesa o vento daquele instante. Com anemômetro e vento abaixo de 0,5 m/s, a direção não é informada. É a direção **de onde o vento vem**. |
| **Temperatura, umidade, pressão** | BME280 em modo forçado (o recomendado pela Bosch para estação meteorológica: sem filtro, sem aquecer o sensor) ou MS5611, média de `samples` leituras. Depois somam-se as correções `temp_offset`, `hum_offset` (umidade presa entre 0 e 100 %) e `pres_offset`. A pressão enviada é a do nível da estação; o site a reduz ao nível do mar com a altitude cadastrada. |
| **Chuva** | Basculadas × `mm_per_tip`. A placa acompanha o nível do pino e acorda na mudança; com `rain_both_edges`, cada mudança é uma basculada. |
| **Bateria** | ADC com média de 16 leituras, vezes `VBAT_DIV`. |

## Configuração remota

O ESP32 manda a versão da configuração que tem (`cfg`). Se o servidor tiver uma mais nova, devolve a nova e o ESP32 salva na flash. Edite em *Configurações* da estação, no site (`#/s/<id>/config`).

| Campo | Padrão | O que faz |
|---|---|---|
| `interval_min` | 10 | Intervalo entre leituras. |
| `wind_window_s` | 8 | Tempo de contagem no modo janela. |
| `gust_window_s` | 3 | Tamanho da janela da rajada. |
| `samples` | 8 | Amostras do BME280 por leitura. |
| `send_every` | 3 | Envia a cada N leituras (1 a 12). |
| `urgent_gust_kmh` | 0 | Envia na hora se a rajada passar disso (0 desliga). |
| `wifi_tx_save` | 0 | 1 = reduz sozinha a potência de transmissão do Wi-Fi quando o sinal é bom (veja abaixo). |
| `continuous_wind` | 0 | 1 = modo contínuo. |
| `wifi_timeout_s` | 10 | Tempo máximo para conectar. |
| `mm_per_tip` | 0,64 | Chuva por basculada do pluviômetro do projeto (funil de 109 cm², 7 mL por basculada). |
| `rain_both_edges` | 1 | Conta as duas mudanças do sinal (pluviômetro do projeto, em que o ímã para sobre o sensor). 0 para sensor de um pulso por basculada. |
| `k_wind` | 1,4 | m/s por volta/s do anemômetro, estimado para os copos Ø50 do projeto. Calibre. |
| `wind_offset` | 0 | Vento de partida, somado quando o rotor gira: v = `wind_offset` + `k_wind` × voltas/s. |
| `dir_offset` | 0 | Graus lidos com a biruta apontando para o norte. |
| `temp_offset`, `hum_offset`, `pres_offset` | 0 | Correções somadas à temperatura (°C), à umidade (pontos) e à pressão (hPa), vindas da comparação com uma referência ([calibracao.md](calibracao.md)). |
| `slow_below_v` / `slow_factor` | 3,55 V / 3 | Economia com bateria baixa. |
| `critical_v` | 3,20 V | Hibernação. |
| `charge_above_v` / `charge_interval_min` | 0 (desligado) / 5 | Acima dessa tensão a estação entende que está **carregando** (sol no painel) e usa o intervalo curto. |
| `bench_min` | 2 | Minutos do modo calibração ao ligar (0 desliga, máximo 30). O BOOT e o pedido pelo site funcionam mesmo com 0. |

A tensão da bateria usa **histerese** de 0,05 V: a estação só passa para o modo lento (ou volta) depois de cruzar o limite por essa folga, para não ficar alternando quando a leitura oscila no limite.

Depois de baixar uma configuração nova, a estação a aplica e, no envio seguinte, informa a versão que tem. O site troca **pendente** por **aplicada** nessa hora.

## Gravar o firmware pelo navegador

Sem PlatformIO e sem instalar nada: o site grava o firmware numa placa pelo cabo USB (Chrome, Edge ou Opera, via Web Serial e [esptool-js](https://github.com/espressif/esptool-js)).

### Qual operação usar?

| Situação | Caminho recomendado | O que muda |
|---|---|---|
| **Placa nova ou em branco** | assistente da placa ([placa-nova.md](placa-nova.md)) | Grava o firmware completo, cria ou escolhe uma estação, configura Wi-Fi e vínculo e confirma a primeira leitura. |
| **Placa já responde e está vinculada** | Assistente da placa ([placa-existente.md](placa-existente.md)) | Atualiza Wi-Fi/vínculo ou aplica os ajustes da estação pela USB. Reconfigurar uma estação existente gera uma chave nova e invalida a anterior para todas as placas que a compartilhavam. |
| **Atualizar somente o aplicativo** | Seção avançada **Atualizar ou recuperar o firmware sem configurar a estação** | Escolha um `.bin` somente do aplicativo e grave em `0x10000` para preservar a configuração. Não escolhe estação nem configura Wi-Fi/chave. |
| **Recuperar ou inicializar a placa** | Assistente para a imagem completa ou imagem completa na seção avançada | Grava bootloader, partições e aplicativo em `0x0`. Pode redefinir dados salvos mesmo sem marcar *Apagar toda a flash*. Use o assistente para também configurar a placa. |
| **Atualização normal de placas em campo** | Atualização pelo ar (OTA), seção abaixo | Publica uma versão e a placa compatível baixa e verifica o firmware após enviar dados. Não precisa de USB. |

Use **Apagar toda a flash** somente quando quiser uma redefinição completa: isso remove Wi-Fi, chave e configuração local. Para atualizar uma placa existente preservando a configuração, grave apenas o aplicativo em `0x10000`; regravar a imagem completa substitui também bootloader e partições, então não conte com os dados locais. Configuração da estação (sensores, pinos, intervalos e energia) é independente do firmware e fica na página da estação.

1. Gere a imagem de fábrica (precisa do PlatformIO, uma vez; repita quando mudar o firmware):

   ```bash
   cd firmware
   python tools/make_factory.py --lan                                  # teste local: embute http://IP-DO-COMPUTADOR:8787
   python tools/make_factory.py --server https://seu-site.workers.dev   # site publicado
   ```

   Isso compila o firmware e escreve `estacao-c3.bin` e `manifest.json` em `web/public/firmware/` (fora do git). O site mostra a versão e a hora em que a imagem foi gerada, para você ver se está desatualizada. Em desenvolvimento (`npm run dev`) a pasta já é servida; para publicar, rode `npm run build`.
2. No site, entre como administrador e abra **Administração → Site e placas → Preparar placa (USB)**. Para uma placa nova, escolha *Nova estação…* ou uma estação cadastrada e informe Wi-Fi, depois toque em *Gravar e deixar a placa pronta*. Para atualizar/reparar apenas o firmware, abra a área avançada e escolha a imagem. Também dá para usar um `.bin` seu (imagem completa em 0x0, ou só o aplicativo em 0x10000).
3. Terminada a gravação, a placa reinicia sozinha e o site a reconhece (veja abaixo).

Se a placa estiver dormindo (a porta não aparece), o site avisa para apertar RESET e recomeça a gravação sozinho quando ela surgir. A USB nativa do ESP32-C3 entra em modo de gravação sozinha; com uma ponte CH340 ou CP210x pode ser preciso segurar BOOT, apertar RESET, soltar o RESET e depois o BOOT. *Apagar toda a flash* remove Wi-Fi e chave salvos.

**Em desenvolvimento**, o endereço que o site grava na placa é o IP do computador (o `npm run dev` descobre sozinho; é só conferir em *Avançado*). Suba a API aberta para a rede com `npm run dev:lan` (pasta `worker`). O endereço `http://` põe a placa em modo assinado, que precisa do ID da estação; o **código de pareamento não funciona** (exige `https://`), então configure a placa pela USB. O firewall do Windows pode pedir permissão para o Node/workerd na rede privada.

## Instalar sem computador: código de pareamento

1. Grave a placa uma vez, por cabo, com o endereço do seu site embutido (veja *Gravar o firmware pelo navegador*; o portal deixa de pedi-lo). Envie já gravada para quem vai instalar.
2. No site, **Adicionar estação** (ou, numa estação existente, *Configurações → Gerar código de pareamento*). O site mostra um código como `K7F-29Q` e um texto pronto para mandar a quem instala.
3. Quem instala liga a placa, conecta o celular em `EstacaoMeteo-XXXX`, escolhe a rede do local e digita o código. Pronto.
4. Assim que conecta ao Wi-Fi, a placa troca o código pela chave (`POST /api/claim`) e passa a enviar. Se faltar internet naquele momento, ela guarda o código e tenta de novo nos próximos ciclos. Se o código estiver errado ou vencido, ela o descarta: gere outro e refaça o portal (segure BOOT por 2 s nos primeiros 6 s depois de ligar).

O pareamento só funciona com o endereço em `https://`, porque a chave viaja na resposta. Os campos *ID* e *chave* do portal continuam existindo como alternativa manual.

## Reconhecimento pela USB (Web Serial)

Com o site aberto no Chrome, Edge ou Opera, a placa plugada é reconhecida sozinha: o site mostra um aviso, diz qual estação ela é e oferece **configurar Wi-Fi, endereço e chave** sem o portal. Na primeira vez, autorize a placa em *Administração → Site e placas → Placa USB* (botão *Autorizar uma placa*) (o navegador exige um clique); depois ela é reconhecida a cada plugada.

Como funciona: ao ligar com o cabo num computador, o firmware escuta a USB por 10 s (60 s se ainda não está configurado; cada comando renova a janela) e responde a comandos em JSON, uma linha por comando (`hello`, `scan`, `provision`, `restart`, em [usblink.cpp](../firmware/src/usblink.cpp)). Ao configurar, o site **gera uma chave nova** para a estação, entrega direto à placa e ela reinicia. Se a placa não responder, o site tenta reiniciá-la pelos sinais DTR/RTS.

- **A porta é de um programa só.** O aviso do site solta a porta quando você troca de janela por alguns segundos (para o PlatformIO ou o monitor serial poderem usá-la) e a retoma quando você volta. Se o site disser que a porta está em uso, feche o monitor serial, a IDE ou a outra aba.
- O site precisa estar em `https://` ou `localhost`, e a placa não alcança `localhost`, então o endereço gravado nela deve ser o publicado ou o IP do computador.


### Comandos de diagnóstico pela USB

Além de `hello`, `scan`, `provision`, `config` e `restart`, a placa entende (uma linha JSON por comando):

| Comando | Para que serve |
|---|---|
| `{"cmd":"diag"}` | Devolve **tudo o que a placa tem guardado** (todos os campos da configuração, inclusive pinos e sensor) e o estado do ciclo: nível de bateria, se está carregando, leituras no lote, falhas seguidas de Wi-Fi, intervalo atual e quanto falta para o próximo ciclo. |
| `{"cmd":"simvbat","v":3.4}` | Simula a tensão da bateria (`v` negativo desliga). Serve para testar economia, hibernação e carga sem uma bateria ligada. Some ao reiniciar. |
| `{"cmd":"portal"}` | Abre o portal Wi-Fi (3 min) como se o BOOT tivesse sido apertado. |
| `{"cmd":"bench"}` | Abre o [modo calibração e teste](#modo-calibração-e-teste-sem-cabo-serial) na hora (10 min): conecta ao Wi-Fi conhecido, ou cria `EstacaoCalib-XXXX`, e responde com `ip`/`host` (ou `ap`) antes de abrir. Leva alguns segundos (a conexão ao Wi-Fi). Quando termina, manda `benchDone`. |
| `{"cmd":"nettest","url":"https://..."}` | Conecta ao Wi-Fi e faz um GET validando o HTTPS, sem mandar dados: diz se a rede e o certificado estão OK. |
| `{"cmd":"body","columns":true}` | Mostra o corpo que o próximo envio levaria (para conferir o formato), sem enviar. |

### Configuração aplicada pelo cabo

Com a placa desta estação ligada ao computador e reconhecida pelo site (painel *Placa USB detectada*), **salvar a configuração a aplica na hora, pelo cabo**: o site manda o comando `{"cmd":"config","config":{...}}` (a mesma configuração que o servidor entregaria no próximo envio) e a placa responde `{"ok":true,"version":N,"restarting":false}`. Sem reiniciar, ela sai da espera, mede e envia já, para o servidor registrar a versão como aplicada. Se a mudança for de pinos ou do modo do vento, a placa reinicia sozinha (`"restarting":true`). Só vale se o `id` da placa for o da estação que está sendo salva; se não houver placa no cabo, a configuração segue pelo servidor, como antes. O firmware precisa ser o 0.4.1 ou mais novo.
## Conexão Wi-Fi (desde a 0.6.8)

A conexão tem três caminhos, do mais rápido ao mais lento: **rápida** (canal, BSSID e IP guardados na memória RTC entre os ciclos de sono; ~0,5 s), **direta** (canal e BSSID do último ponto de acesso guardados na **flash**, usada depois de religar, reiniciar ou atualizar; ~3 s por causa do DHCP) e **varredura de canais** (quando os anteriores falham, com duas tentativas curtas). Só depois entram a potência máxima e a reduzida (8,5 dBm), que algumas placas C3 compactas exigem. A largura de banda é fixa em 20 MHz e, havendo vários roteadores com o mesmo nome, vale o de sinal mais forte.

*Por quê:* na bancada, com a rede da casa em 2,4 e 5 GHz com o mesmo nome (*band steering*) e o 2,4 GHz lotado, a conexão a frio por varredura falhava 1 vez em 4 e outras demoravam 11 a 13 s. Com canal e BSSID guardados, 12 de 12 conexões a frio funcionaram, quase sempre em 3 a 5 s. Se mesmo assim a placa não conectar, veja o motivo em *Configurações → Diagnóstico* (`motivo 39` = o roteador não respondeu a tempo; `202` = senha recusada; `201` = rede não encontrada).

## Modo calibração e teste (sem cabo serial)

Uma página local com as leituras ao vivo (vento, rajada, direção e ângulo bruto, pulsos do anemômetro, chuva, temperatura, umidade, pressão, bateria), o estado do ímã da biruta, a **varredura I²C** (quais chips respondem em 0x36, 0x76 e 0x77), o botão **Calibrar o norte agora** (lê e salva num toque), o **assistente do anemômetro** (mede 20 s, pede o valor do portátil e calcula o fator e o vento de partida; ver [calibracao.md](calibracao.md#2-velocidade-do-vento)), o estado da rede, a memória livre e a versão do firmware e da configuração. Serve para calibrar e para diagnosticar sem monitor serial.

**Como abrir** (qualquer um dos quatro):

| Caminho | Como |
|---|---|
| Botão **BOOT** | Ligue a placa ou aperte RESET e, nos primeiros 6 s, dê **um toque rápido** no BOOT (três piscadas do LED confirmam). Não segure ao ligar (modo de gravação). Sem cabo, a página abre assim que a placa conecta ao Wi-Fi; o primeiro envio ao site (com o endereço da página) acontece só quando ela fecha. **Com o cabo no computador, abre direto**, em poucos segundos, sem esperar o envio. |
| Pelo cabo USB | No site, *Administração → Site e placas → assistente da placa*, com a placa reconhecida: **Modo calibração e teste agora**. O site abre a página da placa numa aba nova (se o navegador permitir pop-ups); sem Wi-Fi, mostra a rede `EstacaoCalib-XXXX`. Equivale ao comando USB `bench`. |
| Pelo site | *Configurações → Diagnóstico → Abrir o modo calibração e teste* (administrador). A estação recebe o pedido no **próximo envio**, que pode levar até `interval_min × send_every` minutos; o painel mostra pedido, entregue e aberto, e o link da página. Para entrar já, use o cabo USB ou o BOOT. |
| Ao ligar | `bench_min` maior que 0: depois da primeira leitura enviada, a página abre por esse tempo. |

**Como acessar (o Wi-Fi conhecido tem prioridade).** A estação primeiro conecta à rede Wi-Fi que já tem salva e a página abre nela: `http://estacao-xxxx.local` ou o IP (o site mostra o link). **Só se não conseguir conectar** ela cria a própria rede, **`EstacaoCalib-XXXX`, aberta e sem senha** (até 3 aparelhos): conecte o celular nela e a página abre sozinha, ou vá a `http://192.168.4.1`. Essa rede não tem internet. Como não há senha nem login, não deixe o modo aberto sem necessidade.

**Todos os sensores valem no teste.** Mesmo que a configuração tenha desligado o anemômetro (`has_wind`) ou o sensor de ambiente (`env_sensor` = 0), a página conta os pulsos e procura o BME280 e o MS5611. É para descobrir o que responde; a configuração não muda. Os pinos continuam os configurados (padrão: anemômetro no GPIO4).

**LED.** Com o LED da placa (GPIO8, o da SuperMini; outra placa: `-DPIN_LED=` e `-DLED_ACTIVE_LOW=` no `platformio.ini`), o estado é visível sem tela: **pisca devagar (1 s)** com o portal Wi-Fi aberto, **pisca rápido** no modo calibração e teste, **três piscadas** quando a placa vê o toque no BOOT, e **apagado** no resto do tempo.

**Duração e fim.** Dura 10 min quando pedido pelo BOOT ou pelo site (ou `bench_min`, se for maior). A página tem *Mais 10 minutos* (máximo 60 no total) e *Terminar*; um toque no **BOOT** da placa também encerra. Acaba sozinho se a bateria chega ao nível crítico (e é recusado, com um evento no site, se já estiver nele). Depois a estação segue a rotina normal. O modo gasta bateria (rádio ligado): em campo, use-o só enquanto precisa.

**Portal Wi-Fi.** O botão *Configurar o Wi-Fi (portal)* da página encerra o modo e abre o portal `EstacaoMeteo-XXXX`.

**Limites.** O BOOT só é lido nos 6 s depois de ligar ou de um RESET: o GPIO9 não acorda o ESP32-C3 do deep sleep. Com a placa dormindo entre as leituras, use RESET + BOOT ou o pedido pelo site.

## Calibração pela porta serial

Ao ligar com o cabo no computador (boot a frio), o monitor serial espera 10 s por uma tecla (60 s se a placa ainda não está configurada):

- **`n`**: com a biruta apontada para o **norte**, mostra o número a digitar em *Ajuste do norte da biruta* no site. No modo bancada não precisa digitar: o botão **Usar como norte** salva na placa e no site.

Se a direção girar ao contrário, troque `DIR_SIGN` para `-1` em [config.h](../firmware/src/config.h). Passo a passo completo em [calibracao.md](calibracao.md).

## Estrutura do código

| Arquivo | Função |
|---|---|
| [`main.cpp`](../firmware/src/main.cpp) | `setup()` e `loop()`: o que fazer ao acordar e a ordem das fases. |
| [`cycle.cpp`](../firmware/src/cycle.cpp) | Os ciclos (janela e contínuo), medição e lote de leituras. |
| [`power.cpp`](../firmware/src/power.cpp) | Sono (deep sleep, ou acordada com o cabo), nível de bateria com histerese, intervalo. |
| [`uplink.cpp`](../firmware/src/uplink.cpp) | Decide se é hora de enviar, abre o portal ou conecta, envia e confirma a configuração. |
| [`state.cpp`](../firmware/src/state.cpp) | O estado do ciclo na memória RTC (sobrevive ao deep sleep). |
| [`diag.cpp`](../firmware/src/diag.cpp) | Estado do ciclo para os comandos USB `diag` e `body`. |
| [`wind.cpp`](../firmware/src/wind.cpp) | Pulsos em light sleep, vento e rajada pelo tempo entre pulsos, direção vetorial ponderada pelo vento (sem direção abaixo de 0,5 m/s), chuva. |
| [`sensors.cpp`](../firmware/src/sensors.cpp) | BME280, MS5611, AS5600, bateria, ângulo do norte pela serial. |
| [`net.cpp`](../firmware/src/net.cpp) | Wi-Fi rápido, portal cativo, envio do lote em colunas, HTTPS validado com as raízes de `roots.h`. |
| [`auth.cpp`](../firmware/src/auth.cpp) | HMAC-SHA256 (mbedtls) dos pedidos e conferência da resposta do servidor. |
| [`ota.cpp`](../firmware/src/ota.cpp) | Atualização pelo ar com conferência de tamanho e SHA-256; prova da versão nova e volta automática. |
| [`guard.cpp`](../firmware/src/guard.cpp) | Vigia da acordada: dorme e tenta de novo se a acordada travar. |
| [`logic.h`](../firmware/src/logic.h) | Regras puras (pinos, bateria com histerese, intervalo, velocidade do vento), testadas no computador. |
| [`usblink.cpp`](../firmware/src/usblink.cpp) | Conversa com o site pela USB (JSON), detecção do computador plugado. |
| [`bench.cpp`](../firmware/src/bench.cpp) | Página local do modo calibração e teste. |
| [`events.cpp`](../firmware/src/events.cpp) | Registro de reinícios e atualizações na RTC, enviado com o lote. |
| [`settings.cpp`](../firmware/src/settings.cpp) | Configuração e rede guardadas na flash. |
| [`config.h`](../firmware/src/config.h) | Constantes de hardware, versão e limites. A estrutura `Settings` está em `settings.h`. |
| [`schema_gen.h`](../firmware/src/schema_gen.h) | Limites e padrões dos campos de configuração (gerado de `shared/board-schema.json` por `tools/gen_schema.py`; não edite). |
| [`roots.h`](../firmware/src/roots.h) | Autoridades raiz para validar o HTTPS (gerado por `tools/make_roots.py`). |

## Testes no computador

As regras puras de [`logic.h`](../firmware/src/logic.h) têm testes em [`firmware/test`](../firmware/test) (Unity). Rode `cd firmware && pio test -e native`; precisa de um compilador C++ no computador (gcc ou clang). `pio run` continua compilando só a placa.

## Envio dos dados

- **Em colunas (0.5+).** Uma lista por medida em vez de um objeto por leitura: menos bytes, menos tempo de rádio. O servidor confirma com `"fmt": 2` e a estação passa a usar; se recusar, ela volta ao formato antigo. Detalhes em [api.md](api.md#formato-em-colunas-firmware-05).
- **Uma conexão por acordada.** O envio, a confirmação da configuração e a atualização reaproveitam a mesma conexão TLS: o aperto de mão, que é o trecho mais caro, acontece uma vez.
- **HTTPS validado.** O certificado do servidor é conferido com as raízes embutidas em [`roots.h`](../firmware/src/roots.h) (as que a Cloudflare usa; gere de novo com `python tools/make_roots.py cacert.pem`). Se a validação falhar, os envios seguem **assinados** (a chave nunca viaja e a resposta é conferida pela assinatura) e a estação registra o evento `tls`, que aparece no diagnóstico do site.
- **Direção e umidade ausentes.** Sem biruta a direção vai vazia (o site mostra "—"), em vez de repetir a última; o MS5611 manda a umidade vazia.
- **Sinal de vida espaçado (`idle_every`).** Uma estação sem sensor manda bateria e sinal a cada `idle_every` leituras, em vez de a cada leitura, para economizar bateria.

## Diagnóstico

Quando o motivo do reinício **não** é o acordar normal do deep sleep (queda de energia, travamento, watchdog), a estação guarda um evento `boot` com o motivo e um contador, e o manda no próximo envio. O site mostra em *Configurações → Diagnóstico*, junto com atualizações e modo calibração. Reinícios repetidos com a tensão caindo apontam para a bateria ou o regulador.

**Caixa-preta (desde a 0.6.4).** Os eventos acima ficam na memória RTC e se perdem ao tirar a estação da tomada. Por isso a placa também anota na flash, a cada vez que liga, o motivo do reinício, até onde chegou (ligou, mediu, tentou o Wi-Fi, conectou), por quanto tempo ficou ligada e as falhas de Wi-Fi e de envio. No primeiro envio que der certo, as sessões com problema vão ao site; com a placa num computador, elas também saem no monitor serial. Depois de uma queda de tensão, o Wi-Fi começa na potência baixa.

**Vigia da acordada (desde a 0.7.0).** Em campo ninguém aperta RESET. Se uma acordada passar do prazo (Wi-Fi que não volta, HTTPS preso, sensor segurando o I²C), um temporizador de alta prioridade põe a placa em deep sleep por 60 s. O lote na memória RTC fica, e o ciclo seguinte tenta de novo. O prazo é `240 s + janela do vento + 6 × wifi_timeout_s` (mais o intervalo no modo contínuo); o portal, o modo calibração e o OTA têm prazos próprios. Com o cabo num computador o vigia não dorme. O site mostra o fato no diagnóstico ("o vigia pôs a placa para dormir").

**Idade das leituras e eventos (desde a 0.6.5).** É contada pelo contador do RTC, que não salta quando o NTP acerta a hora. Antes, a primeira leitura e os eventos anotados logo depois de ligar chegavam ao site com dias de atraso.

## Atualização pelo ar (OTA)

Gere o binário (`pio run`, arquivo `firmware/.pio/build/esp32c3/firmware.bin`), mude `FW_VERSION` em [config.h](../firmware/src/config.h) **antes** de compilar e publique em *Administração → Firmware* e atribua a versão às estações (a página da estação mostra só a situação, em *Configurações → Firmware pelo ar*). A estação:

1. envia as leituras; só se der certo, olha se há firmware publicado com versão **diferente** da dela;
2. adia se a bateria estiver baixa e desiste da versão depois de 3 falhas;
3. baixa, confere tamanho e SHA-256 e só então grava e reinicia.

**Volta automática (desde a 0.7.0).** A versão nova fica *em prova* até o primeiro envio que der certo. Em prova, 3 reinícios por falha (pânico, watchdog ou o vigia) ou 6 envios falhos com o Wi-Fi conectado fazem a placa voltar à versão anterior, que continua gravada na outra partição. A versão que falhou fica recusada até você publicar outra, e o diagnóstico mostra "a versão nova falhou na prova". Não cobre um firmware que trava antes do `setup()` nem um que envia mas mede errado: teste antes numa estação de bancada. A volta só existe a partir de uma versão instalada pela 0.7.0 ou mais nova. Em HTTP assinado, a oferta de atualização vem numa resposta assinada, então ninguém na rede consegue empurrar um firmware falso.

## Envio por HTTP assinado

Se o endereço do site no portal começar com `http://`, a estação não manda a chave: assina cada pedido com HMAC-SHA256 (veja [api.md](api.md#estação-por-http-assinado)) e confere a assinatura da resposta antes de aplicar configuração ou firmware. Precisa do **ID da estação** no portal. Gasta menos energia que o TLS, mas o conteúdo das leituras fica legível na rede. Não vale para dados sensíveis.

## Segurança

- O HTTPS **valida o certificado** com as raízes de [`roots.h`](../firmware/src/roots.h). Se a validação falhar, os envios seguem assinados (a chave não viaja) e a estação registra o evento `tls`. O pareamento por código não tem esse plano B: ele exige certificado válido, porque a chave volta na resposta. O download do OTA não valida o certificado, mas a imagem só é gravada se o SHA-256 bater com o que veio na resposta assinada do envio.
- A chave do dispositivo só autoriza **enviar leituras**. Não dá acesso à configuração nem às outras estações.
- A senha do Wi-Fi e a chave ficam na flash, sem criptografia.

## Limites conhecidos

- **Validação em hardware parcial.** O que foi e o que não foi testado na placa está em [pendencias-de-teste.md](pendencias-de-teste.md); o light sleep com wake por GPIO, o deep sleep em campo e as funções da 0.7.0 ainda não.
- **Espaço para OTA.** O aplicativo ocupa ~89 % da partição de 1,25 MB. Para crescer bem mais, uma placa nova precisaria de outra tabela de partições (gravação completa em `0x0`; não dá para mudar pelo ar). Por isso o firmware segue no core Arduino 2.x (`espressif32@6.9.0`). O core 3.x (ESP-IDF 5) gera um aplicativo maior, que não cabe nessa partição; adotá-lo exige uma tabela nova (por exemplo `min_spiffs.csv`, com 1,875 MB por aplicativo) e regravar cada placa instalada pela USB com a imagem completa. Essa gravação apaga Wi-Fi, chave e calibração, e a estação precisa ser configurada de novo.
- O wake por GPIO no light sleep é por **nível**, então cada pulso acorda duas vezes (descida e subida). Em ventos muito fortes o consumo sobe.
- O relógio não tem hora real: as leituras vão com a idade em segundos e o servidor carimba. Se a estação perder energia, as leituras guardadas na RTC se perdem.
