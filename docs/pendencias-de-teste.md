# Pendências de teste

O que foi e o que **não** foi verificado na reorganização da programação de placa (esquema único, firmware dividido, assistente da placa). Atualizado em 2026-10-24. Teste feito numa ESP32-C3 real (estação `praia`, USB, servidor de desenvolvimento local). O que não está na coluna "Testado" não foi exercitado.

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
9. **Capturas de tela** de `docs/img/guia/*`: mostram a interface antiga do assistente.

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
