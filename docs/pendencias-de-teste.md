# Pendências de teste

O que foi e o que **não** foi verificado na reorganização da programação de placa (esquema único, firmware dividido, assistente da placa). Atualizado em 2026-10-24. Teste feito numa ESP32-C3 real (estação `praia`, USB, servidor de desenvolvimento local). O que não está na coluna "Testado" não foi exercitado.

## Problemas conhecidos

Achados em 2026-12-21 (o primeiro foi visto também na placa: depois de um reinício ela voltou a enviar, e o servidor não guardou as leituras novas) e **ainda não corrigidos**.

1. **Leituras descartadas depois de um reset ou queda de energia.** O diário retoma o número de sequência (`seq`) pela última leitura gravada na flash, mas as que estavam só na memória RTC (até 31) podem já ter sido confirmadas pelo servidor. As leituras novas reutilizam esses números, e o servidor as ignora como repetidas. Além de perder as que ainda não tinham sido enviadas, perde-se até ~31 leituras depois do reinício. Os reinícios pedidos (atualização, site, USB, mudança de pinos) gravam o diário antes e não são afetados. Onde mexer: [`datalog.cpp`](../firmware/src/datalog.cpp) (`logInit`).
2. **Gravar só o aplicativo pode não ter efeito.** Depois de uma atualização pelo ar a placa roda a segunda partição, e o botão **Atualizar o firmware** grava na primeira. Contorno em [firmware.md](firmware.md#gravar-só-o-aplicativo-em-placa-atualizada-pelo-ar).
3. **Configuração "aplicada" que a placa não tem.** A placa só baixa a configuração quando o número da versão dela difere do servidor, e configurar a rede pela USB não zera esse número. Se ela veio de outra estação ou servidor com o mesmo número, fica com os valores antigos e o site mostra **aplicada**. Visto numa placa (versão 18 nos dois lados, `send_every` 12 na placa e 1 no site). Contorno: salve qualquer mudança nas configurações da estação, o que sobe a versão. Confira com o comando USB `diag`.

## Testado na placa

| O quê | Como |
|---|---|
| Firmware dividido (`cycle`, `power`, `uplink`, `state`, `diag`) | `firmware/tools/hwtest/checks.py`: 8/8 |
| Limites do esquema único presos no firmware | Valores fora da faixa viraram os limites; configuração original restaurada |
| Economia de bateria, histerese de 0,05 V, "carregando" | Bateria simulada (`simvbat`) |
| Configuração entregue pelo servidor e confirmada | Alteração pela API; a placa baixou e confirmou (`cfg_applied`) |
| Reinício pedido pelo servidor | Pedido, entregue e confirmado pela placa |
| OTA de ponta a ponta | Versão 0.5.3 publicada, atribuída e instalada; depois removida e a placa voltou à 0.5.2 |
| Assistente: placa nova | Estação, rede e senha pelo navegador; a placa passou a enviar |
| Assistente: Wi-Fi e servidor | Corrigiu a conexão da placa |
| Assistente: Atualizar o firmware | Só o aplicativo (`0x10000`): 0.5.0 → 0.5.2, com Wi-Fi, chave e vínculo preservados |

## Ainda não testado

1. **Assistente: Sensores e pinos.** Salvar no servidor e aplicar pelo cabo. Mudar um pino reinicia a placa: teste primeiro com os toggles (por exemplo, desligar o pluviômetro) e confira a página da estação e o `diag` da placa.
2. **Placa em campo, sem cabo.** Bateria ou painel solar, deep sleep entre ciclos, lote de leituras na memória RTC, portal Wi-Fi por BOOT e consumo real. Os testes acima ficaram o tempo todo com o cabo, sem deep sleep.
3. **Imagem completa (`0x0`) no navegador.** O fluxo "Gravar o firmware agora" para placa em branco com o assistente. Sabe-se que a imagem apaga Wi-Fi, chave e configuração (foi o que se viu quando ela era usada para atualizar).
4. **Placa recuperada pelo estado "não respondeu"** (RESET e nova procura) com a gravação feita pelo assistente.
5. **Usuário comum e dono não administrador.** O assistente é só do administrador; conferir que nada aparece nem abre a porta USB para os outros, e que a página da estação não permite mais editar sensores e pinos.
6. **Publicação.** O comportamento do assistente com o site em `https://` na Cloudflare (a gravação e a configuração foram testadas só em `localhost` com a API na rede local).
7. **CI.** Em 2026-12-16 o job do site falhava no `npm ci` (lockfile gerado pelo npm 11); o lockfile foi refeito com o npm 10, como o do CI. Confira a execução no GitHub depois do push.
8. **Smoke da API** (`worker/scripts/smoke.mjs`): rodado em 2026-12-16 com banco local novo, tudo certo. Ele achou que configurações antigas sem `has_wind`/`has_vane`/`has_rain` apagavam vento, direção e chuva das leituras; o servidor agora completa os campos ausentes com o padrão.

## Troca para AS5600 e DRV5032 (firmware 0.6.0)

Compilado, mas **nada testado em hardware**:

- Imprimir o gabarito do 608 e depois as peças; conferir o encaixe da placa AS5600 e dos suportes do DRV5032.
- Assento do 608 com teto em cone de 45° (00, 03 e 06): conferir que o rolamento para na altura certa, apoiado no chanfro, e que a pista interna gira sem raspar. No fatiamento da A1 não sobrou parede no ar; falta a peça impressa.
- Gerar as peças a partir de um `.3mf` recém-baixado do MakerWorld (só foi testado com o do autor do projeto).
- AS5600: resposta em 0x36, estado do ímã, ângulo em 360° e sentido.
- AS5600 em LPM3: corrente real com o ESP32 em deep sleep.
- DRV5032 com 3 ímãs em arco: 1 pulso por volta, sem extras, a partir de qual rotação começa a perder.
- Pluviômetro: 20 basculadas contadas como 20, com **Contar as duas viradas** ligado.
- Fator do anemômetro contra uma referência.

## Alimentação I²C pelo GPIO, I²C a 400 kHz e biruta numa transação (2026-12-16)

Compilado; os testes da API passam; **nada testado em hardware**:

- [ ] Com `pin_i2c_pwr` em *Não usado*: tudo como antes (BME280, AS5600 e pinos).
- [ ] Com o VCC dos módulos no GPIO10 e `pin_i2c_pwr` = 10: BME280 e AS5600 respondem logo depois do boot e de cada deep sleep; corrente em deep sleep sem o 1,5 mA do AS5600.
- [ ] Sem alimentação parasita: com o pino em nível baixo, medir a tensão no VCC dos módulos (deve ficar perto de 0 V).
- [ ] I²C a 400 kHz com o cabo real da biruta: nenhuma leitura perdida numa hora de bancada.
- [ ] Biruta lida em uma transação: ângulo e estado do ímã iguais aos de antes.
- [ ] Chuva lida pelo registrador na interrupção: 20 basculadas contadas como 20.
- [ ] Assistente: opção *Não usado* em **Alimentação I²C** e validação de pino repetido.

## Lista para a primeira montagem

Na ordem, anotando o resultado na seção acima de cada item:

1. Imprimir o gabarito do 608 e só depois as peças.
2. Bancada no cabo USB: BME280 e AS5600 respondem; `ima ok` na biruta; ângulo cresce no sentido horário.
3. 20 voltas do rotor à mão contam 20 pulsos; 20 basculadas contam 20.
4. Placa fora do cabo: deep sleep, corrente medida, primeiro lote chegando ao site.
5. Dias no campo: vento comparado a uma referência e `k_wind` ajustado.

## Pluviômetro Rain Gauge e copos Ø50

- [ ] Imprimir a báscula com a pausa do ímã e conferir se ela vira livre no filamento.
- [ ] Espaçador 09 no rebaixo: 20 basculadas contadas como 20, acordado e em deep sleep, com a báscula parada de cada lado.
- [ ] Firmware: a placa não fica acordando sozinha com o ímã parado sobre o sensor (conferir o consumo ou o log).
- [ ] Copos Ø50 de parede fina (07): imprimem sem suporte na Bambu Lab com as configurações do guia; os três com o mesmo peso; o rotor parte com cerca de 1 m/s com o rolamento sem graxa, não vibra e as hastes aguentam; 20 voltas dadas à mão contam 20.
- [ ] Placas de `placas_bambu.py` abrem no Bambu Studio na posição certa.
- [ ] Vento pelo tempo entre pulsos: com o rotor girado à mão em ritmo constante, média e rajada iguais; a rajada sobe quando se acelera o rotor no meio da janela.
- [ ] Direção: vazia ("—") com vento abaixo de 0,5 m/s; com vento, igual à de antes. O log mostra a estabilidade (perto de 1 com a biruta firme).
- [ ] `wind_offset`: o site salva e a placa aplica (aparece no `diag`).

## Cilindros baixos, trava do AS5600 e copos novos (2026-12-17)

Conferido só no computador.

- [ ] Clipe da placa AS5600: sai solto da impressão, estala ao entrar, segura ao desplugar o conector e não quebra depois de várias trocas.
- [ ] Medidas da placa (23 × 23 × 1,6 mm) e altura do conector (até 8,6 mm) batem com a placa usada.
- [ ] Ganho do AS5600 com o ímã a 1 mm do rolamento.
- [ ] Sensor do anemômetro e seu conector cabem no cilindro fixo.
- [ ] Copos giram sem raspar na base; hastes de 2,2 mm não vibram nem empenam ao sol.
- [ ] A saia mais curta protege da chuva o cabeçote e o cilindro fixo.

## Revisão geral: firmware 0.7.0, API e site (2026-12-18)

Testado no computador: testes de unidade da API (28), do site (19) e do firmware (12, `pio test -e native`), o smoke da API (167 checagens, banco novo), a checagem de contrato do esquema, a compilação do firmware e a página da estação no navegador (modo demonstração). **Nada testado na placa.**

- [ ] Vigia: com o Wi-Fi desligado no meio do envio (ou o roteador sem internet), a placa dorme depois do prazo e volta no ciclo seguinte; o diagnóstico mostra "o vigia pôs a placa para dormir"; o lote não se perde.
- [ ] Vigia não dispara em acordadas normais (bateria fraca, Wi-Fi lento) nem com o cabo plugado.
- [ ] OTA em prova: atualizar 0.7.0 → 0.7.1 e ver a versão confirmada no primeiro envio (`OTA: versao ... confirmada` no log).
- [ ] Volta automática: publicar uma versão que trava logo no `setup()` (por exemplo, `abort()` depois de `otaBootCheck()`), ver a placa voltar à anterior depois de 3 reinícios e o evento "falhou na prova"; a mesma versão oferecida de novo fica recusada.
- [ ] Correções de temperatura, umidade e pressão: salvar no site, a placa aplica (comando USB `diag`) e a leitura muda pelo valor.
- [ ] Reenvio: derrubar o Wi-Fi logo depois do POST (resposta perdida) e conferir que a leitura não aparece duplicada e a chuva não dobra.
- [ ] Controle de qualidade: um sensor desconectado no meio de uma leitura não para os envios; o evento `qc` aparece no diagnóstico.
- [ ] Cabeçalhos de `web/public/_headers` no site publicado (login com Google, mapa, assistente da placa e localização continuam funcionando).
- [ ] Estação nova criada depois da 0.7.0 vem com 0,64 mm por basculada, as duas viradas ligadas e `k_wind` 1,4.

## Diário na flash e formato 3: firmware 0.8.0 (2026-12-20)

Testado no computador: o núcleo do diário (`pio test -e native`, 12 casos: registro, CRC, anel que dá a volta, queda no meio de um registro e de um cabeçalho, partição com lixo), a compilação do firmware, os testes da API (47) e o smoke da API (186 checagens, banco novo; só falha a checagem do evento `tls`, que já falhava antes desta mudança). **Nada testado na placa.**

- [ ] Gravação na partição `spiffs` pela `esp_partition_*`: o diário abre, grava 32 leituras, e o `diag` mostra `log_seq` e `log_ack` andando (o que o simulador não prova: apagar setor e gravar na flash de verdade).
- [ ] Reiniciar a placa no meio (tirar da tomada com 10 leituras só na RTC, e depois com o lote já gravado): ao religar, `diag` mostra o `log_seq` certo e o servidor não duplica nem perde nada além do que estava só na RTC.
- [ ] Internet cortada por horas: as leituras acumulam, e ao voltar a placa esvazia o atraso em blocos (`POST 200 (48 leituras...)` no log) e o `ack` chega ao `log_seq`.
- [ ] Tirar a energia e religar depois de enviar: a placa retoma do último `ack` salvo na NVS e o servidor responde com `duplicates`.
- [ ] Apagar a flash inteira: o `log_id` muda, o servidor recomeça a contagem, e nada trava.
- [ ] Tempo de abrir o diário (varredura dos 352 cabeçalhos) e de um envio de 48 leituras: conferir o efeito na acordada e no vigia (`guardBudgetS`).
- [ ] Hora das leituras feitas antes do primeiro NTP: ligar sem Wi-Fi, esperar 3 leituras, ligar o Wi-Fi e conferir no site que os horários batem com os de verdade (conversão pelo uptime).
- [ ] Flash do aplicativo em 90,5 % (era 88,7 %): conferir a margem antes de acrescentar mais recursos (candidato: subir para o core 3.x).
- [ ] Atualizar uma placa 0.7.0 para a 0.8.0 pelo ar: o lote da RTC se perde no reinício (a 0.7.0 não grava o diário), e a 0.8.0 começa o diário do zero.

## Medidas do padrão OMM e relógio: firmware 0.8.0 (2026-12-20, sessão 2)

Testado no computador: as contas (`pio test -e native`, `test_windmath`, 20 casos: rajada constante, isolada e com aceleração, Yamartino, média atravessando o norte, direção da rajada, chuva por minuto, acumulador do ambiente, completude, deriva, sono corrigido, alinhamento à fronteira) e a compilação. Na placa de bancada (ESP32-C3 sem sensores, na USB): o firmware 0.8.0 inicia, `checks.py` passa (8 de 8), mede, envia e o `diag` mostra o diário. **Sensores, vento, chuva e relógio reais não foram testados.**

- [ ] Vento com anemômetro e biruta: direção média, `dsd` (deve ser pequeno com vento firme de uma direção) e `gdir`/`gat` da rajada (conferir que a direção da rajada bate com a da biruta naquele instante). Girar a biruta devagar numa calmaria e conferir que a direção não é informada.
- [ ] Biruta lida a 1 Hz nas medições longas (modo contínuo, 10 min): a direção da rajada sai de ~3 leituras. Se ficar ruidosa, pesar subir para 4 Hz (custo: o AS5600 já fica ligado o tempo todo nesse modo).
- [ ] Temperatura e umidade a cada minuto (modo contínuo): `tmin`/`tmax` aparecem no site/CSV; medir o consumo extra (a estimativa é < 5 µA de média) e conferir que a leitura forçada não esquenta o BME280.- [ ] Chuva: derramar água em 1 min e conferir `rr` = basculadas × `mm_per_tip` × 60; conferir que chuva durante o deep sleep (modo janela) também entra (o contador de minutos usa o uptime da RTC dentro da interrupção).
- [ ] Relógio pelo servidor: com o servidor local ou o publicado depois de aplicar a migração, ver `relogio acertado pelo servidor` no log e que um relógio errado de propósito (desligar o NTP) volta a UTC no primeiro envio.
- [ ] Deriva: deixar 24 h; o log mostra `deriva do relogio: N ppm`; conferir que o ciclo acorda dentro de 1-2 s da fronteira (:00, :10) depois de algumas horas. O servidor só dá a hora em segundos inteiros: a estimativa precisa de pelo menos 1 h entre dois acertos.
- [ ] Modo contínuo alinhado: o primeiro período depois de ligar sai mais curto (até a próxima fronteira) e o `n` não o marca como incompleto; conferir no site que isso não vira estranheza no gráfico.
- [ ] Modo janela alinhado: o despertar cai na fronteira; com a chuva acordando o chip no meio, o ciclo não deve se deslocar (`rtcNextDue`).
- [ ] Placa de bancada com 0 pulsos (sem anemômetro): a direção da biruta continua sendo informada (sem filtro de calmaria quando não há anemômetro).

## Internet ruim: firmware 0.8.0 (2026-12-20, sessão 3)

Testado no computador: orçamento de blocos e recuo (`test_logic`), API (Range `206`, `bk`/`sync` no smoke) e o site. Na placa de bancada só se viu o envio normal. **O CSV, o recuo e a retomada do OTA não foram exercitados na placa.**

- [ ] Cortar a internet do roteador (Wi-Fi no ar, sem saída): o log mostra `recuo: envio adiado`, o intervalo entre tentativas cresce (1, 2, 4... ciclos) até ~60 min, e o diário acumula; ao voltar, o primeiro envio tem 1 leitura (a mais nova) e depois vêm os blocos de 48 até o `ack` alcançar o `log_seq`.
- [ ] Desligar o roteador (sem Wi-Fi): a falha termina em poucos segundos (`wifi: ... NO_AP`), sem a segunda varredura nem a tentativa de potência baixa. Medir o tempo e o consumo de uma falha antes e depois.
- [ ] Sinal fraco (RSSI abaixo de −75): conferir que só o primeiro bloco é enviado por conexão e que o atraso diminui devagar, sem travar. Com a bateria em economia, idem.
- [ ] A rajada urgente fura o recuo (no máximo 1 vez por hora) e um pedido do site pela USB também.
- [ ] OTA com a conexão caindo no meio (desligar o roteador a 50 % do download): o log mostra `retomando` e o arquivo termina com o SHA-256 certo. O servidor publicado precisa estar atualizado (o `Range` é novo).
- [ ] OTA recusada: com RSSI fraco, bateria em economia ou menos de 3 envios bons, o log diz `OTA adiada`. Atenção: depois de ligar a placa, a primeira atualização só ocorre depois de 3 envios bons.
- [ ] CSV: abrir o modo calibração (um toque no BOOT), baixar `/diario.csv` no celular com milhares de leituras e conferir tamanho, a hora em UTC e a continuidade do `seq`; `?desde=<seq>` e uma partição vazia.
- [ ] Site: "em recuo" aparece só enquanto `bk` > 0 e some no primeiro envio bom; o alerta de offline não dispara em recuo.
- [ ] **Servidor antigo.** Uma placa 0.8 ligada a um servidor sem a migração 0007 e o código novo não recebe `ack`: o atraso nunca esvazia e cada ciclo reenvia as mesmas leituras. Publique o servidor antes de usar a placa em campo.

## Consumo: firmware 0.8.0 (2026-12-20, sessão 4)

Testado no computador: `pinsValid` com o pino novo, o modelo de energia, a validação e a soma de `en` na API, o smoke (`en` guardado e lido) e a compilação. **Nada disto foi exercitado com um AS5600 real nem com medidor de corrente.**

- [ ] Biruta com `pin_vane_pwr`: ligar o VCC do AS5600 num GPIO livre e conferir que a direção bate com a da biruta parada em 4 posições (compare com o modo sempre ligado).
- [ ] **Tempo de partida** do AS5600 (`VANE_START_MS` = 10 ms): reduzir até a leitura falhar e ficar 2 ms acima. Conferir no log que a segunda tentativa quase nunca é necessária.
- [ ] **Corrente de fuga** com a biruta desligada (SDA e SCL com os pull-ups dos outros módulos): multímetro de µA em série com o 3V3; deve sobrar < 10 µA. Se vazar mais, ver `docs/hardware.md`.
- [ ] Consumo do modo contínuo: antes (~1,9 mA) e depois (~0,45 mA esperado) com PPK2 ou INA219; comparar com o número do site em *Diagnóstico*.
- [ ] Os tempos de `en`: conferir com o PPK2 que a soma de acordada + light sleep + deep sleep fecha o período, e que o Wi-Fi medido (`w`) bate com o do medidor. Ajustar as correntes de `HW` em `energy.ts` com as medidas.
- [ ] Anemômetro com a biruta sendo ligada e desligada: o `delay` de 10 ms por leitura (1 por segundo no contínuo; 4 nas medições curtas) não deve perder pulsos do anemômetro. Girar o rotor a ~10 m/s e comparar a contagem com e sem `pin_vane_pwr`.
- [ ] O pino da biruta fica em nível baixo no deep sleep (modo janela): conferir com o multímetro.

## Chave do divisor e placa impressa: firmware 0.9.0 (2026-12-21)

Testado no computador: `pinsValid` com `pin_vbat_en`, a API, o site, a compilação e as regras geométricas dos arquivos de fabricação. Numa ESP32-C3 em uso (2026-12-21), a 0.9.0 gravada só no aplicativo preservou Wi-Fi, chave e configuração, a placa voltou a enviar e o `env_sensor` antigo passou a BME280. **A placa impressa e a chave do divisor não foram montadas nem medidas.**

- [ ] Placa impressa: antes de soldar módulos, conferir com o multímetro que não há curto entre 3V3, VBAT e GND; que o conector da bateria tem o + do lado marcado; e que o SuperMini encaixa nos barramentos (15,24 mm entre as fileiras).
- [ ] Chave do divisor: com `pin_vbat_en` = 1, comparar a tensão mostrada com o multímetro; no sono, o nó do GPIO0 deve ficar em 0 V e o divisor não deve puxar corrente.
- [ ] No modo calibração, o GPIO0, o VCC dos módulos I²C e o da biruta ficam ligados o tempo todo; ao sair, voltam a desligar.
- [ ] Tempo de assentamento (`VBAT_SETTLE_MS` = 5 ms): conferir no osciloscópio que o nó já estabilizou na hora da leitura.
- [ ] Regulador RT9080 na placa: o Wi-Fi conecta com a bateria em 3,5 V sem reiniciar por queda de tensão.
- [ ] Conectores XH comprados na China: entram nos furos, e a ordem dos pinos do cabo confere com a serigrafia.
- [ ] Antena: comparar o sinal (dBm) do SuperMini encaixado na placa com o do módulo solto, no mesmo lugar.
- [ ] Proteção contra bateria invertida (Q3): com a bateria invertida no J1, nada esquenta e não há tensão no 3V3.

## Torre do sensor de ambiente: módulo AHT20 + BMP280 (2026-12-22)

Gerada e conferida no computador (volume válido; uma placa virtual de 16,3 × 16,3 × 1,6 mm cabe no bolso sem interferência), e o firmware ganhou o sensor de ambiente 4. **A peça não foi impressa e o módulo não foi testado.**

- [ ] **Firmware, com o módulo real:** o sensor de ambiente **4** (AHT20 + BMP280) foi escrito e testado só no computador (contas conferidas com o exemplo da folha de dados do BMP280; conversão e CRC do AHT20). Falta: gravar na placa, ver `0x38` e `0x76`/`0x77` na varredura I²C, comparar temperatura e umidade com uma referência, confirmar a pressão contra a do BME280 ou de uma estação próxima, e medir o tempo e a corrente da leitura (o AHT20 leva ~80 ms por medida; o firmware limita a 4 amostras).
- [x] **Firmware 0.9.1** (2026-12-22): versão subida, imagens geradas (`make_factory.py`) e gravada pelo cabo só o aplicativo (`0x10000`) numa ESP32-C3 em uso; ela respondeu `fw` 0.9.1 com Wi-Fi, chave e configuração preservados (`env_sensor` 1, versão 18). O módulo AHT20 + BMP280 **ainda não estava ligado**. A publicação pelo site (OTA e imagens do site) **não foi feita**.
- [ ] Compatibilidade: uma placa em 0.9.0 que receba `env_sensor` = 4 do servidor vai limitar o valor a 1 (BME280) e não vai ler o módulo, até atualizar para a 0.9.1.
- [ ] Medir a espessura real da placa (suposta 1,6 mm, em `PLACA_E`) e as outras duas medidas (cerca de 16,3 mm, tiradas de foto com régua).
- [ ] Imprimir em PETG: a placa entra por cima sem força, a lingueta estala, a placa não balança e sai ao empurrar a lingueta; a lingueta aguenta repetir isso (a flexão puxa as camadas).
- [ ] Os fios soldados pela face dos componentes cabem sob a placa e passam pelo furo lateral de Ø3,6 mm.
- [ ] Os dois chips ficam de frente, sem sombra de parede, e o calor da base não os aquece.

## Padrão OMM no servidor e no site (2026-12-20, sessão 5)

Testado no computador: marcação de qualidade, resumo por hora e por dia, ficha do local, funções de `omm.ts`, CSV e o smoke.

- [ ] Aplicar a migração `0007` ampliada no D1 remoto e conferir que o resumo por hora se refaz (o cron `backfillHourly` reescreve as horas antigas sem as colunas novas só quando elas são recalculadas: peça uma reconstrução se quiser as horas antigas com `expected`).
- [ ] Com a estação em modo contínuo, conferir em Análises que o dia completo mostra 24/24 horas válidas e que um dia com falha de internet aparece como "incompleto".
- [ ] Comparar a pressão ao nível do mar e o ponto de orvalho da tela com os de uma estação do INMET próxima.
- [ ] Preencher a ficha do local e baixar o CSV: conferir hora UTC e as colunas.

## HTTP assinado opcional: `http_plain` (2026-12-20)

- [ ] Ligar a opção numa estação vinculada e conferir no log da placa `POST 200` por `http://` e a economia de tempo de Wi-Fi (campo `en` do diagnóstico).
- [ ] Com um domínio próprio que force HTTPS: a placa deve registrar "volto ao HTTPS" no primeiro envio e seguir enviando.
- [ ] Atualização do firmware com a opção ligada: o download por `http://` tem de passar na conferência do SHA-256.
