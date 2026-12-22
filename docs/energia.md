# Energia

A bateria dura muito mais ou muito menos conforme **como** a estação mede e envia. Esta página explica as escolhas, o que esperar, como dimensionar bateria e painel e como medir de verdade. Todos os números são **estimativas de folha de dados**: meça na sua placa antes de contar com elas (veja [Como medir](#como-medir-de-verdade)).

![Perfis de consumo](img/energia.svg)

## De onde vem o consumo

| Fase | Tempo | Corrente (estimada) | Energia por ciclo |
|---|---|---|---|
| Deep sleep | quase todo o intervalo (modo janela) | ~12 µA (ESP32) | desprezível |
| Light sleep contando pulsos | o intervalo inteiro (modo contínuo) | ~0,25 mA com a biruta cortada | domina o modo contínuo |
| Boot | 0,4 s (modo janela) | 35 mA | 14 mA·s |
| Leitura do BME280 | ~0,3 s | 6 mA | 2 mA·s |
| Janela de vento (light sleep + pulsos) | 8 s (modo janela) | ~0,25 mA | 2 mA·s |
| Wi-Fi com HTTPS | 2,6 s | 110 mA (picos de ~350 mA) | **286 mA·s** |

**O Wi-Fi domina o que a placa gasta acordada.** Por isso a estação envia **em lote**: mede a cada 10 min, guarda a leitura e conecta só a cada N leituras. O firmware reconecta rápido (canal, BSSID e IP guardados na RTC, sem varredura nem DHCP).

**A biruta pesa mais que tudo isso se ficar ligada.** O AS5600 gasta cerca de **1,5 mA** no modo de baixo consumo (LPM3) e 6,5 mA fora dele. Há dois cortes, conforme o modo de vento:

- **Modo janela:** alimente os módulos I²C por um GPIO (`pin_i2c_pwr`, veja [hardware.md](hardware.md#alimentação-dos-sensores-pelo-gpio)). O firmware os liga ao acordar e os desliga no deep sleep: de ~1,70 para **~0,22 mA**.
- **Modo contínuo:** a placa nunca entra em deep sleep, então o corte é o `pin_vane_pwr`, um pino só para o VCC do AS5600 ([hardware.md](hardware.md#alimentação-só-da-biruta-modo-contínuo)). A biruta liga por ~10 ms a cada leitura de direção (1 por segundo) e desliga: de 1,5 mA para **~0,07 mA** de média. Sem MOSFET: o AS5600 puxa 6,5 mA e um GPIO do ESP32-C3 entrega ~20 mA.

## Os dois perfis de medição

Na página da estação, em *Configurações → Medição, envio e energia*, o seletor **Perfil de medição** escolhe entre os dois.

### Padrão OMM (contínuo): o padrão das estações novas

Fica em light sleep o ciclo inteiro, conta **cada pulso** do anemômetro e, no fim do intervalo, entrega a **média de 10 min, a rajada de 3 s e a direção do período todo**, como os equipamentos profissionais e a OMM pedem. Também lê temperatura e umidade a cada minuto e entrega média, mínima e máxima do período, e guarda a intensidade máxima de chuva em 1 min. Os detalhes de cada medida estão em [padroes-de-medicao.md](padroes-de-medicao.md).

- Exige Hall de baixa corrente (o DRV5032 atende).
- Mudar o perfil reinicia a placa.
- Consumo: ~1,9 mA com a biruta sempre ligada (assim sai de fábrica: o pino da biruta vem como *Não usado*); **~0,48 mA com `pin_vane_pwr`**.

### Econômico (amostra): modo janela

A cada intervalo o chip acorda, conta pulsos por poucos segundos (8 s) em light sleep, lê o BME280, guarda a leitura e volta ao deep sleep. A velocidade e a rajada vêm de uma **amostra** curta, não da média do período: fica **fora do padrão OMM**, e o site avisa isso. A chuva continua certa, porque cada basculada acorda o chip.

## Autonomia estimada (bateria de 3000 mAh, sem sol)

Intervalo de 10 min, envio a cada 3 leituras, 80 % da capacidade aproveitável.

| Perfil | Consumo médio | Autonomia |
|---|---|---|
| Janela, biruta sempre ligada | ≈ 1,70 mA | ~59 dias |
| Contínuo, biruta sempre ligada (como sai de fábrica) | ≈ 1,91 mA | ~52 dias |
| Janela, `pin_i2c_pwr` (VCC cortado no sono) | ≈ 0,22 mA | ~450 dias |
| **Contínuo OMM, `pin_vane_pwr`** | ≈ 0,48 mA | **~210 dias** |
| Contínuo, `pin_vane_pwr`, envio a cada leitura | ≈ 0,80 mA | ~125 dias |
| Contínuo, `pin_vane_pwr`, HTTP assinado e potência do Wi-Fi reduzida | ≈ 0,43 mA | ~235 dias |
| Contínuo, sem biruta | ≈ 0,41 mA | ~245 dias |

Nos perfis de menor consumo a **autodescarga da bateria** (algo como 2 % ao mês) e o frio passam a pesar mais que o chip, e o painel solar vale a pena. O site calcula a autonomia ao vivo conforme você mexe na configuração e, a partir do firmware 0.8, mostra em *Diagnóstico* os **mAh/dia pelos tempos que a placa mediu** ao lado da estimativa. Os tempos (acordada, Wi-Fi, light sleep, envios e falhas) são reais; as correntes de cada estado ainda são de folha de dados.

## Internet ruim gasta menos, não mais

Com falhas seguidas a estação **recua**: pula 1, 2, 4... envios (até 60 min) em vez de ligar o Wi-Fi a cada ciclo, e as leituras ficam guardadas na flash. Com sinal fraco ou bateria baixa ela só manda um envio curto por conexão. Isso é a maior economia de Wi-Fi quando a rede cai. A atualização do firmware só começa com sinal bom, bateria normal e 3 envios bons seguidos. O que está guardado e quando chega: [firmware.md](firmware.md).

## Botões de economia no site

| Opção | Efeito |
|---|---|
| **Intervalo entre envios** | Menos leituras por hora. |
| **Enviar a cada N leituras** | Menos conexões Wi-Fi. É a maior economia. |
| **Enviar na hora se a rajada passar de X km/h** | Mantém o lote longo sem perder o aviso de vento forte. |
| **Economizar abaixo de X V** | Abaixo dessa tensão o intervalo é multiplicado. |
| **Hibernar abaixo de X V** | Abaixo dessa tensão a estação só dorme por 1 h, para proteger a célula. |
| **Carregando acima de X V** | Com painel solar, a tensão alta indica carga. A estação usa o intervalo curto (`charge_interval_min`) enquanto há energia sobrando. 0 desliga. |
| **Reduzir a potência do Wi-Fi automaticamente** | Com sinal bom, transmite com menos potência (~10 % menos de média no Wi-Fi). |
| **Enviar por HTTP assinado, sem TLS** | Dispensa o aperto de mão TLS: 0,5 a 1 s a menos de Wi-Fi por envio. O conteúdo fica legível na rede (não forjável); veja [firmware.md](firmware.md#envio-por-http-assinado). |
| **Modo calibração ao ligar (minutos)** | Wi-Fi ligado por esse tempo a cada boot a frio. Em campo, 0. |

Ao trocar a química da bateria, os dois limites de tensão recebem valores sugeridos para ela. A passagem entre normal, lento e hibernação tem histerese de 0,05 V, para não alternar quando a tensão oscila no limite.

Uma atualização de firmware pelo ar baixa cerca de 1,3 MB com o Wi-Fi ligado: conta como alguns envios de uma vez.

## O piso do hardware

O firmware só chega ao consumo da tabela se a placa não gastar sozinha. Numa ESP32-C3 SuperMini sem mexer:

- **LED de energia:** ~1 mA o tempo todo, quase tanto quanto o resto da estação inteira. Retire o LED (ou o resistor dele).
- **Regulador ME6211:** ~40 µA em repouso. Troque por um de baixa corrente quiescente e pico de pelo menos 500 mA (RT9080, HT7833), ou use um conversor buck de corrente quiescente baixíssima (TPS62840 e parecidos).
- **Divisor da bateria de 10 kΩ ligado direto:** ~210 µA. Use a [chave de MOSFET](hardware.md#divisor-da-bateria) (menos de 1 µA com o divisor de 10 kΩ) ou, sem ela, resistores de 1 MΩ (2 µA).
- **Pull-up baixo na saída do DRV5032:** não precisa; se usar, 1 MΩ.
- **AS5600:** além dos 1,5 mA, a plaquinha pode ter um LED. Use `pin_i2c_pwr` ou `pin_vane_pwr`.
- **Cabo USB num computador:** a placa não dorme enquanto ele estiver ali (para a porta continuar disponível). Em campo, sem cabo ou só com carregador, ela segue o ciclo de baixo consumo.

Meta de deep sleep depois dessas trocas: **20 µA ou menos** no modo janela. Meça de novo a cada mudança de hardware.

### LiFePO4 direto no 3V3, sem regulador

A faixa de 3,0 a 3,6 V de uma célula LiFePO4 serve ao ESP32-C3 (3,0 a 3,6 V), ao BME280, ao AS5600 (modo 3,3 V) e ao DRV5032. Sem regulador some a perda dele, e a célula aguenta melhor calor, frio e ciclos, o que é mais seguro ao ar livre. Cuidados:

- carregador próprio de LiFePO4, com corte em 3,6 V; um carregador de Li-ion (4,2 V) **estraga a célula**;
- nunca carregar abaixo de 0 °C (vale também para a Li-ion);
- escolha o tipo **LiFePO4** em *Bateria e economia* e use `critical_v` em torno de 3,0 V;
- capacitor de 470 µF a 1000 µF perto do ESP32, para os picos do Wi-Fi;
- como a curva de descarga da LiFePO4 é quase plana, a porcentagem de bateria do site é menos precisa: confie mais nos limites de tensão.

## Dimensionamento solar

Quanto de bateria e painel uma estação precisa para atravessar dias sem sol. As contas supõem:

- bateria com **80 % utilizáveis**;
- **2 h de sol pleno por dia** no inverno (sombra, nuvens e ângulo do painel; no Sul e Sudeste do Brasil costuma ser 3 a 4 h num local aberto);
- **70 % de rendimento** do carregador e da fiação;
- tensão média de 3,7 V.

**Bateria mínima** (mAh) para a autonomia sem sol:

| Consumo médio | 5 dias | 10 dias | 15 dias |
|---|---|---|---|
| 0,1 mA | 15 | 30 | 45 |
| 0,5 mA | 75 | 150 | 225 |
| 2 mA | 300 | 600 | 900 |

**Painel mínimo** para repor o consumo de um dia com 2 h de sol:

| Consumo médio | Energia por dia | Painel mínimo |
|---|---|---|
| 0,1 mA | 9 mWh | 6 mW |
| 0,5 mA | 44 mWh | 32 mW |
| 2 mA | 178 mWh | 127 mW |

Com o perfil OMM otimizado (~0,5 mA) um painel de **1 W sobra** por uma ordem de grandeza, e uma bateria de 1000 a 3000 mAh dá meses de autonomia. Então o limite real deixa de ser a energia média e passa a ser:

- **frio:** a bateria rende menos e não pode ser carregada abaixo de 0 °C;
- **sombra:** um painel meio sombreado por uma cerca ou árvore entrega uma fração do nominal;
- **picos do Wi-Fi** (350 mA): a bateria e o capacitor precisam aguentar;
- **autodescarga** e envelhecimento da célula.

Na dúvida use um painel de 1 a 2 W e uma bateria de pelo menos 1000 mAh.

## Como medir de verdade

Use um **Power Profiler Kit II (PPK2)** ou um **INA219** com registro, em série com a bateria; um multímetro de µA só serve para o deep sleep.

1. **Deep sleep** (modo janela, ou com o perfil contínuo desligado): alvo ≤ 20 µA. Se passar, procure LED, regulador e divisores (seção acima).
2. **Light sleep com o rotor parado e girando** (modo contínuo): compare com o ~0,25 mA estimado. Confira o efeito do `pin_vane_pwr`.
3. **Um envio completo:** corrente média e duração do Wi-Fi (conectar, TLS, POST). Compare com 110 mA por 2,6 s.
4. **Uma falha de Wi-Fi** (roteador desligado): tempo até desistir; é o que o recuo evita.
5. **A biruta:** a corrente com o `pin_vane_pwr` ligando e desligando e a fuga com ela desligada (deve sobrar menos de 10 µA).
6. Atualize as constantes de [web/src/lib/energy.ts](../web/src/lib/energy.ts) com os seus números; o site passa a calcular a autonomia e a comparar com os tempos medidos pela placa.

## Ideias para economizar ainda mais

Estas não estão implementadas; os circuitos e as alternativas estão em [circuitos-opcionais.md](circuitos-opcionais.md):

- **ESP-NOW para um gateway:** um segundo ESP32 na tomada recebe o pacote em poucos milissegundos e repassa ao servidor.
- **Coprocessador de baixo consumo (ATtiny)** contando pulsos, ou um **ESP32-C6** com núcleo auxiliar: o chip principal fica em deep sleep e a medida continua contínua.
- **Cache de sessão TLS:** não é viável no Arduino core 2.0.17 (a biblioteca não deixa reaproveitar a sessão); a opção de HTTP assinado cobre o mesmo ganho.
