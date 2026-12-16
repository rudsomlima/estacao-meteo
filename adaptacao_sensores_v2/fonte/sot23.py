# -*- coding: utf-8 -*-
"""Berco do DRV5032 (SOT-23, DBZ) com os fios soldados direto nos terminais.

Coordenadas locais: u = comprimento do corpo, v = lado dos terminais, w = profundidade (boca em w = 0,
peca abaixo). Vista de cima, com a marcacao para cima:

                 fio GND                pino 3 = GND  (lado +v, no meio)
                   |
              .----3----.
              |  DRV    |
              '-1-----2-'              pino 1 = VCC, pino 2 = OUT (lado -v)
                |     |
             fio VCC  fio OUT
"""
from comum import B, box

CORPO_U, CORPO_V = 3.15, 1.6       # corpo 2,9 x 1,3 com folga
PROF = 1.4                         # corpo 1,12 max + folga
CHIP_W = 0.5                       # altura do elemento sensor acima do fundo do bolso (aprox.)


def vazios(topo, fim_v=8.0):
    """solido a RETIRAR: bolso do corpo, 3 nichos de solda e os canais dos fios ate v = +-fim_v."""
    z0, z1 = topo - PROF, topo + 1.0
    partes = [box(-CORPO_U / 2, CORPO_U / 2, -CORPO_V / 2, CORPO_V / 2, z0, z1),
              box(-1.85, -0.35, -2.6, -0.6, z0, z1),     # nicho do pino 1 (VCC)
              box(0.35, 1.85, -2.6, -0.6, z0, z1),       # nicho do pino 2 (OUT)
              box(-0.85, 0.85, 0.6, 2.6, z0, z1),        # nicho do pino 3 (GND)
              box(-1.6, -0.5, -fim_v, -2.4, z0, z1),     # canal VCC
              box(0.5, 1.6, -fim_v, -2.4, z0, z1),       # canal OUT
              box(-0.55, 0.55, 2.4, fim_v, z0, z1)]      # canal GND
    return B('union', *partes)
