# Montagem 3D: peças e materiais

Guias da montagem: [1. peças](montagem-3d-pecas-e-materiais.md) · [2. impressão](montagem-3d-impressao.md) · [3. montagem](montagem-3d-passo-a-passo.md) · [4. sensores e fiação](montagem-3d-sensores-e-fiacao.md) · [5. testes e manutenção](montagem-3d-testes-e-manutencao.md) · [desenhos](montagem-3d-desenhos.md)

Como montar a biruta, o anemômetro, o pluviômetro e a torre do sensor de ambiente, do arquivo 3D ao teste. As peças partem de dois modelos do MakerWorld, adaptados para os sensores abaixo:

- **Biruta, anemômetro e torre do sensor de ambiente:** *Fully optional smart weather station*, de PeppeBytes.
- **Pluviômetro:** [*Rain Gauge*, de laisch](https://makerworld.com/pt/models/1366151-rain-gauge).

| Instrumento | Sensor | Ímãs |
|---|---|---|
| Biruta | AS5600 (ângulo) | 1 ímã 6 × 3 comum, em pé |
| Anemômetro | DRV5032FA (Hall, SOT-23) | 3 ímãs 6 × 3 |
| Pluviômetro | DRV5032FA (Hall, SOT-23) | 1 ímã 6 × 3 |
| Torre do sensor de ambiente | Módulo AHT20 + BMP280 (placa quadrada de cerca de 16,3 mm) | não usa |

> **Firmware:** o módulo AHT20 + BMP280 é o **sensor de ambiente 4** em *Sensores e pinos* (o AHT20 dá temperatura e umidade; o BMP280, a pressão). O suporte foi escrito e as contas foram conferidas no computador (exemplo da folha de dados do BMP280, conversão e CRC do AHT20), mas **ainda não foi testado com o módulo real**. Só vale a partir do firmware que traz esse suporte: a 0.9.0 lê apenas o BME280; vale a partir da 0.9.1. Veja [firmware.md](firmware.md#sensor-de-ambiente).

> **Status:** tudo foi conferido no computador (encaixes, interferências e campo dos ímãs). **Nenhuma peça desta versão foi impressa nem testada em hardware.** Registre o que encontrar.

![Peças para imprimir](img/montagem/pecas-para-imprimir.png)

## 1. Gere os arquivos

Os `.stl` **não são distribuídos**: os modelos têm licença própria (veja [THIRD_PARTY.md](../THIRD_PARTY.md)). Você baixa os dois e um script faz as adaptações.

1. No MakerWorld, baixe o `.3mf` de **Fully optional smart weather station** (PeppeBytes) e o de **Rain Gauge** (laisch).
2. Salve os dois em `adaptacao_sensores_v2/origem/`. Para a **torre do sensor de ambiente** (arquivo 10), salve também ali o STL **`sensors cover tover.stl`** do modelo do autor (a torre do abrigo, de 40 × 40 × 81 mm). Sem ele, a peça 10 não é gerada e as outras saem normalmente.
3. Com Python 3.10 ou mais novo, dentro de `adaptacao_sensores_v2/`:

```bash
pip install -r requirements.txt
python fonte/gerar_pecas.py     # cria imprimir/
python fonte/conferir.py        # deve terminar com TUDO CERTO
```

O script acha as peças pela forma, e não pelo nome. Se o autor atualizar o modelo, ele avisa qual peça não encontrou.

## 2. Peças adaptadas (pasta `imprimir/`)

| Arquivo | O que é | Qtde |
|---|---|---|
| `00_gabarito_608.stl` | Teste do encaixe do rolamento. **Imprima primeiro.** | 1 |
| `01_biruta_copo_base.stl` | Copo que gira, para ímã comum em pé | 1 |
| `01b_biruta_copo_base_ima_diametral.stl` | Alternativa ao 01, para ímã diametral deitado | (ou) |
| `01c_biruta_copo_base_fino.stl` | Igual ao 01 (ímã em pé), com a saia de 0,84 mm: 2,9 g mais leve e a biruta gira mais solta | (ou) |
| `02_biruta_flecha_e_lastro.stl` | Flecha com rabo de andorinha e o lastro | 1 |
| `03_biruta_cabecote.stl` | Parte fixa: rolamento e placa AS5600, presa por lingueta e clipe | 1 |
| `04_biruta_tampa.stl` | Tampa (serve à biruta e ao anemômetro) | **2** |
| `05_anemometro_rotor.stl` | Rotor com 3 bolsos de ímã e 1 de contrapeso | 1 |
| `06_anemometro_cilindro_fixo.stl` | Parte fixa: rolamento e sensor | 1 |
| `07_anemometro_copos_x3.stl` | Três copos Ø50 de parede fina (0,84 mm), boca lisa, com haste fina em D, centro a 83 mm do eixo | 1 |
| `08_suporte_drv5032_anemometro.stl` | Berço do sensor do anemômetro | 1 |
| `09_suporte_drv5032_pluviometro.stl` | Espaçador com o berço do sensor de chuva | 1 |
| `10_torre_sensor_ambiente.stl` | Torre do abrigo (base redonda e mastro do autor) com um **berço de encaixe** para o módulo AHT20 + BMP280, travado por lingueta e com furo lateral para o cabo. Veja [a montagem](montagem-3d-passo-a-passo.md#torre-do-sensor-de-ambiente). | 1 |

Os cilindros são mais baixos que os do autor: montada, a biruta tem **38 mm** (sem a flecha) e o anemômetro, **31 mm**.

## 3. Peças do autor, sem mudanças

Imprima direto do `.3mf`:

| Para | Peças |
|---|---|
| Pluviômetro (*Rain Gauge*) | `Base`, `Bucket_V3`, `Funnel`, `Mesh`, `Electronics_Lid`, `cable_plug` e, se for usar, o suporte `Mounting` |
| Fixação | `supporti ...` (braços e acoplamento ao mastro) |
| Abrigo e caixa | `scatola da palo ...`. A torre `sensors cover ...` **não** se imprime direto: a peça 10 a substitui, com o berço do módulo. |

**Não imprima** `cilindro rotante`, `Banderuola`, `Cilindro fisso`, `anemometro_cil_rot`, `anemometro_cil_fisso` nem `anemometro pala`: os arquivos 01 a 07 substituem todas.

## 4. Lista de compras (vento e chuva)

| Qtde | Item | Observação |
|---|---|---|
| 5 | Ímã de neodímio **6 × 3 mm** | 1 biruta, 3 anemômetro, 1 pluviômetro. O ímã comum (polos nas faces) serve. Compre alguns a mais. |
| 1 | Módulo **AS5600** | A plaquinha comum de cerca de 23 × 23 mm. **Meça a sua.** |
| 2 | **DRV5032FADBZR** (SOT-23) | Anemômetro e pluviômetro. Compre 2 de reserva: são minúsculos |
| 1 | Módulo **AHT20 + BMP280** | Placa quadrada de cerca de **16,3 × 16,3 mm**, com 4 furos (VDD, SDA, GND, SCL) e dois furos de fixação. **Meça a sua** (a espessura, sobretudo). O firmware precisa ter o suporte ao sensor 4: veja o aviso no início deste guia. |
| 2 | Capacitor cerâmico de 100 nF | Um junto de cada DRV5032 |
| 2 | Rolamento **608ZZ** (8 × 22 × 7 mm) | Em área com maresia, prefira 2RS |
| ~1,3 g | Fio de solda | Contrapeso do rotor. Nada que o ímã atraia. |
| — | Fio 28 a 30 AWG | 4 vias (biruta) e 3 vias (anemômetro e pluviômetro) |
| — | Epóxi ou cola quente, termorretrátil fino | |
| 9 | Inserto de latão M3 e parafuso M3 × 12 cabeça chata | Pluviômetro, conforme o autor |
| — | Filamento de 1,75 mm | Eixo da báscula do pluviômetro |
| — | Parafusos e mastro | Conforme os modelos dos autores |

Ferramentas: ferro de solda de ponta fina, pinça, multímetro, lupa (ajuda muito) e, se possível, uma balança de 0,1 g.

A eletrônica da estação (ESP32-C3, sensores de ambiente, bateria) está em [hardware.md](hardware.md).

Próximo: [impressão](montagem-3d-impressao.md).
