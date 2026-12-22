# Instalação numa cerca de madeira

Onde e como prender cada instrumento numa cerca de madeira comum, com mourões e tábuas. Os suportes de tubo 3/4", o abrigo do sensor e a caixa do poste são os do modelo do autor ([THIRD_PARTY.md](../THIRD_PARTY.md)); o mastro fica com suportes de aço comprados.

![Instalação numa cerca de madeira](img/montagem/instalacao-cerca.png)

> **Status:** recomendações de instalação; nada foi instalado em campo ainda. Registre o que encontrar.

## Por que a cerca pede cuidado

- **A cerca freia o vento.** Logo acima e atrás dela o ar fica turbulento, e o anemômetro mede menos que o vento real. Por isso o anemômetro fica **pelo menos 1 m acima do topo da cerca**.
- **A cerca balança.** As tábuas vibram com a rajada, e a biruta junto. Prenda tudo nos **mourões**, nunca nas tábuas.
- **A madeira esquenta no sol.** O sensor de temperatura perto dela mede o calor da madeira, não o do ar.

## Material

| Item | Para quê |
|---|---|
| Tubo galvanizado 3/4" (cerca de 27 mm de diâmetro externo), cerca de 2,5 m | Mastro |
| 2 suportes de antena de parede, de aço galvanizado, com abraçadeira para o tubo | Prendem o mastro no mourão |
| Parafusos para madeira (soberba) de aço inox ou galvanizado, 5 × 50 mm ou maiores | Fixação dos suportes |
| Travessa de tubo ou de perfil de alumínio, cerca de 60 cm | Anemômetro e biruta lado a lado |
| Suportes do autor para tubo 3/4" (*supporti anemometro e banderuola*), e caixa (*scatola da palo*) | Impressos em PETG ou ASA |
| Torre do sensor de ambiente (peça 10, a *sensors cover* com o berço do módulo) | Impressa em PETG ou ASA |
| Suporte do pluviômetro (*Mounting*, do modelo de laisch) e uma tábua ou cantoneira nivelada | Pluviômetro no outro mourão |
| Abraçadeiras de nylon com proteção UV, prensa-cabos e fita de autofusão | Cabos |

## Disposição

| Instrumento | Onde | Altura | Cuidados |
|---|---|---|---|
| **Mastro** | Mourão da ponta da cerca, do lado de onde vem o vento predominante | Do chão até cerca de 1 m acima do topo da cerca | Dois suportes de aço afastados cerca de 40 cm, mastro no prumo (nível de bolha) |
| **Anemômetro** | Uma ponta da travessa | No topo do mastro | O círculo dos copos tem cerca de 22 cm |
| **Biruta** | Outra ponta da travessa, a pelo menos 60 cm do anemômetro | Mesma altura | A cauda gira livre, sem bater no mastro nem nos fios |
| **Caixa da eletrônica** | No mastro, logo abaixo da travessa | Cerca de 2,5 m | Na sombra, prensa-cabos virados para baixo e uma curva de gotejamento em cada fio |
| **Painel solar** | No mastro, abaixo da caixa | Acima da cerca | Voltado para o **norte**, inclinado pela latitude mais uns 10°, sem sombra ao longo do dia |
| **Abrigo do sensor de ambiente** (torre, peça 10) | Num braço de pelo menos 30 cm, no lado **sul** do mastro ou do mourão | **1,5 a 2 m** do chão | Longe da madeira, da caixa e do painel, sobre grama e não sobre concreto |
| **Pluviômetro** | **Outro mourão**, a alguns metros do mastro | Boca cerca de 10 a 30 cm acima do topo da cerca | Boca nivelada; nunca embaixo da travessa (a água escorre dela para o funil); longe de árvores e telhados |

No hemisfério sul o sol passa pelo norte: o lado sul do mourão fica na sombra a maior parte do dia, por isso o abrigo vai ali.

Regra prática para obstáculos (árvores, casa, galpão): mantenha o pluviômetro a uma distância de pelo menos **duas vezes a altura** do obstáculo acima da boca do funil, e o anemômetro o mais longe possível deles.

## Cabos

- **I²C (biruta e abrigo do BME280): até cerca de 1 m da caixa.** Por isso a caixa fica no alto do mastro. Se a caixa precisar ficar embaixo, volte o I²C para 100 kHz ([datasheets.md](datasheets.md#velocidade-do-barramento)) e teste antes de fechar.
- **Hall do anemômetro e do pluviômetro:** sinal digital simples, aceita alguns metros de cabo. O do pluviômetro desce do mastro e corre preso ao mourão e às tábuas.
- Use cabo com cobertura para uso externo, prenda com abraçadeira UV a cada 30 cm e deixe folga perto de cada instrumento, para tirá-lo na manutenção.
- Se usar a alimentação I²C pelo GPIO ([hardware.md](hardware.md#alimentação-dos-sensores-pelo-gpio)), o fio de VCC da biruta e do abrigo sai desse pino.

## Montagem, na ordem

1. Na bancada: monte e teste tudo com o cabo USB ([testes](montagem-3d-testes-e-manutencao.md)).
2. Parafuse os dois suportes de aço no mourão, no prumo, e prenda o mastro.
3. Monte a travessa, depois o anemômetro e a biruta. Confira com o nível de bolha.
4. Prenda a caixa, o painel e o abrigo; passe e prenda os cabos.
5. Instale o pluviômetro no outro mourão e nivele a boca.
6. Ligue, espere a primeira leitura no site e faça o [ajuste do norte da biruta](calibracao.md#1-direção-da-biruta).

## Segurança

- Trabalhe em dupla e com escada firme. Nunca instale perto de rede elétrica.
- Em local exposto, aterre o mastro ([hardware.md](hardware.md)).
- Depois de uma ventania, confira os parafusos dos suportes e o prumo do mastro.
