# Hardware

Tudo o que é preciso para montar uma estação: lista de materiais, ligações, alimentação e cuidados de instalação.

> **Aviso:** o firmware compila, a API e o site foram testados e a estação já foi **ligada numa placa real** (gravação, configuração pela USB e envio de leituras), mas **o consumo e a eletrônica de campo ainda não foram medidos em bancada**. Confira cada ligação com um multímetro antes de ligar a bateria e relate o que encontrar (veja [CONTRIBUTING](../CONTRIBUTING.md)).

![Diagrama de ligação](img/ligacao.svg)

> Há uma **placa de circuito impresso** para mandar fabricar, com conectores para todos os módulos: veja [`pcb/`](../pcb/README.md) (ainda nunca fabricada). O circuito inteiro está no [esquema elétrico](#esquema-elétrico).

## Lista de materiais

Esta lista é a da montagem com fios. Para a placa impressa, a relação de peças (com conectores, regulador e proteções) está em [`pcb/lista-de-pecas.csv`](../pcb/lista-de-pecas.csv).

| Qtde | Item | Observações |
|---|---|---|
| 1 | **ESP32-C3** (módulo nu ou placa SuperMini) | Placas de desenvolvimento têm LED e regulador que gastam centenas de µA em sono. Para campo, remova o LED de energia ou use o módulo nu. |
| 1 | **BME280** (temperatura, umidade, pressão) | Módulo de 3,3 V. Confira se é BME280 mesmo, e não BMP280, que não mede umidade. Endereço 0x76 (SDO em GND) ou 0x77. **Alternativa:** o módulo combinado **AHT20 + BMP280** (placa quadrada de 16,3 mm, 4 furos), escolhido como sensor de ambiente 4 no site; a torre 3D foi feita para ele. |
| 1 | **Módulo AS5600** (direção) | Ângulo magnético, I²C **0x36**, com um ímã 6 × 3 (comum, em pé, ou diametral). |
| 1 | **DRV5032FADBZR** (anemômetro) | Veja [o sensor Hall](#o-sensor-hall). |
| 1 | **DRV5032FADBZR** (pluviômetro) | O mesmo do anemômetro. |
| 5 | Ímãs de neodímio 6 × 3 mm | 1 na biruta, 3 no rotor do anemômetro e 1 na báscula do pluviômetro. |
| 2 | Resistor de 10 kΩ, 1 % | Divisor da bateria (marcação `1002` ou `01C`). |
| 2 | Resistor de 100 kΩ | Chave do divisor (marcação `1003` ou `01D`). |
| 1 | MOSFET canal P em SOT-23 (AO3401, SI2301) | Liga o divisor à bateria. Veja [Divisor da bateria](#divisor-da-bateria). |
| 1 | MOSFET canal N em SOT-23 (2N7002) | Comanda o canal P a partir do ESP32. |
| 2 | Capacitor de 100 nF | Um junto de cada DRV5032. |
| 1 | Capacitor de 100 nF | Filtro do ADC da bateria. |
| 1 | Capacitor de 470 µF | Perto do ESP32, para os picos do Wi-Fi. |
| 1 | **Bateria** | Li-ion 18650, LiFePO4, LiPo 1S ou 2× AA. Veja [Alimentação](#alimentação). |
| 1 | Painel solar de 5 a 6 V, 1 a 2 W | Opcional, mas recomendado. |
| 1 | Carregador de bateria com proteção | Compatível com a química escolhida. |
| 1 | Regulador de 3,3 V | Pico ≥ 500 mA e corrente quiescente baixa. |
| — | Rolamentos 608ZZ ×2 (8×22×7 mm), cola quente ou epóxi | Um na biruta, outro no anemômetro. |
| — | Abrigo de radiação (tipo Stevenson) | Para o BME280. Pode ser impresso ou comprado. A [torre 3D](montagem-3d-pecas-e-materiais.md) (peça 10) guarda um módulo **AHT20 + BMP280** de placa quadrada de 16,3 mm; o firmware lê esse módulo como sensor de ambiente 4 (veja o aviso no guia de peças). |
| — | Caixa estanque, prensa-cabos, sílica gel | Para a eletrônica. |

### O sensor Hall

O **DRV5032FA** funciona de 1,65 a 5,5 V, gasta poucos µA, aciona com qualquer polo do ímã e tem saída push-pull (não precisa de pull-up).

Ele olha o campo só cerca de 20 vezes por segundo. Por isso o rotor leva 3 ímãs em arco, e com o braço curto do projeto a contagem é confiável, pelo cálculo, até cerca de 14 m/s, ou 50 km/h (9 m/s no pior caso). Veja [o limite](montagem-3d-sensores-e-fiacao.md#por-que-3-ímãs-e-até-que-vento-mede).

## Pinagem do ESP32-C3

![Pinagem do ESP32-C3 SuperMini](img/pinagem.svg)

Padrão do projeto (qualquer um deles se muda no assistente da placa, em *Sensores e pinos*):

| Sinal | Pino do ESP32-C3 | Vai para |
|---|---|---|
| 3V3 | 3V3 | VCC do BME280, do AS5600 e dos Halls |
| GND | GND | GND de tudo |
| SDA | **GPIO6** | SDA do BME280 e do AS5600 |
| SCL | **GPIO7** | SCL do BME280 e do AS5600 |
| Vento | **GPIO4** | OUT do DRV5032 do anemômetro |
| Chuva | **GPIO3** | OUT do DRV5032 do pluviômetro. Acorda do deep sleep. |
| Bateria | **GPIO0** (ADC) | Meio do [divisor da bateria](#divisor-da-bateria), com 100 nF para o GND |
| Chave do divisor (opcional) | não usado; sugerido **GPIO1** | Gate do MOSFET canal N que liga o divisor só na hora de medir. |
| Alimentação I²C (opcional) | não usado; sugerido **GPIO10** | VCC do AS5600 e do BME280, no lugar do 3V3. Veja abaixo. |
| Alimentação da biruta (opcional) | não usado; sugerido **GPIO5** | VCC só do AS5600, no lugar do 3V3 (modo contínuo, firmware 0.8). Veja abaixo. |
| Portal | GPIO9 (BOOT) | Botão da placa. Nos primeiros 6 s depois de ligar ou de um RESET: toque rápido pede o modo calibração e teste (no Wi-Fi conhecido; sem ele, na rede aberta EstacaoCalib-XXXX); segurado por 2 s abre o portal Wi-Fi. LED (GPIO8, o da SuperMini): pisca devagar no portal, rápido na calibração. Não segure BOOT durante o reset: isso coloca o ESP32-C3 no modo de gravação. |

Por que esses pinos: só GPIO0 a GPIO5 acordam o ESP32-C3 do deep sleep, GPIO0 a GPIO4 são ADC1 (a leitura da bateria precisa de um deles), e GPIO2, GPIO8 e GPIO9 são pinos de boot. Os módulos I²C já trazem pull-up de 10 kΩ.

### Alimentação dos sensores pelo GPIO

O AS5600 não tem modo de repouso: ligado no 3V3, ele gasta cerca de 1,5 mA também com a placa em deep sleep, mais que todo o resto ([energia.md](energia.md)). Para cortar esse gasto:

1. Ligue o **VCC** do AS5600 e do BME280 a um GPIO livre (sugerido: **GPIO10**) em vez do 3V3. Os Halls continuam no 3V3: o do pluviômetro precisa acordar a placa.
2. No assistente da placa, em *Sensores e pinos*, escolha esse GPIO em **Alimentação I²C** (o padrão é *Não usado*).

O firmware liga o pino ao acordar, espera 10 ms e só então inicia o I²C; antes do deep sleep desliga o barramento e prende o pino em nível baixo. Os dois módulos juntos pedem menos de 10 mA, dentro do que um GPIO fornece.

No **modo calibração e teste** nada é desligado: os módulos I²C, a biruta e o divisor da bateria ficam ligados direto enquanto a página está no ar, o que permite medir as tensões com o multímetro.

- **Todos os módulos do barramento** devem sair desse pino. Um módulo que fique no 3V3 mantém SDA e SCL em nível alto pelos pull-ups dele e alimenta os outros por dentro dos pinos, o que gasta corrente e pode danificar os chips.
- Confira com um multímetro de µA o consumo em deep sleep depois da mudança ([como medir](energia.md)).
- Com o pino em *Não usado* nada muda: os módulos ficam no 3V3, como antes.

### Alimentação só da biruta (modo contínuo)

No modo contínuo a placa nunca entra em deep sleep, então cortar a alimentação I²C no sono não adianta: o AS5600 ficaria em ~1,5 mA o tempo todo (cerca de 80 % do consumo desse modo). Com um pino só para ele, o firmware o **liga a cada leitura de direção, espera ~10 ms pela partida, lê o ângulo e o desliga**: a média cai para cerca de 0,07 mA (a 1 leitura por segundo).

1. Ligue o **VCC do AS5600** a um GPIO livre (sugerido **GPIO5**; 255 = não usado). O GND, o SDA e o SCL continuam como estavam. **Não precisa de MOSFET nem de transistor**: o chip puxa 6,5 mA ao ligar, bem dentro do que um GPIO do ESP32-C3 fornece (~20 mA).
2. No assistente da placa, em *Sensores e pinos*, escolha esse GPIO em **Alimentação da biruta**. O pino não pode repetir nenhum outro (inclusive o da alimentação I²C).
3. O BME280 fica no 3V3 (ou na alimentação I²C), porque é lido a cada minuto.

Cuidados:
- **Corrente de fuga pelo barramento.** Com o VCC do AS5600 desligado, os pull-ups dos outros módulos mantêm SDA e SCL em 3,3 V, e o chip pode se alimentar por dentro dos pinos (diodos de proteção). Meça com um multímetro de µA em série com o 3V3 da placa, com a biruta desligada: o consumo extra deve ser desprezível (alguns µA). Se não for, passe o SDA e o SCL do AS5600 por um chaveador ou use só a alimentação I²C inteira.
- **Partida.** O tempo de 10 ms (`VANE_START_MS` em [`config.h`](../firmware/src/config.h)) vem da folha de dados. Meça na bancada: se a primeira leitura depois de ligar vier errada, o firmware já repete uma vez depois de 5 ms; se ainda falhar, aumente o tempo.
- Com o pino em *Não usado* nada muda: a biruta fica ligada o tempo todo no modo de baixo consumo (LPM3), como antes.

### Trocar os pinos

Se a sua placa ou a sua caixa pedem outra fiação, escolha os pinos no site e **ligue os fios do mesmo jeito**. Regras (iguais no site, no servidor e no firmware):

| Função | Pinos aceitos | Motivo |
|---|---|---|
| Chuva | GPIO0 a 5 | Precisa acordar o chip do deep sleep. |
| Bateria | GPIO0 a 4 | Precisa ser entrada analógica do ADC1 (o ADC2 não é usado). |
| SDA, SCL, vento | GPIO0 a 7, 10, 20, 21 | Qualquer um livre. |
| Nenhuma | GPIO8, 9, 11 a 19 | 8 e 9 são de boot, 11 a 17 da memória flash, 18 e 19 da USB. |

Duas funções não podem usar o mesmo pino. Ao receber uma mudança de pino a placa reinicia sozinha, e só depois a medição passa a usar os pinos novos. Exemplo para liberar o GPIO6 e o GPIO7 (por exemplo, para outro uso na placa): SDA no GPIO5 e SCL no GPIO10. Nesse caso o pluviômetro continua no GPIO3 e o anemômetro no GPIO4.

## Módulos I²C: endereços e ligação

![Ligação dos módulos I²C](img/ligacao-i2c.svg)

Os dois módulos usam os mesmos quatro fios (3V3, GND, SDA, SCL) e se distinguem pelo **endereço I²C**:

| Módulo | Chip | Endereço | Como escolher |
|---|---|---|---|
| BME280 | Bosch BME280 | **0x76** ou 0x77 | SDO no GND = 0x76; SDO no 3V3 = 0x77. CSB no 3V3 (modo I²C). |
| AHT20 + BMP280 (módulo combinado) | AHT20 e Bosch BMP280 | **0x38** (AHT20) e **0x76** ou 0x77 (BMP280) | Placa de 4 furos: VDD, SDA, GND, SCL. É o sensor de ambiente 4 do site; não use junto com o BME280, que ocupa o mesmo endereço do BMP280. |
| AS5600 | AS5600 | **0x36** (fixo) | Não muda. DIR no GND; OUT e PGO soltos. |

- Numa placa sem sensor de ambiente, escolha **Nenhum** em *Sensores e pinos*: a estação manda só o sinal de vida (bateria e Wi-Fi).
- Mantenha os fios do barramento curtos (até cerca de 1 m; veja [datasheets.md](datasheets.md#velocidade-do-barramento)) e longe de cabos de potência. Um cabo de 4 fios trançado em pares (SDA com GND, SCL com GND) reduz ruído.

## Esquema elétrico

![Esquema elétrico da estação](img/esquema.svg)

É o circuito da [placa impressa](../pcb/README.md), com o painel, o carregador, a célula e os módulos que ficam fora dela. Numa montagem com fios valem as mesmas ligações; os conectores (J), jumpers (JP) e pontos de teste (TP) só existem na placa. As peças marcadas *(opc.)* podem ficar vazias. Para ampliar, [abra a figura](img/esquema.svg).

O esquema é desenhado por [`pcb/gerar_esquema.py`](../pcb/gerar_esquema.py), que só grava o arquivo se os fios desenhados ligarem exatamente os mesmos pinos que a placa.

## Divisor da bateria

O divisor fica ligado à bateria **só na hora de medir**. Assim ele não gasta nada no sono e pode usar resistores de 10 kΩ, comuns, de 1 % e que o ADC do ESP32-C3 lê bem (com 1 MΩ a fonte é fraca demais para o conversor).

```
              Q1 canal P (AO3401, SI2301)
BAT+ ──┬────── S            D ──[ 10 kΩ ]──┬──[ 10 kΩ ]── GND
       │              G                    ├── GPIO0
       └──[ 100 kΩ ]──┤                    └──[ 100 nF ]── GND
                      │
                      D
GPIO1 ──┬──────────── G   Q2 canal N (2N7002)
        │             S ── GND
        └──[ 100 kΩ ]── GND
```

- **GPIO1 em nível baixo** (ou solto, no sono e no boot): Q2 aberto, o resistor de 100 kΩ puxa o gate de Q1 para a bateria e o divisor fica desligado.
- **GPIO1 em nível alto:** Q2 conduz, puxa o gate de Q1 para o GND e o divisor é ligado. O firmware espera 5 ms (`VBAT_SETTLE_MS` em [`config.h`](../firmware/src/config.h)), lê e desliga.
- **No modo calibração e teste** a chave fica ligada direto.
- Consumo: ligado, cerca de 250 µA (210 µA do divisor e 42 µA do resistor de gate) por alguns milissegundos; desligado, só a fuga dos MOSFETs (abaixo de 1 µA).
- No assistente da placa, em *Sensores e pinos*, escolha **GPIO1** em **Chave do divisor da bateria**. Sem isso a chave nunca liga e a estação mostra "sem bateria".
- **Não** troque Q1 por um canal N no lado do GND: com o divisor aberto, o GPIO0 ficaria na tensão da bateria (4,2 V), acima do que o ESP32-C3 aguenta.

A relação é 2,0 (`VBAT_DIV`). A tensão no ADC tem que ficar abaixo de ~3,1 V: 4,2 V de bateria cheia dá 2,1 V.

**Sem os MOSFETs** o circuito antigo continua valendo: 1 MΩ + 1 MΩ direto da bateria, 100 nF no GPIO0 (2 µA o tempo todo) e *Chave do divisor* em *Não usado*.

### Aproveitando peças de placa-mãe

| Peça | Onde achar | Como conferir |
|---|---|---|
| Q2, canal N | 2N7002 em SOT-23, muito comum (marcações como `702`, `7002`, `72K`, `12W`) | Multímetro em teste de diodo: ponta vermelha no pino 2 (S) e preta no pino 3 (D) marca ~0,6 V. |
| Q1, canal P | SOT-23 perto de chaves de 3V3/5 V e da USB (AO3401 `A19T`, SI2301 `A1SHB`); mais raro que o canal N | Invertido: ponta vermelha no pino 3 (D) e preta no pino 2 (S) marca ~0,6 V. |
| 10 kΩ e 100 kΩ | Espalhados pela placa, quase sempre 1 % | Meça fora da placa; escolha dois de 10 kΩ com valores iguais. |

Pinos do SOT-23, com o lado de um pino só para cima: **1 = gate** (embaixo à esquerda), **2 = source** (embaixo à direita), **3 = dreno** (em cima). As marcações variam entre fabricantes, então confirme sempre com o multímetro. Os MOSFETs grandes do regulador da CPU são canal N de encapsulamento largo e não servem aqui. Resistores 0402 não têm marcação e são difíceis de soldar à mão: prefira os 0603 ou maiores.

## Alimentação

![Perfis de consumo](img/energia.svg)

| Química | Faixa | Observações |
|---|---|---|
| **Li-ion 18650** | 3,0 a 4,2 V | A mais comum. Use célula com proteção. Evite carregar abaixo de 0 °C. |
| **LiFePO4** | 2,8 a 3,6 V | Melhor para locais frios e quentes. Precisa de carregador próprio para LiFePO4. |
| **LiPo 1S** | 3,3 a 4,2 V | Leve, mas sensível ao calor. |
| **2× AA alcalina** | 2,0 a 3,2 V | Sem painel solar. O regulador precisa funcionar bem abaixo de 3,3 V, ou alimente o ESP32 direto. |

- **Tipo e capacidade** são escolhidos por estação no site. Isso define a curva de % da bateria e a autonomia estimada.
- **O carregador tem que ser da química da bateria.** Carregador de Li-ion em célula LiFePO4 é perigoso.
- **Regulador:** escolha um de corrente quiescente baixa. O Wi-Fi chega a ~350 mA de pico, então confira a corrente máxima da peça. Reguladores minúsculos de poucos µA costumam ser limitados a 150 ou 250 mA, e nesse caso o capacitor de 470 µF é obrigatório. Alternativa: conversor buck de baixíssima corrente quiescente.
- **Consumo:** veja [energia.md](energia.md) para os perfis, as estimativas e como medir.

## Pluviômetro

No pluviômetro do projeto o ímã para sobre o sensor num dos lados: ligue **Contar as duas viradas do pluviômetro** e cada mudança do sinal é uma basculada (0,64 mm). Com um sensor que dá um pulso por basculada, deixe a opção desligada. O volume por basculada vem do funil: `mm por basculada = volume (mL) ÷ área do funil (cm²) × 10`. Meça despejando um volume conhecido e contando as basculadas, e informe o resultado em *Chuva por basculada* na configuração do site. Detalhes em [calibracao.md](calibracao.md).

## Montagem mecânica

A biruta e o anemômetro partem do modelo **Fully optional smart weather station** (PeppeBytes) e o pluviômetro, do **Rain Gauge** (laisch), com peças adaptadas para o AS5600 e o DRV5032. O passo a passo está em [Montagem 3D](README.md#montagem-3d) e os arquivos em [adaptacao_sensores_v2/README.md](../adaptacao_sensores_v2/README.md). Sobre a licença, veja [THIRD_PARTY.md](../THIRD_PARTY.md).

## Instalação

- **Altura:** o padrão da OMM é 10 m, em terreno aberto. Em instalações domésticas, quanto mais alto e mais livre de obstáculos, melhor. Em telhados, afaste dos beirais e das chaminés.
- **Temperatura e umidade:** o BME280 vai **fora da caixa**, dentro do abrigo de radiação, longe de paredes e do calor da eletrônica. Sol direto no sensor dá leitura errada.
- **Pressão:** a placa envia a do **nível da estação**; o site calcula a do nível do mar pela altitude cadastrada ([padroes-de-medicao.md](padroes-de-medicao.md#medidas-derivadas)).
- **Norte:** aponte a biruta para o norte geográfico e informe o *ajuste do norte* no site (veja [calibracao.md](calibracao.md)).
- **Água:** use prensa-cabos, deixe os cabos fazerem uma curva para baixo antes de entrar na caixa, e coloque sílica gel. Teste a vedação antes de subir o mastro.
- **Raios:** em locais expostos, aterre o mastro e considere protetores de surto.

Circuitos que não são necessários mas ajudam (relógio externo, memória, medida de energia, gateway, LoRa, coprocessador e proteção contra descargas) estão em [circuitos-opcionais.md](circuitos-opcionais.md). O piso de consumo da placa (LED, regulador, LiFePO4 direto no 3V3) está em [energia.md](energia.md#o-piso-do-hardware).

## Próximos testes de bancada

Estas medições faltam e são o melhor jeito de contribuir:

1. Corrente de deep sleep com a sua placa (alvo ≤ 20 µA).
2. Corrente média no modo janela e no modo contínuo.
3. Ângulo medido pelo AS5600 em 360° com a biruta montada (ver calibração).
4. Velocidade máxima em que o DRV5032 ainda conta todos os pulsos.
5. Alcance do Wi-Fi na posição real da estação.
