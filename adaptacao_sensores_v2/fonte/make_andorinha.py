# -*- coding: utf-8 -*-
"""Encaixe rabo de andorinha entre a flecha e o copo base (PETG) + poste do copo.

Usado por gerar_pecas.py (nao roda sozinho).

Copo base : - poste com nervuras para o 608 (comum.poste_608);
            - o rasgo (6,2 x 4 mm, passante) ganha no centro uma CAMARA em rabo de andorinha
              (6,2 mm na face, abre a 30 graus ate ~10,8 mm no teto) e, do lado do nariz,
              uma JANELA retangular por onde o tenon da flecha entra (encaixe "fechadura").
Flecha    : a BANDEIRA aponta para o lado de FORA do copo (a flecha fica na face do rasgo, com a bandeira
            para cima quando o copo e montado de cabeca para baixo, como na biruta).  A peca sai na
            orientacao de impressao original (bandeira para cima, base plana); o tenon fica na base do boom,
            LARGO EMBAIXO (sem overhang), e o pescoco de 6,10 mm acima dele.
            Tenon em cunha na planta: folga C_FRENTE na frente (lado da cauda) e interferencia |C_ATRAS| atras.
Cotas no copo:  z_copo = 3,85 - z_flecha  (boom 0,15 mm abaixo do teto do rasgo; 2,15 mm saem pela face)
"""
import os, numpy as np, trimesh
from trimesh import creation
from comum import B, box, poste_608, POSTE_D
from comum import cyl as _cyl

def cyl(r, z0, z1):
    return _cyl(r, z0, z1)


SLOT_HW, SLOT_D, ANG = 3.1, 4.0, np.radians(30)    # rasgo: meia-largura 3,1 ; profundidade 4 ; paredes a 30 graus
ZB = SLOT_D - 0.15                                 # z_copo do plano de base da flecha (0,15 abaixo do teto)
LT = 12.0                                          # comprimento do tenon
LC = LT + 0.3                                      # comprimento da camara
WIN_L, WIN_HW = LT + 1.5, SLOT_HW + SLOT_D * np.tan(ANG) + 0.35
C_FRENTE, C_ATRAS = 0.12, -0.05                    # folga (+) / interferencia (-) por lado, na frente e atras do tenon
NECK_HW, NECK_L = 3.05, 25.0                       # pescoco do boom no trecho do copo (rasgo = 3,1)
NOSE_DA_PONTA, NOSE_L, NOSE_HW, NOSE_Z0 = 13.4, 21.0, 3.5, 3.0     # bolso do lastro na ponta: 21 x 7 mm, do z 3 ao topo (z 12)
s = lambda z: SLOT_HW + z * np.tan(ANG)            # meia-largura da parede inclinada do copo a altura z

def encaixe(can, flexa, ima, ponta):
    """devolve (copo base, flecha com tenon, lastro). `ima` = ('em_pe' | 'deitado') na ponta do poste.

    can: copo base centrado em x,y com z=0 no fundo. flexa: a Banderuola do autor, ja na orientacao de
    impressao (bandeira para cima, z=0 na base).
    """
    nx0 = flexa.bounds[0, 0] + NOSE_DA_PONTA; nx1 = nx0 + NOSE_L
    xp = flexa.center_mass[0]; yc = (flexa.bounds[0, 1] + flexa.bounds[1, 1]) / 2
    # ---- copo base: poste, camara e janela (x relativo ao eixo; nariz para -x) ----
    fora = cyl(5.2, 7.0, 40.0)
    can = B('difference', can, fora)                                           # tira o poste original acima do ressalto (z = 7)
    post = B('union', poste_608(6.9, 14.2), cyl(POSTE_D / 2, 13.0, ponta))      # nervuras so sob o rolamento
    if ima == 'em_pe':      # ima 6x3 comum (magnetizado na face), em pe: o campo sai de lado
        bolso = box(-3.05 / 2, 3.05 / 2, -6.1 / 2, 6.1 / 2, ponta - 6.0, ponta + 1.5)
    else:                   # ima 6x3 diametral, deitado
        bolso = cyl(6.15 / 2, ponta - 3.1, ponta + 1.5)
    can = B('difference', B('union', can, post), bolso)
    pts = np.array([[x, sg * s(max(z, 0)), z] for x in (-LC / 2, LC / 2) for z in (-0.5, SLOT_D) for sg in (-1, 1)])
    cut = B('union', trimesh.convex.convex_hull(pts), box(-LC / 2 - WIN_L, -LC / 2 + 0.01, -WIN_HW, WIN_HW, -1, SLOT_D))
    can2 = B('difference', can, cut)
    # ---- flecha (orientacao de impressao): tenon largo embaixo + pescoco ----
    x0, x1 = xp - LT / 2, xp + LT / 2
    f = B('difference', flexa, box(x0, x1, yc - 5, yc + 5, -1, 6.5))                   # abre o trecho do tenon
    pts = []
    for x, c in ((x1, C_FRENTE), (x0, C_ATRAS)):                                       # frente = lado da cauda (x maior)
        for z in (0.0, ZB):                                                            # z_flecha 0 (largo) a ZB (estreito)
            zc = ZB - z
            for sg in (-1, 1): pts.append([x, yc + sg * max(s(zc) - c, 2.9), z])
    ten = trimesh.convex.convex_hull(np.array(pts))
    ten_neck = box(x0, x1, yc - 3.0, yc + 3.0, ZB - 0.05, 6.0)                         # continua o boom 6x6 acima do tenon
    neck = box(xp - NECK_L, xp + NECK_L, yc - NECK_HW, yc + NECK_HW, 0.0, 6.0)         # pescoco 6,10 no trecho do copo
    fl2 = B('union', f, ten, ten_neck, neck)
    fl2 = B('difference', fl2, box(nx0, nx1, yc - NOSE_HW, yc + NOSE_HW, NOSE_Z0, 13.0))   # baixo-relevo para o lastro
    lastro = box(nx0 + 0.2, nx1 - 0.2, -NOSE_HW + 0.2, NOSE_HW - 0.2, 0.0, 12.0 - NOSE_Z0 - 0.2)
    return can2, fl2, lastro


def montar_flecha(flexa, xp, dx=0.0):
    """leva a flecha da orientacao de impressao para dentro do copo (coordenadas do copo base)."""
    yc = (flexa.bounds[0, 1] + flexa.bounds[1, 1]) / 2
    g = flexa.copy(); g.vertices = g.vertices * [1, 1, -1] + [-xp + dx, -yc, ZB]; g.invert()
    return g
