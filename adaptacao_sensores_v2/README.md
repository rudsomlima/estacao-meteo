# Sensores de vento e chuva: peças 3D

Scripts que adaptam dois modelos do MakerWorld para AS5600 e DRV5032FA, com ímãs de 6 × 3 mm: **Fully optional smart weather station** (PeppeBytes, biruta e anemômetro) e **Rain Gauge** (laisch, pluviômetro). Também adaptam a torre do abrigo (*sensors cover*, do primeiro modelo) para o módulo **AHT20 + BMP280**.

> **Os arquivos 3D não são distribuídos.** O modelo tem licença própria; baixe-o do autor e gere as peças. Veja [THIRD_PARTY.md](../THIRD_PARTY.md).

![Peças](../docs/img/montagem/pecas-para-imprimir.png)

![Biruta em 3D](../docs/img/montagem/biruta-3d.png)

![Anemômetro em 3D](../docs/img/montagem/anemometro-3d.png)

## Uso

1. Baixe o `.3mf` dos dois modelos no MakerWorld (é preciso entrar com uma conta) e salve os dois numa pasta `origem/` que você cria aqui. O nome dos arquivos não importa: o script acha as peças pelo nome delas dentro do `.3mf`. Para a **torre do sensor de ambiente** (peça 10), salve também em `origem/` o STL `sensors cover tover.stl` do modelo do autor; sem ele, só a peça 10 deixa de ser gerada.
2. Rode:

```bash
pip install -r requirements.txt
python fonte/gerar_pecas.py     # cria imprimir/ (inclui a torre 10, se origem/ tiver o STL dela)
python fonte/torre_ambiente.py  # só a torre do sensor de ambiente (opcional)
python fonte/placas_bambu.py A1 # placas para Bambu Lab em imprimir/bambu/ (A1, P1P, P1S ou X1C)
python fonte/conferir.py        # interferências, encaixes e campo dos ímãs
pip install cadquery-ocp        # só para o STEP
python fonte/exportar_step.py   # sólidos para o Fusion 360 (opcional)
python fonte/figuras.py
python fonte/figuras_detalhes.py  # refaz docs/img/montagem/ (opcional)
```

3. Siga os guias: [peças](../docs/montagem-3d-pecas-e-materiais.md) · [impressão](../docs/montagem-3d-impressao.md) · [montagem](../docs/montagem-3d-passo-a-passo.md) · [sensores e fiação](../docs/montagem-3d-sensores-e-fiacao.md) · [testes](../docs/montagem-3d-testes-e-manutencao.md) · [desenhos](../docs/montagem-3d-desenhos.md).

## Editar no Fusion 360

`exportar_step.py` grava um `.step` por peça em `imprimir/step/`. No Fusion, **Arquivo → Abrir → Abrir do meu computador**: a peça entra como sólido, pronta para cortar, furar, extrudar e usar *Pressionar/Puxar* nas faces planas.

As peças nascem como malhas, então o STEP é **facetado**: cilindros e esferas são faixas planas, e não há histórico nem cotas. Para mudar uma medida do projeto, é melhor editar `gerar_pecas.py` e gerar tudo de novo. O copo do anemômetro sai uma vez só (os três são iguais).

### Arquivo nativo do Fusion (`.f3d`, com histórico e parâmetros)

Só o próprio Fusion grava `.f3d`, então a peça é reconstruída por um **script do Fusion**, com esboços, extrusões, filetes e linha do tempo, como se tivesse sido modelada à mão. O script fica na pasta de scripts do Fusion (`%APPDATA%\Autodesk\Autodesk Fusion 360\API\Scripts\EstacaoMeteo`), **fora do repositório**: ele reproduz a geometria do modelo do autor (licença MakerWorld) e não vai para o GitHub.

- **Como rodar:** no Fusion, `Shift+S` → *Meus scripts* → **EstacaoMeteo** → *Executar*. Cada peça abre em um documento novo.
- **Peças prontas (piloto, ainda não testado no Fusion):** cilindro fixo do anemômetro (`06`) e tampa (`04`). As demais continuam só em STEP.
- **Saída:** `imprimir/f3d/*.f3d` e `resultado.txt` (volume do `.f3d` contra o do STL, ou o passo que falhou). A pasta não vai para o GitHub.
- **Editar:** *Modificar → Alterar parâmetros* (`Altura`, `D_assento`, `D_fios` etc.). Posições de torres e abas ficam nos esboços.
- **Reconstrução aproximada:** chanfros e filetes podem diferir um pouco do STL; confira o volume antes de imprimir.
- **Atenção:** o cilindro fixo ainda traz o encaixe de placa do autor (rebaixo no fundo e duas abas, passos "do autor" na linha do tempo, que podem ser suprimidos). O furo de fios da tampa tem só 6 mm (`D_fios`): confira se o conector do sensor Hall passa.

## Pastas

| Pasta | O que tem | Vai para o GitHub? |
|---|---|---|
| `fonte/` | Os scripts | Sim |
| `origem/` | Os `.3mf` que você baixou | Não |
| `imprimir/` | As peças geradas (13 STL e os STEP) | Não |
| `antigos/` | Versões anteriores (GY-273, Hall A3144), só na máquina do autor | Não |

O GitHub não traz `origem/` nem `imprimir/`: as duas são ignoradas pelo `.gitignore` (`*.3mf`, `*.stl`), por causa das licenças dos modelos.

## Scripts

| Arquivo | Função |
|---|---|
| `gerar_pecas.py` | Gera todas as peças; as medidas principais ficam no começo de cada seção |
| `comum.py` | Pastas, encaixe do rolamento 608 e busca das peças no `.3mf` |
| `make_andorinha.py` | Encaixe entre a flecha e o copo, poste e bolso do ímã da biruta |
| `sot23.py` | Berço do DRV5032 com os fios soldados |
| `torre_ambiente.py` | Torre do abrigo com o berço do módulo AHT20 + BMP280 (peça 10): lê `origem/sensors cover tover.stl`, corta o mastro, põe o berço com trava por lingueta e furo lateral para o cabo, e confere com uma placa virtual. As medidas da placa ficam no começo do arquivo (`PLACA_*`, `FOLGA`) |
| `campo.py` | Cálculo do campo dos ímãs e da contagem de pulsos |
| `conferir.py` | Conferência das montagens |
| `figuras.py` | Vistas montadas, explodidas, cortes e diagramas |
| `figuras_detalhes.py` | Fichas das peças, passo a passo em imagens e detalhes de encaixe |
| `exportar_step.py` | Converte os STL em sólidos STEP (`imprimir/step/`), para editar no Fusion 360 |
| `placas_bambu.py` | Placas de impressão para Bambu Lab em `imprimir/bambu/` ([configurações](../docs/montagem-3d-impressao.md#placas-prontas-para-bambu-lab)) |
| `bambu_projeto.py` | Usado por `placas_bambu.py`: com o Bambu Studio instalado, grava impressora, filamento, processo e ajustes por peça em cada placa |
| `figura_instalacao.py` | Desenho da instalação numa cerca de madeira ([guia](../docs/instalacao-na-cerca.md)) |
