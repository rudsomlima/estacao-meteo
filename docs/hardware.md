# Hardware

Tudo o que é preciso para montar uma estação: lista de materiais, ligações, alimentação e cuidados de instalação.

> **Aviso:** o firmware compila, a API e o site foram testados e a estação já foi **ligada numa placa real** (gravação, configuração pela USB e envio de leituras), mas **o consumo e a eletrônica de campo ainda não foram medidos em bancada**. Confira cada ligação com um multímetro antes de ligar a bateria e relate o que encontrar (veja [CONTRIBUTING](../CONTRIBUTING.md)).

![Diagrama de ligação](img/ligacao.svg)

> O diagrama mostra o BME280. Para o MS5611 (GY-63), veja [Módulos I²C](#módulos-i²c-endereços-e-ligação): a ligação é a mesma, mudam só o módulo e o endereço.

## Lista de materiais

| Qtde | Item | Observações |
|---|---|---|
| 1 | **ESP32-C3** (módulo nu ou placa SuperMini) | Placas de desenvolvimento têm LED e regulador que gastam centenas de µA em sono. Para campo, remova o LED de energia ou use o módulo nu. |
| 1 | **BME280** (temperatura, umidade, pressão) | Módulo de 3,3 V. Confira se é BME280 mesmo, e não BMP280, que não mede umidade. Endereço 0x76 (SDO em GND) ou 0x77. |
| 0 ou 1 | **GY-63 com MS5611** (pressão e temperatura) | Opcional: no lugar do BME280 (se não precisar de umidade) ou junto com ele, para uma pressão mais precisa. Veja [Escolha do sensor de ambiente](#escolha-do-sensor-de-ambiente). |
| 1 | **Módulo AS5600** (direção) | Ângulo magnético, I²C **0x36**, com um ímã 6 × 3 (comum, em pé, ou diametral). |
| 1 | **DRV5032FADBZR** (anemômetro) | Veja [o sensor Hall](#o-sensor-hall). |
| 1 | **DRV5032FADBZR** (pluviômetro) | O mesmo do anemômetro. |
| 5 | Ímãs de neodímio 6 × 3 mm | 1 na biruta, 3 no rotor do anemômetro e 1 na báscula do pluviômetro. |
| 2 | Resistor de 1 MΩ | Divisor da bateria. |
| 2 | Capacitor de 100 nF | Um junto de cada DRV5032. |
| 1 | Capacitor de 100 nF | Filtro do ADC da bateria. |
| 1 | Capacitor de 470 µF | Perto do ESP32, para os picos do Wi-Fi. |
| 1 | **Bateria** | Li-ion 18650, LiFePO4, LiPo 1S ou 2× AA. Veja [Alimentação](#alimentação). |
| 1 | Painel solar de 5 a 6 V, 1 a 2 W | Opcional, mas recomendado. |
| 1 | Carregador de bateria com proteção | Compatível com a química escolhida. |
| 1 | Regulador de 3,3 V | Pico ≥ 500 mA e corrente quiescente baixa. |
| — | Rolamentos 608ZZ ×2 (8×22×7 mm), cola quente ou epóxi | Um na biruta, outro no anemômetro. |
| — | Abrigo de radiação (tipo Stevenson) | Para o BME280. Pode ser impresso ou comprado. |
| — | Caixa estanque, prensa-cabos, sílica gel | Para a eletrônica. |

### O sensor Hall

O **DRV5032FA** funciona de 1,65 a 5,5 V, gasta poucos µA, aciona com qualquer polo do ímã e tem saída push-pull (não precisa de pull-up).

Ele olha o campo só cerca de 20 vezes por segundo. Por isso o rotor leva 3 ímãs em arco, e com o braço curto do projeto a contagem é confiável, pelo cálculo, até cerca de 14 m/s, ou 50 km/h (9 m/s no pior caso). Veja [o limite](montagem-3d-sensores-e-fiacao.md#por-que-3-ímãs-e-até-que-vento-mede).

## Pinagem do ESP32-C3

![Pinagem do ESP32-C3 SuperMini](img/pinagem.svg)

Padrão do projeto (o site muda qualquer um deles na página da estação, em o assistente da placa (*Sensores e pinos*)):

| Sinal | Pino do ESP32-C3 | Vai para |
|---|---|---|
| 3V3 | 3V3 | VCC do BME280, do MS5611, do AS5600 e dos Halls |
| GND | GND | GND de tudo |
| SDA | **GPIO6** | SDA do BME280, do MS5611 e do AS5600 |
| SCL | **GPIO7** | SCL do BME280, do MS5611 e do AS5600 |
| Vento | **GPIO4** | OUT do DRV5032 do anemômetro |
| Chuva | **GPIO3** | OUT do DRV5032 do pluviômetro. Acorda do deep sleep. |
| Bateria | **GPIO0** (ADC) | Meio do divisor 1 MΩ + 1 MΩ, com 100 nF para o GND |
| Alimentação I²C (opcional) | não usado; sugerido **GPIO10** | VCC do AS5600, do BME280 e do MS5611, no lugar do 3V3. Veja abaixo. |
| Alimentação da biruta (opcional) | não usado; sugerido **GPIO5** | VCC só do AS5600, no lugar do 3V3 (modo contínuo, firmware 0.8). Veja abaixo. |
| Portal | GPIO9 (BOOT) | Botão da placa. Nos primeiros 6 s depois de ligar ou de um RESET: toque rápido pede o modo calibração e teste (no Wi-Fi conhecido; sem ele, na rede aberta EstacaoCalib-XXXX); segurado por 2 s abre o portal Wi-Fi. LED (GPIO8, o da SuperMini): pisca devagar no portal, rápido na calibração. Não segure BOOT durante o reset: isso coloca o ESP32-C3 no modo de gravação. |

Por que esses pinos: só GPIO0 a GPIO5 acordam o ESP32-C3 do deep sleep, GPIO0 a GPIO4 são ADC1 (a leitura da bateria precisa de um deles), e GPIO2, GPIO8 e GPIO9 são pinos de boot. Os módulos I²C já trazem pull-up de 10 kΩ.

### Alimentação dos sensores pelo GPIO

O AS5600 não tem modo de repouso: ligado no 3V3, ele gasta cerca de 1,5 mA também com a placa em deep sleep, mais que todo o resto ([energia.md](energia.md)). Para cortar esse gasto:

1. Ligue o **VCC** do AS5600, do BME280 e do MS5611 a um GPIO livre (sugerido: **GPIO10**) em vez do 3V3. Os Halls continuam no 3V3: o do pluviômetro precisa acordar a placa.
2. No assistente da placa, em *Sensores e pinos*, escolha esse GPIO em **Alimentação I²C** (o padrão é *Não usado*).

O firmware liga o pino ao acordar, espera 10 ms e só então inicia o I²C; antes do deep sleep desliga o barramento e prende o pino em nível baixo. Os três módulos juntos pedem menos de 10 mA, dentro do que um GPIO fornece.

- **Todos os módulos do barramento** devem sair desse pino. Um módulo que fique no 3V3 mantém SDA e SCL em nível alto pelos pull-ups dele e alimenta os outros por dentro dos pinos, o que gasta corrente e pode danificar os chips.
- Confira com um multímetro de µA o consumo em deep sleep depois da mudança ([como medir](energia.md)).
- Com o pino em *Não usado* nada muda: os módulos ficam no 3V3, como antes.

### Alimentação só da biruta (modo contínuo)

No modo contínuo a placa nunca entra em deep sleep, então cortar a alimentação I²C no sono não adianta: o AS5600 ficaria em ~1,5 mA o tempo todo (cerca de 80 % do consumo desse modo). Com um pino só para ele, o firmware o **liga a cada leitura de direção, espera ~10 ms pela partida, lê o ângulo e o desliga**: a média cai para cerca de 0,07 mA (a 1 leitura por segundo).

1. Ligue o **VCC do AS5600** a um GPIO livre (sugerido **GPIO5**; 255 = não usado). O GND, o SDA e o SCL continuam como estavam. **Não precisa de MOSFET nem de transistor**: o chip puxa 6,5 mA ao ligar, bem dentro do que um GPIO do ESP32-C3 fornece (~20 mA).
2. No assistente da placa, em *Sensores e pinos*, escolha esse GPIO em **Alimentação da biruta**. O pino não pode repetir nenhum outro (inclusive o da alimentação I²C).
3. O BME280 e o MS5611 ficam no 3V3 (ou na alimentação I²C), porque são lidos a cada minuto.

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

## Escolha do sensor de ambiente

Na página da estação, em *Configurações da estação → Placa e sensores → Sensor de ambiente*:

| Opção | Mede | Quando usar |
|---|---|---|
| **BME280** (padrão) | temperatura, umidade, pressão | Uso geral. Um módulo só. |
| **MS5611 (GY-63)** | temperatura, pressão (resolução de cerca de 0,012 hPa) | Quando a umidade não interessa, ou para variação de pressão e altitude com mais precisão. O site mostra "—" na umidade. |
| **BME280 + MS5611** | umidade e temperatura do BME280, pressão do MS5611 | O melhor dos dois. Cada módulo num endereço diferente. |
| **Nenhum** | nada | Placa de bancada ou sem sensor: só manda o sinal de vida (bateria e Wi-Fi). |

## Módulos I²C: endereços e ligação

![Ligação dos módulos de ambiente](img/ligacao-i2c.svg)

Os três módulos usam os mesmos quatro fios (3V3, GND, SDA, SCL) e se distinguem pelo **endereço I²C**:

| Módulo | Chip | Endereço | Como escolher |
|---|---|---|---|
| BME280 | Bosch BME280 | **0x76** ou 0x77 | SDO no GND = 0x76; SDO no 3V3 = 0x77. CSB no 3V3 (modo I²C). |
| GY-63 | MS5611 | **0x77** ou 0x76 | CSB no GND = 0x77; CSB no 3V3 = 0x76. PS no 3V3 (modo I²C). SDO solto. |
| AS5600 | AS5600 | **0x36** (fixo) | Não muda. DIR no GND; OUT e PGO soltos. |

### Passo a passo do GY-63 (MS5611)

1. Desligue a alimentação. Ligue **VCC** ao 3V3 do ESP32 (o módulo aceita 3 a 5 V, mas use 3,3 V para casar com o nível lógico do ESP32).
2. **GND** ao GND.
3. **SCL** ao pino SCL do ESP32 (GPIO7 no padrão) e **SDA** ao pino SDA (GPIO6).
4. Confira os jumpers do módulo: **PS** em nível alto (3V3) para o modo I²C (a maioria dos GY-63 já vem assim) e **CSB** em GND para o endereço 0x77. Deixe **SDO** sem ligar.
5. No site, em o assistente da placa (*Sensores e pinos*), escolha **MS5611 (GY-63)** (ou **BME280 + MS5611**, se os dois estiverem ligados) e salve.
6. Na próxima conexão, a placa recebe a configuração. Na página da estação a pressão e a temperatura aparecem no envio seguinte. Se não aparecer, veja a [solução de problemas](solucao-de-problemas.md#leituras-estranhas).

### Os dois juntos (BME280 + MS5611)

- O BME280 em **0x76** (SDO no GND) e o MS5611 em **0x77** (CSB no GND). Nunca os dois no mesmo endereço.
- Dois ou três módulos com pull-up de 10 kΩ cada em paralelo dão um pull-up equivalente de uns 3 kΩ, que está dentro do que o I²C a 100 kHz aceita. Se usar cabos longos (mais de 30 cm) ou mais módulos, remova os resistores de pull-up de alguns módulos, ou diminua o comprimento do cabo.
- Mantenha os fios do barramento curtos e longe de cabos de potência. Um cabo de 4 fios trançado em pares (SDA com GND, SCL com GND) reduz ruído.

### Cuidados com o MS5611

- É **sensível à luz**: o furo do sensor expõe o gel. Deixe-o dentro do abrigo de radiação, sem luz direta, como o BME280.
- Não é à prova d'água: proteja da chuva e da condensação (ventilação sem respingo).
- A leitura é a do **nível da estação**, como a do BME280, e não é convertida para o nível do mar.
- Não mede umidade. Com "MS5611" sozinho, o ponto de orvalho e a sensação térmica não aparecem no site.

## Ligações da estação inteira

![Diagrama de ligação](img/ligacao.svg)

### Divisor da bateria

```
BAT+ ──[ 1 MΩ ]──┬──[ 1 MΩ ]── GND
                 ├── GPIO0
                 └──[ 100 nF ]── GND
```

A relação é 2,0 (`VBAT_DIV`). Com 1 MΩ o divisor consome 2 µA, o que importa em deep sleep. A tensão do divisor tem que ficar abaixo de ~3,1 V no ADC: para 4,2 V de bateria cheia dá 2,1 V, sem problema. Para tensões maiores, troque os resistores e o `VBAT_DIV`.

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
- **Pressão:** a leitura é a do **nível da estação**. Não é convertida para o nível do mar.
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
