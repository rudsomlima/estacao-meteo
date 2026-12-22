# Firmware

Firmware do ESP32-C3 em PlatformIO (Arduino). Mede, guarda cada leitura num diário na flash, envia por HTTPS, recebe a configuração e dorme.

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
    B -- "contínuo (padrão)" --> D["Conta pulsos pelo intervalo inteiro<br/>(light sleep); lê o BME280 a cada minuto"]
    B -- janela --> C["Conta pulsos por N s<br/>(light sleep entre pulsos);<br/>lê o BME280 uma vez"]
    C --> F["Leitura com número de sequência e hora UTC:<br/>RTC e, a cada 32, diário na flash"]
    D --> F
    F --> G{"send_every leituras sem confirmação,<br/>rajada urgente ou primeiro boot?"}
    G -- não --> H{Modo}
    G -- sim --> I["Liga o Wi-Fi e envia as leituras<br/>sem confirmação, em blocos"]
    I --> J["Servidor responde: ack, hora e,<br/>se houver, a configuração nova"]
    J --> K[Grava o que mudou]
    K --> H
    H -- janela --> L[Deep sleep até o próximo ciclo]
    H -- contínuo --> A
```

- **Chuva:** em modo janela cada basculada acorda o chip do deep sleep por GPIO, soma na memória RTC e volta a dormir. Em modo contínuo é contada no próprio light sleep. O valor só é zerado depois que vira leitura.
- **Falha de Wi-Fi:** as leituras ficam guardadas na RTC e no [diário da flash](#diário-de-leituras-desde-a-08) e vão nos próximos envios, com o [recuo progressivo](#internet-ruim-desde-a-08). Depois de **3 falhas seguidas** (e de novo após 9, 27 e 81) a estação abre o portal **EstacaoMeteo-XXXX** por 3 minutos para o celular escolher outra rede: é o caso de levar a estação para outro lugar ou trocar a senha do roteador. Com o cabo no computador o portal não abre (configure pelo site).
- **Reiniciar pelo site:** o administrador pede o reinício; a estação recebe no próximo envio, reinicia e o envio seguinte confirma.
- **Sem diário** (partição ausente ou flash com defeito): só o lote da RTC (32 leituras); quando enche, a mais antiga é descartada e a chuva dela é somada na seguinte.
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
| 4 | AHT20 + BMP280 | módulo combinado: AHT20 em 0x38 (temperatura e umidade) e BMP280 em 0x76 ou 0x77 (pressão). Os valores 2 e 3 foram sensores retirados no 0.9.0 e valem BME280. |

### Sensor de ambiente

O firmware fala com o sensor pelo I²C (400 kHz) e o inicia uma vez por ciclo (uma vez por período, no modo contínuo). O BME280 usa a biblioteca da Adafruit. O módulo **AHT20 + BMP280** (sensor 4) **não usa biblioteca**: a Adafruit recusa o chip BMP280 (ID 0x58), então as contas ficam em [`env_math.h`](../firmware/src/env_math.h) e a leitura em `sensors.cpp`.

- **AHT20 (0x38):** espera 40 ms depois de ligar, confere o bit de calibração (e manda a inicialização se faltar), dispara a medida (`0xAC 0x33 0x00`), espera ~80 ms e lê 7 bytes com **CRC-8**. Um CRC errado descarta a medida.
- **BMP280 (0x76 ou 0x77):** confere o ID, lê os 24 bytes de calibração, dispara uma medida forçada (temperatura x1, pressão x1, sem filtro) e calcula com as fórmulas da folha de dados. Pressão fora de 300 a 1100 hPa descarta a medida.
- **Resultado:** temperatura e umidade do AHT20 (±0,3 °C), pressão do BMP280. Se qualquer um dos dois chips não responder, a leitura inteira é descartada e o ciclo registra "sensor de ambiente nao respondeu".
- O valor 4 do `env_sensor` é novo: os 2 e 3 foram sensores retirados no 0.9.0 e continuam valendo BME280, para não trocar o sensor de uma estação antiga sem querer.

Pinos (`pin_sda`, `pin_scl`, `pin_wind`, `pin_rain`, `pin_vbat`), padrão 6, 7, 4, 3, 0. `pin_vbat_en` é opcional (255 = não usado, o padrão; 1 na [placa impressa](../pcb/README.md)): o GPIO que liga o MOSFET do divisor da bateria só na hora de medir ([hardware.md](hardware.md#divisor-da-bateria)). `pin_vane_pwr` é opcional (255 = não usado, o padrão): o GPIO que alimenta só o AS5600, ligado a cada leitura de direção ([hardware.md](hardware.md#alimentação-só-da-biruta-modo-contínuo)). `pin_i2c_pwr` é opcional (255 = não usado, o padrão): o GPIO que alimenta os módulos I²C e é desligado no deep sleep ([hardware.md](hardware.md#alimentação-dos-sensores-pelo-gpio)). Em placa alimentada só pela USB, sem bateria nem divisor, marque **Bateria (ADC)** como *Não usado* (`pin_vbat` = 255; firmware 0.6.3 ou mais novo): o pino solto pode indicar tensão falsa, e a estação dorme 1 hora por achar que a bateria está crítica. Regras, iguais no site, no servidor e no firmware: sem repetir pino; GPIO0 a 7, 10, 20 e 21 (ficam de fora 8 e 9 de boot, 11 a 17 da flash, 18 e 19 da USB); o da chuva precisa acordar do deep sleep (0 a 5); o da bateria precisa ser ADC1 (0 a 4) ou 255 (sem bateria). O servidor responde 422 a um conjunto inválido, e o firmware ignora um conjunto inválido. Mudar um pino reinicia a placa ao receber a configuração. A fiação tem de estar igual ao configurado.

## Medição

| Grandeza | Como é medida |
|---|---|
| **Velocidade média** | `wind_offset + k_wind × voltas/s`, com as voltas/s tiradas do tempo entre o primeiro e o último pulso (se cobrem menos de meia janela, pulsos ÷ segundos). 1 pulso por volta (3 ímãs em arco); rotor parado marca 0. |
| **Rajada** | Maior número de voltas por segundo numa janela de `gust_window_s` segundos (padrão 3 s), medido pelo tempo entre pulsos, para sair contínua em vez de em degraus. |
| **Direção** | AS5600 amostrado 4 vezes por segundo (janelas curtas) ou 1 vez por segundo (longas). **Média vetorial** de vetores unitários, para que 350° e 10° deem 0°, e não 180°; cada leitura pesa o vento daquele instante. Com anemômetro e vento abaixo de 0,5 m/s, a direção não é informada. É a direção **de onde o vento vem**. |
| **Temperatura, umidade, pressão** | Com o módulo AHT20 + BMP280 (sensor 4), a temperatura e a umidade vêm do AHT20 e a pressão do BMP280, em modo forçado, sem biblioteca (`env_math.h`; no máximo 4 amostras por leitura, porque cada medida do AHT20 leva ~80 ms). Se um dos dois chips não responde, a leitura toda é descartada. Com o BME280: BME280 em modo forçado (o recomendado pela Bosch para estação meteorológica: sem filtro, sem aquecer o sensor), média de `samples` leituras. Depois somam-se as correções `temp_offset`, `hum_offset` (umidade presa entre 0 e 100 %) e `pres_offset`. A pressão enviada é a do nível da estação; o site a reduz ao nível do mar com a altitude cadastrada. |
| **Chuva** | Basculadas × `mm_per_tip`. A placa acompanha o nível do pino e acorda na mudança; com `rain_both_edges`, cada mudança é uma basculada. |
| **Bateria** | ADC com média de 16 leituras, vezes `VBAT_DIV`. Com `pin_vbat_en`, liga a chave do divisor, espera 5 ms, lê e desliga. |

## Configuração remota

O ESP32 manda a versão da configuração que tem (`cfg`). Se o servidor tiver uma mais nova, devolve a nova e o ESP32 salva na flash. Edite em *Configurações* da estação, no site (`#/s/<id>/config`).

| Campo | Padrão | O que faz |
|---|---|---|
| `interval_min` | 10 | Intervalo entre leituras. |
| `wind_window_s` | 8 | Tempo de contagem no modo janela. |
| `gust_window_s` | 3 | Tamanho da janela da rajada. |
| `samples` | 8 | Amostras do BME280 por leitura. |
| `send_every` | 3 | Envia quando há N leituras sem confirmação (1 a 12). |
| `urgent_gust_kmh` | 0 | Envia na hora se a rajada passar disso (0 desliga). |
| `wifi_tx_save` | 0 | 1 = reduz sozinha a potência de transmissão do Wi-Fi quando o sinal é bom (veja abaixo). |
| `continuous_wind` | 1 | 1 = modo contínuo (padrão OMM: o vento é medido o intervalo inteiro); 0 = janela de `wind_window_s` segundos. |
| `wifi_timeout_s` | 10 | Tempo máximo para conectar. |
| `http_plain` | 0 | 1 = envia por HTTP assinado, sem TLS ([abaixo](#envio-por-http-assinado)). |
| `idle_every` | 1 | Estação sem sensor: envia o sinal de vida a cada N leituras. |
| `env_sensor` | 1 | Sensor de ambiente (tabela acima). |
| `has_wind`, `has_vane`, `has_rain` | 1 | Há anemômetro, biruta e pluviômetro. Com 0, a medida vai vazia. |
| `pin_*` | ver [Sensores e pinos](#sensores-e-pinos-env_sensor-pin_) | GPIOs. |
| `battery_mah` | 3000 | Capacidade da bateria; só o site usa (autonomia estimada). |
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
| **Atualizar somente o aplicativo** | Seção avançada **Atualizar ou recuperar o firmware sem configurar a estação** | Escolha um `.bin` somente do aplicativo e grave em `0x10000` para preservar a configuração. Não escolhe estação nem configura Wi-Fi/chave. Placa já atualizada pelo ar: veja o [aviso abaixo](#gravar-só-o-aplicativo-em-placa-atualizada-pelo-ar). |
| **Recuperar ou inicializar a placa** | Assistente para a imagem completa ou imagem completa na seção avançada | Grava bootloader, partições e aplicativo em `0x0`. Pode redefinir dados salvos mesmo sem marcar *Apagar toda a flash*. Use o assistente para também configurar a placa. |
| **Atualização normal de placas em campo** | Atualização pelo ar (OTA), seção abaixo | Publica uma versão e a placa compatível baixa e verifica o firmware após enviar dados. Não precisa de USB. |

Use **Apagar toda a flash** somente quando quiser uma redefinição completa: isso remove Wi-Fi, chave e configuração local. Para atualizar uma placa existente preservando a configuração, grave apenas o aplicativo em `0x10000`; regravar a imagem completa substitui também bootloader e partições, então não conte com os dados locais. Configuração da estação (sensores, pinos, intervalos e energia) é independente do firmware e fica na página da estação.

#### Gravar só o aplicativo em placa atualizada pelo ar

A flash tem duas partições para o aplicativo, `app0` (`0x10000`) e `app1` (`0x150000`), e um registro (`otadata`, `0xE000`) que diz qual delas usar. Depois de uma [atualização pelo ar](#atualização-pelo-ar-ota) a placa pode estar rodando a `app1`: aí gravar só em `0x10000` (botão **Atualizar o firmware** do assistente, ou a seção avançada) termina sem erro, mas a versão que liga continua a antiga. Confira a versão depois de gravar. Se não mudou:

- grave pelo PlatformIO (`pio run -t upload`), que reescreve também o `otadata`; ou
- apague só o `otadata` e a placa volta à `app0`: `python -m esptool --chip esp32c3 --port COM5 erase_region 0xE000 0x2000` (troque a porta).

Nenhum dos dois mexe em Wi-Fi, chave, calibração ou diário.

1. Gere a imagem de fábrica (precisa do PlatformIO, uma vez; repita quando mudar o firmware):

   ```bash
   cd firmware
   python tools/make_factory.py --lan                                  # teste local: embute http://IP-DO-COMPUTADOR:8787
   python tools/make_factory.py --server https://seu-site.workers.dev   # site publicado
   ```

   Isso compila o firmware e escreve `estacao-c3.bin` (imagem completa), `estacao-c3-app.bin` (só o aplicativo) e `manifest.json` em `web/public/firmware/` (fora do git). O site mostra a versão e a hora em que a imagem foi gerada, para você ver se está desatualizada. Em desenvolvimento (`npm run dev`) a pasta já é servida; para publicar, rode `npm run build`.
2. No site, entre como administrador e abra **Administração → Site e placas → Preparar placa (USB)**. Para uma placa nova, escolha *Nova estação…* ou uma estação cadastrada e informe Wi-Fi, depois toque em *Gravar e deixar a placa pronta*. Para atualizar/reparar apenas o firmware, abra a área avançada e escolha a imagem. Também dá para usar um `.bin` seu (imagem completa em 0x0, ou só o aplicativo em 0x10000).
3. Terminada a gravação, a placa reinicia sozinha e o site a reconhece (veja abaixo).

Se a placa estiver dormindo (a porta não aparece), o site avisa para apertar RESET e recomeça a gravação sozinho quando ela surgir. A USB nativa do ESP32-C3 entra em modo de gravação sozinha; com uma ponte CH340 ou CP210x pode ser preciso segurar BOOT, apertar RESET, soltar o RESET e depois o BOOT. *Apagar toda a flash* remove Wi-Fi e chave salvos.

**Em desenvolvimento**, o endereço que o site grava na placa é o IP do computador (o `npm run dev` descobre sozinho; é só conferir em *Avançado*). Suba a API aberta para a rede com `npm run dev:lan` (pasta `worker`). O endereço `http://` põe a placa em modo assinado, que precisa do ID da estação; o **código de pareamento não funciona** (exige `https://`), então configure a placa pela USB. O firewall do Windows pode pedir permissão para o Node/workerd na rede privada.

## Instalar sem computador: código de pareamento

1. Grave a placa uma vez, por cabo, com o endereço do seu site embutido (veja *Gravar o firmware pelo navegador*; o portal deixa de pedi-lo). Envie já gravada para quem vai instalar.
2. No site, **Adicionar estação** (ou, numa estação existente, *Configurações → Instalação → Gerar código de pareamento*). O site mostra um código como `K7F-29Q` e um texto pronto para mandar a quem instala.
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
| `{"cmd":"body"}` | Mostra o corpo que o próximo envio levaria (as leituras mais antigas sem confirmação), sem enviar. |

### Configuração aplicada pelo cabo

Com a placa desta estação ligada ao computador e reconhecida pelo site (painel *Placa USB detectada*), **salvar a configuração a aplica na hora, pelo cabo**: o site manda o comando `{"cmd":"config","config":{...}}` (a mesma configuração que o servidor entregaria no próximo envio) e a placa responde `{"ok":true,"version":N,"restarting":false}`. Sem reiniciar, ela sai da espera, mede e envia já, para o servidor registrar a versão como aplicada. Se a mudança for de pinos ou do modo do vento, a placa reinicia sozinha (`"restarting":true`). Só vale se o `id` da placa for o da estação que está sendo salva; se não houver placa no cabo, a configuração segue pelo servidor, como antes. O firmware precisa ser o 0.4.1 ou mais novo.
## Conexão Wi-Fi (desde a 0.6.8)

A conexão tem três caminhos, do mais rápido ao mais lento: **rápida** (canal, BSSID e IP guardados na memória RTC entre os ciclos de sono; ~0,5 s), **direta** (canal e BSSID do último ponto de acesso guardados na **flash**, usada depois de religar, reiniciar ou atualizar; ~3 s por causa do DHCP) e **varredura de canais** (quando os anteriores falham, com duas tentativas curtas). Só depois entram a potência máxima e a reduzida (8,5 dBm), que algumas placas C3 compactas exigem. A largura de banda é fixa em 20 MHz e, havendo vários roteadores com o mesmo nome, vale o de sinal mais forte.

*Por quê:* na bancada, com a rede da casa em 2,4 e 5 GHz com o mesmo nome (*band steering*) e o 2,4 GHz lotado, a conexão a frio por varredura falhava 1 vez em 4 e outras demoravam 11 a 13 s. Com canal e BSSID guardados, 12 de 12 conexões a frio funcionaram, quase sempre em 3 a 5 s. Se mesmo assim a placa não conectar, veja o motivo em *Configurações → Diagnóstico e firmware* (`motivo 39` = o roteador não respondeu a tempo; `202` = senha recusada; `201` = rede não encontrada).

## Modo calibração e teste (sem cabo serial)

Uma página local com as leituras ao vivo (vento, rajada, direção e ângulo bruto, pulsos do anemômetro, chuva, temperatura, umidade, pressão, bateria), o estado do ímã da biruta, a **varredura I²C** (quais chips respondem em 0x36, 0x76 e 0x77), o botão **Calibrar o norte agora** (lê e salva num toque), o **assistente do anemômetro** (mede 20 s, pede o valor do portátil e calcula o fator e o vento de partida; ver [calibracao.md](calibracao.md#2-velocidade-do-vento)), o estado da rede, a memória livre e a versão do firmware e da configuração. Serve para calibrar e para diagnosticar sem monitor serial.

**Como abrir** (qualquer um dos quatro):

| Caminho | Como |
|---|---|
| Botão **BOOT** | Ligue a placa ou aperte RESET e, nos primeiros 6 s, dê **um toque rápido** no BOOT (três piscadas do LED confirmam). Não segure ao ligar (modo de gravação). Sem cabo, a página abre assim que a placa conecta ao Wi-Fi; o primeiro envio ao site (com o endereço da página) acontece só quando ela fecha. **Com o cabo no computador, abre direto**, em poucos segundos, sem esperar o envio. |
| Pelo cabo USB | No site, *Administração → Site e placas → assistente da placa*, com a placa reconhecida: **Modo calibração e teste agora**. O site abre a página da placa numa aba nova (se o navegador permitir pop-ups); sem Wi-Fi, mostra a rede `EstacaoCalib-XXXX`. Equivale ao comando USB `bench`. |
| Pelo site | *Configurações → Diagnóstico e firmware → Abrir o modo calibração e teste* (administrador). A estação recebe o pedido no **próximo envio**, que pode levar até `interval_min × send_every` minutos; o painel mostra pedido, entregue e aberto, e o link da página. Para entrar já, use o cabo USB ou o BOOT. |
| Ao ligar | `bench_min` maior que 0: depois da primeira leitura enviada, a página abre por esse tempo. |

**Como acessar (o Wi-Fi conhecido tem prioridade).** A estação primeiro conecta à rede Wi-Fi que já tem salva e a página abre nela: `http://estacao-xxxx.local` ou o IP (o site mostra o link). **Só se não conseguir conectar** ela cria a própria rede, **`EstacaoCalib-XXXX`, aberta e sem senha** (até 3 aparelhos): conecte o celular nela e a página abre sozinha, ou vá a `http://192.168.4.1`. Essa rede não tem internet. Como não há senha nem login, não deixe o modo aberto sem necessidade.

**Todos os sensores valem no teste.** Mesmo que a configuração tenha desligado o anemômetro (`has_wind`) ou o sensor de ambiente (`env_sensor` = 0), a página conta os pulsos e procura o BME280. É para descobrir o que responde; a configuração não muda. Os pinos continuam os configurados (padrão: anemômetro no GPIO4). No modo, os módulos I²C, a biruta e o divisor da bateria ficam **ligados direto**, sem o liga e desliga que economiza energia.

**LED.** Com o LED da placa (GPIO8, o da SuperMini; outra placa: `-DPIN_LED=` e `-DLED_ACTIVE_LOW=` no `platformio.ini`), o estado é visível sem tela: **pisca devagar (1 s)** com o portal Wi-Fi aberto, **pisca rápido** no modo calibração e teste, **três piscadas** quando a placa vê o toque no BOOT, e **apagado** no resto do tempo.

**Duração e fim.** Dura 10 min quando pedido pelo BOOT ou pelo site (ou `bench_min`, se for maior). A página tem *Mais 10 minutos* (máximo 60 no total) e *Terminar*; um toque no **BOOT** da placa também encerra. Acaba sozinho se a bateria chega ao nível crítico (e é recusado, com um evento no site, se já estiver nele). Depois a estação segue a rotina normal. O modo gasta bateria (rádio ligado): em campo, use-o só enquanto precisa.

**Portal Wi-Fi.** O botão *Configurar o Wi-Fi (portal)* da página encerra o modo e abre o portal `EstacaoMeteo-XXXX`.

**Limites.** O BOOT só é lido nos 6 s depois de ligar ou de um RESET: o GPIO9 não acorda o ESP32-C3 do deep sleep. Com a placa dormindo entre as leituras, use RESET + BOOT ou o pedido pelo site.

## Calibração pela porta serial

Ao ligar com o cabo no computador (boot a frio), o monitor serial espera 10 s por uma tecla (60 s se a placa ainda não está configurada):

- **`n`**: com a biruta apontada para o **norte**, mostra o número a digitar em *Ajuste do norte da biruta* no site. No modo calibração e teste não precisa digitar: o botão **Usar como norte** salva na placa e no site.

Se a direção girar ao contrário, troque `DIR_SIGN` para `-1` em [config.h](../firmware/src/config.h). Passo a passo completo em [calibracao.md](calibracao.md).

## Estrutura do código

| Arquivo | Função |
|---|---|
| [`main.cpp`](../firmware/src/main.cpp) | `setup()` e `loop()`: o que fazer ao acordar e a ordem das fases. |
| [`account.cpp`](../firmware/src/account.cpp) | Soma os tempos acordado, de Wi-Fi e de light sleep para a [contabilidade de energia](#contabilidade-de-energia-desde-a-08). |
| [`cycle.cpp`](../firmware/src/cycle.cpp) | Os ciclos (janela e contínuo), medição e lote de leituras. |
| [`power.cpp`](../firmware/src/power.cpp) | Sono (deep sleep, ou acordada com o cabo), nível de bateria com histerese, intervalo. |
| [`uplink.cpp`](../firmware/src/uplink.cpp) | Decide se é hora de enviar, abre o portal ou conecta, envia e confirma a configuração. |
| [`state.cpp`](../firmware/src/state.cpp) | O estado do ciclo na memória RTC (sobrevive ao deep sleep). |
| [`datalog.cpp`](../firmware/src/datalog.cpp) | Diário de leituras: número de sequência, lote na RTC, gravação na flash, ponto de envio. |
| [`datalog_core.h`](../firmware/src/datalog_core.h) | O anel de setores e o formato do registro (regra pura, testada no computador em `test/test_datalog`). |
| [`diag.cpp`](../firmware/src/diag.cpp) | Estado do ciclo para os comandos USB `diag` e `body`. |
| [`wind.cpp`](../firmware/src/wind.cpp) | Pulsos em light sleep, vento e rajada pelo tempo entre pulsos, direção por vetores unitários sem as amostras de calmaria, σθ, hora e direção da rajada, leitura do ambiente a cada minuto, chuva e sua intensidade. |
| [`windmath.h`](../firmware/src/windmath.h) | As contas dessas medidas sem Arduino (Yamartino, rajada por anel de pulsos, chuva por minuto, acumulador do ambiente), testadas em `test/test_windmath`. |
| [`clock.cpp`](../firmware/src/clock.cpp) | Acerto do relógio pela hora do servidor, deriva do oscilador e correção do tempo de sono. |
| [`sensors.cpp`](../firmware/src/sensors.cpp) | BME280, AHT20 + BMP280, AS5600, bateria, alimentação dos módulos, ângulo do norte pela serial. |
| [`env_math.h`](../firmware/src/env_math.h) | As contas do AHT20 e do BMP280 sem Arduino (calibração, compensação, CRC), testadas em `test/test_envmath` com o exemplo da folha de dados. |
| [`net.cpp`](../firmware/src/net.cpp) | Wi-Fi rápido, portal cativo, envio do lote em colunas, HTTPS validado com as raízes de `roots.h`. |
| [`auth.cpp`](../firmware/src/auth.cpp) | HMAC-SHA256 (mbedtls) dos pedidos e conferência da resposta do servidor. |
| [`ota.cpp`](../firmware/src/ota.cpp) | Atualização pelo ar com conferência de tamanho e SHA-256; prova da versão nova e volta automática. |
| [`guard.cpp`](../firmware/src/guard.cpp) | Vigia da acordada: dorme e tenta de novo se a acordada travar. |
| [`logic.h`](../firmware/src/logic.h) | Regras puras (pinos, bateria com histerese, intervalo, velocidade do vento, deriva do relógio e alinhamento à fronteira), testadas no computador. |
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

- **Em colunas.** Uma lista por medida em vez de um objeto por leitura: menos bytes, menos tempo de rádio. Desde a 0.8 é o único formato que a placa envia (o servidor ainda aceita os antigos). Detalhes em [api.md](api.md#formato-em-colunas-firmware-05).
- **Formato 3, com diário e confirmação (0.8+).** Cada leitura vai com número de sequência e hora UTC, e o servidor confirma até onde recebeu. Em [api.md](api.md#formato-3-diário-na-placa-e-confirmação-firmware-08).
- **Uma conexão por acordada.** O envio, a confirmação da configuração e a atualização reaproveitam a mesma conexão TLS: o aperto de mão, que é o trecho mais caro, acontece uma vez.
- **HTTPS validado.** O certificado do servidor é conferido com as raízes embutidas em [`roots.h`](../firmware/src/roots.h) (as que a Cloudflare usa; gere de novo com `python tools/make_roots.py cacert.pem`). Se a validação falhar, os envios seguem **assinados** (a chave nunca viaja e a resposta é conferida pela assinatura) e a estação registra o evento `tls`, que aparece no diagnóstico do site.
- **Direção e umidade ausentes.** Sem biruta a direção vai vazia (o site mostra "—"), em vez de repetir a última; sem resposta do BME280, temperatura, umidade e pressão vão vazias.
- **Sinal de vida espaçado (`idle_every`).** Uma estação sem sensor manda bateria e sinal a cada `idle_every` leituras, em vez de a cada leitura, para economizar bateria.

## Diagnóstico

Quando o motivo do reinício **não** é o acordar normal do deep sleep (queda de energia, travamento, watchdog), a estação guarda um evento `boot` com o motivo e um contador, e o manda no próximo envio. O site mostra em *Configurações → Diagnóstico e firmware*, junto com atualizações e modo calibração. Reinícios repetidos com a tensão caindo apontam para a bateria ou o regulador.

**Caixa-preta (desde a 0.6.4).** Os eventos acima ficam na memória RTC e se perdem ao tirar a estação da tomada. Por isso a placa também anota na flash, a cada vez que liga, o motivo do reinício, até onde chegou (ligou, mediu, tentou o Wi-Fi, conectou), por quanto tempo ficou ligada e as falhas de Wi-Fi e de envio. No primeiro envio que der certo, as sessões com problema vão ao site; com a placa num computador, elas também saem no monitor serial. Depois de uma queda de tensão, o Wi-Fi começa na potência baixa.

**Vigia da acordada (desde a 0.7.0).** Em campo ninguém aperta RESET. Se uma acordada passar do prazo (Wi-Fi que não volta, HTTPS preso, sensor segurando o I²C), um temporizador de alta prioridade põe a placa em deep sleep por 60 s. O lote na memória RTC fica, e o ciclo seguinte tenta de novo. O prazo é `240 s + janela do vento + 6 × wifi_timeout_s` (mais o intervalo no modo contínuo); o portal, o modo calibração e o OTA têm prazos próprios. Com o cabo num computador o vigia não dorme. O site mostra o fato no diagnóstico ("o vigia pôs a placa para dormir").

**Idade das leituras e eventos (desde a 0.6.5).** É contada pelo contador do RTC, que não salta quando o NTP acerta a hora. Antes, a primeira leitura e os eventos anotados logo depois de ligar chegavam ao site com dias de atraso.

## Medidas no padrão OMM (desde a 0.8)

As contas ficam em [`windmath.h`](../firmware/src/windmath.h), sem Arduino, com testes no computador.

- **Vento.** A média escalar sai do período entre pulsos. A **direção média** é a média de vetores unitários (cos, sen) das leituras da biruta, **sem as de calmaria** (vento instantâneo abaixo de 0,5 m/s, quando há anemômetro). O **σθ** (`dsd`) é o desvio-padrão da direção pelo método de Yamartino sobre as mesmas leituras. A **rajada** é a maior média de `gust_window_s` segundos que termina num pulso; guarda-se a hora em que ela terminou (`gat`, segundos desde o início do período) e a **direção** média das leituras dentro dessa janela (`gdir`). A biruta é lida 4 vezes por segundo em medições de até 30 s e 1 vez por segundo nas mais longas.
- **Temperatura e umidade (só no modo contínuo).** Dentro da medição de vento, o sensor de ambiente é lido **uma vez por minuto** (no meio de cada minuto): o ambiente é iniciado uma vez por período e depois só se dispara a medição (BME280 em modo forçado). A leitura gravada é a média do período; `tmin` e `tmax` são os extremos dos valores de 1 min. No modo janela (uma leitura por ciclo) `tmin` e `tmax` vão vazios. O ponto de orvalho não é calculado na placa (o servidor o tira da temperatura e da umidade).
- **Chuva.** Além do total, a placa guarda o maior número de basculadas dentro de um mesmo minuto (contadas pelo uptime, na RAM RTC, também durante o deep sleep). A intensidade (`rr`, mm/h) é esse máximo × `mm_per_tip` × 60. Funciona nos dois modos.
- **Completude (`n`).** Percentual do que se esperava e foi medido: a pior entre as leituras da biruta que responderam e as leituras de 1 min do ambiente (no modo janela, a leitura única).

### Relógio

- **Hora pelo servidor.** A resposta de cada envio assinado traz `now` (UTC); a placa soma metade do tempo do pedido e, se a diferença para o relógio dela passar de 1 s, acerta o relógio. O NTP continua no boot a frio (o certificado só valida com o relógio certo), mas só se a hora ainda não estiver certa.
- **Deriva do oscilador.** O oscilador RC interno adianta ou atrasa. A cada acerto com pelo menos 1 h desde o anterior a placa estima a deriva em ppm (limitada a ±5 %), mistura com a estimativa anterior e **corrige o tempo de sono** (`sleepFor`). Fica na RAM RTC e na NVS (no máximo uma gravação por dia).
- **Ciclos alinhados.** Com a hora certa, o próximo despertar mira o próximo múltiplo de `interval_min` em UTC (:00, :10, :20...) e, no modo contínuo, o período termina nessa fronteira (o primeiro pode sair mais curto). Sem hora, segue como antes. No modo contínuo o envio acontece entre períodos, então o vento deixa de ser medido por alguns segundos a cada ciclo (a diferença entre o intervalo e o período medido).
- **Carimbo.** Cada leitura leva `ts` em UTC (fim do período). Antes do primeiro acerto, `ts` = 0 mais o uptime e o número da energização; o primeiro acerto converte as pendentes da mesma energização.

## Diário de leituras (desde a 0.8)

Antes, as leituras esperavam o envio numa lista de 12 posições na memória RTC (cerca de 2 h a cada 10 min), que se perdia numa queda de tensão. Agora cada leitura recebe um **número de sequência** (`seq`) e vai para dois lugares:

1. o **lote na memória RTC** (até 32 leituras), que atravessa o deep sleep;
2. o **diário na flash**, na partição `spiffs` da tabela de partições padrão (1408 KB que o firmware não usava), tratada como memória bruta, sem sistema de arquivos. O lote é gravado nele a cada 32 leituras (~5 h a cada 10 min), antes de qualquer reinício pedido (OTA, mudança de modo, reinício pelo site ou pela USB) e a cada leitura enquanto a bateria está em economia. Uma queda de energia ou um reset não planejado perde as leituras que ainda estavam só na RTC e, por um [problema conhecido](pendencias-de-teste.md#problemas-conhecidos), o servidor pode descartar até ~31 das leituras seguintes.

O diário é um anel de setores de 4 KB; cada setor guarda 102 registros de 40 bytes com CRC e começa com um cabeçalho (marca, id do diário, primeiro `seq`). Cabem cerca de 35 900 leituras, **~250 dias a cada 10 min**. Quando enche, apaga o setor mais antigo. Cada setor é apagado uma vez por volta do anel (a cada ~250 dias), então o desgaste da flash é desprezível. Uma queda de energia no meio de uma gravação deixa um registro ou um setor inválido, que o CRC recusa; o resto continua legível.

**Confirmação.** A estação só considera enviada a leitura que o servidor confirmou (`ack`). O ponto "enviado até" fica na RTC e é regravado na memória NVS a cada 100 leituras confirmadas ou a cada 6 h. Depois de uma queda de energia a placa retoma desse ponto: no máximo 100 leituras vão em dobro, e o servidor as ignora pelo `seq`. Se a internet some por dias, o diário acumula e, quando ela volta, a placa esvazia o atraso em até 5 envios por conexão (se a bateria estiver normal ou carregando), com o ponteiro andando a cada confirmação.

**Hora.** Cada leitura leva a hora UTC se a placa já a sabia. As feitas antes do primeiro NTP de uma energização recebem a hora na hora do envio, pelo contador do RTC.

**Cuidados.**
- **Apagar toda a flash** (`esptool erase_flash`, ou a opção do site) zera o diário e muda o `log`: o servidor começa a contagem de novo e o que a placa tinha guardado e não enviou se perde. Avise isso antes de recomendar o apagamento total.
- Gravar só o aplicativo (`0x10000`) ou a imagem completa de fábrica (`0x0`) **não** mexe no diário (a imagem completa apaga Wi-Fi e chave, que ficam na NVS).
- Uma tabela de partições personalizada sem `spiffs` deixa o diário só na RTC (até 32 leituras, sem sobreviver a uma queda de energia). Nunca mude a tabela de partições: isso obrigaria a gravar a imagem completa e apagaria Wi-Fi e chave.
- Comando USB `diag`: mostra `unsent` (sem confirmação), `log_id`, `log_seq`, `log_ack`, `log_lo`. O comando `body` mostra o corpo do próximo envio (as mais antigas sem confirmação).

## Contabilidade de energia (desde a 0.8)

[`account.cpp`](../firmware/src/account.cpp) soma, na RAM RTC, o tempo acordado, com o Wi-Fi ligado e em light sleep, os despertos por pulso e por chuva e os envios e falhas desde o último envio bom. Tudo vai no envio (`en`, veja [api.md](api.md)) e o site mostra, no diagnóstico, os **mAh/dia** que esses tempos dão com as correntes de [`energy.ts`](../web/src/lib/energy.ts), ao lado da estimativa do modelo. Os tempos são reais; as correntes ainda são de folha de dados, então o número serve para comparar configurações (Wi-Fi mais longo que o previsto, falhas, recuo), e não como medida de amperímetro. Com a biruta num pino próprio, cada leitura de direção liga o chip por ~10 ms ([`sensors.cpp`](../firmware/src/sensors.cpp), `vaneSample`).

## Internet ruim (desde a 0.8)

- **Envio em blocos.** Cada conexão tem um orçamento de envios: até **10** com a bateria normal (ou carregando) e sinal acima de −75 dBm; **1** na economia, no crítico ou com sinal fraco. Com atraso de mais de 48 leituras e orçamento para esvaziá-lo, o primeiro envio leva só a **leitura mais nova** (o site fica ao vivo) e depois vêm blocos de até 48, do mais antigo para o mais novo. Com orçamento de 1, vai o bloco mais antigo. As regras estão em [`logic.h`](../firmware/src/logic.h) (`blockBudget`).
- **Recuo progressivo.** Depois de `k` falhas seguidas a placa **pula 2^(k−1) envios devidos** (1, 2, 4, 8...), no máximo o que cabe em 60 min, e continua medindo e guardando no diário. Um envio bom zera o recuo. O boot a frio, o pedido do site (USB) e a rajada urgente (no máximo uma vez por hora) furam o recuo. O portal Wi-Fi depois de falhas segue contando só as tentativas feitas. O envio informa `bk` (quantos envios foram pulados), e o site mostra "em recuo".
- **Falha rápida do Wi-Fi.** Se o driver informa que o roteador não está no ar (`WL_NO_SSID_AVAIL`) ou que recusou a conexão, a espera termina na hora, e a placa não repete a varredura nem tenta a potência baixa. Isso poupa a maior parte dos ~10 s de rádio de uma falha.
- **Atualização pelo ar com retomada.** O download usa `Range`: se a conexão cair, a placa continua do byte onde parou (até 6 tentativas, na mesma acordada). Só começa com sinal acima de −75 dBm, bateria normal ou carregando e pelo menos 3 envios bons seguidos. **Retomar numa acordada seguinte não existe** (a gravação em andamento se perde ao dormir); a tentativa recomeça do zero.
- **CSV do diário.** No modo calibração, o botão **Baixar CSV do diário** (rota `/diario.csv`, também `?desde=<seq>`) baixa o diário da flash, com a hora em UTC (ISO 8601). Serve quando a internet ficou fora por muito tempo e dá para ir até a estação com o celular.

## Atualização pelo ar (OTA)

Gere o binário (`pio run`, arquivo `firmware/.pio/build/esp32c3/firmware.bin`), mude `FW_VERSION` em [config.h](../firmware/src/config.h) **antes** de compilar e publique em *Administração → Firmware* e atribua a versão às estações (a página da estação mostra só a situação, em *Configurações → Diagnóstico e firmware*). A estação:

1. envia as leituras; só se der certo, olha se há firmware publicado com versão **diferente** da dela;
2. adia se a bateria estiver baixa e desiste da versão depois de 3 falhas;
3. baixa, confere tamanho e SHA-256 e só então grava e reinicia.

**Volta automática (desde a 0.7.0).** A versão nova fica *em prova* até o primeiro envio que der certo. Em prova, 3 reinícios por falha (pânico, watchdog ou o vigia) ou 6 envios falhos com o Wi-Fi conectado fazem a placa voltar à versão anterior, que continua gravada na outra partição. A versão que falhou fica recusada até você publicar outra, e o diagnóstico mostra "a versão nova falhou na prova". Não cobre um firmware que trava antes do `setup()` nem um que envia mas mede errado: teste antes numa estação de bancada. A volta só existe a partir de uma versão instalada pela 0.7.0 ou mais nova. Em HTTP assinado, a oferta de atualização vem numa resposta assinada, então ninguém na rede consegue empurrar um firmware falso.

## Envio por HTTP assinado

Se o endereço do site no portal começar com `http://`, a estação não manda a chave: assina cada pedido com HMAC-SHA256 (veja [api.md](api.md#estação-por-http-assinado)) e confere a assinatura da resposta antes de aplicar configuração ou firmware. Precisa do **ID da estação** no portal. Gasta menos energia que o TLS, mas o conteúdo das leituras fica legível na rede. Não vale para dados sensíveis.

**Sem mexer no portal (desde a 0.8.0).** Em *Configurações → Medição, envio e energia*, a opção **Enviar por HTTP assinado, sem TLS** (`http_plain`, desligada por padrão) troca o `https://` do endereço por `http://` só nos envios e na atualização do firmware. Funciona só com a estação já vinculada (com ID). Se o servidor ou o domínio redirecionar o HTTP para HTTPS (a opção "Sempre usar HTTPS" do Cloudflare), a placa percebe o redirecionamento, volta ao HTTPS e não tenta de novo até faltar energia. O endereço `workers.dev` aceita HTTP sem redirecionar. Estimativa: 0,5 a 1 s a menos de Wi-Fi por envio; meça no seu local.

## Segurança

- O HTTPS **valida o certificado** com as raízes de [`roots.h`](../firmware/src/roots.h). Se a validação falhar, os envios seguem assinados (a chave não viaja) e a estação registra o evento `tls`. O pareamento por código não tem esse plano B: ele exige certificado válido, porque a chave volta na resposta. O download do OTA não valida o certificado, mas a imagem só é gravada se o SHA-256 bater com o que veio na resposta assinada do envio.
- A chave do dispositivo só autoriza **enviar leituras**. Não dá acesso à configuração nem às outras estações.
- A senha do Wi-Fi e a chave ficam na flash, sem criptografia.

## Limites conhecidos

- **Validação em hardware parcial.** O que foi e o que não foi testado na placa está em [pendencias-de-teste.md](pendencias-de-teste.md); o light sleep com wake por GPIO, o deep sleep em campo e as funções da 0.7.0 ainda não.
- **Espaço para OTA.** O aplicativo ocupa ~91 % da partição de 1,25 MB. Para crescer bem mais, uma placa nova precisaria de outra tabela de partições (gravação completa em `0x0`; não dá para mudar pelo ar). Por isso o firmware segue no core Arduino 2.x (`espressif32@6.9.0`). O core 3.x (ESP-IDF 5) gera um aplicativo maior, que não cabe nessa partição; adotá-lo exige uma tabela nova (por exemplo `min_spiffs.csv`, com 1,875 MB por aplicativo) e regravar cada placa instalada pela USB com a imagem completa. Essa gravação apaga Wi-Fi, chave e calibração, e a estação precisa ser configurada de novo.
- O wake por GPIO no light sleep é por **nível**, então cada pulso acorda duas vezes (descida e subida). Em ventos muito fortes o consumo sobe.
- Antes do primeiro acerto de uma energização a placa não sabe a hora; as leituras desse trecho são datadas quando ele acontece. Queda de energia ou reset não planejado: veja os [problemas conhecidos](pendencias-de-teste.md#problemas-conhecidos).
