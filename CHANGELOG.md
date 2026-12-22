# Mudanças

O formato segue o [Keep a Changelog](https://keepachangelog.com/pt-BR/1.1.0/). As versões do firmware seguem o [SemVer](https://semver.org/lang/pt-BR/).

## Esquema elétrico, manuais e textos do site (2026-12-21)

Publicado em https://estacao-meteo.rudsomlima.workers.dev (versão do Worker `d5844964`), sem migração do D1. O firmware não mudou.

### Novo

- Esquema elétrico do circuito em [`docs/img/esquema.svg`](docs/img/esquema.svg), gerado por `pcb/gerar_esquema.py`, que confere o desenho contra as ligações da placa impressa.
- Manuais: [problemas conhecidos](docs/pendencias-de-teste.md#problemas-conhecidos) (leituras descartadas depois de um reset; gravação só do aplicativo em placa atualizada pelo ar; configuração antiga marcada como aplicada).

### Mudou

- Manuais, diagramas e capturas de tela atualizados para o diário na flash, o padrão OMM, os pinos opcionais, os menus atuais e o consumo revisto.
- Site: "modo bancada" passa a "modo calibração e teste" em todas as telas; "veleta" e "bússola" passam a "biruta".
- `docs/tools/capture_screens.mjs` usa um banco de exemplo separado e uma placa simulada para as telas do assistente.

## Firmware 0.9.0, API e site (2026-12-21, chave do divisor e placa impressa)

Publicado em https://estacao-meteo.rudsomlima.workers.dev (versão do Worker `bff6a58a`). Não há migração do D1.

### Novo

- Placa de circuito impresso em [`pcb/`](pcb/README.md): 80 × 60 mm, duas camadas, ESP32-C3 SuperMini em soquete, regulador RT9080, proteção contra bateria invertida, conectores XH para os quatro sensores, jumpers de alimentação, Gerbers prontos para a fábrica, lista de peças e gabarito 1:1. **Ainda não fabricada nem montada.**
- Firmware, API e site: campo `pin_vbat_en` ("Chave do divisor da bateria", opcional). O GPIO liga o divisor por MOSFET só na hora de medir, e o divisor passa a usar resistores comuns de 10 kΩ. Circuito e peças de sucata em [`docs/hardware.md`](docs/hardware.md#divisor-da-bateria).
- Firmware: no modo de teste, os módulos I²C, a biruta e o divisor ficam ligados o tempo todo.

### Mudou

- Removido o suporte ao barômetro MS5611. `env_sensor` aceita só 0 (nenhum) e 1 (BME280); estações configuradas com outro valor passam a usar o BME280.

### Corrigido

- O desenho da pinagem do SuperMini (`docs/img/pinagem.svg`) estava espelhado. Quem ligou fios seguindo o desenho deve conferir pela serigrafia da placa.

## Firmware 0.8.0 e API (2026-12-20, diário na flash e envio com confirmação)

Publicado em https://estacao-meteo.rudsomlima.workers.dev (versão do Worker `ff021bbc`), com a migração 0007 aplicada ao D1.

### Novo

- Firmware: diário de leituras na partição `spiffs` da flash (sem hardware novo). Cabe ~250 dias a cada 10 min; o lote da memória RTC passa de 12 para 32 leituras e é gravado na flash a cada 32, antes de reiniciar e com a bateria em economia.
- Firmware: cada leitura tem número de sequência e hora UTC. O servidor confirma o que recebeu (`ack`), e a placa só descarta o que foi confirmado; depois de uma queda de energia ou de dias sem internet, reenvia o atraso em blocos de até 48 leituras, até 5 envios por conexão.
- API: formato de envio 3 (`v: 3`, em `docs/api.md`): `log`, `lo`, `seq`, `ts` e as colunas do padrão OMM (`tmin`, `tmax`, `dsd`, `gdir`, `gat`, `rr`, `n`), até 100 leituras por envio. A resposta traz `log` e `ack`. O servidor ignora um `seq` já recebido, então reenviar não conta a chuva em dobro. Leituras com hora UTC valem até a retenção (400 dias), não só 7 dias.
- API: migração `0007_diario_e_formato_3.sql` (colunas em `readings` e em `stations`, índice único `(station_id, log_id, seq)`). Rode antes de publicar o firmware 0.8.
- Firmware: medidas do padrão OMM. Direção média por vetores unitários sem as leituras de calmaria, σθ de Yamartino, hora e direção da rajada, temperatura e umidade lidas a cada minuto no modo contínuo (média, mínima e máxima do período), intensidade máxima da chuva em 1 min e completude do período. Contas em `src/windmath.h`.
- Firmware: relógio. O servidor devolve `now` em cada resposta e a placa acerta o relógio por ela; a deriva do oscilador é estimada e corrige o tempo de sono; os ciclos acordam alinhados à fronteira do intervalo em UTC (:00, :10, :20...).
- Firmware: internet ruim. Orçamento de blocos por conexão (até 10 com bateria normal e sinal bom; 1 caso contrário), primeiro envio só com a leitura mais nova quando há muito atraso, recuo progressivo depois de falhas seguidas (1, 2, 4... envios pulados, até 60 min) e falha rápida do Wi-Fi quando o roteador não está no ar.
- Firmware: atualização pelo ar retoma o download com `Range` se a conexão cair, e só começa com sinal bom, bateria normal e 3 envios bons seguidos.
- Firmware: o modo calibração baixa o diário em CSV (`/diario.csv`).
- API e site: o envio informa `bk`; a estação mostra "em recuo" e "dados atrasados chegando", e o alerta de offline espera 90 min enquanto ela está em recuo. `GET /api/ota/firmware.bin` aceita `Range`. Coluna nova `stations.sync` (na migração 0007).
- Firmware, API e site: campo novo `pin_vane_pwr` (VCC só do AS5600, opcional, 255 = não usado). O firmware liga a biruta por ~10 ms a cada leitura de direção, e o modelo de energia estima 1,5 mA → ~0,07 mA no modo contínuo. Fiação em `docs/hardware.md`; sem MOSFET.
- Firmware, API e site: campo `http_plain` (desligado por padrão). Com a estação vinculada, envia e baixa o firmware por HTTP assinado, sem TLS; se houver redirecionamento para HTTPS, volta ao HTTPS.
- Padrão OMM por omissão: `continuous_wind` passa a 1 nas estações novas; seletor "Padrão OMM / Econômico" em Configurações.
- API: leituras marcadas como suspeitas em `readings.qc` (saltos e incoerências); resumo por hora com `expected`, `qc_s`, rajada com direção e hora, intensidade máxima de chuva e umidade mínima; `GET /daily` com média das médias horárias, horas válidas e `complete`; ficha do local (`site`, coluna `stations.meta`).
- Site: tabela "Resumo diário" em Análises, ficha do local em Configurações, pressão ao nível do mar com a temperatura de 12 h atrás, sensação por índice de calor ou vento frio, CSV em ISO 8601 UTC com as colunas do padrão OMM e `qc`.
- Firmware, API e site: contabilidade de energia. O envio traz `en` (tempos acordada, Wi-Fi, light sleep, despertos, envios e falhas), a API guarda em `energy_log` (60 dias) e o diagnóstico da estação mostra os mAh/dia pelos tempos ao lado da estimativa.
- Teste: `pio test -e native` ganha `test_datalog` (formato do registro e do anel), e a API ganha `test/diary.test.ts`.

### Mudou

- API: a resposta do envio anuncia `"fmt": 3` e traz `"now"` (hora do servidor). O servidor ainda aceita os formatos 2 e de objetos, mas o firmware 0.8 só envia no formato 3 (o envio em formato antigo e o `fmt` do comando USB `body` saíram do firmware).
- Firmware: o uso da flash do aplicativo sobe para 90,9 %. A janela de vento do modo contínuo termina na fronteira do intervalo, e o modo janela dorme até a próxima fronteira, em vez de contar o intervalo desde o início do ciclo.

### Atenção

- Apagar toda a flash da placa agora também apaga o diário (ver `docs/firmware.md`). Gravar o aplicativo (`0x10000`) ou a imagem completa de fábrica (`0x0`) não mexe nele.

## Firmware, API e site (2026-12-20, calibração guiada)

### Novo

- Firmware: o modo calibração tem um assistente do anemômetro. Mede 20 s, pede o valor do anemômetro portátil (m/s, km/h, nós ou mph), aceita vários pontos (também com ventilador) e calcula o fator e o vento de partida. O resultado é salvo na placa e no site.
- API: evento `wind_cal` (`k`, `offset`) atualiza `k_wind` e `wind_offset` da estação, dentro dos limites.

### Mudou

- Firmware: o norte da biruta se calibra num toque só (**Calibrar o norte agora**): a placa lê e já salva.

## Firmware e site (2026-12-18, modo calibração pelo cabo)

### Novo

- Firmware: comando USB `bench`, que abre o modo calibração na hora e responde com o endereço da página.
- Site: botão **Modo calibração e teste agora** no assistente da placa. Abre a página da placa numa aba nova sozinho.

### Mudou

- Firmware: com o cabo no computador, o toque no BOOT abre a calibração direto, sem esperar a janela da USB, a medição e o primeiro envio.
- Firmware: o modo calibração liga todos os sensores, mesmo os desligados na configuração (anemômetro e sensor de ambiente).

## Site (2026-12-18, segunda rodada)

### Novo

- Preferência **Início do dia**: meia-noite ou 12 UTC, como o INMET soma a chuva diária.

### Mudou

- O arquivo principal do site caiu de 176 kB para 133 kB comprimido, e o MapLibre ficou em arquivo próprio.
- As animações de entrada passam a ser CSS e respeitam o movimento reduzido.
- O lint fica sem avisos, e o CI falha com qualquer aviso novo.

## Firmware 0.7.0, API e site (2026-12-18)

### Novo

- Firmware: vigia da acordada. Se um ciclo travar sem USB, a placa dorme 60 s e volta registrando o evento `vigia`.
- Firmware: volta automática do OTA. Depois de 3 reinícios com falha ou 6 envios sem sucesso, a placa volta à versão anterior e recusa a versão ruim.
- Calibração por offset de temperatura, umidade e pressão, configurável no painel.
- API: controle de qualidade. Uma leitura fora da faixa física vira nula e gera o evento `qc`.
- API: um reenvio com os mesmos valores em até 20 s não duplica a leitura.
- Site: pressão ao nível do mar e tendência de 3 h pelas faixas do Met Office.
- Testes automáticos: 12 nativos no firmware, 28 na API e 19 no site, e `tools/check_contract.py`.

### Mudou

- Padrões da configuração iguais ao hardware do projeto: 0,64 mm por basculada, k do vento 1,4 e contagem nas duas bordas do pluviômetro.
- Calmaria abaixo de 0,5 m/s (OMM) na rosa dos ventos.
- A limpeza de dados antigos roda uma vez por dia no cron.
- Os campos de sensores e pinos só podem ser alterados por administrador.
- O texto secundário foi clareado para atingir contraste AA.
- O site e a API enviam cabeçalhos de segurança.
- CI: Node 24, testes do site, da API e do firmware, e imagens do firmware como artefato.
