# Montagem 3D: sensores e fiação

Guias da montagem: [1. peças](montagem-3d-pecas-e-materiais.md) · [2. impressão](montagem-3d-impressao.md) · [3. montagem](montagem-3d-passo-a-passo.md) · [4. sensores e fiação](montagem-3d-sensores-e-fiacao.md) · [5. testes e manutenção](montagem-3d-testes-e-manutencao.md) · [desenhos](montagem-3d-desenhos.md)

> **Status:** tudo foi conferido no computador (encaixes, interferências e campo dos ímãs). **Nenhuma peça desta versão foi impressa nem testada em hardware.** Registre o que encontrar.

## DRV5032 (anemômetro e pluviômetro)

Versão **FA**, encapsulamento SOT-23 (código `DRV5032FADBZR`): omnipolar, saída push-pull, 1,65 a 5,5 V, poucos µA.

![Pinos e solda](img/montagem/sensor-sot23-solda.png)

| Terminal | Sinal | Fio sugerido | Na estação |
|---|---|---|---|
| 1 | VCC | vermelho | 3V3 |
| 2 | OUT | amarelo | GPIO **4** (vento) ou **3** (chuva) |
| 3 | GND | preto | GND |

- Confira os terminais no datasheet da TI antes de soldar.
- A saída é push-pull: **não precisa de pull-up**. Um resistor de 1 MΩ para 3V3 é opcional e evita que a entrada fique solta se o cabo romper.
- O sensor mede o campo que atravessa a face do encapsulamento: ele vai **deitado** no bolso, nunca de lado.
- No pluviômetro, num dos lados da báscula o ímã **fica parado** sobre o sensor, e o pino fica em nível baixo. Isso é o esperado.

![Onde fica o sensor do pluviômetro](img/montagem/pluviometro-corte.png)

![Suportes](img/montagem/sensor-suportes.png)

## AS5600 (biruta)

Endereço I²C fixo: **0x36**.

| Pino da placa | Ligação |
|---|---|
| VCC | 3V3, ou o pino de alimentação I²C (recomendado, veja abaixo) |
| GND | GND |
| SDA | GPIO **6** |
| SCL | GPIO **7** |
| **DIR** | **GND** (o ângulo cresce no sentido horário, visto de cima) |
| OUT, PGO | Soltos |

- Em 3,3 V o AS5600 precisa de VDD5V e VDD3V3 ligados entre si. A maioria das placas já traz a ligação; se o chip não responder, confira.
- A placa entra por [lingueta e clipe](montagem-3d-passo-a-passo.md#biruta), sem cola. O espaço atrás dela é de **8,6 mm**: um Dupont em pino reto não cabe; use pino a 90°, conector baixo ou fios soldados.
- O ímã fica a 1 mm do rolamento, que é de aço e pode enfraquecer um pouco o campo: confira o **ganho** na bancada.
- Se a placa tiver LED, retire-o: ele gasta bateria o tempo todo.
- No 3V3 o chip fica **sempre alimentado** (cerca de 1,5 mA), o que pesa muito na bateria. Ligue o VCC dos módulos I²C num GPIO e escolha-o em **Alimentação I²C** no assistente: veja [hardware.md](hardware.md#alimentação-dos-sensores-pelo-gpio).
- **Ímã:** o AS5600 foi feito para ímã **diametral** (Ø6 × 2,5 mm). O ímã comum 6 × 3 em pé funciona, porque o campo atravessa o chip de lado, mas o ângulo fica menos linear: se encontrar um diametral, prefira-o. Com o ímã 6 × 3 comum, deixe cerca de **1 mm** entre o ímã e o topo do chip (acima de 1,4 mm o campo já fica fraco). O estado do ímã aparece no [modo calibração e teste](firmware.md#modo-calibração-e-teste-sem-cabo-serial) (`ima fraco`, `ima forte`), junto com o **ganho** do chip, de 0 a 128: perto de 64 é o ideal, mais alto quer dizer ímã longe, mais baixo quer dizer perto.
- Os números do chip estão em [datasheets.md](datasheets.md#as5600-ams-osram--biruta).

## Módulo AHT20 + BMP280 (torre do sensor de ambiente)

Placa quadrada de cerca de **16,3 × 16,3 mm**, com os 4 furos do conector numa borda, os dois chips na borda oposta e dois furos de fixação no meio. O AHT20 mede temperatura e umidade; o BMP280, temperatura e pressão. Cada um tem seu endereço no mesmo barramento I²C (o AHT20 costuma ser **0x38**; o BMP280, **0x76** ou 0x77, conforme o módulo).

| Furo da placa | Ligação |
|---|---|
| VDD | 3V3, ou o pino de **Alimentação I²C** (veja [hardware.md](hardware.md#alimentação-dos-sensores-pelo-gpio)) |
| GND | GND |
| SDA | GPIO **6** |
| SCL | GPIO **7** |

- A ordem impressa na placa é VDD, SDA, GND, SCL: **não** é a ordem do BME280 comum. Confira cada furo pela serigrafia antes de soldar.
- Solde os fios pela **face dos componentes** e corte as sobras atrás ([montagem](montagem-3d-passo-a-passo.md#torre-do-sensor-de-ambiente)).
- **Firmware:** escolha **AHT20 + BMP280** em *Sensores e pinos*. Temperatura e umidade vêm do AHT20, a pressão do BMP280; se um dos dois chips não responder, a leitura inteira é descartada e o site mostra "Sensor de ambiente não respondeu". Não precisa de biblioteca: o firmware fala com os chips direto ([firmware.md](firmware.md#sensor-de-ambiente)). Ainda **não testado** com o módulo real.
- Os dois endereços são conferidos na varredura I²C do [modo calibração e teste](firmware.md#modo-calibração-e-teste-sem-cabo-serial): com o módulo certo ligado, devem aparecer os dois.

## Ligação à estação

![Ligação da estação](img/ligacao.svg)

Os GPIOs se escolhem no assistente da placa; os da tabela são o padrão ([hardware.md](hardware.md#pinagem-do-esp32-c3)). Mantenha o cabo do I²C em até cerca de 1 m, e use conectores que permitam trocar um instrumento sem refazer soldas. O circuito completo, com os capacitores e o divisor da bateria, está no [esquema elétrico](hardware.md#esquema-elétrico); para não soldar fios no módulo, há a [placa impressa](../pcb/README.md).

## Por que 3 ímãs, e até que vento mede

O DRV5032FA olha o campo só cerca de **20 vezes por segundo** ([datasheet](datasheets.md#drv5032-texas-instruments--anemômetro-e-pluviômetro)), e o limiar varia de unidade para unidade (liga entre 1,5 e 4,8 mT). Se o ímã passa entre duas olhadas, o pulso se perde e o vento forte aparece **mais fraco**.

Três ímãs a 0°, 60° e 120° formam um "ímã comprido": o sensor fica ligado de 49 a 53 % da volta em toda a faixa do datasheet, com **1 pulso por volta**. Com 4 ímãs, um sensor sensível ficaria quase sempre ligado; com 1, o tempo ligado seria curto demais.

O gargalo é essa amostragem. Ímãs a mais não ajudam: o sensor já fica ligado cerca de metade da volta, que é o melhor possível. O rotor pode dar no máximo meia volta entre duas olhadas do sensor.

O projeto usa o **braço curto do autor** (centro do copo a 83 mm do eixo), com copos **Ø50 de parede fina** e haste em D de **2,2 × 6 mm** ([por que](montagem-3d-impressao.md#por-que-o-anemômetro-é-assim)):

| | Valor (calculado) |
|---|---|
| `k_wind` para começar | **1,4** m/s por volta/s |
| Vento máximo, sensor típico (20 Hz) | cerca de 14 m/s (**50 km/h**) |
| Vento máximo, pior unidade (13,3 Hz) | cerca de 9 m/s (34 km/h) |
| Vento de partida, rolamento sem graxa | cerca de 0,7 a 1,3 m/s (com a graxa de fábrica, cerca de 3 m/s) |
| Círculo dos copos | cerca de 22 cm |
| Esforço na haste a 120 km/h | cerca de 10 MPa (o PETG aguenta cerca de 50); a ponta dobra cerca de 3 mm |
| Massa de cada copo com haste | cerca de 5,5 g |

**Por que Ø50:** o rotor parte quando o vento vence o atrito do rolamento, e a força nos copos cresce com a área deles. O copo maior parte com brisa mais fraca sem mudar o raio, e portanto sem mudar o limite de cima. Com a parede de 0,84 mm ele pesa cerca de 5,2 g com a haste, e acompanha a rajada cerca de 50 % mais rápido que o copo original de Ø40. Mais importante que o copo é o **rolamento sem graxa** ([montagem](montagem-3d-passo-a-passo.md#anemômetro)).

**Rajadas acima do limite:** com o DRV5032FA o vento acima de cerca de 50 km/h (34 km/h na pior unidade) aparece **menor** que o real. Para medir rajadas fortes com o braço curto há duas saídas, sem mudar as peças além do berço do sensor:

- **DRV5032DG**, da mesma família, amostra a 80 Hz (40 a 120 Hz): limite de cerca de 100 km/h na pior unidade. É unipolar (os 3 ímãs com o mesmo polo virado para o sensor) e vem em encapsulamento X2SON, que pede plaquinha adaptadora.
- **Reed switch** no lugar do Hall do anemômetro: sem limite de amostragem e sem consumo em repouso.

São valores **calculados**. Acima do limite a leitura pode aparecer **menor** que o vento real. Antes de confiar, gire o rotor à mão contando 20 voltas e confira se a estação registra 20 pulsos, e [calibre o `k_wind`](calibracao.md).

Próximo: [testes e manutenção](montagem-3d-testes-e-manutencao.md). A calibração está em [calibracao.md](calibracao.md).
