# Documentação

| Guia | Para quê |
|---|---|
| [guia-primeira-estacao.md](guia-primeira-estacao.md) | **Comece aqui:** passo a passo com telas para colocar uma estação nova no ar |
| [placa-nova.md](placa-nova.md) | Do cabo ao primeiro dado: o assistente da placa para uma placa nova |
| [placa-existente.md](placa-existente.md) | Atualizar o firmware, trocar a rede ou mudar sensores e pinos de uma placa cadastrada |
| [pendencias-de-teste.md](pendencias-de-teste.md) | O que já foi testado na placa real e o que ainda falta testar |
| [plano-revisao.md](plano-revisao.md) | Plano e resultado da revisão geral de 2026-12 (firmware, API, site, peças, manuais) |
| [plano-medicao-energia-internet.md](plano-medicao-energia-internet.md) | Plano: medições no padrão OMM, consumo e internet ruim, com as decisões pendentes |
| [arquitetura.md](arquitetura.md) | Como as partes se falam e por que foi feito assim |
| [hardware.md](hardware.md) | Lista de materiais, ligações, alimentação e instalação |
| [../pcb/README.md](../pcb/README.md) | Placa de circuito impresso: arquivos para a fábrica, lista de peças, montagem e pinos |
| [firmware.md](firmware.md) | Gravar, primeiro acesso, ciclo de medição, configuração |
| [energia.md](energia.md) | Consumo, perfis de medição, autonomia, bateria e painel solar, e como medir |
| [padroes-de-medicao.md](padroes-de-medicao.md) | O que cada medida significa: período, método, resolução, dia e qualidade (padrão OMM) |
| [circuitos-opcionais.md](circuitos-opcionais.md) | Relógio externo, memória, medida de energia, gateway, LoRa, coprocessador e proteção |
| [calibracao.md](calibracao.md) | Direção, velocidade, chuva e temperatura |
| [datasheets.md](datasheets.md) | Links dos datasheets e os parâmetros de cada chip que o projeto usa |
| [instalacao-na-cerca.md](instalacao-na-cerca.md) | Onde e como prender biruta, anemômetro, pluviômetro, abrigo e caixa numa cerca de madeira |
| [implantacao.md](implantacao.md) | Publicar na Cloudflare, mapa, domínio, backup |
| [api.md](api.md) | Endpoints, formatos e limites |
| [solucao-de-problemas.md](solucao-de-problemas.md) | Sintomas comuns e o que verificar |

## Montagem 3D

Biruta, anemômetro e pluviômetro (AS5600 e DRV5032, rolamentos **608ZZ**). Leia na ordem.

| Guia | Para quê |
|---|---|
| [montagem-3d-pecas-e-materiais.md](montagem-3d-pecas-e-materiais.md) | Peças modificadas (biruta, anemômetro, pluviômetro e torre do sensor de ambiente) e itens de compra |
| [montagem-3d-impressao.md](montagem-3d-impressao.md) | Medidas a conferir, material e orientação |
| [montagem-3d-passo-a-passo.md](montagem-3d-passo-a-passo.md) | Montagem da biruta, do anemômetro, do pluviômetro e da torre do sensor de ambiente |
| [montagem-3d-sensores-e-fiacao.md](montagem-3d-sensores-e-fiacao.md) | AS5600, DRV5032, AHT20 + BMP280, ligações e limite de velocidade |
| [montagem-3d-testes-e-manutencao.md](montagem-3d-testes-e-manutencao.md) | Testes de bancada, falhas comuns e manutenção |
| [montagem-3d-desenhos.md](montagem-3d-desenhos.md) | Desenhos de cada peça, cortes, detalhes e montagem em imagens |

## Figuras

| Figura | Onde está | Como se gera |
|---|---|---|
| Diagramas: arquitetura, ligação, ligação I²C, pinagem, perfis de consumo | `img/*.svg` | `python docs/tools/make_diagrams.py`. Edite o script, e não os SVGs. |
| [Esquema elétrico](hardware.md#esquema-elétrico) | `img/esquema.svg` | `python pcb/gerar_esquema.py`. Confere o desenho contra as ligações da placa impressa e para se não baterem. |
| Telas do site | `img/captura-*.png` e `img/guia/*.png` | `node docs/tools/capture_screens.mjs` contra um banco de exemplo separado (passo a passo no cabeçalho do script). Precisa do Chrome e de `playwright-core`. |

Ao mudar uma tela do site que aparece em um guia, refaça as capturas e confira o texto do guia. `python docs/tools/check_links.py` confere os links entre os documentos.

As telas `guia/06` a `guia/10` (aviso da placa USB) usam uma placa simulada no navegador.
