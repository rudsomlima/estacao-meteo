# -*- coding: utf-8 -*-
"""Confere as montagens no computador: interferencias, folgas, encaixes e campo magnetico.

    python fonte/conferir.py
"""
import numpy as np
import trimesh

from comum import BRG_d, B, M, T, box, cyl, peca, perfil, at
import gerar_pecas as g
import make_andorinha
import campo

ERROS = []


def inter(a, b):
    return (M(a) ^ M(b)).volume()


def checa(nome, valor, limite, unidade='mm3'):
    ok = valor <= limite
    print('  [%s] %-58s %8.2f %s (max %.2f)' % ('ok' if ok else 'FALHA', nome, valor, unidade, limite))
    if not ok:
        ERROS.append(nome)


def mover(m, x=0, y=0, z=0):
    m = m.copy(); m.apply_translation([x, y, z]); return m


def anel608(z0, c=0.3):
    """608 com a quebra minima de canto da pista externa (r_s min 0,3 mm): o teto do assento apoia nela."""
    externo = perfil([(11 - c, z0), (11, z0 + c), (11, z0 + 7 - c), (11 - c, z0 + 7)])
    return B('difference', externo, cyl(BRG_d / 2, z0 - 1, z0 + 8))


def soquetes():
    """angulos (graus) e raio dos tres rasgos do rotor onde entram as hastes."""
    r = g.rotor()
    ang = np.arange(0, 360, 1)
    for raio in (21.0, 20.0, 18.0, 16.0):
        p = np.c_[raio * np.cos(np.radians(ang)), raio * np.sin(np.radians(ang)), np.full(len(ang), 5.0)]
        vazio = ~r.contains(p)
        ini = [a for a in ang if vazio[a] and not vazio[a - 1]]
        grupos = []
        for a in ini:
            n = 0
            while vazio[(a + n) % 360]:
                n += 1
            grupos.append((a + (n - 1) / 2) % 360)
        if len(grupos) == 3:
            return grupos, raio
    raise SystemExit('rasgos das hastes nao encontrados')


if __name__ == '__main__':
    print('BIRUTA')
    copo, flecha, lastro, xp = g.biruta('em_pe')
    cab = g.cabecote()
    cabm = mover(cab, z=g.Z_CAB)
    checa('cabecote x copo base (montados)', inter(cabm, copo), 0.01)
    fm = make_andorinha.montar_flecha(flecha, xp)
    checa('flecha na camara do copo (tenon)', inter(fm, copo), 0.1)
    placa = g.quad(g.PCB, g.FACE_Z + 0.05, g.FACE_Z + 0.05 + g.PCB_T)
    checa('placa AS5600 x cabecote', inter(placa, cab), 0.01)
    # trava: placa assentada nao encosta; se for puxada 1 mm, o clipe e a lingueta seguram
    puxada = mover(placa, z=1.0)
    for nome, peca_trava in (('clipe', g.clipe()), ('lingueta', g.lingueta())):
        checa('placa assentada x ' + nome, inter(placa, peca_trava), 0.01)
        checa('%s NAO segura a placa (falta volume, mm3)' % nome, max(2.0 - inter(puxada, peca_trava), 0), 0.01)
    tcab = g.peca('tampa'); tcab.vertices = tcab.vertices * [1, -1, -1]; tcab.invert()
    checa('tampa x cabecote (com o cabecote curto)', inter(mover(tcab, z=cab.bounds[1, 2] + 2.0), cab), 1.0)
    # o clipe precisa estar solto do resto: um bloco na fenda (0,4 mm) nao pode encontrar material
    u = (g.PCB + g.FOLGA) / 2
    fenda = g._prisma_uz([(u - 0.38, g.CLIPE_RAIZ + 0.5), (u + 0.02, g.CLIPE_RAIZ + 0.5),
                          (u + 0.02, g.FACE_Z - 0.1), (u - 0.38, g.FACE_Z - 0.1)], g.CLIPE_L, g.CLIPE_ANG)
    checa('material na fenda atras do clipe', inter(fenda, cab), 0.01)
    ima = box(-1.5, 1.5, -3, 3, g.PONTA - 6.0, g.PONTA)
    checa('ima 6x3 em pe x copo (bolso)', inter(ima, copo), 0.2)
    checa('608 x nervuras do poste (deve ser pequeno)', inter(anel608(7.0), copo), 1.5)
    checa('608 x nervuras do cabecote (deve ser pequeno)', inter(anel608(-0.8), cab), 1.5)
    bz = campo.biruta(g.GAP + campo.PROF_DIE)
    print('  ima (topo do chip): %.2f mm | Bz calculado no silicio: %.0f mT (AS5600: 30 a 90)'
          % (g.FACE_Z - g.CHIP_H - g.Z_IMA, bz))
    checa('campo da biruta fora de 45 a 80 mT (excesso, mT)', max(45 - bz, bz - 80, 0), 0.01)

    print('ANEMOMETRO')
    rot, fix = g.rotor(), g.cilindro_fixo()
    fixm = mover(fix, z=g.PISO_ROTOR + 1)                                  # boca apoiada no ressalto do poste (z do piso + 1)
    checa('rotor x cilindro fixo (montados)', inter(rot, fixm), 0.01)
    checa('608 x nervuras do poste', inter(anel608(g.PISO_ROTOR + 1), rot), 1.5)
    checa('608 x nervuras do cilindro', inter(anel608(0), fix), 1.5)
    sup = g.suporte_anemometro()
    sup.apply_transform(trimesh.transformations.rotation_matrix(np.radians(g.ANG_SUP), [0, 0, 1]))
    a = np.radians(g.ANG_SUP)
    sup = mover(sup, g.R_IMA * np.cos(a), g.R_IMA * np.sin(a), 2.0 + 0.02)
    checa('suporte do sensor x cilindro fixo (rebarba do filete)', inter(sup, fix), 0.2)
    tfix = g.peca('tampa'); tfix.vertices = tfix.vertices * [1, -1, -1]; tfix.invert()
    checa('tampa x cilindro fixo (curto)', inter(mover(tfix, z=fix.bounds[1, 2] + 2.0), fix), 1.0)
    base = g.PISO_ROTOR + 1 + g.H_FIXO + 2                 # face externa da tampa (onde encosta a base)
    folga = base - (5.0 + g.pa().bounds[1, 1])              # 5,0 = meio do rasgo da haste no rotor
    checa('copos x base plana sob a tampa (falta para 4 mm de folga)', max(4.0 - folga, 0), 0.01, 'mm')
    print('  folga dos copos ate a base: %.1f mm' % folga)
    angs, raio = soquetes()
    print('  rasgos das hastes em %s graus' % [round(a) for a in angs])
    n, fr = zip(*[campo.pulsos(campo.anemometro(g.DIST_SENSOR, g.ANG_IMAS, g.R_IMA), b, r) for b, r in
                  ((1.5, 0.5), (1.5, 1.0), (3, 1.5), (4.8, 3), (4.8, 0.5))])
    checa('pulsos por volta (todos os limiares)', max(n), 1, 'pulsos')
    print('  sensor ligado de %.0f%% a %.0f%% da volta' % (100 * min(fr), 100 * max(fr)))

    print('PLUVIOMETRO')
    base, bas = peca('base'), g.bascula_montada()
    base.apply_translation([0, 0, -34])                        # peca() apoia em z = 0; aqui z = 0 e o meio
    reg = g.suporte_pluviometro(); reg.apply_transform(g.T_SUPORTE); reg.fix_normals()
    checa('espacador x base (pino no rebaixo)', inter(reg, base), 1.0)
    for giro in (0, g.INCLINACAO, 2 * g.INCLINACAO):
        b = g.girar_bascula(bas, giro)
        checa('bascula x espacador (giro %.0f graus)' % giro, inter(b, reg), 0.01)
        checa('bascula x base (giro %.0f graus)' % giro, inter(b, base), 8.0)
    res = [campo.mudancas(campo.pluviometro(g.DIST_PLUV, meia=c), b, r) for c in (15, 18, g.INCLINACAO, 25)
           for b, r in ((1.5, 0.5), (1.5, 1.0), (3, 1.5), (4.8, 3), (4.8, 0.5))]
    checa('mudancas por basculada (cursos de 15 a 25 graus)', max(res), 1, 'vezes')
    checa('limiares sem nenhuma mudanca (basculada perdida)', sum(r == 0 for r in res), 0, 'casos')
    b = campo.pluviometro(g.DIST_PLUV)
    checa('campo no lado sem sensor', abs(b[-1]), 0.5, 'mT')
    print('  campo no lado do sensor: %.0f mT (precisa passar de 4,8)' % abs(b[0]))
    print('\n%s' % ('TUDO CERTO' if not ERROS else 'FALHAS: %s' % ERROS))
