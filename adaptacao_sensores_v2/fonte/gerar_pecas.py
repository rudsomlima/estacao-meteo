# -*- coding: utf-8 -*-
"""Gera TODAS as pecas de imprimir/ a partir do 3mf do modelo do autor (em origem/).

    python fonte/gerar_pecas.py

Modelo de partida: "Fully optional smart weather station", de PeppeBytes (MakerWorld). Os arquivos gerados
derivam dele e nao devem ser redistribuidos (veja THIRD_PARTY.md).
"""
import numpy as np
import trimesh

from trimesh import creation
from comum import (B, M, T, box, cyl, peca, perfil, salva, BRG_B, FURO_D,
                   furo_608, nervuras_furo, poste_608, teto_45, CANTO_R)
import make_andorinha
import sot23

# ================= BIRUTA (AS5600) =================
BRG_Z, RELIEF_R = 6.2, 7.0      # fundo do bolso do 608 (sobra 0,8 mm = folga entre pisos) e alivio
Z_CAB = 7.8                     # z da face do cabecote no referencial do copo base
PCB, PCB_T = 23.0, 1.6          # placa AS5600: MECA A SUA
FOLGA, BORDA = 0.3, 1.5
JANELA = 16.0                   # vao sob a placa
CHIP_H = 1.6                    # altura do chip AS5600 sobre a placa
GAP = 1.0                       # distancia ima - topo do chip (o silicio fica campo.PROF_DIE abaixo)
Z_IMA = 25.5 - Z_CAB            # ponta do poste no referencial do cabecote
FACE_Z = Z_IMA + GAP + CHIP_H   # face da placa (lado do chip)
TOPO = FACE_Z + PCB_T + 0.6


def quad(lado, z0, z1):
    """quadrado girado 45 graus: os cantos da placa fogem das torres dos parafusos."""
    m = box(-lado / 2, lado / 2, -lado / 2, lado / 2, z0, z1)
    m.apply_transform(trimesh.transformations.rotation_matrix(np.pi / 4, [0, 0, 1]))
    return m


def cabecote():
    c = B('difference', peca('cabecote'), furo_608(0, BRG_Z))
    c = B('union', c, B('difference', cyl(11.7, BRG_Z, 7.2), cyl(RELIEF_R, BRG_Z - 1, 8)))
    c = B('union', c, nervuras_furo(0.8, BRG_Z + 0.1))
    lado = PCB + FOLGA + 2 * BORDA
    base = quad(lado, FACE_Z - 0.8, FACE_Z - 0.3)
    saia = trimesh.convex.convex_hull(np.vstack([cyl(12.5, FACE_Z - 7.0, FACE_Z - 6.9).vertices, base.vertices]))
    c = B('union', c, B('union', saia, quad(lado, FACE_Z - 0.5, TOPO)))
    c = B('difference', c, cyl(4.98, FACE_Z - 8.0, 21.0))                       # furo do poste
    vaos = [quad(PCB + FOLGA, FACE_Z, TOPO + 1),                                # bolso da placa
            quad(JANELA, 20.0, FACE_Z + 0.01),                                  # chip e componentes
            box(-17, -5, -3, 3, FACE_Z - 1.0, TOPO + 1)]                        # fios
    c = B('difference', c, B('union', *vaos))
    # teto do assento em cone de 45 graus ate o furo de 10 mm: no lugar dos dois degraus planos (22->14->10 mm) que
    # o fatiador deixava soltos no ar. O rolamento apoia pelo chanfro da pista externa; a pista interna fica livre.
    c = teto_45(c, BRG_Z, 4.9)
    return trimesh.util.concatenate([q for q in c.split(only_watertight=False) if q.volume > 0])


def flecha_autor():
    """a Banderuola do 3mf, virada para a orientacao de impressao (bandeira para cima)."""
    f = peca('flecha')
    f.vertices = f.vertices * [1, -1, -1]
    f.apply_translation([0, 0, -f.bounds[0, 2]])
    return f


def biruta(ima='em_pe'):
    f = flecha_autor()
    copo, flecha, lastro = make_andorinha.encaixe(peca('copo_base'), f, ima)
    return copo, flecha, lastro, f.center_mass[0]


# Opcao fina (01c): so a saia do copo base vai para 0,84 mm (2 linhas), abrindo por dentro; a folga para o cabecote
# (r 21,2) passa de 0,8 para 1,6 mm. Fundo, encaixe da flecha, poste do ima e pingadeira ficam como estao.
SAIA_R_EXT, SAIA_T_FINA = 23.6, 0.84
SAIA_Z0, SAIA_Z1 = 7.5, 41.0          # de logo acima do fundo ate antes da pingadeira


def copo_base_fino(copo):
    r_in = SAIA_R_EXT - SAIA_T_FINA
    corte = perfil([(r_in, SAIA_Z0), (r_in, SAIA_Z1 - (r_in - 21.95)), (21.95, SAIA_Z1)])   # sai em rampa de 45 graus
    anel = B('difference', corte, cyl(21.0, SAIA_Z0 - 1, SAIA_Z1 + 1))
    return B('difference', copo, anel)

# ================= ANEMOMETRO (DRV5032) =================
R_IMA = 15.0
ANG_IMAS = (0, 60, 120)
IMA_D, IMA_T = 6.15, 3.0
CP_ANG, CP_D, CP_T = 240, 9.0, 5.0      # contrapeso (~1,3 g)
PISO_ROTOR = 20.0                       # piso interno do rotor (face dos imas)
DIST_SENSOR = 6.2                       # face dos imas -> elemento sensor
ANG_SUP = 90                            # angulo do suporte do sensor no cilindro fixo (piso plano)


def em(r, ang, z0, z1, d, sec=96):
    a = np.radians(ang)
    return cyl(d / 2, z0, z1, r * np.cos(a), r * np.sin(a), n=sec)


def rotor():
    m = M(peca('rotor'))
    p = PISO_ROTOR
    m += M(em(R_IMA, 180, p - 3.3, p, 6.6))                                     # tampa o bolso original de 180 graus
    bolsos = [em(R_IMA, a, p - IMA_T, p + 1, IMA_D) for a in ANG_IMAS]
    bolsos.append(em(R_IMA, CP_ANG, p - CP_T, p + 1, CP_D))
    for b in bolsos:
        m -= M(b)
    m -= M(B('difference', cyl(5.5, p + 1, p + 9), cyl(3.0, p, p + 10)))        # tira o poste original
    m += M(poste_608(p + 0.9, p + 8))
    return T(m)


def cilindro_fixo():
    """bolso original 22,0 x 10 sem batente -> furo com nervuras e batente a 7 mm.
    O vao acima do rolamento fecha em cone de 45 graus (sem anel solto no ar) e termina numa ponte de 15 mm em z 10."""
    batente = cyl(FURO_D / 2 + 0.05, BRG_B, 10.15)
    m = T((M(peca('fixo')) - M(furo_608(0, BRG_B))) + M(batente) + M(nervuras_furo(0.8, BRG_B + 0.05)))
    return teto_45(m, BRG_B, CANTO_R - (10.05 - BRG_B))


# Braco curto do autor: centro do copo a 83 mm do eixo. Na pa original o copo fica centrado em x = -25 e o encaixe
# no rotor em x = 38..45; o eixo do rotor cai em x = +58. O copo e a haste sao desenhados aqui (so o encaixe e do autor).
COPO_X = -25.0
COPO_D = 50.0          # boca do copo: o torque de partida cresce com a area; a massa, com area x parede
COPO_T = 0.84          # parede = 2 linhas de 0,42 (bico 0,4): casca leve, sem preenchimento
COPO_ALFA = 55.0       # perto da boca e hemisferio; a partir de 55 graus da vertical vira cone (imprime sem suporte)
ABA_L, ABA_H = 1.6, 0.8   # aba externa na boca: borda rigida, mais arrasto do lado concavo e boa aderencia na mesa
HASTE_Y = 3.0          # espessura da haste na vertical (em uso)
HASTE_Z = 8.0          # largura no sentido do giro; a borda de cima e arredondada (perfil em D)
X_ENCAIXE = 36.0


def _copo_perfis():
    """(externo, interno) da casca: listas (raio, z) da boca (z = 0) ate a ponta."""
    a = np.radians(COPO_ALFA)
    def lado(R):
        th = np.linspace(0, a, 24)
        pts = [(R * np.cos(t), R * np.sin(t)) for t in th]
        return pts + [(0.05, (R - 0.05 * np.sin(a)) / np.sin(a))]   # cone tangente a esfera ate (quase) o eixo
    return lado(COPO_D / 2), lado(COPO_D / 2 - COPO_T)


def copo_casca():
    """copo ogival de parede fina, boca na mesa (z = 0), centrado na origem."""
    ext, inn = _copo_perfis()
    R = COPO_D / 2
    cheio = perfil([(R + ABA_L, 0.0), (R + ABA_L, ABA_H)] + [p for p in ext if p[1] > ABA_H] , n=128)
    vazio = perfil([(r, z) for r, z in inn[:-1]] + [inn[-1]], n=128)
    vazio.apply_translation([0, 0, -0.01])
    return B('difference', cheio, vazio), vazio


def haste_D(x0, x1):
    """haste com perfil em D: base plana na mesa, topo arredondado (ataque no giro), de x0 a x1."""
    r = HASTE_Y / 2
    corpo = box(x0, x1, -r, r, 0, HASTE_Z - r)
    topo = creation.cylinder(radius=r, height=x1 - x0, sections=48)
    topo.apply_transform(trimesh.transformations.rotation_matrix(np.pi / 2, [0, 1, 0]))
    topo.apply_translation([(x0 + x1) / 2, 0, HASTE_Z - r])
    return B('union', corpo, topo)


def pa():
    """copo O50 de parede fina + haste em D + encaixe original no rotor; centro do copo a 83 mm do eixo."""
    casca, vazio = copo_casca()
    casca.apply_translation([COPO_X, 0, 0]); vazio.apply_translation([COPO_X, 0, 0])
    borda = COPO_X + COPO_D / 2
    haste = haste_D(borda - 2.0, X_ENCAIXE + 2.0)
    # pe da haste no copo: abre de 3 para 10 mm e sobe ate 12 mm, espalhando o esforco na casca fina
    pe = trimesh.convex.convex_hull(np.vstack([box(borda + 10, borda + 10.5, -HASTE_Y / 2, HASTE_Y / 2, 0, HASTE_Z - 1).vertices,
                                               box(borda - 3.0, borda - 2.5, -5.0, 5.0, 0, 12.0).vertices]))
    # transicao para o encaixe quadrado de 7,8
    raiz = trimesh.convex.convex_hull(np.vstack([box(X_ENCAIXE - 8, X_ENCAIXE - 7.5, -HASTE_Y / 2, HASTE_Y / 2, 0, HASTE_Z - 1).vertices,
                                                 box(X_ENCAIXE + 1.5, X_ENCAIXE + 2.0, -3.9, 3.9, 0, 7.8).vertices]))
    encaixe = T(M(peca('pa')).trim_by_plane((1, 0, 0), X_ENCAIXE))
    solido = B('union', casca, haste, pe, raiz, encaixe)
    return B('difference', solido, vazio)          # nada da haste entra na concha do copo


def copos():
    """as tres pas (copo + haste), lado a lado na mesa."""
    out = []
    for i in range(3):
        p = pa()
        p.apply_translation([0, i * (COPO_D + 2 * ABA_L + 5.0), 0])
        out.append(p)
    return trimesh.util.concatenate(out)


# piso do cilindro fixo em z = 2 no referencial dele; a boca fica 1 mm acima dos imas
H_SUP = round(DIST_SENSOR - 1.0 - 2.0 - sot23.CHIP_W + sot23.PROF, 2)
SUP_RAD, SUP_TAN = 5.2, 14.0


def suporte_anemometro():
    """placa de 5,2 x 14 x H: u radial, v tangencial; fios saem pelas duas pontas."""
    base = box(-SUP_RAD / 2, SUP_RAD / 2, -SUP_TAN / 2, SUP_TAN / 2, 0, H_SUP)
    k = box(-0.8, 0.8, -SUP_TAN, SUP_TAN, -0.8, 0.8)                 # chanfro no filete junto a cupula central
    k.apply_transform(trimesh.transformations.rotation_matrix(np.pi / 4, [0, 1, 0]))
    k.apply_translation([-SUP_RAD / 2, 0, 0])
    return B('difference', base, sot23.vazios(H_SUP), k)


# ================= PLUVIOMETRO (DRV5032) =================
# "Rain Gauge", de laisch. Coordenadas da Base do autor (centrada; z = -34 no fundo). A bascula gira num eixo
# paralelo a y, pelos dois furos de 2 mm em x = 0, z = -25,5. O ima (dentro do braco, eixo magnetico em y) para,
# num dos lados, em frente ao rebaixo redondo da parede da caixa eletronica; no outro fica a 39 mm dele.
EIXO_Z = -25.5
BRACO_IMA, INCLINACAO = 51.98, 21.82            # do eixo ao ima (mm) e meio curso (graus)
Y_IMA = 12.35                                   # centro do ima
REBAIXO = (-19.31, 16.8, 22.77)                 # centro e fundo do rebaixo da parede
Y_PAREDE = 17.5                                 # face interna da parede
Y_SENSOR = 20.0                                 # elemento sensor (perto demais, o sensor liga duas vezes por basculada)
DIST_PLUV = Y_SENSOR - Y_IMA                    # centro do ima -> elemento sensor
PLACA_U, PLACA_V = 5.6, 10.0
ESP_SUP = round(Y_SENSOR - Y_PAREDE + sot23.PROF - sot23.CHIP_W, 2)


def suporte_pluviometro():
    """espacador em coordenadas do berco: placa (w de 0 a ESP_SUP) com o bolso em w = ESP_SUP e um pino redondo
    nas costas (w < 0) que entra no rebaixo da parede. VCC e OUT saem por -v, GND por +v."""
    placa = box(-PLACA_U / 2, PLACA_U / 2, -PLACA_V / 2, PLACA_V / 2, 0, ESP_SUP)
    pino = cyl(2.4, -(Y_PAREDE - REBAIXO[1]), 0.05)
    return B('difference', B('union', placa, pino), sot23.vazios(ESP_SUP))


# da peca (u, v, w) para a Base: u -> -x, v -> z, w -> +y
T_SUPORTE = np.array([[-1, 0, 0, REBAIXO[0]], [0, 0, 1, Y_PAREDE], [0, 1, 0, REBAIXO[2]], [0, 0, 0, 1.0]])


def bascula_montada():
    """a bascula do autor na posicao de repouso do lado do sensor, no referencial da Base (z = 0 no meio)."""
    b = peca('bascula')
    b.apply_translation([0, 0, -b.bounds[1, 2] / 2])          # volta ao centro da peca, como no 3mf
    b.apply_translation([-4.29, -4.85, EIXO_Z + 23.0])        # furo do eixo (x 4,29; z -23) no eixo da Base
    return b


def girar_bascula(m, graus):
    """gira a partir do repouso do lado do sensor em direcao ao outro lado."""
    m = m.copy()
    m.apply_transform(trimesh.transformations.rotation_matrix(np.radians(graus), [0, 1, 0], [0, 0, EIXO_Z]))
    return m


# ================= GABARITO =================
def gabarito():
    anel = B('difference', cyl(14.0, 0, BRG_B + 1.5), furo_608(0, BRG_B), cyl(10.0, BRG_B - 1, BRG_B + 3))
    anel = teto_45(B('union', anel, nervuras_furo(0.8, BRG_B + 0.05)), BRG_B, 10.0)
    pino = B('union', cyl(9.0, 0, 2.0), cyl(5.0, 1.9, 3.0), poste_608(2.9, 3.0 + BRG_B))
    pino.apply_translation([28, 0, 0])
    return trimesh.util.concatenate([anel, pino])


if __name__ == '__main__':
    print('Gerando em imprimir/:')
    salva(gabarito(), '00_gabarito_608.stl')
    copo, flecha, lastro, _ = biruta('em_pe')
    salva(copo, '01_biruta_copo_base.stl')
    salva(biruta('deitado')[0], '01b_biruta_copo_base_ima_diametral.stl')
    salva(copo_base_fino(copo), '01c_biruta_copo_base_fino.stl')
    fl = flecha.copy(); fl.apply_translation(-np.r_[fl.bounds.mean(0)[:2], fl.bounds[0, 2]])
    la = lastro.copy(); la.apply_translation([0, 25, -la.bounds[0, 2]])
    salva(trimesh.util.concatenate([fl, la]), '02_biruta_flecha_e_lastro.stl')
    salva(cabecote(), '03_biruta_cabecote.stl')
    salva(peca('tampa'), '04_biruta_tampa.stl')
    salva(rotor(), '05_anemometro_rotor.stl')
    salva(cilindro_fixo(), '06_anemometro_cilindro_fixo.stl')
    salva(copos(), '07_anemometro_copos_x3.stl')
    salva(suporte_anemometro(), '08_suporte_drv5032_anemometro.stl')
    reg = suporte_pluviometro()                                  # imprime com o bolso na mesa e o pino para cima
    reg.apply_transform(trimesh.transformations.rotation_matrix(np.pi, [1, 0, 0]))
    reg.apply_translation([0, 0, -reg.bounds[0, 2]])
    salva(reg, '09_suporte_drv5032_pluviometro.stl')
    print('suporte anemometro: altura %.1f mm | espacador do pluviometro: %.1f mm' % (H_SUP, ESP_SUP))
