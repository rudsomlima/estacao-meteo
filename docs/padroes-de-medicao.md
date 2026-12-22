# Padrões de medição

O que cada número da estação significa: o **período**, o **método** e a **resolução** de cada medida, e as convenções de dia e de hora. A estação segue as práticas do Guia de Instrumentos e Métodos de Observação da OMM (WMO-No. 8) onde o hardware permite, e este manual diz onde ela **não** segue.

Para ligar o modo certo, veja [energia.md](energia.md#os-dois-perfis-de-medição). Para ajustar fator, norte e chuva, veja [calibracao.md](calibracao.md).

## Dois perfis

| | **Padrão OMM (contínuo)** | **Econômico (amostra)** |
|---|---|---|
| Vento | média, rajada e direção do período inteiro (10 min) | uma amostra de 8 s a cada intervalo |
| Temperatura e umidade | lidas a cada minuto: média, mínima e máxima | uma leitura por intervalo |
| Chuva | soma e intensidade máxima em 1 min | soma |
| Consumo | ~0,5 mA com `pin_vane_pwr` | ~0,2 mA |
| Conforme a OMM | sim | **não** (vento): o site avisa "fora do padrão OMM" |

As estações novas nascem no **Padrão OMM**. As estações antigas continuam como estavam até você trocar o perfil na página da estação, em *Configurações → Medição, envio e energia*.

## O que cada medida é

| Medida | Período e método | Resolução | Observação |
|---|---|---|---|
| **Temperatura** | média de 10 min das leituras de 1 min; `tmin` e `tmax` são o menor e o maior valor de 1 min | 0,1 °C | no perfil econômico não há mínima e máxima do período |
| **Umidade relativa** | média das leituras de 1 min | 1 % | só com BME280 |
| **Pressão da estação** (QFE) | média das leituras do período | 0,1 hPa | é a pressão no local do sensor |
| **Vento médio** | média dos pulsos do anemômetro nos 10 min | 0,1 m/s | só vale se o fator de calibração (`k_wind`) estiver certo |
| **Rajada** | maior média móvel de **3 s** (`gust_window_s`) do período, com a **hora** e a **direção** em que ocorreu | 0,1 m/s | o DRV5032 limita a medida a ~14 m/s (veja abaixo) |
| **Direção do vento** | média **vetorial** das direções (vetores unitários), **sem** as leituras de calmaria (< 0,5 m/s) | 1° | de onde o vento vem, 0° = Norte, horário |
| **Dispersão da direção** (σθ) | desvio-padrão de Yamartino das direções do período | 1° | indica turbulência |
| **Chuva** | soma das basculadas × `mm_per_tip` desde a leitura anterior | uma basculada (por exemplo 0,64 mm) | a basculada acorda a placa: nenhuma se perde |
| **Intensidade de chuva** | maior número de basculadas em **1 min**, em mm/h | uma basculada por minuto | |
| **Completude** (`n`) | % das amostras esperadas que foram válidas no período (biruta e ambiente; vale o pior) | 1 % | 100 % = nada faltou |

**Por que a direção ignora a calmaria.** Com vento fraco demais para girar a biruta, a direção lida é lixo. Médias de direção com esses valores enganam; por isso eles ficam de fora. Se **todo** o período foi calmaria, a direção sai vazia.

**Por que a média é vetorial.** A média aritmética de 350° e 10° dá 180°, o contrário do certo (0°). Com vetores unitários, ela dá 0°.

## Hora, relógio e período

- **Toda hora é UTC.** A placa recebe a hora do servidor a cada envio (campo `now`, numa resposta assinada), estima a deriva do oscilador dela (em ppm) e corrige o tempo de sono. Os ciclos acordam alinhados à fronteira do intervalo em UTC: :00, :10, :20, :30...
- Cada leitura guardada na placa leva um **número de sequência** e a hora UTC. Se a internet cair, o servidor recebe as leituras depois, com a hora certa de cada uma, e **nada é contado em dobro** (a chuva não soma duas vezes).
- O CSV exportado traz a hora em ISO 8601 UTC (`2026-12-20T12:00:00Z`).

## O dia

Há duas convenções, e o site deixa escolher nas configurações do site (*Unidades e mapa → Início do dia*):

- **Dia local:** da meia-noite à meia-noite no fuso do navegador.
- **12 UTC a 12 UTC:** o dia D vai das 12 UTC de D−1 às 12 UTC de D (9 h em Brasília). É a convenção do INMET para a **chuva diária**. Use esta ao comparar com estação do INMET.

O resumo diário usa a convenção escolhida para somar a chuva e achar as mínimas e máximas.

## Horas e dias válidos

Uma **hora** vale se tiver pelo menos **75 %** das leituras esperadas (60 ÷ intervalo; com 10 min, 4,5, isto é, 5 de 6). Um **dia** é **completo** com as **24 horas válidas**. Só então a média diária (a média das médias horárias) vale como "média do dia". Dias com falha de internet ou de energia aparecem como **incompletos** em Análises, com as horas válidas (por exemplo 21/24). As máximas, mínimas e a chuva são mostradas mesmo assim, porque são o que foi medido.

## Controle de qualidade

O servidor **nunca descarta** uma leitura só porque ela parece estranha: ele a guarda e **marca** a medida suspeita (campo `qc`). São suspeitas:

- **salto** de mais de 5 °C, 25 % de umidade ou 2 hPa em até 10 min;
- **incoerência:** rajada menor que o vento médio; temperatura mínima acima da média, ou máxima abaixo dela;
- **sensor travado:** temperatura ou pressão idênticas em 6 ou mais leituras da mesma hora.

Valores **fisicamente impossíveis** (fora da faixa do sensor) viram vazio, e o fato fica no evento "qc" da estação. O cartão técnico mostra "última leitura com medida suspeita", Análises mostra o número de leituras suspeitas por dia, e o CSV traz a coluna `qc`.

## Medidas derivadas

Calculadas no site a partir das medidas; não são gravadas.

| Grandeza | Como |
|---|---|
| **Ponto de orvalho** | fórmula de Magnus |
| **Pressão ao nível do mar** (QFF) | fórmula hipsométrica com a **temperatura de agora e a de 12 h atrás** e a altitude da estação (informe a altitude certa em *Configurações*; erro de 10 m dá ~1,2 hPa) |
| **QNH** | a pressão que, reduzida pela atmosfera padrão, dá a altitude da estação (a usada em aviação) |
| **Tendência da pressão** | diferença em 3 h, e o **código de característica** 0 a 8 do boletim sinótico |
| **Sensação térmica** | **índice de calor** (NWS) com T ≥ 27 °C e UR ≥ 40 %; **sensação pelo vento** com T ≤ 10 °C e vento > 4,8 km/h; fora disso, a fórmula de Steadman |
| **Vento a 10 m** | o medido, reduzido pelo perfil logarítmico com a altura do anemômetro e a rugosidade do terreno (`z0`) da *Ficha do local* |
| **Vento a 2 m** | FAO-56 (para evapotranspiração) |
| **Evapotranspiração de referência (ETo)** | Hargreaves-Samani, só com a temperatura e a latitude |

## Ficha do local

Na página da estação, em *Configurações → Placa e sensores → Ficha do local*, guarde o que dá sentido às medidas:

- **altura** do anemômetro (a OMM pede 10 m em terreno aberto), do sensor de temperatura (1,25 a 2 m) e do pluviômetro;
- **rugosidade do terreno** `z0` (0,03 m é grama baixa; 0,1 a 0,25 m com arbustos; 0,5 a 1 m em área urbana);
- **classe de exposição** de 1 (terreno aberto) a 5 (muito abrigado): uma estação de classe 4 ou 5 não é comparável com uma de classe 1;
- modelos dos sensores e datas das últimas calibrações.

A ficha **não vai para a placa**: serve só para interpretar os dados.

## Limites conhecidos

- **Faixa do anemômetro.** O DRV5032FA amostra a 20 Hz; com 3 ímãs isso limita a medida a cerca de **14 m/s (50 km/h)**. Acima disso o vento é subestimado. A OMM pede medir até 50 a 75 m/s. O projeto mantém o DRV5032 por causa do consumo; veja [montagem-3d-sensores-e-fiacao.md](montagem-3d-sensores-e-fiacao.md).
- **Altura do anemômetro.** Numa cerca ou num mastro curto o vento é menor que a 10 m. Informe a altura na ficha.
- **Perfil econômico.** O vento é uma amostra de 8 s, não a média de 10 min, e não há mínima e máxima de temperatura do período.
- **Exatidão.** Os números do site são os do sensor depois dos ajustes de calibração; sem comparar com um instrumento de referência, eles não são "certificados". Compare uma semana com a estação automática do INMET mais próxima (temperatura, umidade, pressão ao nível do mar, chuva diária e vento, lembrando da diferença de altura).

Como exportar: [api.md](api.md) (`/readings?res=raw`) e o botão **Baixar CSV** em *Administração → Site e placas → Exportar leituras (CSV)*.
