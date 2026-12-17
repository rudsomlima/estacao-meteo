# -*- coding: utf-8 -*-
"""Todas as figuras de montagem, em docs/img/montagem/ (usa pyvista para as vistas 3D).

    python fonte/figuras.py
"""
import os

import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt
import numpy as np
import pyvista as pv
import trimesh
import vtk
from matplotlib.patches import Circle, FancyBboxPatch, PathPatch, Rectangle
from matplotlib.path import Path as MPath

from comum import B, box, cyl, peca, RAIZ, IMPRIMIR, BRG_d, FURO_D, PONTA_EXT_D, POSTE_D, PONTA_INT_D
import gerar_pecas as g
import make_andorinha
import sot23

SAIDA = os.path.join(os.path.dirname(RAIZ), 'docs', 'img', 'montagem')

COR = dict(copo='#1d8fa6', flecha='#ee7a3a', lastro='#8d949e', cab='#d9dde3', tampa='#b8bec8', brg='#aab1bc', pcb='#7b2d8e',
           chip='#151515', ima='#e03131', cp='#f59f00', rotor='#1d8fa6', pa='#58b368', fixo='#d9dde3', sup='#ffa94d',
           sensor='#151515', base='#c9ced6', bascula='#4dabf7', funil='#dee2e6', tela='#adb5bd', tt='#868e96', eixo='#495057',
           reg='#ffa94d')
FIOS = ('#c92a2a', '#212529', '#f08c00', '#2b8a3e')


def br(v, n=1):
    return ('%.*f' % (n, v)).replace('.', ',')


# ------------------------------------------------------------------ utilidades 3D
def mv(m, x=0, y=0, z=0):
    m = m.copy(); m.apply_translation([x, y, z]); return m


def girar(m, graus, eixo=(0, 0, 1)):
    m = m.copy(); m.apply_transform(trimesh.transformations.rotation_matrix(np.radians(graus), eixo)); return m


def espelhar_z(m):
    m = m.copy(); m.vertices = m.vertices * [1, 1, -1]; m.invert(); return m


def anel608(z0):
    return B('difference', cyl(11, z0, z0 + 7), cyl(BRG_d / 2, z0 - 1, z0 + 8))


def cil_y(d, comp, x, y, z):
    return mv(girar(cyl(d / 2, -comp / 2, comp / 2), 90, (1, 0, 0)), x, y, z)


def sot(topo_bolso):
    """DRV5032 dentro do berco (coordenadas u, v, w do sot23.py)."""
    z = topo_bolso - sot23.PROF
    partes = [box(-1.45, 1.45, -0.65, 0.65, z + 0.08, z + 1.1)]
    partes += [box(u - 0.2, u + 0.2, v0, v1, z + 0.1, z + 0.3) for u, v0, v1 in
               ((-0.95, -1.2, -0.65), (0.95, -1.2, -0.65), (0, 0.65, 1.2))]
    return trimesh.util.concatenate(partes)


def ampliar(m, fator=4.0):
    m = m.copy(); c = m.bounds.mean(0); m.vertices = (m.vertices - c) * fator + c; return m


class Cena:
    def __init__(self):
        self.it = []

    def add(self, m, cor, op=1.0, passo=None, ancora=None):
        self.it.append(dict(m=m, cor=cor, op=op, passo=passo, ancora=ancora))

    def fio(self, pontos, cor, r=0.6):
        self.it.append(dict(m=pv.Spline(np.array(pontos, float), 200).tube(radius=r), cor=cor, op=1.0, passo=None, ancora=None))

    def render(self, az, el, tam=(1500, 1500), corte=False, zoom=1.0):
        pl = pv.Plotter(off_screen=True, window_size=tam)
        pl.set_background('white')
        pts = []
        for i in self.it:
            m = i['m']
            if isinstance(m, trimesh.Trimesh):
                m = pv.wrap(m)
            if corte:
                m = m.clip(normal=(1, 0, 0) if corte == 'x' else (0, 1, 0), origin=(0.001, 0.001, 0), invert=False)
            if m.n_points == 0:
                continue
            pl.add_mesh(m, color=i['cor'], opacity=i['op'], smooth_shading=True, split_sharp_edges=True,
                        specular=0.3, specular_power=20, ambient=0.3, diffuse=0.8)
            pts.append(np.array(m.points))
        pts = np.vstack(pts)
        c = (pts.min(0) + pts.max(0)) / 2
        a, e = np.radians(az), np.radians(el)
        d = np.array([np.cos(e) * np.cos(a), np.cos(e) * np.sin(a), np.sin(e)])
        direita = np.cross([0, 0, 1], d); direita /= np.linalg.norm(direita)
        cima = np.cross(d, direita)
        meia = max(np.ptp(pts @ cima), np.ptp(pts @ direita) * tam[1] / tam[0]) / 2
        for eixo in (direita, cima):                        # centraliza pelo que aparece na tela
            v = pts @ eixo
            c = c + eixo * ((v.min() + v.max()) / 2 - c @ eixo)
        pl.camera_position = [tuple(c + d * 3000), tuple(c), (0, 0, 1)]
        pl.camera.parallel_projection = True
        pl.camera.parallel_scale = meia * 1.06 / zoom
        pl.reset_camera_clipping_range()
        pl.enable_anti_aliasing('ssaa')
        img = pl.screenshot(return_img=True)

        def proj(p):
            k = vtk.vtkCoordinate(); k.SetCoordinateSystemToWorld(); k.SetValue(*[float(v) for v in p])
            x, y = k.GetComputedDoubleDisplayValue(pl.renderer)
            return x, tam[1] - y
        return pl, img, proj


def salvar(f, arquivo):
    os.makedirs(SAIDA, exist_ok=True)
    f.savefig(os.path.join(SAIDA, arquivo), dpi=100); plt.close(f)
    print(' ', arquivo)


def montada(cena, arquivo, titulo, sub, az, el, corte, az_corte, el_corte):
    """duas vistas lado a lado: montado e em corte."""
    f, (a, b) = plt.subplots(1, 2, figsize=(16, 9))
    for ax, args, t in ((a, dict(az=az, el=el), 'Montado'),
                        (b, dict(az=az_corte, el=el_corte, corte=corte), 'Em corte (pelo eixo)')):
        pl, img, _ = cena.render(**args)
        ax.imshow(img); ax.axis('off'); ax.set_title(t, fontsize=13)
        pl.close()
    f.suptitle(titulo, x=0.01, ha='left', fontsize=19, fontweight='bold')
    f.text(0.01, 0.015, sub, fontsize=11, color='#495057')
    f.tight_layout(rect=(0, 0.03, 1, 0.95))
    salvar(f, arquivo)


def explodida(cena, legenda, arquivo, titulo, az, el):
    """vista explodida com baloes numerados; legenda = [(nome, etiqueta, descricao)]."""
    pl, img, proj = cena.render(az, el, tam=(1300, 1800))
    ancoras = {}
    for i in cena.it:
        if i['passo'] is not None and i['passo'] not in ancoras:
            p = i['ancora'] if i['ancora'] is not None else i['m'].bounds.mean(0)
            ancoras[i['passo']] = proj(p)
    pl.close()
    f = plt.figure(figsize=(17, 13))
    ax = f.add_axes([0.0, 0.0, 0.56, 0.93]); ax.imshow(img); ax.set_xlim(-170, 1470); ax.set_ylim(1800, 0); ax.axis('off')
    for lado, x in ((0, -100), (1, 1400)):
        meus = sorted((k for k in ancoras if (ancoras[k][0] > 650) == bool(lado)), key=lambda k: ancoras[k][1])
        y = -60
        for k in meus:
            y = min(max(ancoras[k][1], y + 95), 1760)
            ax.plot([x, ancoras[k][0]], [y, ancoras[k][1]], color='#212529', lw=0.9)
            ax.plot(*ancoras[k], 'o', color='#212529', ms=5)
            ax.add_patch(Circle((x, y), 36, color='#212529', zorder=5))
            ax.text(x, y, str(k), color='white', ha='center', va='center', fontsize=12, fontweight='bold', zorder=6)
    f.text(0.01, 0.968, titulo, fontsize=21, fontweight='bold')
    y, passo = 0.90, min(0.095, 0.88 / len(legenda))
    for n, (nome, etiqueta, desc) in enumerate(legenda, 1):
        f.text(0.585, y, str(n), color='white', fontsize=12, fontweight='bold', ha='center', va='center',
               bbox=dict(boxstyle='circle,pad=0.3', fc='#212529', ec='none'))
        f.text(0.605, y, '%s  [%s]' % (nome, etiqueta), fontsize=12.5, fontweight='bold', va='center')
        f.text(0.605, y - 0.022, desc, fontsize=10, color='#495057', va='top', linespacing=1.35)
        y -= passo
    salvar(f, arquivo)


# ------------------------------------------------------------------ cortes 2D
def lacos(m, origem, normal, ix, iy):
    s = m.section(plane_origin=origem, plane_normal=normal)
    return [] if s is None else [p[:, [ix, iy]] for p in s.discrete if len(p) > 2]


def preencher(ax, m, cor, origem=(0, 0, 0), normal=(0, 1, 0), ix=0, iy=2):
    ll = lacos(m, origem, normal, ix, iy)
    if not ll:
        return
    verts, cods = [], []
    for i, l in enumerate(ll):
        prof = sum(MPath(o).contains_point(l[0]) for j, o in enumerate(ll) if j != i)
        area = np.sum(l[:-1, 0] * l[1:, 1] - l[1:, 0] * l[:-1, 1])
        if (area > 0) != (prof % 2 == 0):
            l = l[::-1]
        verts += list(l); cods += [MPath.MOVETO] + [MPath.LINETO] * (len(l) - 2) + [MPath.CLOSEPOLY]
    ax.add_patch(PathPatch(MPath(verts, cods), fc=cor, ec='#212529', lw=0.9))


def cota(ax, p, q, texto, off=(0, 0), cor='#c92a2a'):
    ax.annotate('', xy=q, xytext=p, arrowprops=dict(arrowstyle='<->', color=cor, lw=1.1, shrinkA=0, shrinkB=0))
    ax.text((p[0] + q[0]) / 2 + off[0], (p[1] + q[1]) / 2 + off[1], texto, color=cor, fontsize=10, ha='center', va='center',
            bbox=dict(fc='white', ec='none', pad=1, alpha=0.9))


def rotulo(ax, texto, xy, xytext, cor='#212529'):
    ax.annotate(texto, xy=xy, xytext=xytext, fontsize=10, color=cor, va='center',
                arrowprops=dict(arrowstyle='->', color=cor, lw=0.9))


def pagina(titulo, sub, tam):
    f, ax = plt.subplots(figsize=tam)
    ax.set_aspect('equal'); ax.axis('off')
    f.text(0.01, 0.975, titulo, fontsize=18, fontweight='bold', va='top')
    f.text(0.01, 0.935, sub, fontsize=11, color='#495057', va='top')
    return f, ax


# ------------------------------------------------------------------ BIRUTA
def pecas_biruta():
    copo, flecha, lastro, xp = g.biruta('em_pe')
    yc = (flecha.bounds[0, 1] + flecha.bounds[1, 1]) / 2
    fm = make_andorinha.montar_flecha(flecha, xp)
    lm = mv(lastro, 0, yc, make_andorinha.NOSE_Z0 + 0.1)
    lm.vertices = lm.vertices * [1, 1, -1] + [-xp, -yc, make_andorinha.ZB]; lm.invert()
    face = g.Z_CAB + g.FACE_Z
    return dict(copo=copo, flecha=fm, lastro=lm, cab=mv(g.cabecote(), z=g.Z_CAB),
                tampa=mv(espelhar_z(peca('tampa')), z=g.Z_CAB + g.H_CAB + 2), ima=box(-1.5, 1.5, -3, 3, g.PONTA - 6, g.PONTA),
                pcb=g.quad(g.PCB, face, face + g.PCB_T), chip=g.quad(5.0, face - g.CHIP_H, face), brg=anel608(7.0))


def cena_biruta(expl=False):
    P = {k: espelhar_z(v) for k, v in pecas_biruta().items()}       # posicao de uso: copo por cima
    d = dict(copo=75, ima=45, brg=15, cab=-32, pcb=-92, chip=-92, tampa=-125, flecha=75, lastro=100) if expl else {}
    num = dict(copo=1, ima=2, brg=3, cab=4, chip=None, pcb=5, tampa=6, flecha=7, lastro=8)
    c = Cena()
    for k in ('copo', 'ima', 'brg', 'cab', 'pcb', 'chip', 'tampa', 'flecha', 'lastro'):
        dx = -100 if expl and k in ('flecha', 'lastro') else 0
        m = mv(P[k], dx, 0, d.get(k, 0))
        anc = None
        if k in ('copo', 'cab'):
            anc = [m.bounds[1, 0] - 1, 0, m.bounds.mean(0)[2]]
        if k == 'flecha':
            anc = [m.bounds[1, 0] - 30, m.bounds.mean(0)[1], m.bounds.mean(0)[2]]
        c.add(m, COR[k], passo=num[k], ancora=anc)
    face = -(g.Z_CAB + g.FACE_Z + g.PCB_T) + d.get('pcb', 0)
    for i, cor in enumerate(FIOS):
        y = -3 + 2 * i
        c.fio([[-9, y, face], [-16, y, face - 4], [-17, y, face - 18], [-17, y * 2, face - 34]], cor, 0.55)
    if expl:
        c.it[-1].update(passo=9, ancora=np.array([-17, 3, face - 34]))
    return c


LEG_BIRUTA = [
    ('Copo base', 'IMPRIMIR 01', 'Gira com a flecha. Poste com nervuras para o rolamento\ne bolso do ímã na ponta.'),
    ('Ímã 6 × 3 em pé', 'COMPRAR', 'Ímã comum, apoiado na borda dentro do bolso.'),
    ('Rolamento 608ZZ', 'COMPRAR', '8 × 22 × 7 mm, prensado no cabeçote.'),
    ('Cabeçote', 'IMPRIMIR 03', 'Fixo. Segura o rolamento e a placa AS5600.'),
    ('Módulo AS5600', 'COMPRAR', 'Chip voltado para o ímã. Fios 3V3, GND, SDA e SCL.\nPino DIR no GND.'),
    ('Tampa', 'IMPRIMIR 04', 'Peça original do autor.'),
    ('Flecha', 'IMPRIMIR 02', 'Entra pela janela do copo e trava no rabo de andorinha.'),
    ('Lastro', 'IMPRIMIR 02', 'Vai no rebaixo do nariz. Acrescente peso se precisar.'),
    ('Fios', 'COMPRAR', 'Saem pelo canal lateral do cabeçote e pelo furo da tampa.'),
]


# ------------------------------------------------------------------ ANEMOMETRO
def pecas_anemo():
    pas = []
    for ang in (0, 120, 240):
        p = g.pa()                                       # copo O50 em x = -25, ponta em x = +45
        p.apply_translation([-45, 0, -3.9])              # ponta na origem
        p = girar(p, 90, (1, 0, 0))                      # boca do copo de lado
        p = girar(p, 180)                                # haste para fora
        pas.append(girar(mv(p, 13.1, 0, 5.0), ang))
    p = g.PISO_ROTOR
    imas = [mv(cyl(3, p - 3, p), g.R_IMA * np.cos(np.radians(a)), g.R_IMA * np.sin(np.radians(a))) for a in g.ANG_IMAS]
    a = np.radians(g.CP_ANG)
    cp = mv(cyl(5.5, p - g.CP_T, p), g.R_IMA * np.cos(a), g.R_IMA * np.sin(a))
    a = np.radians(g.ANG_SUP)
    pos = (g.R_IMA * np.cos(a), g.R_IMA * np.sin(a), p + 3)
    return dict(rotor=g.rotor(), pas=pas, imas=imas, cp=cp, brg=anel608(p + 1), fixo=mv(g.cilindro_fixo(), z=p + 1),
                sup=mv(girar(g.suporte_anemometro(), g.ANG_SUP), *pos), sensor=mv(girar(sot(g.H_SUP), g.ANG_SUP), *pos),
                tampa=mv(espelhar_z(peca('tampa')), z=topo_anemo() + 2), pos=pos)


def topo_anemo():
    """boca do cilindro fixo montado (referencial do rotor)."""
    return g.PISO_ROTOR + 1 + g.H_FIXO


def cena_anemo(expl=False):
    P = pecas_anemo()
    d = dict(imas=62, cp=62, brg=90, sup=125, sensor=145, fixo=190, tampa=252) if expl else {}
    c = Cena()
    c.add(P['rotor'], COR['rotor'], passo=1, ancora=[0, -23.5, 18])
    for i, p in enumerate(P['pas']):
        ang = np.radians(i * 120)
        o = 28 if expl else 0
        m = mv(p, o * np.cos(ang), o * np.sin(ang))
        c.add(m, COR['pa'], passo=2 if i == 0 else None)
    for i, m in enumerate(P['imas']):
        c.add(mv(m, z=d.get('imas', 0)), COR['ima'], passo=3 if i == 1 else None)
    for k, n, anc in (('cp', 4, None), ('brg', 5, None), ('sup', 6, None), ('sensor', 7, None), ('fixo', 8, [20, 0, g.PISO_ROTOR + 9]), ('tampa', 9, None)):
        m = mv(ampliar(P[k]) if (expl and k == 'sensor') else P[k], z=d.get(k, 0))
        c.add(m, COR[k], passo=n, ancora=None if anc is None else [anc[0], anc[1], anc[2] + d.get(k, 0)])
    x, y, z = P['pos']
    z += d.get('sensor', 0) + g.H_SUP - 1
    for i, cor in enumerate(FIOS[:3]):
        dx = -1.2 + 1.2 * i
        c.fio([[x + dx, y, z], [x + dx * 2, y - 2.5, z + 6], [7 + dx, 12, topo_anemo() + d.get('sensor', 0)], [7 + dx, 12, topo_anemo() + 10 + d.get('sensor', 0)]], cor, 0.45)
    return c


LEG_ANEMO = [
    ('Rotor', 'IMPRIMIR 05', 'Poste com nervuras, 3 bolsos de ímã e 1 de contrapeso.'),
    ('Copos (3×)', 'IMPRIMIR 07', 'Copos originais do autor, todos com a boca para o mesmo lado.'),
    ('Ímãs 6 × 3 (3×)', 'COMPRAR', 'A 0°, 60° e 120°, todos com o mesmo polo para cima.'),
    ('Contrapeso', 'COMPRAR', 'Cerca de 1,3 g de fio de solda no bolso oposto.'),
    ('Rolamento 608ZZ', 'COMPRAR', 'Prensado no cilindro fixo até o batente.'),
    ('Suporte do sensor', 'IMPRIMIR 08', 'Colado no piso do cilindro fixo, a 15 mm do eixo.'),
    ('DRV5032FA (SOT-23)', 'COMPRAR', '3 fios soldados direto nos terminais.\n(desenhado 4× maior para aparecer)'),
    ('Cilindro fixo', 'IMPRIMIR 06', 'Assento do rolamento com nervuras e batente.'),
    ('Tampa', 'IMPRIMIR 04', 'Peça original "anemometro tappo".'),
]


# ------------------------------------------------------------------ PLUVIOMETRO
def centro_ima(giro=0.0):
    """centro do ima no referencial da Base, `giro` graus a partir do repouso do lado do sensor."""
    a = np.radians(giro - g.INCLINACAO)
    return np.array([g.BRACO_IMA * np.sin(a), g.Y_IMA, g.EIXO_Z + g.BRACO_IMA * np.cos(a)])


def pecas_pluv():
    base = peca('base'); base.apply_translation([0, 0, -34])
    reg = g.suporte_pluviometro(); reg.apply_transform(g.T_SUPORTE); reg.fix_normals()
    sen = sot(g.ESP_SUP); sen.apply_transform(g.T_SUPORTE); sen.fix_normals()
    x, y, z = centro_ima()
    return dict(base=base, bascula=g.bascula_montada(), ima=cil_y(6, 3, x, y, z),
                eixo=cil_y(1.75, 41, 0, -2.5, g.EIXO_Z), reg=reg, sensor=sen,
                tt=mv(peca('tampa_eletronica'), -31.8, 29.55, 28.0), funil=mv(peca('funil'), z=-34.0),
                tela=mv(peca('tela'), z=81.0))


def cena_pluv(expl=False):
    P = pecas_pluv()
    d = dict(bascula=(0, -55, 30), ima=(0, -25, 30), eixo=(0, -110, 0), reg=(0, -5, 62), sensor=(0, 18, 62),
             tt=(0, 0, 92), funil=(0, 0, 190), tela=(0, 0, 225)) if expl else {}
    num = dict(base=1, bascula=2, ima=3, eixo=4, reg=5, sensor=6, tt=7, funil=8, tela=9)
    c = Cena()
    for k, n in num.items():
        m = mv(ampliar(P[k], 3.0) if (expl and k == 'sensor') else P[k], *d.get(k, (0, 0, 0)))
        anc = None
        if k == 'base':
            anc = [55, -25, -31]
        if k == 'funil':
            anc = [m.bounds[1, 0] - 4, 0, m.bounds.mean(0)[2]]
        if k == 'bascula':
            anc = list(m.bounds.mean(0) + [15, 0, 0])
        c.add(m, COR[k], op=0.16 if (k == 'funil' and not expl) else 1.0, passo=n, ancora=anc)
    o = np.array(d.get('sensor', (0, 0, 0)), float)
    x, _, z = g.REBAIXO
    for dx, cor in zip((-1.05, 1.05, 2.2), FIOS):
        c.fio(np.array([[x + dx, 20.6, z - 5], [x + dx, 22, 0], [x - 6 + dx, 28, -24], [x - 10 + dx, 30, -40]]) + o, cor, 0.55)
    return c


LEG_PLUV = [
    ('Base', 'AUTOR', 'Peça "Base" do Rain Gauge, sem mudanças.'),
    ('Báscula', 'AUTOR', 'Peça "Bucket_V3". O ímã entra durante a impressão.'),
    ('Ímã 6 × 3', 'COMPRAR', 'Fica dentro do braço da báscula.'),
    ('Eixo', 'COMPRAR', 'Um pedaço de filamento de 1,75 mm.'),
    ('Espaçador do sensor', 'IMPRIMIR 09', 'O pino entra no rebaixo redondo da parede,\npor dentro da caixa.'),
    ('DRV5032FA (SOT-23)', 'COMPRAR', '3 fios soldados direto, no bolso do espaçador.\n(desenhado 3× maior para aparecer)'),
    ('Tampa da caixa', 'AUTOR', 'Peça "Electronics_Lid".'),
    ('Funil', 'AUTOR', 'Peça "Funnel".'),
    ('Tela', 'AUTOR', 'Peça "Mesh".'),
]


# ------------------------------------------------------------------ cortes cotados
def corte_biruta():
    P = {k: espelhar_z(v) for k, v in pecas_biruta().items()}
    f, ax = pagina('Biruta: corte cotado', 'Posição de uso (o copo gira por cima; o cabeçote é fixo). Medidas em mm.', (14, 10))
    for k in ('copo', 'cab', 'tampa', 'brg', 'ima', 'pcb', 'chip'):
        preencher(ax, P[k], COR[k])
    ponta, face = -g.PONTA, -(g.Z_CAB + g.FACE_Z)           # posicao de uso: z invertido
    zc, fundo = face + g.CHIP_H, -(g.Z_CAB + g.H_CAB + 2)
    cota(ax, (33, -14), (33, -7), 'rolamento 7', (8, 0))
    cota(ax, (9, ponta), (9, zc), 'folga %s' % br(g.GAP), (8, 0))
    cota(ax, (-9, ponta), (-9, ponta + 6), 'ímã 6', (-5, 0))
    cota(ax, (-25.2, 6), (25.2, 6), 'Ø50,4 (copo)')
    cota(ax, (-21.2, fundo - 7), (21.2, fundo - 7), 'Ø42,4 (cabeçote)')
    cota(ax, (-37, fundo), (-37, 0), br(-fundo), (-4, 0))
    rotulo(ax, 'ímã em pé no poste', (1.5, ponta + 3), (32, ponta + 4), '#c92a2a')
    rotulo(ax, 'chip AS5600', (2.5, zc - 0.8), (32, zc - 3), '#7b2d8e')
    rotulo(ax, 'placa AS5600 (%d × %d)' % (g.PCB, g.PCB), (10, face - 0.8), (32, face - 8), '#7b2d8e')
    rotulo(ax, 'tampa', (15, fundo), (32, fundo))
    ax.set_xlim(-55, 62); ax.set_ylim(fundo - 12, 10)
    salvar(f, 'biruta-corte.png')


def corte_anemo():
    P = pecas_anemo()
    p = g.PISO_ROTOR
    alto = P['rotor'].bounds[1, 2]
    f, ax = pagina('Anemômetro: corte cotado', 'Corte pelo eixo e pelo sensor. Medidas em mm.', (14, 8))
    for k in ('rotor', 'fixo', 'brg', 'tampa', 'sup', 'sensor'):
        preencher(ax, P[k], COR[k], normal=(1, 0, 0), ix=1, iy=2)
    ax.add_patch(Rectangle((g.R_IMA - 3, p - 3), 6, 3, fc=COR['ima'], ec='k', lw=0.8))
    z = p + 3 + g.H_SUP - sot23.PROF + sot23.CHIP_W
    cota(ax, (19.8, p), (19.8, z), 'ímã → sensor %s' % br(g.DIST_SENSOR), (15, 0))
    cota(ax, (-27, p), (-27, p + 1), 'folga 1', (-7, 0))
    cota(ax, (0, p - 8), (g.R_IMA, p - 8), 'raio 15', (0, -2))
    cota(ax, (-24, -3.5), (24, -3.5), 'Ø48 (rotor)')
    cota(ax, (-37, 0), (-37, alto), br(alto, 0), (-4, 0))
    cota(ax, (-46, 0), (-46, topo_anemo() + 2), 'total %s' % br(topo_anemo() + 2, 0), (-7, 0))
    rotulo(ax, 'ímã 6 × 3 (o rotor gira)', (g.R_IMA + 2, p - 2), (30, p - 7), '#c92a2a')
    rotulo(ax, 'DRV5032 no suporte', (g.R_IMA + 1, z), (30, topo_anemo() + 5), '#d9480f')
    rotulo(ax, 'rolamento 608', (-9.5, p + 4), (-30, topo_anemo() + 11))
    rotulo(ax, 'batente do rolamento', (-10.5, p + 8), (-4, topo_anemo() + 8))
    rotulo(ax, 'poste com nervuras', (-3, p + 7), (-30, -9))
    ax.set_xlim(-62, 64); ax.set_ylim(-13, topo_anemo() + 15)
    salvar(f, 'anemometro-corte.png')


def corte_pluv():
    P = pecas_pluv()
    f, (a, b) = plt.subplots(1, 2, figsize=(16, 9), gridspec_kw=dict(width_ratios=[1, 1.35]))
    f.suptitle('Pluviômetro: onde fica o sensor (medidas em mm)', x=0.01, ha='left', fontsize=18, fontweight='bold')
    x = g.REBAIXO[0]
    for k in ('base', 'bascula', 'reg', 'sensor'):
        preencher(a, P[k], COR[k], origem=(x, 0, 0), normal=(1, 0, 0), ix=1, iy=2)
    z = g.REBAIXO[2]
    a.add_patch(Rectangle((g.Y_IMA - 1.5, z - 3), 3, 6, fc=COR['ima'], ec='k', lw=0.8))
    cota(a, (g.Y_IMA, z + 9), (g.Y_SENSOR, z + 9), br(g.DIST_PLUV), (0, 2))
    rotulo(a, 'ímã', (g.Y_IMA, z - 2), (-3, z - 12), '#c92a2a')
    rotulo(a, 'parede da caixa', (16.5, z - 8), (-6, z - 22))
    rotulo(a, 'sensor no\nespaçador', (20.2, z - 1), (27, z - 12), '#d9480f')
    a.set_xlim(-12, 40); a.set_ylim(-6, 45); a.set_title('Corte pelo ímã e pelo sensor', loc='left')
    eixo = np.array([0, g.EIXO_Z])
    for giro, alfa, nome in ((0, 1.0, 'lado do sensor:\nsinal LIGADO'), (2 * g.INCLINACAO, 0.45, 'outro lado:\nsinal desligado')):
        c = centro_ima(giro)[[0, 2]]
        b.plot(*zip(eixo, c), color='#4dabf7', lw=7, alpha=alfa, solid_capstyle='round')
        b.add_patch(Circle(c, 3, fc=COR['ima'], ec='k', alpha=alfa))
        b.text(c[0], c[1] + 8, nome, ha='center', fontsize=10)
    t = np.radians(np.linspace(-g.INCLINACAO, g.INCLINACAO, 60))
    b.plot(g.BRACO_IMA * np.sin(t), g.EIXO_Z + g.BRACO_IMA * np.cos(t), ':', color='#868e96')
    b.add_patch(Rectangle((x - 1.5, z - 0.8), 3, 1.6, fc='#212529'))
    b.plot(*eixo, 'o', color='k', ms=9)
    rotulo(b, 'eixo (filamento)', tuple(eixo), (12, g.EIXO_Z - 4))
    rotulo(b, 'sensor', (x, z), (x - 22, z - 14), '#d9480f')
    cota(b, (x, z - 7), (-x, z - 7), br(-2 * x))
    cota(b, (33, g.EIXO_Z), (33, z), br(z - g.EIXO_Z), (7, 0))
    b.set_xlim(-48, 48); b.set_ylim(g.EIXO_Z - 10, 45); b.set_title('Visto de frente: os dois repousos', loc='left')
    for ax in (a, b):
        ax.set_aspect('equal'); ax.axis('off')
    f.tight_layout(rect=(0, 0, 1, 0.93))
    salvar(f, 'pluviometro-corte.png')


def trava():
    """como a placa AS5600 entra e sai do cabecote."""
    cab = g.cabecote()
    placa = g.quad(g.PCB, g.FACE_Z, g.FACE_Z + g.PCB_T)
    aberto = B('difference', cab, cyl(30, g.TOPO + 3.2, 60))           # parede cortada para a vista alcancar o bolso
    f, (a, b) = plt.subplots(1, 2, figsize=(16, 7.5), gridspec_kw=dict(width_ratios=[1, 1.25]))
    f.suptitle('Trava da placa AS5600: lingueta fixa e clipe', x=0.01, ha='left', fontsize=18, fontweight='bold')
    c = Cena(); c.add(aberto, COR['cab']); c.add(placa, COR['pcb'])
    pl, img, _ = c.render(-70, 55, tam=(1100, 900)); a.imshow(img); pl.close(); a.axis('off')
    a.set_title('Placa travada, vista pelo lado da tampa', loc='left')
    ang = np.radians(g.CLIPE_ANG)
    d = np.array([np.cos(ang), np.sin(ang), 0])
    giro = trimesh.transformations.rotation_matrix(-ang, [0, 0, 1])
    for m, cor in ((cab, COR['cab']), (placa, COR['pcb'])):
        m = m.copy(); m.apply_transform(giro)
        preencher(b, m, cor)
    z = g.FACE_Z + g.PCB_T
    rotulo(b, 'clipe: puxe para fora\npara soltar a placa', (12.4, z + 1.5), (13, z + 9), '#c92a2a')
    rotulo(b, 'lingueta fixa: a placa\nentra inclinada por baixo', (-11, z + 0.8), (-20, z + 9), '#c92a2a')
    rotulo(b, 'placa AS5600', (0, z - 0.8), (-4, z + 5), '#7b2d8e')
    b.set_xlim(-22, 22); b.set_ylim(3, z + 12); b.set_aspect('equal'); b.axis('off')
    b.set_title('Corte pelos dois pontos de trava', loc='left')
    f.tight_layout(rect=(0, 0, 1, 0.93))
    salvar(f, 'biruta-trava.png')


# ------------------------------------------------------------------ vistas em 3D, na posicao de uso
def _virar(m):
    return girar(m, 180, (1, 0, 0))


def _vp(pontos):
    return [[x, -y, -z] for x, y, z in pontos]


def uso_biruta():
    P = pecas_biruta()
    c = Cena()
    for k in ('copo', 'ima', 'brg', 'cab', 'pcb', 'chip', 'tampa', 'flecha', 'lastro'):
        c.add(_virar(P[k]), COR[k], passo=k)
    topo, z = g.Z_CAB + g.H_CAB, g.Z_CAB + g.FACE_Z + g.PCB_T
    for i, cor in enumerate(FIOS):
        d = -1.8 + 1.2 * i
        c.fio(_vp([[-9, d, z], [-9 + d, 4, z + 4], [2, 10 + d / 2, z + 5], [7 + d, 12, topo], [7 + d, 12, topo + 14]]), cor, 0.55)
    return c


def uso_anemo():
    P = pecas_anemo()
    c = Cena()
    c.add(_virar(P['rotor']), COR['rotor'], passo='rotor')
    for m in P['pas']:
        c.add(_virar(m), COR['pa'])
    for m in P['imas']:
        c.add(_virar(m), COR['ima'])
    for k in ('cp', 'brg', 'sup', 'sensor', 'fixo', 'tampa'):
        c.add(_virar(P[k]), COR[k], passo=k)
    x, y, z = P['pos']
    z, topo = z + g.H_SUP - 1, topo_anemo()
    for i, cor in enumerate(FIOS[:3]):
        d = -1.2 + 1.2 * i
        c.fio(_vp([[x + d, y, z], [x + 2 * d, y - 1.5, z + 3], [7 + d, 12, topo - 3], [7 + d, 12, topo], [7 + d, 12, topo + 14]]),
              cor, 0.45)
    return c


def quatro_vistas(cena_fn, arquivo, titulo, vistas, transparentes):
    """vistas = [(titulo, camera, transparente?, cores a esconder)]."""
    f, axs = plt.subplots(2, 2, figsize=(16, 13.5))
    for ax, (t, camera, fantasma, fora) in zip(axs.flat, vistas):
        c = cena_fn()
        c.it = [i for i in c.it if i['cor'] not in fora]
        if fantasma:
            for i in c.it:
                if i['passo'] in transparentes:
                    i['op'] = 0.22
        pl, img, _ = c.render(tam=(1400, 1100), **camera)
        ax.imshow(img); ax.axis('off'); ax.set_title(t, fontsize=15)
        pl.close()
    f.suptitle(titulo, x=0.01, ha='left', fontsize=21, fontweight='bold')
    f.tight_layout(rect=(0, 0, 1, 0.96), h_pad=1.5)
    salvar(f, arquivo)


def vistas_3d():
    fl, pa = (COR['flecha'], COR['lastro']), (COR['pa'],)
    quatro_vistas(uso_biruta, 'biruta-3d.png', 'Biruta em 3D, na posição de uso', [
        ('Montada', dict(az=-60, el=20), False, ()), ('Montada, vista de baixo', dict(az=-60, el=-28), False, ()),
        ('Transparente (sem a flecha)', dict(az=-70, el=20), True, fl),
        ('Corte pelo eixo (sem a flecha)', dict(az=-90, el=6, corte=True), False, fl)], ('copo', 'cab', 'tampa'))
    quatro_vistas(uso_anemo, 'anemometro-3d.png', 'Anemômetro em 3D, na posição de uso', [
        ('Montado', dict(az=-60, el=24), False, ()), ('Montado, vista de baixo', dict(az=-60, el=-28), False, ()),
        ('Transparente (sem os copos)', dict(az=-35, el=24), True, pa),
        ('Corte pelo eixo e pelo sensor (sem os copos)', dict(az=180, el=6, corte='x'), False, pa)], ('rotor', 'fixo', 'tampa'))


def copos_na_base():
    """os copos passam acima de uma base plana encostada na tampa."""
    P, face = pecas_anemo(), topo_anemo() + 2
    base = cyl(95, face, face + 3)
    folga = face - P['pas'][0].bounds[1, 2]
    f, axs = plt.subplots(1, 2, figsize=(16, 7))
    for ax, com_base, camera, t in ((axs[0], True, dict(az=-90, el=0),
                                     'De lado, sobre uma base plana: %s mm de folga' % br(folga, 0)),
                                    (axs[1], False, dict(az=-60, el=30), 'Copos de boca lisa e haste fina')):
        c = Cena()
        for k in ('rotor', 'fixo', 'tampa'):
            c.add(_virar(P[k]), COR[k])
        for m in P['pas']:
            c.add(_virar(m), COR['pa'])
        if com_base:
            c.add(_virar(base), '#c9a06a')
        pl, img, _ = c.render(tam=(1500, 1100), **camera)
        ax.imshow(img); ax.axis('off'); ax.set_title(t, fontsize=14)
        pl.close()
    f.tight_layout()
    salvar(f, 'anemometro-copos-na-base.png')


# ------------------------------------------------------------------ sensor, imas, encaixe
def solda_sot23():
    f, (a, b) = plt.subplots(1, 2, figsize=(15, 7.5), gridspec_kw=dict(width_ratios=[1, 1.15]))
    f.suptitle('DRV5032FA (SOT-23): pinos e solda dos fios', x=0.01, ha='left', fontsize=18, fontweight='bold')
    a.set_title('Visto de cima, com a marcação para cima', loc='left')
    a.add_patch(FancyBboxPatch((-1.45, -0.65), 2.9, 1.3, boxstyle='round,pad=0,rounding_size=0.12', fc='#212529'))
    a.text(0, 0, 'DRV5032', color='white', ha='center', va='center', fontsize=12)
    for u, v, n, nome, cor in ((-0.95, -1.2, '1', 'VCC (3V3)\nvermelho', FIOS[0]), (0.95, -1.2, '2', 'OUT (sinal)\namarelo', FIOS[2]),
                               (0, 0.65, '3', 'GND\npreto', FIOS[1])):
        baixo = v < 0
        a.add_patch(Rectangle((u - 0.2, v), 0.4, 0.55, fc='#ced4da', ec='k'))
        ini = v + 0.15 if baixo else v + 0.45
        a.plot([u, u * 1.35, u * 1.35], [ini, ini * 1.55, -2.7 if baixo else 2.7], color=cor, lw=5, solid_capstyle='round')
        a.add_patch(Circle((u, ini), 0.2, fc='#adb5bd', ec='#495057', zorder=3))
        a.text(u - 0.45 if u <= 0 else u + 0.45, v + 0.3, n, fontsize=13, fontweight='bold', ha='center', va='center')
        a.text(u * 1.7, -3.5 if baixo else 3.5, nome, ha='center', va='center', fontsize=11, color=cor)
    a.set_xlim(-4, 4); a.set_ylim(-4.6, 4.6)
    b.set_title('Passo a passo', loc='left')
    passos = ['O lado com DOIS terminais tem VCC (1) à esquerda e OUT (2) à direita,\ncom a marcação para cima e esse lado virado para você.',
              'Prenda o componente (fita Kapton ou massinha) e estanhe os\n3 terminais com toque rápido (poucos segundos cada).',
              'Use fio 28 a 30 AWG. Desencape 1 mm e estanhe a ponta.',
              'Encoste o fio no terminal e reaqueça. Um fio de cada vez.',
              'Com o multímetro, confira que não há curto entre os três fios.',
              'Capacitor de 100 nF entre VCC e GND, perto do sensor, isolado.',
              'Teste: 3V3 e GND ligados, OUT fica em 3V3 sem ímã e cai\npara 0 V com o ímã a uns 5 mm.',
              'Assente no bolso, fios nos canais, e cubra com cola quente ou epóxi.']
    y = 7.6
    for n, t in enumerate(passos, 1):
        b.text(0, y, str(n), color='white', fontweight='bold', ha='center', va='center', bbox=dict(boxstyle='circle,pad=0.3', fc='#212529', ec='none'))
        b.text(0.55, y, t, fontsize=11, va='center')
        y -= 1.08
    b.set_xlim(-0.5, 12); b.set_ylim(-1, 8.4)
    for ax in (a, b):
        ax.set_aspect('equal'); ax.axis('off')
    f.tight_layout(rect=(0, 0, 1, 0.94))
    salvar(f, 'sensor-sot23-solda.png')


def suportes():
    f, (a, b) = plt.subplots(1, 2, figsize=(15, 9), gridspec_kw=dict(width_ratios=[1, 1.5]))
    f.suptitle('Suportes do DRV5032: onde vai o sensor e por onde saem os fios', x=0.01, ha='left', fontsize=17, fontweight='bold')
    s = g.suporte_anemometro()
    preencher(a, s, COR['sup'], origem=(0, 0, g.H_SUP - 0.5), normal=(0, 0, 1), ix=0, iy=1)
    preencher(a, sot(g.H_SUP), COR['sensor'], origem=(0, 0, g.H_SUP - sot23.PROF + 0.2), normal=(0, 0, 1), ix=0, iy=1)
    a.set_title('08: anemômetro (visto de cima)', loc='left', fontweight='bold')
    cota(a, (-2.6, -9), (2.6, -9), '5,2', (0, -1))
    cota(a, (-4.5, -7), (-4.5, 7), '14', (-1.5, 0))
    rotulo(a, 'VCC e OUT', (0, -6), (4.5, -6))
    rotulo(a, 'GND', (0, 5.5), (4.5, 5.5))
    a.text(0, -11.5, 'altura %s; o lado de 5,2 segue o raio' % br(g.H_SUP), ha='center', fontsize=10)
    a.set_xlim(-9, 11); a.set_ylim(-13, 10)
    r = g.suporte_pluviometro()
    preencher(b, r, COR['sup'], origem=(0, 0, g.ESP_SUP - 0.5), normal=(0, 0, 1), ix=0, iy=1)
    preencher(b, sot(g.ESP_SUP), COR['sensor'], origem=(0, 0, g.ESP_SUP - sot23.PROF + 0.2), normal=(0, 0, 1), ix=0, iy=1)
    b.add_patch(Circle((0, 0), 2.4, fc='none', ec='#495057', ls='--'))
    b.set_title('09: pluviômetro (visto de frente)', loc='left', fontweight='bold')
    cota(b, (-2.8, -7), (2.8, -7), br(g.PLACA_U), (0, -1))
    cota(b, (-5, -5), (-5, 5), br(g.PLACA_V), (-1.5, 0))
    rotulo(b, 'VCC e OUT', (0, -4), (4.5, -4))
    rotulo(b, 'GND', (0, 4), (4.5, 4))
    rotulo(b, 'pino atrás (rebaixo)', (1.7, -1.7), (4.5, -1))
    b.text(0, -9.5, 'espessura %s mais o pino; bolso virado para dentro da caixa' % br(g.ESP_SUP), ha='center', fontsize=10)
    b.set_xlim(-10, 14); b.set_ylim(-11, 8)
    for ax in (a, b):
        ax.set_aspect('equal'); ax.axis('off')
    f.tight_layout(rect=(0, 0, 1, 0.93))
    salvar(f, 'sensor-suportes.png')


def imas():
    f, (a, b, c) = plt.subplots(1, 3, figsize=(17, 7), gridspec_kw=dict(width_ratios=[1.25, 1, 1]))
    f.suptitle('Onde e como vai cada ímã (todos 6 × 3 mm)', x=0.01, ha='left', fontsize=18, fontweight='bold')
    a.add_patch(Circle((0, 0), 22, fc='#e7f5ff', ec='#1d8fa6', lw=2))
    a.add_patch(Circle((0, 0), 4, fc='#ced4da', ec='k'))
    a.add_patch(Circle((0, 0), 15, fc='none', ec='#868e96', ls='--'))
    for ang in g.ANG_IMAS:
        t = np.radians(ang)
        a.add_patch(Circle((15 * np.cos(t), 15 * np.sin(t)), 3, fc=COR['ima'], ec='k'))
        a.text(15 * np.cos(t), 15 * np.sin(t), 'N', color='white', ha='center', va='center', fontweight='bold')
        a.text(25 * np.cos(t), 25 * np.sin(t), '%d°' % ang, ha='center', va='center')
    t = np.radians(g.CP_ANG)
    a.add_patch(Circle((15 * np.cos(t), 15 * np.sin(t)), g.CP_D / 2, fc=COR['cp'], ec='k'))
    a.text(15 * np.cos(t), -23, 'contrapeso 1,3 g (240°)', ha='center', va='top')
    a.set_title('Anemômetro: rotor visto de cima\n3 ímãs com o MESMO polo para cima', loc='left')
    a.set_xlim(-28, 31); a.set_ylim(-30, 30)
    for ax, tit, em_pe in ((b, 'Biruta, opção A (padrão)\nímã comum EM PÉ: arquivo 01', True),
                           (c, 'Biruta, opção B\nímã diametral deitado: arquivo 01b', False)):
        ax.add_patch(Rectangle((-3.9, -1), 7.8, 12, fc='#c5f6fa', ec='#1d8fa6', lw=1.5))
        alt, meia = (6, 1.5) if em_pe else (3, 3)
        ax.add_patch(Rectangle((-meia, -1), meia, alt, fc='#e03131', ec='k'))
        ax.add_patch(Rectangle((0, -1), meia, alt, fc='#4dabf7', ec='k'))
        ax.text(-meia / 2, -1 + alt / 2, 'N', color='white', ha='center', va='center', fontweight='bold')
        ax.text(meia / 2, -1 + alt / 2, 'S', color='white', ha='center', va='center', fontweight='bold')
        if em_pe:
            cota(ax, (5.5, -1), (5.5, 5), '6', (1, 0))
        cota(ax, (-meia, alt + 0.3), (meia, alt + 0.3), '3' if em_pe else '6')
        ax.add_patch(Rectangle((-2.5, -1 - g.GAP - g.CHIP_H), 5, g.CHIP_H, fc='#2b8a3e', ec='k'))
        ax.add_patch(Rectangle((-9, -1 - g.GAP - g.CHIP_H - 1.6), 18, 1.6, fc='#7b2d8e', ec='k'))
        cota(ax, (-6, -1 - g.GAP), (-6, -1), br(g.GAP), (-1.5, 0))
        ax.text(0, -8.6, 'a ponta do poste aponta para o chip', ha='center', fontsize=10)
        ax.set_title(tit, loc='left'); ax.set_xlim(-11, 11); ax.set_ylim(-9.5, 12)
    for ax in (a, b, c):
        ax.set_aspect('equal'); ax.axis('off')
    f.tight_layout(rect=(0, 0, 1, 0.92))
    salvar(f, 'imas.png')


def encaixe608():
    f, (a, b) = plt.subplots(1, 2, figsize=(15, 8))
    f.suptitle('Encaixe do rolamento 608ZZ: nervuras de esmagamento', x=0.01, ha='left', fontsize=18, fontweight='bold')
    anel = B('difference', cyl(14.0, 0, 8.5), g.furo_608(0, 7), cyl(10.0, 6, 10))
    anel = B('union', anel, g.nervuras_furo(0.8, 7.05))
    preencher(a, anel, '#d9dde3', origem=(0, 0, 4), normal=(0, 0, 1), ix=0, iy=1)
    a.add_patch(Circle((0, 0), 11, fc='none', ec='#e8590c', lw=1.5, ls='--'))
    for ax, d, ang, txt, off in ((a, FURO_D, 0, 'furo Ø%s' % br(FURO_D, 2), 1.5), (a, PONTA_EXT_D, np.pi / 8, 'nas nervuras Ø%s' % br(PONTA_EXT_D, 2), -2.5)):
        p = (d / 2 * np.cos(ang), d / 2 * np.sin(ang))
        cota(ax, (-p[0], -p[1]), p, txt, (0, off))
    a.set_title('Furo (pista externa), 8 nervuras', loc='left'); a.set_xlim(-16, 16); a.set_ylim(-16, 16)
    preencher(b, g.poste_608(0, 7), '#d9dde3', origem=(0, 0, 3), normal=(0, 0, 1), ix=0, iy=1)
    b.add_patch(Circle((0, 0), 4, fc='none', ec='#e8590c', lw=1.5, ls='--'))
    for d, ang, txt, off in ((PONTA_INT_D, 0, 'nas nervuras Ø%s' % br(PONTA_INT_D, 2), 0.8), (POSTE_D, np.pi / 6, 'corpo Ø%s' % br(POSTE_D, 2), -1)):
        p = (d / 2 * np.cos(ang), d / 2 * np.sin(ang))
        cota(b, (-p[0], -p[1]), p, txt, (0, off))
    b.set_title('Poste (pista interna), 6 nervuras', loc='left'); b.set_xlim(-6, 6); b.set_ylim(-6, 6)
    for ax in (a, b):
        ax.set_aspect('equal'); ax.axis('off')
    f.text(0.01, 0.02, 'Tracejado laranja = rolamento. Se o gabarito ficar duro ou frouxo, ajuste INTERF_EXT e INTERF_INT em fonte/comum.py.', fontsize=11)
    f.tight_layout(rect=(0, 0.04, 1, 0.93))
    salvar(f, 'rolamento-608-encaixe.png')


def pecas_imprimir():
    nomes = sorted(n for n in os.listdir(IMPRIMIR) if n.endswith('.stl'))
    f, axs = plt.subplots(3, 4, figsize=(17, 13))
    for ax in axs.flat:
        ax.axis('off')
    for ax, n in zip(axs.flat, nomes):
        m = trimesh.load(os.path.join(IMPRIMIR, n))
        c = Cena(); c.add(m, '#1d8fa6')
        pl, img, _ = c.render(-60, 40, tam=(700, 600))
        pl.close()
        ax.imshow(img); ax.set_title('%s\n%.0f × %.0f × %.0f mm' % ((n[:-4],) + tuple(m.extents)), fontsize=10)
    f.suptitle('Peças para imprimir, na orientação de impressão', x=0.01, ha='left', fontsize=18, fontweight='bold')
    f.tight_layout(rect=(0, 0, 1, 0.95))
    salvar(f, 'pecas-para-imprimir.png')


if __name__ == '__main__':
    pecas_imprimir()
    montada(cena_biruta(), 'biruta-montada.png', 'Biruta montada',
            'O copo gira no rolamento; o ímã na ponta do poste gira sobre o chip do AS5600.', -60, 20, True, -90, 8)
    explodida(cena_biruta(True), LEG_BIRUTA, 'biruta-explodida.png', 'Biruta: vista explodida', -72, 14)
    montada(cena_anemo(), 'anemometro-montado.png', 'Anemômetro montado',
            'O rotor e os copos giram; o cilindro fixo entra por cima, com o rolamento e o sensor.', -60, 28, 'x', 180, 8)
    explodida(cena_anemo(True), LEG_ANEMO, 'anemometro-explodido.png', 'Anemômetro: vista explodida', -35, 20)
    montada(cena_pluv(), 'pluviometro-montado.png', 'Pluviômetro montado',
            'Num dos lados o ímã para em frente ao sensor, que fica dentro da caixa eletrônica.', 215, 20, 'x', 180, 6)
    explodida(cena_pluv(True), LEG_PLUV, 'pluviometro-explodido.png', 'Pluviômetro: vista explodida', 215, 20)
    corte_biruta(); corte_anemo(); corte_pluv()
    solda_sot23(); suportes(); imas(); encaixe608(); trava()
    vistas_3d(); copos_na_base()
