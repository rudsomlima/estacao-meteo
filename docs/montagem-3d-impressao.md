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

Depois de mudar, rode `gerar_pecas.py` e `conferir.py` outra vez.

## Material e parâmetros de partida

| Item | Sugestão |
|---|---|
| Material | **PETG** ou **ASA**, cor clara. PLA só para teste na bancada. |
| Bico e camada | 0,4 mm e 0,2 mm (0,12 mm nos arquivos 08 e 09) |
| Perímetros | 3 ou mais |
| Preenchimento | 20 a 30 % (100 % no 08) |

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
| 07 e 07b copos | Base da haste na mesa |
| 08 suporte do anemômetro | Bolso do sensor para cima, sem suporte |
| 09 espaçador do pluviômetro | Bolso do sensor **na mesa**, pino para cima |

Se o fatiador tiver **compensação de "pé de elefante"**, ligue (cerca de 0,15 mm): as bocas dos rolamentos encostam na mesa.

## Báscula do pluviômetro: pausa para o ímã

A peça `Bucket_V3` tem uma cavidade fechada no braço. No fatiador, programe uma **pausa na camada 18** (camada de 0,2 mm, como pede o autor), ponha o ímã 6 × 3 na cavidade e continue. O polo não importa. Confira antes da pausa se o bico não vai puxar o ímã: uma gota de cola ajuda.

## Teste o rolamento primeiro

![Encaixe do rolamento](img/montagem/rolamento-608-encaixe.png)

Os assentos usam **nervuras**: o furo e o poste têm folga, e só as nervuras tocam o rolamento, amassando um pouco. Isso absorve a variação de cada impressora.

Imprima o `00_gabarito_608.stl` com o mesmo material e os mesmos parâmetros das peças. O rolamento deve entrar no anel e no pino **com pressão firme** e não balançar.

| No gabarito | Em [comum.py](../adaptacao_sensores_v2/fonte/comum.py) |
|---|---|
| Não entra, ou o rolamento passa a girar pesado | Diminua `INTERF_EXT` (anel) ou `INTERF_INT` (pino) em 0,05 |
| Entra solto ou balança | Aumente em 0,05 |

Gere as peças de novo antes de imprimir as demais.

Próximo: [montagem](montagem-3d-passo-a-passo.md).
