# Circuitos opcionais

Ideias de hardware para quem quer mais precisão, mais memória, menos consumo ou outro tipo de enlace. **Nenhuma é necessária** para a estação funcionar, e quase nenhuma tem suporte no firmware atual: cada item diz o que faz, o consumo, como ligar, o custo aproximado e se o firmware já atende. Preços são ordens de grandeza (2026) e variam.

**Antes de ligar qualquer coisa nos pinos da placa**, leia a pinagem em [hardware.md](hardware.md#pinagem-do-esp32-c3): só os **GPIO0 a GPIO5 acordam do deep sleep**, e o **GPIO8 e o GPIO9 são de boot** (nível errado na partida impede o chip de iniciar). O firmware recusa configurações de pinos inválidas.

Para o consumo, veja [energia.md](energia.md). Os números aqui são de folha de dados: meça.

| Item | Para quê | Firmware |
|---|---|---|
| [Relógio externo](#relógio-externo) | hora exata sem depender da internet | não precisa: o relógio é corrigido por software |
| [Mais memória](#mais-memória) | guardar mais dias sem internet | não (a flash interna guarda ~250 dias) |
| [Medida de energia](#medida-de-energia) | bateria e painel medidos de verdade | não |
| [Gateway ESP-NOW](#gateway-esp-now) | Wi-Fi ruim no local da estação | não (plano à parte) |
| [Outros enlaces](#outros-enlaces) | LoRa e celular, onde não há Wi-Fi | não |
| [Coprocessador](#coprocessador-de-baixo-consumo) | medida contínua sem o ESP32 acordado | não |
| [Proteção](#proteção-contra-descargas-e-ruído) | cabos longos e raios | sim, nada a configurar |
| [Sensores melhores](#sensores-melhores) | umidade e radiação | não |
| [Limite do anemômetro](#limite-do-anemômetro) | até onde o vento é medido | já documentado |

## Relógio externo

- **RV-3028-C7:** ±1 ppm, **45 nA**, I²C. Tem saída de interrupção (INT) que pode acordar a placa no segundo exato. Cerca de R$ 40 a 80.
- **DS3231:** ±2 ppm com cristal compensado, mas gasta mais (~2 µA) e é o mais fácil de encontrar. Cerca de R$ 15 a 30.
- **Ligação:** SDA e SCL no mesmo barramento dos sensores; INT num GPIO0 a GPIO5 (acorda do deep sleep).
- **Firmware:** **não atende.** A estação já corrige a deriva sozinha: a hora vem do servidor a cada envio, a placa estima a deriva do oscilador (em ppm) e ajusta o tempo de sono, e os ciclos acordam na fronteira do intervalo em UTC. Um relógio externo só vale a pena se a estação ficar semanas sem internet **e** a hora absoluta importar.

## Mais memória

O diário na flash interna (partição `spiffs`) guarda cerca de **35 900 leituras**: ~250 dias a cada 10 min. Para a maioria dos locais, isso basta, e não precisa de nada além da placa.

- **FRAM MB85RC256V** (32 KB, I²C): gravações ilimitadas, não desgasta e consome ~0,1 µA parada. Cerca de R$ 40. Cabem ~800 registros de 40 B: serve de **cache de escrita** (bom contra o desgaste da flash), não de arquivo longo.
- **Cartão microSD** com a alimentação cortada por um GPIO: maior capacidade, mas gasta **50 a 100 mA** na gravação e pede um barramento SPI (4 pinos). Só vale com muita coisa para guardar.
- **Firmware:** não atende. Uma chave de armazenamento no firmware seria um plano à parte.

## Medida de energia

- **MAX17048:** mede a **porcentagem real** de uma célula Li-ion (modelo de bateria dentro do chip), 3 µA em hibernação. Cerca de R$ 30.
- **INA219 ou INA226:** corrente e tensão do painel e da carga, I²C. Cerca de R$ 15 a 40. Com dois chips, um no painel e outro na carga, você mede o saldo de energia por dia.
- **Ligação:** I²C no mesmo barramento. O INA fica em série com a linha que mede (**resistor de shunt**), então a ligação errada pode queimar a medida: confira a polaridade.
- **Firmware:** não atende. Serve para medição de bancada e para corrigir as constantes de [energy.ts](../web/src/lib/energy.ts).

## Gateway ESP-NOW

Um segundo ESP32, **ligado na tomada perto do roteador**, recebe o pacote da estação por ESP-NOW (com o modo de longo alcance 802.11 LR, centenas de metros em campo aberto) e o repassa ao servidor.

- A estação gasta **~3 mA·s por envio**, em vez de ~290 mA·s com Wi-Fi + TLS.
- O gateway não tem limite de bateria, guarda e reenvia o que a internet não deixou passar, e pode servir um painel local na rede da casa quando a internet cai.
- É a melhor solução quando o Wi-Fi no local da estação é fraco.
- **Firmware:** não atende. Exige o firmware do gateway, o emparelhamento e a segurança (a assinatura HMAC já existe e serve de base). É um plano à parte.

## Outros enlaces

- **LoRa (SX1262):** ~0,2 µA dormindo, ~120 mA por ~100 ms por envio. Ponto a ponto com um gateway próprio, ou por LoRaWAN. Alcance de quilômetros, mas a taxa é baixa (poucas leituras por pacote). Cerca de R$ 60 a 120 o módulo.
- **Celular NB-IoT / LTE-M (SIM7080G):** ~3 µA em PSM. Para onde não há Wi-Fi nenhum, ao custo de um chip de operadora (plano IoT) e de mais complexidade.
- **Firmware:** não atende nenhum dos dois.

## Coprocessador de baixo consumo

O ESP32-C3 não tem contador de pulsos que funcione dormindo (não tem PCNT nem núcleo de baixo consumo). Por isso, no modo contínuo, ele fica em **light sleep** e acorda a cada pulso do anemômetro (~0,25 mA).

- Um **ATtiny1616** (ou parecido) pode contar os pulsos do vento e da chuva, ligar a biruta, ler o AS5600 e calcular média, rajada de 3 s e direção sozinho, a **~10 µA**, entregando o resultado por I²C. O ESP32-C3 então fica em **deep sleep** e acorda só para ler e enviar, com a **medida contínua do padrão OMM** a um consumo da ordem de dezenas de µA (estimativa, a medir).
- Alternativa: trocar a placa por um **ESP32-C6**, que tem núcleo de baixo consumo (LP), o que exige ESP-IDF e revisão do projeto.
- **Firmware:** não atende. Seria um plano à parte (firmware do coprocessador, protocolo I²C, atualização).

## Proteção contra descargas e ruído

Para cabos de sensor com mais de poucos metros, principalmente numa cerca ou mastro (raios próximos induzem picos de centenas de volts):

- **TVS** (por exemplo SMAJ5.0A ou parecido) e **filtro RC** (1 kΩ em série + 10 nF para o terra) em cada linha de sensor que sai da caixa (a [placa impressa](../pcb/README.md) já traz o filtro RC nas linhas do anemômetro e do pluviômetro; o TVS não está nela);
- **ponto único de terra** (estrela) na caixa, para não criar laços de corrente;
- cabos blindados com a malha ligada ao terra **só numa ponta**;
- a caixa e o mastro metálico não devem ficar como o ponto mais alto da cerca sem um para-raios dedicado e aterrado.

Nenhuma proteção segura um raio direto: o objetivo é sobreviver a descargas próximas. **Firmware:** nada a configurar.

## Sensores melhores

- **SHT45** no lugar do BME280 para a umidade: ±1 % de umidade relativa (o BME280 faz ±3 %), com **aquecedor** contra condensação. Exigiria um tipo novo em `env_sensor` no firmware, num plano à parte.
- **Sensor de radiação solar** (piranômetro ou fotodiodo calibrado): necessário para a evapotranspiração de **Penman-Monteith**. O site calcula a ETo de Hargreaves só com a temperatura.

## Limite do anemômetro

O **DRV5032FA** amostra a 20 Hz, o que limita o anemômetro de 3 ímãs a cerca de **14 m/s (50 km/h)**. Acima disso o vento é subestimado, e a OMM pede medir até 50 a 75 m/s. O projeto **mantém o DRV5032 em todos os sensores** por causa do consumo, então isso é uma **limitação de faixa**, registrada também em [padroes-de-medicao.md](padroes-de-medicao.md#limites-conhecidos).

Alternativa sem consumo: uma **chave reed** (contato magnético) no lugar do Hall, que não tem limite de amostragem; em compensação, o contato gasta e pode rebater. Veja o limite de cada Hall em [montagem-3d-sensores-e-fiacao.md](montagem-3d-sensores-e-fiacao.md).
