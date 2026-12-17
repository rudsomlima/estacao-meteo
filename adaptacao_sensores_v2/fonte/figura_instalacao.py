# -*- coding: utf-8 -*-
"""Figura da instalacao numa cerca de madeira (vista de frente, fora de escala nos detalhes). Gera
docs/img/montagem/instalacao-cerca.png. So matplotlib."""
import os
import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt
from matplotlib.patches import Rectangle, Circle, Polygon, FancyArrowPatch

RAIZ = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
SAIDA = os.path.join(RAIZ, 'docs', 'img', 'montagem', 'instalacao-cerca.png')

MADEIRA, ACO, PECA, TXT, COTA = '#b07a45', '#8d949e', '#1d8fa6', '#222', '#c2410c'


def cota_v(ax, x, y0, y1, txt):
    ax.add_patch(FancyArrowPatch((x, y0), (x, y1), arrowstyle='<->', mutation_scale=10, color=COTA, lw=1))
    ax.text(x + 0.04, (y0 + y1) / 2, txt, color=COTA, fontsize=8, va='center')


def cota_h(ax, x0, x1, y, txt):
    ax.add_patch(FancyArrowPatch((x0, y), (x1, y), arrowstyle='<->', mutation_scale=10, color=COTA, lw=1))
    ax.text((x0 + x1) / 2, y + 0.05, txt, color=COTA, fontsize=8, ha='center')


def main():
    fig, ax = plt.subplots(figsize=(11, 7.5))
    ax.set_xlim(-0.6, 4.4)
    ax.set_ylim(-0.15, 3.75)
    ax.set_aspect('equal')
    ax.axis('off')

    # chao, cerca: mouroes em 0 e 2,5 m, tabuas ate 1,5 m
    ax.plot([-0.6, 4.4], [0, 0], color='#5c4033', lw=2)
    for x in (0.0, 2.5):
        ax.add_patch(Rectangle((x - 0.06, 0), 0.12, 1.6, color=MADEIRA))
    for y in (0.35, 0.8, 1.25):
        ax.add_patch(Rectangle((-0.3, y), 3.2, 0.14, color=MADEIRA, alpha=0.55))
    ax.text(1.25, 0.15, 'cerca de madeira (tábuas)', ha='center', fontsize=8, color='#5c4033')

    # mastro de tubo 3/4" no mourao da esquerda, 2 suportes de aco
    ax.add_patch(Rectangle((0.08, 0.9), 0.035, 2.25, color=ACO))
    for y in (1.0, 1.45):
        ax.add_patch(Rectangle((0.04, y), 0.11, 0.05, color='#555'))
    ax.text(0.2, 1.0, 'suportes de antena (aço),\nparafusados no mourão', fontsize=8, va='center')

    # travessa e instrumentos
    yt = 3.15
    ax.add_patch(Rectangle((-0.25, yt - 0.02), 0.75, 0.04, color=ACO))
    # anemometro (esquerda) e biruta (direita)
    ax.add_patch(Rectangle((-0.27, yt), 0.05, 0.12, color=PECA))
    ax.plot([-0.38, -0.14], [yt + 0.14, yt + 0.14], color=PECA, lw=2)
    for xc in (-0.38, -0.14):
        ax.add_patch(Circle((xc, yt + 0.14), 0.025, color=PECA))
    ax.text(-0.25, yt + 0.24, 'anemômetro', ha='center', fontsize=9, color=PECA, weight='bold')
    ax.add_patch(Rectangle((0.45, yt), 0.05, 0.12, color=PECA))
    ax.add_patch(Polygon([[0.35, yt + 0.12], [0.62, yt + 0.12], [0.66, yt + 0.2], [0.62, yt + 0.16], [0.35, yt + 0.16]], color=PECA))
    ax.text(0.5, yt + 0.27, 'biruta', ha='center', fontsize=9, color=PECA, weight='bold')
    cota_h(ax, -0.25, 0.47, yt - 0.12, '≥ 60 cm')

    # caixa da eletronica logo abaixo da travessa
    ax.add_patch(Rectangle((0.13, 2.6), 0.16, 0.22, color='#e9ecef', ec='#333'))
    ax.text(0.33, 2.72, 'caixa (ESP32, bateria)\nprensa-cabos para baixo', fontsize=8, va='center')
    # painel solar
    ax.add_patch(Polygon([[0.12, 2.25], [0.42, 2.38], [0.42, 2.42], [0.12, 2.29]], color='#1e3a8a'))
    ax.text(0.47, 2.35, 'painel solar, voltado ao norte', fontsize=8, va='center')
    # abrigo do BME280 num braco, lado sul
    ax.plot([0.1, 0.45], [1.75, 1.75], color=ACO, lw=2)
    for i in range(5):
        ax.add_patch(Rectangle((0.42, 1.62 + i * 0.045), 0.16, 0.025, color='#f8f9fa', ec='#555', lw=0.6))
    ax.text(0.62, 1.72, 'abrigo do BME280\n(lado sul, ≥ 30 cm da madeira)', fontsize=8, va='center')

    # pluviometro no outro mourao
    ax.add_patch(Rectangle((2.44, 1.6), 0.12, 0.25, color=MADEIRA))
    ax.add_patch(Rectangle((2.38, 1.85), 0.24, 0.03, color=ACO))
    ax.add_patch(Polygon([[2.4, 1.88], [2.6, 1.88], [2.64, 2.05], [2.36, 2.05]], color=PECA))
    ax.text(2.5, 2.12, 'pluviômetro\n(boca nivelada)', ha='center', fontsize=9, color=PECA, weight='bold')
    cota_h(ax, 0.12, 2.36, 2.0, 'outro mourão: nunca embaixo da travessa')

    # alturas
    cota_v(ax, 3.4, 0, 1.6, 'topo da cerca\n(~1,5 m)')
    cota_v(ax, 3.9, 1.6, yt, '≥ 1 m acima\nda cerca')
    ax.plot([0.5, 3.9], [yt, yt], color=COTA, lw=0.5, ls=':')
    ax.plot([0.1, 3.4], [1.6, 1.6], color=COTA, lw=0.5, ls=':')
    cota_v(ax, -0.5, 0, 1.75, 'abrigo:\n1,5 a 2 m')
    ax.text(2.0, 3.65, 'Instalação numa cerca de madeira (vista de frente, fora de escala)', ha='center', fontsize=11, weight='bold', color=TXT)
    ax.text(2.0, -0.1, 'Mastro no mourão da ponta, do lado de onde vem o vento predominante. Cabos I²C (biruta e abrigo) até ~1 m da caixa.',
            ha='center', fontsize=8, color='#555')

    os.makedirs(os.path.dirname(SAIDA), exist_ok=True)
    fig.savefig(SAIDA, dpi=130, bbox_inches='tight', facecolor='white')
    print('figura:', os.path.relpath(SAIDA, RAIZ))


if __name__ == '__main__':
    main()
