# Montagem 3D: impressão

Guias da montagem: [1. peças](montagem-3d-pecas-e-materiais.md) · [2. impressão](montagem-3d-impressao.md) · [3. montagem](montagem-3d-passo-a-passo.md) · [4. sensores e fiação](montagem-3d-sensores-e-fiacao.md) · [5. testes e manutenção](montagem-3d-testes-e-manutencao.md) · [desenhos](montagem-3d-desenhos.md)

> **Status:** tudo foi conferido no computador (encaixes, interferências e campo dos ímãs). **Nenhuma peça desta versão foi impressa nem testada em hardware.** Registre o que encontrar.

## Meça antes de imprimir

| O que medir | Usado no projeto | Se for diferente, mude em [gerar_pecas.py](../adaptacao_sensores_v2/fonte/gerar_pecas.py) |
|---|---|---|
| Lado da placa AS5600 | 23,0 mm | `PCB` |
| Espessura da placa | 1,6 mm | `PCB_T` |
| Altura do chip sobre a placa | 1,6 mm | `CHIP_H` |
| Ímã | Ø6 × 3 mm | `IMA_D`, `IMA_T` (rotor) e o bolso em `make_andorinha.py` (biruta) |
| Placa do módulo AHT20 + BMP280: largura × altura | 16,3 × 16,3 mm | `PLACA_L`, `PLACA_A` em [torre_ambiente.py](../adaptacao_sensores_v2/fonte/torre_ambiente.py) |
| Espessura dessa placa | 1,6 mm (**suposto**, não medido) | `PLACA_E` (o bolso leva 0,3 mm de folga, `FOLGA`) |

Depois de mudar, rode `gerar_pecas.py` e `conferir.py` outra vez (a torre 10 também se refaz sozinha com `python fonte/torre_ambiente.py`).

## Placas prontas para Bambu Lab

`python fonte/placas_bambu.py A1` (depois de `gerar_pecas.py`) monta as placas em `adaptacao_sensores_v2/imprimir/bambu/`, para mesa de 256 × 256 mm. Troque `A1` por `P1P`, `P1S` ou `X1C`. Cada placa junta peças que usam **as mesmas configurações**. A A1 mini (180 mm) imprime tudo menos a flecha.

Com o **Bambu Studio instalado** no computador, cada placa já sai como **projeto configurado**: impressora com bico de 0,4 mm, Generic PETG HF, mesa Textured PEI, o processo e os ajustes da tabela abaixo, inclusive os ajustes por peça (rotor e lastro). Abra com **Arquivo → Abrir projeto**, troque o filamento pelo seu se quiser e fatie. Sem o Bambu Studio, o arquivo traz só a geometria: importe com **Arquivo → Importar** e aplique a tabela à mão.

### Antes de tudo

| Item | Como |
|---|---|
| Filamento | **PETG HF** (A1 e P1P, impressora aberta) ou **ASA** (P1S e X1C, fechadas; aguenta mais sol). Cor clara, para esquentar menos. PLA só para teste na bancada. |
| Secagem | PETG e ASA absorvem umidade: 65 °C por 8 h (PETG) ou 80 °C por 4 h (ASA). Filamento úmido dá fios e bolhas, e estraga os copos de parede fina. |
| Mesa | Textured PEI. Na lisa, passe cola bastão antes do PETG. |
| Calibração | Marque **Flow dynamics calibration** na janela de impressão. |
| Ordem | Imprima a **placa 1** primeiro e teste o rolamento. Só depois as outras. |
| Suporte | **Desligado em todas as placas** (*Support → Enable support* desmarcado). O teto dos assentos do 608 (00, 03 e 06) sobe em **cone de 45°** e o rolamento apoia pelo chanfro da pista externa; antes eram batentes planos, que o fatiador imprimia como **anéis soltos no ar**. O que fica no ar agora são só **pontes** (de até 15 mm), que o Bambu Studio faz sem suporte. Suporte dentro dos assentos estragaria o encaixe. Conferido fatiando as placas na A1. |

### Configurações por placa

Partida: o perfil do sistema indicado em *Process*; mude só o que está na tabela. Os nomes são os do Bambu Studio em inglês.

| Placa | Peças | Perfil de partida | Mude |
|---|---|---|---|
| **1. Gabarito 608** | 00 | 0.20mm Standard | Wall loops **4**; Sparse infill **25 % gyroid**; Top/Bottom shell layers **5 / 4**; Elephant foot compensation **0,15 mm**. São as mesmas da placa 2, para o teste valer. |
| **2. Estrutura** | 01 (ou 01b), 03, 04 × 2, 05, 06. A **placa 2b** é a mesma com o **01c** (copo base fino) | 0.20mm Standard | Igual à placa 1. No 01c a saia tem 0,84 mm: o fatiador faz ali só 2 linhas sozinho, e o fundo continua com 4. No **05 rotor**, com botão direito → *Add settings*: Wall loops **3** e Sparse infill **10 %** (ele gira: mais leve é melhor). Support: **off**. |
| **3. Flecha e lastro** | 02 | 0.20mm Standard | Wall loops **3**; Sparse infill **10 % gyroid**; Top/Bottom shell layers **4 / 3**. No **lastro**, *Add settings* → Sparse infill **100 %**. |
| **4. Copos** | 07 (os 3 copos) | **0.16mm Optimal** | Wall loops **2** (a parede tem 0,84 mm, duas linhas de 0,42); Sparse infill **50 % gyroid** (só a haste e o encaixe têm miolo); Top/Bottom shell layers **4 / 3**; Detect thin wall **on**; Slow down for overhangs **on**; Seam position **Back**; Support **off** (o copo não precisa);  Brim **No brim** (a boca não tem aba: só um anel de 0,84 mm e a base da haste tocam a mesa; use PEI texturizada limpa com álcool, ou uma camada fina de bastão de cola, e não mexa na mesa durante a primeira hora). Os 3 copos juntos, para saírem com o mesmo peso. |
| **5. Suportes dos sensores** | 08 × 2, 09 × 2 | **0.12mm Fine** | Wall loops **3**; Sparse infill **100 %**; Support **off**. Vão 2 de cada: as peças são pequenas e fáceis de perder. |
| **6. Torre do sensor de ambiente** | 10 | **0.16mm Optimal** | Wall loops **3**; Sparse infill **25 % gyroid**; Top/Bottom shell layers **4 / 4**; Support **off** (o berço não tem parede no ar). **Use PETG.** A lingueta de trava tem 1,2 mm e flexiona no sentido que puxa as camadas: com 3 paredes de PETG ela aguenta, mas em PLA tende a trincar. |

Para o **pluviômetro**, imprima as peças pelo arquivo do autor (já vem configurado para Bambu Lab), com a **pausa na camada 18** da báscula descrita abaixo.

### Depois de imprimir

- **Copos:** pese os três. Diferença acima de 0,2 g desequilibra o rotor: lixe a boca do mais pesado.
- **Flecha:** com a biruta montada e o eixo **deitado**, ela deve parar em qualquer posição. Se a cauda cair, ponha peso no bolso do lastro (fio de solda enrolado ou chumbo de pesca, colado); a flecha leve com o lastro cheio responde melhor que uma flecha pesada.
- Retire fios de plástico de dentro dos copos: sobras soltas desequilibram.

## Por que o anemômetro é assim

O rotor parte quando o vento vence o atrito do rolamento (força ∝ área do copo) e acompanha a rajada tanto melhor quanto menor a inércia por área de copo. Por isso o copo é **grande e de parede fina**:

| | Original Ø40 | Ø50 ampliado | **Ø50 de parede fina, haste fina (atual)** |
|---|---|---|---|
| Massa por copo com haste | 5,8 g | 9,6 g | **5,2 g** |
| Inércia por copo (g·mm²), estimada | 29 600 | 55 900 | **30 000** |
| Área ÷ inércia (resposta à rajada) | 1,00 | 0,83 | **cerca de 1,5** |

- **Copo ogival sem suporte:** arco de círculo junto à boca (parede vertical, como num copo hemisférico, que é o que pega o vento) e cone de 42° até um topo plano de Ø6 mm. Nenhuma parede passa de 42° da vertical, então cada camada se apoia na de baixo e não sobram fios soltos. Parede de 0,84 mm **medida na horizontal** (o fatiador faz só 2 linhas, sem fresta para preencher) e boca lisa, sem aba. O copo ficou 3,5 mm mais fundo (34 mm), o que não muda a boca nem a área exposta ao vento.
- **Haste em D**, de 2,2 × 6 mm: os 2,2 mm são o que bate no ar ao girar, menos arrasto parasita. Com o vento a 120 km/h trabalha a cerca de 10 MPa (o PETG aguenta cerca de 50).
- **Copo 4 mm acima da haste:** o conjunto ficou baixo, e assim os copos passam **5 mm** acima de uma base plana encostada na tampa.
- Um copo menor seria mais leve, mas partiria com mais vento: a massa e a força caem juntas, e o atrito do rolamento fica.

## Orientação

Todos os arquivos saem na orientação de impressão.

| Arquivo | Como fica na mesa |
|---|---|
| 00 gabarito | Anel na mesa, pino em pé |
| 01 copo base | Abertura para cima |
| 02 flecha e lastro | Bandeira para cima |
| 03 cabeçote | Abertura para cima (boca do rolamento na mesa) |
| 05 rotor | Abertura para cima |
| 06 cilindro fixo | Boca do rolamento na mesa |
| 07 copos | Boca do copo e base da haste na mesa |

O cabeçote (03) tem um **clipe** que flexiona: se ele sair grudado na parede do bolso, passe um estilete na fenda de 0,5 mm antes de flexionar.
| 08 suporte do anemômetro | Bolso do sensor para cima, sem suporte |
| 09 espaçador do pluviômetro | Bolso do sensor **na mesa**, pino para cima |
| 10 torre do sensor de ambiente | Base redonda na mesa, mastro e berço **em pé** |

Se o fatiador tiver **compensação de "pé de elefante"**, ligue (cerca de 0,15 mm): as bocas dos rolamentos encostam na mesa.

## Báscula do pluviômetro: pausa para o ímã

A peça `Bucket_V3` tem uma cavidade fechada no braço. No fatiador, programe uma **pausa na camada 18** (camada de 0,2 mm, como pede o autor), ponha o ímã 6 × 3 na cavidade e continue. O polo não importa. Confira antes da pausa se o bico não vai puxar o ímã: uma gota de cola ajuda.

## Teste o rolamento primeiro

![Encaixe do rolamento](img/montagem/rolamento-608-encaixe.png)

Os assentos usam **nervuras**: o furo e o poste têm folga, e só as nervuras tocam o rolamento, amassando um pouco. Isso absorve a variação de cada impressora.

Os pinos são feitos para um furo de **8,30 mm**, medido no rolamento usado neste projeto (o nominal de um 608 é 8,00 mm). Meça o seu: se for diferente, mude `BRG_d` em [comum.py](../adaptacao_sensores_v2/fonte/comum.py) e gere as peças de novo.

Imprima o `00_gabarito_608.stl` com o mesmo material e os mesmos parâmetros das peças. O rolamento deve entrar no anel e no pino **com pressão firme** e não balançar.

| No gabarito | Em [comum.py](../adaptacao_sensores_v2/fonte/comum.py) |
|---|---|
| Não entra, ou o rolamento passa a girar pesado | Diminua `INTERF_EXT` (anel) ou `INTERF_INT` (pino) em 0,05 |
| Entra solto ou balança | Aumente em 0,05 |

Gere as peças de novo antes de imprimir as demais.

Próximo: [montagem](montagem-3d-passo-a-passo.md).
