# Placa de circuito impresso

[Índice dos manuais](../docs/README.md) · [Hardware e ligações](../docs/hardware.md)

Placa de 80 × 60 mm, duas camadas, que junta o ESP32-C3 SuperMini, o regulador de 3,3 V, a chave do divisor da bateria e os conectores dos quatro sensores. Os sensores ficam fora da placa, ligados por cabos com conector XH.

> **Situação: nunca foi fabricada nem montada.** As trilhas, folgas e ligações foram conferidas por software. Peça o lote mínimo e faça a [primeira energização](#primeira-energização) com um multímetro antes de encaixar o ESP32.

| Frente | Verso |
| --- | --- |
| ![Frente da placa](previa-frente.png) | ![Verso da placa](previa-verso.png) |

## Arquivos

| Arquivo | Para que serve |
| --- | --- |
| [`estacao-meteo-gerbers.zip`](estacao-meteo-gerbers.zip) | O que vai para a fábrica (Gerbers e furação). |
| [`lista-de-pecas.csv`](lista-de-pecas.csv) | Peças, quantidades e termos de busca para comprar. Abre no Excel. |
| [`gabarito-1x1.pdf`](gabarito-1x1.pdf) | Desenho em escala real para conferir as peças no papel. |
| [`gerar_pcb.py`](gerar_pcb.py) | A fonte: ligações, posições, roteamento e conferência. |
| [`gerar_esquema.py`](gerar_esquema.py) | Desenha o [esquema elétrico](#esquema-elétrico) e confere se ele bate com as ligações da placa. |
| `fabricacao/` | Os mesmos arquivos do zip, soltos. |

Não há projeto do KiCad: para mudar a placa, edite `gerar_pcb.py` e rode `python pcb/gerar_pcb.py` (precisa de `numpy`, `shapely` e `matplotlib`). O programa só grava os arquivos se as ligações e as folgas passarem na conferência. Depois rode `python pcb/gerar_esquema.py`, que redesenha o esquema e para com erro se ele não bater com a placa.

## Esquema elétrico

![Esquema elétrico da placa e dos módulos](../docs/img/esquema.svg)

As referências (U1, Q1, R1, J1...) são as da serigrafia e da lista de peças. O que está fora da placa (bateria, módulos I²C e sensores) aparece ligado aos conectores.

## Antes de pedir

1. Imprima o `gabarito-1x1.pdf` em **100%** (sem "ajustar à página") e confira a linha de 50 mm com uma régua.
2. Encoste o **seu** SuperMini no desenho. As duas fileiras de pinos têm de ficar a **15,24 mm** uma da outra, com passo de 2,54 mm. Não existe desenho oficial do módulo e há clones diferentes.
3. Confira a ordem dos pinos na serigrafia do módulo. Com os componentes para cima e a USB à esquerda (como na placa): em cima `5V G 3V3 4 3 2 1 0`, embaixo `5 6 7 8 9 10 20 21`. **Se a sua ordem for outra, não use esta placa** sem ajustar o `gerar_pcb.py`.
4. Se já tiver os conectores XH, o regulador e os MOSFETs, encoste-os no desenho também.

## Pedir na PCBWay

Em [pcbway.com](https://www.pcbway.com/), escolha a cotação de PCB, envie o `estacao-meteo-gerbers.zip` e confira os campos:

| Campo | Valor |
| --- | --- |
| Tamanho | 80 × 60 mm |
| Camadas | 2 |
| Material e espessura | FR-4, 1,6 mm |
| Cobre | 1 oz |
| Trilha e folga mínimas | 6/6 mil basta (a menor folga é de 0,25 mm) |
| Furo mínimo | 0,3 mm basta (o menor é de 0,4 mm) |
| Acabamento | HASL sem chumbo |
| Cor | qualquer, com serigrafia contrastante |
| Quantidade | o mínimo (5) |

Antes de pagar, abra o visualizador de Gerber do site e confira o contorno, os furos (inclusive os quatro de fixação, sem metalização) e a serigrafia.

## O que comprar

A relação completa está no [`lista-de-pecas.csv`](lista-de-pecas.csv). Os pontos que costumam dar errado:

- **Conectores XH:** nas lojas chinesas aparecem como `XH2.54`. O passo do original é 2,5 mm; até 4 vias, os dois servem nestes furos. Compre já com o cabo crimpado.
- **SuperMini:** duas barras **fêmea** de 1 × 8, para poder tirar o módulo.
- **Regulador:** RT9080-33GJ5, encapsulamento de 5 pinos (LCSC C841192).
- **MOSFETs:** dois canal P (AO3401 ou SI2301) e um canal N (2N7002), em SOT-23. Podem sair de sucata: veja [como identificar](../docs/hardware.md#divisor-da-bateria).
- **Resistores:** as ilhas 0805 também aceitam 0603 tirado de placa-mãe. Meça antes de soldar.
- **Opcionais:** R7 a R10 podem ficar vazios.
- **Carregador:** o módulo TP4056 com proteção fica **fora** da placa.

## Montagem

Solde do mais baixo para o mais alto: U2, Q1 a Q3, resistores e capacitores SMD, barras de pinos, conectores XH e, por último, o C3.

- **C3 tem polaridade.** O positivo vai no furo quadrado, marcado com `+`. A faixa do capacitor indica o negativo.
- **U2** tem um ponto na serigrafia junto do pino 1.
- **Q1 e Q3** são canal P e **Q2** é canal N. O encapsulamento é igual: confira a marcação antes de soldar.
- **R5 e R6** podem virar um pedaço de fio se você não tiver o resistor de 1 kΩ.
- **XH:** os pinos não ficam no meio do corpo, e o conector entra nos furos também ao contrário. A parede **mais afastada** dos pinos vai para a borda de baixo (J3 a J6) e para a borda direita (J1), como no contorno impresso. Invertido, o cabo entra com a ordem dos pinos trocada.

## Ligação da bateria e do painel

```text
painel solar ──► TP4056 (IN+ / IN-)
célula Li-ion ─► TP4056 (B+ / B-)
TP4056 (OUT+ / OUT-) ──► J1 (+ / -)
```

- **Nunca ligue o painel direto no J1.** O regulador suporta no máximo 5,5 V.
- O Q3 protege contra inversão **no J1**. Ele não protege a célula ligada invertida no TP4056.
- O caminho dentro da placa é: J1 → Q3 → J2 (chave) → regulador → JP3 → 3V3.

## Conectores dos sensores

| Conector | Pinos, na ordem da serigrafia | Sensor |
| --- | --- | --- |
| J3 | VCC, GND, SCL, SDA | BME280 |
| J4 | VCC, GND, SCL, SDA | AS5600 (biruta) |
| J5 | 3V3, GND, OUT | DRV5032 do anemômetro |
| J6 | 3V3, GND, OUT | DRV5032 do pluviômetro |
| J7 | GPIO9, GND | botão externo de modo (opcional) |

As cores dos cabos prontos não seguem padrão. Confira pino a pino, do nome na placa ao nome no módulo. O capacitor de 100 nF de cada DRV5032 continua junto do sensor, na outra ponta do cabo.

## Jumpers

| Jumper | Posição | Efeito |
| --- | --- | --- |
| JP1 | `3V3` | Módulos I²C sempre alimentados. **Comece assim.** |
| JP1 | `IO10` | O firmware desliga os módulos I²C no deep sleep. |
| JP2 | `I2C` | A biruta usa o mesmo VCC dos outros módulos. **Comece assim.** |
| JP2 | `IO5` | O firmware liga a biruta só na hora de ler. |
| JP3 | fechado | O regulador alimenta a placa. |
| JP3 | aberto | Para usar a USB do SuperMini ou medir a corrente. |
| J2 | chave ou jumper | Liga e desliga a bateria. |

**Tire o JP3 antes de ligar o cabo USB**, para o regulador do SuperMini e o da placa não ficarem em paralelo. Para medir o consumo, ponha o multímetro em µA no lugar do JP3; o Wi-Fi puxa centenas de mA, então feche o jumper enquanto a placa transmite.

## Primeira energização

Sem o SuperMini e sem os sensores:

1. Com o multímetro, confira que não há curto entre os pontos `GND` e `3V3` e entre `GND` e `VBAT`.
2. Ligue a bateria no J1, feche o J2 e deixe o JP3 aberto.
3. Meça cerca de 3,3 V no pino quadrado do JP3, contra o `GND`.
4. Desligue, feche o JP3 e confira 3,3 V no ponto `3V3`.
5. Desligue, encaixe o SuperMini com a USB para o lado indicado (`< USB`) e ligue os sensores.

## Configuração no site

Precisa do firmware **0.9.0** ou mais novo. No assistente da placa, confira os pinos:

| Campo | Pino |
| --- | --- |
| SDA (I²C) | GPIO6 |
| SCL (I²C) | GPIO7 |
| Anemômetro | GPIO4 |
| Pluviômetro | GPIO3 |
| Bateria (ADC) | GPIO0 |
| **Chave do divisor da bateria** | **GPIO1** |
| Alimentação I²C | GPIO10 |
| Alimentação da biruta | GPIO5 |

- **Chave do divisor:** vem como "Não usado". Sem escolher o GPIO1, a estação lê "sem bateria" e a proteção de bateria fraca não age.
- **Alimentação I²C e da biruta:** também vêm como "Não usado". Monte com o JP1 em `3V3` e o JP2 em `I2C`. Depois que a estação receber a configuração com GPIO10 e GPIO5, desligue e mude os jumpers para `IO10` e `IO5`.
- No modo de teste, o firmware deixa os sensores e o divisor ligados o tempo todo, para dar para medir com o multímetro.

## O que foi conferido e o que falta

Conferido por software: cada ligação está completa, não há contato entre ligações diferentes, a menor folga é de 0,26 mm e os arquivos Gerber foram relidos por uma segunda biblioteca.

Falta conferir em uma placa de verdade: o encaixe do SuperMini e dos conectores, o alcance do Wi-Fi com o módulo sobre a placa, a leitura da bateria e o consumo dormindo. Anote o resultado em [`pendencias-de-teste.md`](../docs/pendencias-de-teste.md).
