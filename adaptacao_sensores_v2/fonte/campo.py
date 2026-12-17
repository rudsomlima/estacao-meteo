# -*- coding: utf-8 -*-
"""Campo dos imas 6x3 (N35, Br = 1,2 T) nos tres sensores. So numpy; serve para conferir as distancias.

O ima cilindrico e modelado pelas cargas magneticas nas duas faces. Coordenadas em mm, resultado em mT.
"""
import numpy as np

BR = 1200.0                     # mT
R, T = 3.0, 3.0                 # raio e espessura do ima


def _disco(n=40):
    rs = (np.arange(n) + 0.5) / n * R
    th = (np.arange(3 * n) + 0.5) / (3 * n) * 2 * np.pi
    rr, tt = np.meshgrid(rs, th)
    da = rr * (R / n) * (2 * np.pi / (3 * n))
    return rr.ravel() * np.cos(tt.ravel()), rr.ravel() * np.sin(tt.ravel()), da.ravel()


def ima(ponto, centro, eixo):
    """campo (mT) em `ponto` de um ima com centro e eixo de magnetizacao dados."""
    w = np.asarray(eixo, float) / np.linalg.norm(eixo)
    u = np.cross(w, [1, 0, 0] if abs(w[0]) < 0.9 else [0, 1, 0]); u /= np.linalg.norm(u)
    v = np.cross(w, u)
    a, b, da = _disco()
    B = np.zeros(3)
    for s in (1, -1):
        q = np.asarray(centro, float) + s * T / 2 * w + a[:, None] * u + b[:, None] * v
        d = np.asarray(ponto, float) - q
        B += s * (d * (da / np.linalg.norm(d, axis=1) ** 3)[:, None]).sum(0)
    return BR / (4 * np.pi) * B


PROF_DIE = 0.6                  # silicio do AS5600 abaixo do topo do encapsulamento (estimativa)
RAIO_HALL = 1.0                 # o AS5600 mede Bz (vertical) num circulo deste raio (datasheet: 30 a 90 mT)


def _bz_no_circulo(campo_em, gap):
    """maior Bz no circulo dos sensores Hall, gap mm abaixo da ponta do ima (z = 0)."""
    ang = np.linspace(0, 2 * np.pi, 72, endpoint=False)
    return max(abs(campo_em((RAIO_HALL * np.cos(a), RAIO_HALL * np.sin(a), -gap))[2]) for a in ang)


def biruta(gap):
    """ima em pe na ponta do poste, silicio gap mm abaixo, no eixo. Devolve o Bz que o AS5600 ve."""
    return _bz_no_circulo(lambda p: ima(p, (0, 0, R), (1, 0, 0)), gap)


def biruta_diametral(gap):
    """ima diametral deitado: disco com eixo vertical e magnetizacao lateral. Devolve o Bz que o AS5600 ve."""
    n = 36
    zs = (np.arange(n // 2) + 0.5) / (n // 2) * T
    th = (np.arange(180) + 0.5) / 180 * 2 * np.pi
    zz, tt = np.meshgrid(zs, th)
    q = np.c_[R * np.cos(tt.ravel()), R * np.sin(tt.ravel()), zz.ravel()]
    sig = np.cos(tt.ravel()) * R * (T / (n // 2)) * (2 * np.pi / 180)       # sigma = M.n na lateral do cilindro

    def campo_em(p):
        d = np.array(p) - q
        return BR / (4 * np.pi) * (d * (sig / np.linalg.norm(d, axis=1) ** 3)[:, None]).sum(0)
    return _bz_no_circulo(campo_em, gap)


def anemometro(dist, angulos=(0, 40, 80, 120), r=15.0, passo=2):
    """Bz no sensor (parado em 0 grau, dist mm acima das faces) para cada posicao do rotor."""
    faces = [ima((r * np.cos(np.radians(a)), r * np.sin(np.radians(a)), dist), (r, 0, -T / 2), (0, 0, 1))[2] for a in range(0, 360, passo)]
    ang = np.arange(0, 360, passo)
    tab = dict(zip(ang, faces))
    return np.array([sum(tab[(a - m) % 360] for m in angulos) for a in ang])


def pluviometro(dist, braco=51.98, meia=21.82, desloc=19.31, n=121):
    """campo no sensor (normal = eixo do ima) enquanto a bascula vai do lado do sensor (indice 0) ao outro.
    O sensor fica a `desloc` mm do plano do eixo e a `dist` mm do centro do ima, na direcao do eixo magnetico."""
    out = []
    for th in np.radians(np.linspace(-meia, meia, n)):
        c = (braco * np.sin(th), 0, braco * np.cos(th))
        out.append(ima((-desloc, dist, braco * np.cos(np.radians(meia))), c, (0, 1, 0))[1])
    return np.array(out)


def pulsos(b, bop, brp, circular=True):
    """quantas vezes um sensor omnipolar liga (|B| > bop, desliga abaixo de brp) e fracao ligado."""
    on, n, s = False, 0, []
    seq = list(np.abs(b))
    for k, x in enumerate(seq * (2 if circular else 1)):
        novo = x > brp if on else x > bop
        conta = k >= len(seq) or not circular
        if novo and not on and conta:
            n += 1
        on = novo
        if conta:
            s.append(on)
    return n, float(np.mean(s))


def mudancas(b, bop, brp):
    """quantas vezes a saida muda ao longo de um curso que comeca no primeiro ponto de b."""
    seq = np.abs(b)
    on, n = seq[0] > bop, 0
    for x in seq:
        novo = x > brp if on else x > bop
        n += novo != on
        on = novo
    return int(n)


if __name__ == '__main__':
    print('BIRUTA (AS5600 pede Bz de 30 a 90 mT, ideal ~60; folga ate o silicio)')
    for g in (1.0, 1.5, 2.0, 2.5, 3.0):
        print('  folga %.1f mm: ima em pe %5.0f mT | diametral %5.0f mT' % (g, biruta(g), biruta_diametral(g)))
    print('ANEMOMETRO (DRV5032FA: opera entre ~1,5 e 4,8 mT)')
    for d in (4.0, 4.5, 5.0, 5.5):
        b = anemometro(d)
        for bop, brp in ((1.5, 1.0), (3.0, 2.0), (4.8, 3.0)):
            n, f = pulsos(b, bop, brp)
            print('  dist %.1f Bop %.1f: pico %.0f mT, %d pulso(s)/volta, ligado %.0f%%' % (d, bop, np.abs(b).max(), n, 100 * f))
    print('PLUVIOMETRO (uma mudanca do sinal por basculada)')
    for d in (4.95, 6.45, 7.65, 8.65):
        b = pluviometro(d)
        for bop, brp in ((1.5, 0.5), (4.8, 3.0)):
            print('  dist %.2f Bop %.1f: lado do sensor %.0f mT, outro lado %.2f mT, %d mudanca(s)'
                  % (d, bop, abs(b[0]), abs(b[-1]), mudancas(b, bop, brp)))
    print('ANEMOMETRO sem histerese (sensor religado a cada amostra): pulsos por volta em cada limiar')
    b = anemometro(6.2, (0, 60, 120))
    print('  ' + ' | '.join('%.1f mT: %d' % (t, pulsos(b, t, t)[0]) for t in (0.5, 1.0, 1.5, 3.0, 4.8)))
    print('ANEMOMETRO com DRV5033FA (Bop/Brp dos extremos do datasheet)')
    for bop, brp in ((1.8, 0.5), (3.5, 2.0), (6.8, 4.2)):
        n, f = pulsos(b, bop, brp)
        print('  Bop %.1f Brp %.1f: %d pulso(s)/volta, ligado %.0f%%' % (bop, brp, n, 100 * f))
