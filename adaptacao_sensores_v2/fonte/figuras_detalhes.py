# -*- coding: utf-8 -*-
"""Desenhos detalhados em docs/img/montagem/: uma ficha por peca, a montagem passo a passo e os detalhes.

    python fonte/figuras_detalhes.py        (depois de gerar_pecas.py)
"""
import os

import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt
import numpy as np
import pyvista as pv
import trimesh

import figuras as F
import gerar_pecas as g
from comum import IMPRIMIR, box

pv.global_theme.allow_empty_mesh = True
FANTASMA = '#868e96'


def nova(titulo, sub, linhas, colunas, tam):
    f, axs = plt.subplots(linhas, colunas, figsize=tam, squeeze=False)
    for ax in axs.flat:
        ax.axis('off')
    f.suptitle(titulo, x=0.01, y=0.985, ha='left', fontsize=18, fontweight='bold')
    f.text(0.01, 0.945, sub, fontsize=11, color='#495057', va='top')
    return f, axs


def fechar(f, arquivo):
    f.tight_layout(rect=(0, 0, 1, 0.91))
    F.salvar(f, arquivo)


def vista(ax, cena, az, el, titulo, tam=(900, 800), zoom=0.92, cotar=None):
    """cotar = (malha, eixo horizontal, eixo vertical): cotas sobre uma vista ortogonal."""
    pl, img, proj = cena.render(az, el, tam=tam, zoom=zoom)
    ax.imshow(img)
    ax.set_title(titulo, fontsize=12, loc='left')
    if cotar:
        cotas_px(ax, proj, *cotar)
    pl.close()                              # a projecao so vale com o renderizador aberto


def cotas_px(ax, proj, m, eixo_h, eixo_v):
    """cotas de largura e altura da caixa envolvente sobre uma vista ortogonal."""
    (a, b) = m.bounds
    meio = (a + b) / 2

    def ponto(h, v):
        p = meio.copy(); p[eixo_h] = h; p[eixo_v] = v
        return np.array(proj(p))

    p1, p2 = ponto(a[eixo_h], a[eixo_v]), ponto(b[eixo_h], a[eixo_v])
    baixo = max(p1[1], p2[1]) + 28
    F.cota(ax, (p1[0], baixo), (p2[0], baixo), F.br(b[eixo_h] - a[eixo_h]))
    q1, q2 = ponto(a[eixo_h], a[eixo_v]), ponto(a[eixo_h], b[eixo_v])
    esq = min(q1[0], q2[0], p2[0]) - 28
    F.cota(ax, (esq, q1[1]), (esq, q2[1]), F.br(b[eixo_v] - a[eixo_v]))
    ax.set_xlim(esq - 45, ax.get_images()[0].get_array().shape[1])
    ax.set_ylim(baixo + 30, 0)


# ------------------------------------------------------------------ fichas das pecas
# arquivo, nome, funcao, normal do corte, origem do corte, o que observar
FICHAS = [
    ('00_gabarito_608', 'Gabarito do rolamento', 'Imprima primeiro e teste o 608ZZ no furo (anel) e no poste (pino).',
     1, 0, 'Se ficar duro ou frouxo, ajuste as interferências em fonte/comum.py.'),
    ('01_biruta_copo_base', 'Copo base da biruta (ímã em pé)', 'Gira com a flecha. O poste entra no rolamento e leva o ímã na ponta.',
     1, 0, 'Fenda de 3,05 × 6,1 × 6 mm para o ímã comum em pé.'),
    ('01b_biruta_copo_base_ima_diametral', 'Copo base (ímã diametral)', 'Alternativa ao 01, só para ímã magnetizado de lado.',
     1, 0, 'Bolso Ø6,15 × 3,1 mm para o ímã deitado.'),
    ('01c_biruta_copo_base_fino', 'Copo base fino (ímã em pé)', 'Igual ao 01, com a saia de 0,84 mm: 2,9 g mais leve.',
     1, 0, 'Fundo, encaixe da flecha, poste e pingadeira iguais ao 01.'),
    ('02_biruta_flecha_e_lastro', 'Flecha e lastro', 'A flecha trava no copo por rabo de andorinha; o lastro vai no nariz.',
     1, 0, 'O tenon da flecha tem a base mais larga: não precisa de suporte.'),
    ('03_biruta_cabecote', 'Cabeçote da biruta', 'Parte fixa: rolamento de um lado, placa AS5600 do outro, presa por lingueta e clipe.',
     1, 0, 'Meça a sua placa AS5600: o bolso é de 23 × 23 mm.'),
    ('04_biruta_tampa', 'Tampa (imprimir 2×)', 'Fecha o cabeçote da biruta e o cilindro do anemômetro.',
     1, 0, 'Peça original do autor.'),
    ('05_anemometro_rotor', 'Rotor do anemômetro', 'Leva os três copos, três ímãs e o contrapeso.',
     1, 0, 'Ímãs a 0°, 60° e 120°; contrapeso a 240°.'),
    ('06_anemometro_cilindro_fixo', 'Cilindro fixo do anemômetro', 'Segura o rolamento e o suporte do sensor.',
     1, 0, 'O rolamento entra pela boca até o batente de 7 mm.'),
    ('07_anemometro_copos_x3', 'Copos (três)', 'Copos Ø50 de parede fina (0,84 mm), boca lisa, parede a até 42° da vertical (sem suporte), haste fina em D; centro a 83 mm do eixo.',
     1, 0, 'Copo mais alto que a haste, bocas para o mesmo lado; k_wind começa em 1,4.'),
    ('08_suporte_drv5032_anemometro', 'Suporte do sensor do anemômetro', 'Berço do DRV5032 (SOT-23) com os fios soldados.',
     0, 0, 'O chanfro fica do lado da cúpula central.'),
    ('09_suporte_drv5032_pluviometro', 'Espaçador do sensor do pluviômetro', 'Encaixa no rebaixo da parede da caixa e afasta o sensor do ímã.',
     2, None, 'Imprima com o bolso na mesa e o pino para cima.'),
]


def ficha(arq, nome, funcao, eixo, origem, obs):
    m = trimesh.load(os.path.join(IMPRIMIR, arq + '.stl'))
    tam = m.extents
    f, axs = nova('%s: %s' % (arq.split('_')[0], nome),
                  '%s\nArquivo %s.stl, na orientação de impressão. Envelope %s × %s × %s mm. %s'
                  % (funcao, arq, F.br(tam[0]), F.br(tam[1]), F.br(tam[2]), obs), 2, 2, (15, 13))
    c = F.Cena(); c.add(m, '#1d8fa6')
    vista(axs[0, 0], c, -55, 35, 'Perspectiva')
    vista(axs[0, 1], c, -90, 89.9, 'Planta (vista de cima)', zoom=0.85, cotar=(m, 0, 1))
    vista(axs[1, 0], c, -90, 0, 'Frente', zoom=0.85, cotar=(m, 0, 2))

    ax = axs[1, 1]
    o = m.bounds.mean(0)
    o[eixo] = origem if origem is not None else m.bounds[1, 2] - 0.5
    normal = [0, 0, 0]; normal[eixo] = 1
    ix, iy = [(1, 2), (0, 2), (0, 1)][eixo]
    F.preencher(ax, m, '#74c0fc', origem=o, normal=normal, ix=ix, iy=iy)
    ax.set_title(('Corte lateral pelo meio', 'Corte vertical pelo meio', 'Corte a 0,5 mm da face do bolso')[eixo],
                 fontsize=12, loc='left')
    ax.set_aspect('equal'); ax.autoscale_view(); ax.margins(0.06)
    ax.axis('on'); ax.tick_params(labelsize=8); ax.set_xlabel('mm', fontsize=8)
    for s in ax.spines.values():
        s.set_color('#dee2e6')
    fechar(f, 'peca-%s.png' % arq.split('_')[0])


# ------------------------------------------------------------------ montagem passo a passo
def passos(arquivo, titulo, sub, P, lista, az, el, colunas=3):
    """lista = [(titulo, pecas ja montadas, {peca nova: deslocamento})]. Novas coloridas, antigas em cinza."""
    linhas = int(np.ceil(len(lista) / colunas))
    f, axs = nova(titulo, sub, linhas, colunas, (6 * colunas, 6.2 * linhas + 1))
    for n, (ax, (texto, antes, novas)) in enumerate(zip(axs.flat, lista), 1):
        c = F.Cena()
        for k in antes:
            for m in (P[k] if isinstance(P[k], list) else [P[k]]):
                c.add(m, FANTASMA, op=0.35)
        for k, d in novas.items():
            for i, m in enumerate(P[k] if isinstance(P[k], list) else [P[k]]):
                extra = np.zeros(3)
                if callable(d):
                    extra = d(i)
                else:
                    extra = np.array(d, float)
                c.add(F.mv(m, *extra), F.COR.get(k) or F.COR[k[:-1]])
        vista(ax, c, az, el, '%d. %s' % (n, texto), tam=(800, 800))
    fechar(f, arquivo)


def passos_biruta():
    P = {k: F.espelhar_z(v) for k, v in F.pecas_biruta().items()}
    passos('biruta-passos.png', 'Biruta: montagem passo a passo',
           'A peça colorida é a que entra no passo; o que já estava montado aparece em cinza. Posição de uso.', P, [
               ('Ímã na ponta do poste', ['copo'], {'ima': (0, 0, -20)}),
               ('Placa AS5600 no cabeçote', ['cab'], {'pcb': (0, 0, -30), 'chip': (0, 0, -30)}),
               ('Rolamento 608 no cabeçote', ['cab', 'pcb'], {'brg': (0, 0, 30)}),
               ('Flecha e lastro no copo', ['copo', 'ima'], {'flecha': (-60, 0, 0), 'lastro': (-60, 0, 22)}),
               ('Poste no rolamento', ['cab', 'pcb', 'brg'],
                {'copo': (0, 0, 40), 'ima': (0, 0, 40), 'flecha': (0, 0, 40), 'lastro': (0, 0, 40)}),
               ('Passe os fios e feche a tampa', ['cab', 'brg', 'copo', 'flecha', 'lastro'], {'tampa': (0, 0, -30)}),
           ], -72, 16)


def passos_anemo():
    P = F.pecas_anemo()

    def radial(i):
        a = np.radians(i * 120)
        return np.array([28 * np.cos(a), 28 * np.sin(a), 0])

    passos('anemometro-passos.png', 'Anemômetro: montagem passo a passo',
           'A peça colorida é a que entra no passo; o que já estava montado aparece em cinza.', P, [
               ('Três ímãs no rotor, mesmo polo para cima', ['rotor'], {'imas': (0, 0, 28)}),
               ('Contrapeso no bolso maior', ['rotor', 'imas'], {'cp': (0, 0, 28)}),
               ('Suporte e sensor no cilindro fixo', ['fixo'], {'sup': (0, 0, 40), 'sensor': (0, 0, 46)}),
               ('Rolamento até o batente', ['fixo', 'sup'], {'brg': (0, 0, -28)}),
               ('Poste do rotor no rolamento', ['fixo', 'brg', 'sup'],
                {'rotor': (0, 0, -36), 'imas': (0, 0, -36), 'cp': (0, 0, -36)}),
               ('Três copos, boca para o mesmo lado', ['rotor', 'fixo'], {'pas': radial}),
               ('Tampa no topo', ['rotor', 'fixo', 'pas'], {'tampa': (0, 0, 30)}),
           ], -55, 30, colunas=4)


def passos_pluv():
    P = F.pecas_pluv()
    P['sensor'] = F.ampliar(P['sensor'], 2.5)
    passos('pluviometro-passos.png', 'Pluviômetro: montagem passo a passo',
           'A peça colorida é a que entra no passo; o que já estava montado aparece em cinza. Sensor ampliado 2,5×.', P, [
               ('Ímã no braço, na pausa da impressão', ['bascula'], {'ima': (0, 25, 0)}),
               ('Sensor no bolso do espaçador', ['reg'], {'sensor': (0, 14, 0)}),
               ('Espaçador no rebaixo, dentro da caixa', ['base'], {'reg': (0, 0, 50), 'sensor': (0, 0, 50)}),
               ('Báscula e eixo de filamento', ['base', 'reg'], {'bascula': (0, 0, 45), 'ima': (0, 0, 45), 'eixo': (0, -45, 0)}),
               ('Fios pelo piso e tampa da caixa', ['base', 'bascula', 'eixo'], {'tt': (0, 0, 35)}),
               ('Funil e tela, depois do teste', ['base', 'bascula', 'tt'], {'funil': (0, 0, 95), 'tela': (0, 0, 120)}),
           ], 215, 24)


# ------------------------------------------------------------------ detalhes
def recorte(m, limites):
    return F.pv.wrap(m).clip_box(limites, invert=False).extract_surface(algorithm='dataset_surface')


def cena(*itens, limites=None):
    """itens = (malha, cor[, opacidade]); limites = caixa (x0, x1, y0, y1, z0, z1) que sera mostrada."""
    c = F.Cena()
    for it in itens:
        m, cor = it[0], it[1]
        if limites is not None:
            m = recorte(m, limites)
        c.add(m, cor, op=it[2] if len(it) > 2 else 1.0)
    return c


def secao(ax, titulo, pecas, origem, normal, ix, iy, xlim, ylim):
    for m, cor in pecas:
        F.preencher(ax, m, cor, origem=origem, normal=normal, ix=ix, iy=iy)
    ax.set_xlim(*xlim); ax.set_ylim(*ylim); ax.set_aspect('equal'); ax.set_title(titulo, fontsize=12, loc='left')


def detalhes_biruta():
    P = F.pecas_biruta()                      # referencial do copo base (z = 0 no fundo)
    C = F.COR
    f, a = nova('Biruta: detalhes de encaixe', 'Referencial de impressão do copo base (em uso fica de cabeça para baixo).', 2, 2, (15, 13))
    vista(a[0, 0], cena((P['copo'], C['copo']), limites=(-7, 7, -7, 7, 11, g.PONTA + 0.5)), -55, 40, 'Ponta do poste: fenda do ímã')
    vista(a[0, 1], cena((P['copo'], C['copo'], 0.35), (P['flecha'], C['flecha'])), -35, -40, 'Flecha travada no copo (visto por baixo)')
    secao(a[1, 0], 'Rabo de andorinha: corte atravessado no tenon', [(P['copo'], C['copo']), (P['flecha'], C['flecha'])],
          (0, 0, 0), (1, 0, 0), 1, 2, (-11, 11), (-4, 9))
    a[1, 0].annotate('tenon da flecha', xy=(0, 2), xytext=(5, -3), fontsize=10, arrowprops=dict(arrowstyle='->'))
    cab = F.mv(P['cab'], z=-g.Z_CAB); pcb = F.mv(P['pcb'], z=-g.Z_CAB); chip = F.mv(P['chip'], z=-g.Z_CAB)
    z1 = g.TOPO + 2
    vista(a[1, 1], cena((cab, '#868e96'), (pcb, C['pcb']), (chip, C['chip']), limites=(-30, 30, -30, 30, g.FACE_Z - 0.2, z1)),
          -90, 89.9, 'Placa AS5600 no bolso (vista por trás)')
    fechar(f, 'biruta-detalhes.png')


def detalhes_anemo():
    P = F.pecas_anemo()
    C = F.COR
    f, a = nova('Anemômetro: detalhes de encaixe', 'Posições reais de montagem.', 2, 2, (15, 13))
    vista(a[0, 0], cena((P['rotor'], C['rotor']), *[(m, C['ima']) for m in P['imas']], (P['cp'], C['cp'])),
          -90, 89.9, 'Rotor visto de cima: 3 ímãs e contrapeso')
    fx = P['fixo']
    meio = fx.bounds.mean(0)
    vista(a[0, 1], cena((fx, '#adb5bd'), (P['sup'], C['sup']), (P['sensor'], C['sensor']),
                        limites=(-40, 40, -40, 40, fx.bounds[0, 2], meio[2])),
          -90, 89.9, 'Cilindro fixo aberto: suporte e sensor a 15 mm do eixo')
    vista(a[1, 0], cena((P['rotor'], C['rotor']), *[(m, C['pa']) for m in P['pas']]), -90, 89.9, 'Hastes dos copos nos rasgos do rotor')
    corte = (-0.01, 40, -40, 40, -10, 80)
    vista(a[1, 1], cena((P['rotor'], C['rotor']), (P['fixo'], C['fixo'], 0.5), (P['brg'], C['brg']), (P['sup'], C['sup']),
                        (P['sensor'], C['sensor']), *[(m, C['ima']) for m in P['imas']], limites=corte),
          180, 25, 'Metade cortada: rolamento, sensor e ímã')
    fechar(f, 'anemometro-detalhes.png')


def detalhes_pluv():
    P = F.pecas_pluv()
    C = F.COR
    f, a = nova('Pluviômetro: detalhes de encaixe', 'Posições reais de montagem, com a báscula do lado do sensor.', 2, 2, (15, 13))
    x, y, z = F.centro_ima()
    secao(a[0, 0], 'Corte horizontal na altura do sensor (visto de cima)',
          [(P['base'], C['base']), (P['bascula'], C['bascula']), (P['reg'], C['reg']), (P['sensor'], C['sensor'])],
          (0, 0, z), (0, 0, 1), 0, 1, (-42, 2), (2, 32))
    a[0, 0].add_patch(F.Rectangle((x - 3, y - 1.5), 6, 3, fc=C['ima'], ec='k', lw=0.8))
    a[0, 0].annotate('ímã', xy=(x + 2, y), xytext=(-8, 6), fontsize=10, arrowprops=dict(arrowstyle='->'))
    a[0, 0].annotate('DRV5032', xy=(x + 0.5, 20.2), xytext=(-10, 27), fontsize=10, arrowprops=dict(arrowstyle='->'))
    vista(a[0, 1], cena((P['reg'], C['reg']), (P['sensor'], C['sensor'])), 68, 22, 'Sensor no espaçador, com o pino atrás')
    vista(a[1, 0], cena((P['bascula'], C['bascula']), (P['eixo'], C['eixo'])), 215, 18, 'Báscula no eixo de filamento')
    vista(a[1, 1], cena((P['base'], C['base'], 0.35), (P['reg'], C['reg']), (P['sensor'], C['sensor']), (P['bascula'], C['bascula']),
                        (P['ima'], C['ima'])), 250, 35, 'Dentro da caixa (base transparente)')
    fechar(f, 'pluviometro-detalhes.png')


if __name__ == '__main__':
    for item in FICHAS:
        ficha(*item)
    passos_biruta(); passos_anemo(); passos_pluv()
    detalhes_biruta(); detalhes_anemo(); detalhes_pluv()
