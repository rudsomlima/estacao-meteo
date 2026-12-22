# -*- coding: utf-8 -*-
"""Gera TODAS as pecas de imprimir/ a partir do 3mf do modelo do autor (em origem/).

    python fonte/gerar_pecas.py

Modelo de partida: "Fully optional smart weather station", de PeppeBytes (MakerWorld). Os arquivos gerados
derivam dele e nao devem ser redistribuidos (veja THIRD_PARTY.md).
"""
import numpy as np
import trimesh

from trimesh import creation
from comum import (B, M, T, box, cyl, encurtar, peca, perfil, salva, BRG_B, FURO_D,
                   furo_608, nervuras_furo, poste_608, teto_45, CANTO_R)
import make_andorinha
import sot23

# ================= BIRUTA (AS5600) =================
BRG_Z, RELIEF_R = 6.2, 7.0      # fundo do bolso do 608 (sobra 0,8 mm = folga entre pisos) e alivio
Z_CAB = 7.8                     # z da face do cabecote no referencial do copo base
PONTA = 21.0                    # ponta do poste (z do copo): rolamento acaba em 14 + 1 de folga + ima de 6
CORTE_CAB = (22.0, 34.0)        # fatia tirada do cabecote: 40 -> 28 mm
H_CAB = 40.0 - (CORTE_CAB[1] - CORTE_CAB[0])
CORTE_COPO = (27.0, 39.0)       # fatia tirada do copo base: 45 -> 33 mm
PCB, PCB_T = 23.0, 1.6          # placa AS5600: MECA A SUA
FOLGA, BORDA = 0.3, 1.5
JANELA = 16.0                   # vao sob a placa
CHIP_H = 1.6                    # altura do chip AS5600 sobre a placa
GAP = 1.0                       # distancia ima - topo do chip (o silicio fica campo.PROF_DIE abaixo)
Z_IMA = PONTA - Z_CAB           # ponta do poste no referencial do cabecote
FACE_Z = Z_IMA + GAP + CHIP_H   # face da placa (lado do chip)
TOPO = FACE_Z + PCB_T + 0.6
# trava da placa: lingueta rigida em um lado, clipe de encaixe no lado oposto (so tocam a borda)
CLIPE_ANG = 135                 # lado do clipe; a lingueta fica a 180 graus dele
CLIPE_T, CLIPE_L, CLIPE_ENGATE = 1.4, 8.0, 0.8      # espessura, largura e quanto o dente passa sobre a placa
CLIPE_RAIZ = 7.0                # o clipe flexiona daqui para cima (~10,5 mm livres)
LING_L, LING_ENGATE = 10.0, 0.9


def quad(lado, z0, z1):
    """quadrado girado 45 graus: os cantos da placa fogem das torres dos parafusos."""
    m = box(-lado / 2, lado / 2, -lado / 2, lado / 2, z0, z1)
    m.apply_transform(trimesh.transformations.rotation_matrix(np.pi / 4, [0, 0, 1]))
    return m


def _prisma_uz(pontos, larg, ang):
    """extrusao de um perfil convexo (u radial, z), largura `larg`, girada para o angulo `ang`."""
    v = [[u, y, z] for u, z in pontos for y in (-larg / 2, larg / 2)]
    m = trimesh.convex.convex_hull(np.array(v))
    m.apply_transform(trimesh.transformations.rotation_matrix(np.radians(ang), [0, 0, 1]))
    return m


def clipe():
    """braco flexivel com dente: face de baixo plana (segura), rampa em cima (entra sozinho) e aba de soltar."""
    u0 = (PCB + FOLGA) / 2 + 0.05
    u1, z = u0 + CLIPE_T, FACE_Z + PCB_T + 0.15
    dente = PCB / 2 - CLIPE_ENGATE
    braco = _prisma_uz([(u0, 2.0), (u1, 2.0), (u1, z + 3.0), (u0, z + 3.0)], CLIPE_L, CLIPE_ANG)
    nariz = _prisma_uz([(u0 + 0.1, z), (dente, z), (dente, z + 0.4), (u0 + 0.1, z + 1.9)], CLIPE_L, CLIPE_ANG)
    return B('union', braco, nariz)


def lingueta():
    """dente fixo no lado oposto: a placa entra inclinada por baixo dele."""
    u0 = (PCB + FOLGA) / 2
    z = FACE_Z + PCB_T + 0.3
    dente = PCB / 2 - LING_ENGATE
    parede = _prisma_uz([(u0, FACE_Z - 1.0), (u0 + 1.8, FACE_Z - 1.0), (u0 + 1.8, z + 1.6), (u0, z + 1.6)],
                        LING_L, CLIPE_ANG + 180)
    nariz = _prisma_uz([(u0 + 0.1, z), (dente, z), (dente, z + 0.6), (u0 + 0.1, z + 1.6)], LING_L, CLIPE_ANG + 180)
    return B('union', parede, nariz)


def cabecote():
    c = B('difference', encurtar(peca('cabecote'), *CORTE_CAB), furo_608(0, BRG_Z))
    c = B('union', c, B('difference', cyl(11.7, BRG_Z, 7.2), cyl(RELIEF_R, BRG_Z - 1, 8)))
    c = B('union', c, nervuras_furo(0.8, BRG_Z + 0.1))
    lado = PCB + FOLGA + 2 * BORDA
    base = quad(lado, FACE_Z - 0.8, FACE_Z - 0.3)
    saia = trimesh.convex.convex_hull(np.vstack([cyl(12.5, FACE_Z - 7.0, FACE_Z - 6.9).vertices, base.vertices]))
    c = B('union', c, B('union', saia, quad(lado, FACE_Z - 0.5, TOPO)))
    c = B('difference', c, cyl(4.98, FACE_Z - 8.0, 21.0))                       # furo do poste
    vaos = [quad(PCB + FOLGA, FACE_Z, TOPO + 1),                                # bolso da placa
            quad(JANELA, FACE_Z - 1.8, FACE_Z + 0.01),                          # chip e componentes
            box(-17, -5, -3, 3, FACE_Z - 1.0, TOPO + 1)]                        # fios
    c = B('difference', c, B('union', *vaos))
    # teto do assento em cone de 45 graus ate o furo de 10 mm: no lugar dos dois degraus planos (22->14->10 mm) que
    # o fatiador deixava soltos no ar. O rolamento apoia pelo chanfro da pista externa; a pista interna fica livre.
    c = teto_45(c, BRG_Z, 4.9)
    s = M(c) - M(cyl(14.0, TOPO, TOPO + 6))                                     # sobras do miolo do autor acima da placa
    # rasgo que solta o clipe (1 mm de cada lado e todo o espaco atras dele), depois o clipe e a lingueta
    u0 = (PCB + FOLGA) / 2
    rasgo = _prisma_uz([(u0 - 0.45, CLIPE_RAIZ), (18.9, CLIPE_RAIZ), (18.9, TOPO + 6), (u0 - 0.45, TOPO + 6)],   # 0,5 de fenda
                       CLIPE_L + 2.0, CLIPE_ANG)
    c = T(s - M(rasgo) + M(clipe()) + M(lingueta()))
    return trimesh.util.concatenate([q for q in c.split(only_watertight=False) if q.volume > 0])


def flecha_autor():
    """a Banderuola do 3mf, virada para a orientacao de impressao (bandeira para cima)."""
    f = peca('flecha')
    f.vertices = f.vertices * [1, -1, -1]
    f.apply_translation([0, 0, -f.bounds[0, 2]])
    return f


def biruta(ima='em_pe'):
    f = flecha_autor()
    copo, flecha, lastro = make_andorinha.encaixe(encurtar(peca('copo_base'), *CORTE_COPO), f, ima, PONTA)
    return copo, flecha, lastro, f.center_mass[0]


# Opcao fina (01c): so a saia do copo base vai para 0,84 mm (2 linhas), abrindo por dentro; a folga para o cabecote
# (r 21,2) passa de 0,8 para 1,6 mm. Fundo, encaixe da flecha, poste do ima e pingadeira ficam como estao.
SAIA_R_EXT, SAIA_T_FINA = 23.6, 0.84
SAIA_Z0, SAIA_Z1 = 7.5, 41.0 - (CORTE_COPO[1] - CORTE_COPO[0])         # de logo acima do fundo ate antes da pingadeira


def copo_base_fino(copo):
    r_in = SAIA_R_EXT - SAIA_T_FINA
    corte = perfil([(r_in, SAIA_Z0), (r_in, SAIA_Z1 - (r_in - 21.95)), (21.95, SAIA_Z1)])   # sai em rampa de 45 graus
    anel = B('difference', corte, cyl(21.0, SAIA_Z0 - 1, SAIA_Z1 + 1))
    return B('difference', copo, anel)

# ================= ANEMOMETRO (DRV5032) =================
R_IMA = 15.0
ANG_IMAS = (0, 60, 120)
IMA_D, IMA_T = 6.15, 3.0
CP_ANG, CP_D, CP_T = 240, 11.2, 3.2     # contrapeso (~1,3 g)
PISO_ROTOR = 13.0                       # piso interno do rotor (face dos imas)
DIST_SENSOR = 6.2                       # face dos imas -> elemento sensor
ANG_SUP = 90                            # angulo do suporte do sensor no cilindro fixo (piso plano)


def em(r, ang, z0, z1, d, sec=96):
    a = np.radians(ang)
    return cyl(d / 2, z0, z1, r * np.cos(a), r * np.sin(a), n=sec)


CORTE_SAIA_ROTOR = (29.0, 51.0)         # fatia da saia
CORTE_PISO_ROTOR = (9.5, 9.5 + 20.0 - PISO_ROTOR)   # macico entre o encaixe dos copos (ate 9) e os imas
CORTE_FIXO = (13.0, 37.0)               # cilindro fixo: 39 -> 15 mm (1 mm entre nervuras e tampa, como no autor)
H_FIXO = 39.0 - (CORTE_FIXO[1] - CORTE_FIXO[0])


def rotor():
    m = M(encurtar(encurtar(peca('rotor'), *CORTE_SAIA_ROTOR), *CORTE_PISO_ROTOR))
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
    m = T((M(encurtar(peca('fixo'), *CORTE_FIXO)) - M(furo_608(0, BRG_B))) + M(batente) + M(nervuras_furo(0.8, BRG_B + 0.05)))
    return teto_45(m, BRG_B, CANTO_R - (10.05 - BRG_B))


# Braco curto do autor: centro do copo a 83 mm do eixo. Na pa original o copo fica centrado em x = -25 e o encaixe
# no rotor em x = 38..45; o eixo do rotor cai em x = +58. O copo e a haste sao desenhados aqui (so o encaixe e do autor).
COPO_X = -25.0
COPO_D = 50.0          # boca do copo: o torque de partida cresce com a area; a massa, com area x parede
COPO_T = 0.84          # parede medida na horizontal = 2 linhas de 0,42 (bico 0,4): o fatiador faz so 2 perimetros, sem miolo nem preenchimento de fresta
COPO_ALFA = 42.0       # inclinacao maxima da parede em relacao a vertical: ate ~45 graus cada camada se apoia na de baixo (sem suporte, sem fios soltos)
COPO_TOPO_R = 3.0      # raio do topo plano; o teto interno tem ~6 mm de ponte, que o fatiador faz sozinho
COPO_TETO = 0.8        # espessura do topo (5 camadas de 0,16)
COPO_SOBE = 4.0        # copo deslocado para longe da tampa: com o cilindro apoiado numa base plana, sobram 5 mm
HASTE_Y = 2.2          # espessura na vertical (em uso): e a area que a haste "bate" no ar ao girar
HASTE_Z = 6.0          # largura no sentido do giro; a borda de ataque e arredondada (perfil em D)
X_ENCAIXE = 36.0


def _copo_perfis():
    """(externo, interno) da casca: listas (raio, z) da boca (z = 0) ate o topo.
    Externo: arco de circulo (vertical na boca) ate COPO_ALFA, cone tangente a ele e topo plano.
    Interno: o externo deslocado COPO_T para dentro, na horizontal (parede de 2 linhas em toda a altura)."""
    R, a = COPO_D / 2, np.radians(COPO_ALFA)
    arco = [(R * np.cos(t), R * np.sin(t)) for t in np.linspace(0, a, 28)]
    r0, z0 = arco[-1]
    z_topo = z0 + (r0 - COPO_TOPO_R) / np.tan(a)                  # o cone sobe 1/tan(a) por mm de raio
    ext = arco + [(COPO_TOPO_R, z_topo), (0.05, z_topo)]
    z_teto = z_topo - COPO_TETO
    dentro = [(r - COPO_T, z) for r, z in ext[:-2] if z < z_teto]
    r_teto = COPO_TOPO_R + (z_topo - z_teto) * np.tan(a) - COPO_T  # raio interno onde o cone cruza o teto
    return ext, dentro + [(r_teto, z_teto), (0.05, z_teto)]


def copo_casca():
    """copo de parede fina, boca na mesa (z = 0), centrado na origem."""
    ext, inn = _copo_perfis()
    cheio = perfil(ext, n=128)                                   # boca lisa, sem aba
    vazio = perfil(inn, n=128)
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
    """copo O50 de parede fina + haste fina em D + encaixe original no rotor; centro do copo a 83 mm do eixo.
    +y da peca aponta para a tampa (para baixo em uso): o copo fica COPO_SOBE para o lado oposto."""
    casca, vazio = copo_casca()
    casca.apply_translation([COPO_X, -COPO_SOBE, 0]); vazio.apply_translation([COPO_X, -COPO_SOBE, 0])
    borda = COPO_X + np.sqrt((COPO_D / 2) ** 2 - COPO_SOBE ** 2)       # onde a boca cruza a linha da haste
    haste = haste_D(borda - 2.5, X_ENCAIXE + 2.0)
    # pe curto da haste no copo (espalha o esforco na casca fina) e transicao curta para o encaixe quadrado de 7,8
    pe = trimesh.convex.convex_hull(np.vstack([box(borda + 5, borda + 5.5, -HASTE_Y / 2, HASTE_Y / 2, 0, HASTE_Z - 1).vertices,
                                               box(borda - 2.5, borda - 2.0, -2.0, 2.0, 0, HASTE_Z + 1).vertices]))
    raiz = trimesh.convex.convex_hull(np.vstack([box(X_ENCAIXE - 4, X_ENCAIXE - 3.5, -HASTE_Y / 2, HASTE_Y / 2, 0, HASTE_Z - 1).vertices,
                                                 box(X_ENCAIXE + 1.5, X_ENCAIXE + 2.0, -3.9, 3.9, 0, 7.8).vertices]))
    encaixe = T(M(peca('pa')).trim_by_plane((1, 0, 0), X_ENCAIXE))
    solido = B('union', casca, haste, pe, raiz, encaixe)
    return B('difference', solido, vazio)          # nada da haste entra na concha do copo


def copos():
    """as tres pas (copo + haste), lado a lado na mesa."""
    out = []
    for i in range(3):
        p = pa()
        p.apply_translation([0, i * (COPO_D + 8.0), 0])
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
    import torre_ambiente                                        # peca 10: so se origem/ tiver o STL da torre
    torre_ambiente.main()
