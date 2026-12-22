# -*- coding: utf-8 -*-
"""Torre dos sensores adaptada para receber SOMENTE o modulo AHT20 + BMP280 (AliExpress, placa quadrada ~16,3 x 16,3 mm).

Parte de "sensors cover tover.stl" (origem/, nao distribuido): mantem a base redonda (furos de fio,
parafusos) e o mastro inclinado, corta o mastro em Z_CORTE e poe no lugar da moldura do topo um berco:

  * a placa entra DE CIMA, deslizando entre o fundo e dois "labios" laterais (nada de ferramenta);
  * para na sede e e travada por uma lingueta flexivel com gancho (ramp na entrada: so empurrar);
  * para tirar: empurre a ponta da lingueta para tras e puxe a placa para cima;
  * furo lateral para o cabo (4 fios soldados pela FACE DOS COMPONENTES nos furos VDD/SDA/GND/SCL; corte as sobras atras para a placa encostar no fundo), como os furos da base;
  * a face dos componentes (furo do sensor) fica aberta para o ar.

Medidas em mm. Confira o seu modulo com paquimetro e ajuste PLACA_* se precisar.
Uso: python fonte/torre_ambiente.py   ->  imprimir/10_torre_sensor_ambiente.stl
"""
import os
import numpy as np
import trimesh
from shapely.geometry import Polygon
from comum import ORIGEM, IMPRIMIR

ENTRADA = os.path.join(ORIGEM, 'sensors cover tover.stl')
SAIDA = os.path.join(IMPRIMIR, '10_torre_sensor_ambiente.stl')

# ---- modulo BME280 ----
PLACA_L, PLACA_A, PLACA_E = 16.3, 16.3, 1.6   # largura (u), altura (z), espessura da placa (confirme com paquimetro)
FOLGA = 0.30                                   # folga do bolso (cada medida)

# ---- berco ----
PAREDE = 2.0          # parede lateral
LABIO = 1.2           # quanto o labio cobre a borda da placa
LABIO_E = 1.2         # espessura do labio (em v)
BLOCO = 4.0           # base maciça do berco
ASSENTO = 6.0         # altura do assento acima do bloco (cavidade dos fios abaixo da placa)
CAV_L = 10.4           # largura da cavidade sob a placa (u); o assento e o que sobra dos lados
FIO_D = 3.6           # furo lateral do cabo
FIO_Z = 2.8           # altura do centro do furo acima do bloco
# lingueta de trava
ARM_L = 5.0           # largura da lingueta
ARM_FENDA = 0.8       # fenda de cada lado
ARM_COMP = 14.5       # comprimento livre (flexao)
GANCHO = 1.4          # quanto o gancho entra sobre a borda da placa
Z_CORTE = 44.0        # altura em que o mastro original e cortado
TRANSICAO = 8.0       # altura da rampa entre o mastro (30 mm) e o berco


def malha_2d(poly, comprimento, mapa):
    """Extruda um poligono 2D; mapa decide a que eixos locais (u,v,z) correspondem x,y e a extrusao."""
    m = trimesh.creation.extrude_polygon(poly, comprimento)
    return trimesh.Trimesh(m.vertices[:, mapa], m.faces)


def caixa(u0, u1, v0, v1, z0, z1):
    return trimesh.creation.box(bounds=[[u0, v0, z0], [u1, v1, z1]])  # (u,v,z)


def main():
    if not os.path.exists(ENTRADA):
        print('torre do sensor de ambiente: falta origem/sensors cover tover.stl (veja o README); peca 10 nao gerada')
        return
    orig = trimesh.load(ENTRADA)
    # eixo do mastro (u ao longo do comprimento, v normal) a partir de um corte limpo
    s = np.vstack(trimesh.load(ENTRADA).section(plane_origin=[0, 0, Z_CORTE], plane_normal=[0, 0, 1]).discrete)[:, :2]
    c = s.mean(0)
    w, vec = np.linalg.eigh(np.cov((s - c).T))
    U = vec[:, 1] * (1 if vec[1, 1] < 0 else -1)         # aponta para -y
    V = np.array([-U[1], U[0]])                          # (U, V, Z) destro
    uu, vv = (s - c) @ U, (s - c) @ V
    O = c + U * (uu.min() + uu.max()) / 2 + V * (vv.min() + vv.max()) / 2
    MAST_L = uu.max() - uu.min()
    MAST_E = vv.max() - vv.min()
    e2 = MAST_E / 2
    print(f'mastro: largura {MAST_L:.1f}, espessura {MAST_E:.2f}, centro {O.round(2)}, U {U.round(3)}')

    T = np.eye(4)
    T[:2, 0], T[:2, 1], T[:2, 3] = U, V, O          # local (u,v,z) -> mundo

    # ---------- parte do original que fica: tudo abaixo de Z_CORTE ----------
    base = orig.slice_plane( [0, 0, Z_CORTE], [0, 0, -1], cap=True)

    # ---------- berco (coordenadas locais) ----------
    z0 = Z_CORTE + TRANSICAO              # fundo do bloco
    zs = z0 + BLOCO + ASSENTO             # assento da placa
    zt = zs + PLACA_A + FOLGA             # topo da placa
    pw = PLACA_L + FOLGA                  # largura do bolso
    hu = pw / 2 + PAREDE                  # meia largura externa
    bolso = PLACA_E + FOLGA               # profundidade do bolso (em v)
    v_f = e2 + bolso                      # face frontal do bolso
    v_t = v_f + LABIO_E                   # frente do labio
    z_top = zt + 0.5 + GANCHO + 1.6 + 0.6 # topo da lingueta
    partes = []

    # rampa do mastro ate o bloco (loft convexo, 39 graus da vertical)
    pts = []
    for (hu_, v1, z) in ((MAST_L / 2 - 0.8, e2 - 0.1, Z_CORTE - 0.5), (hu, v_t, z0)):
        for su in (-1, 1):
            for (va, vb) in ((-e2 + (0.1 if z < z0 else 0), v1),):
                pts += [[su * hu_, va, z], [su * hu_, vb, z]]
    partes.append(trimesh.convex.convex_hull(np.array(pts)))

    partes.append(caixa(-hu, hu, -e2, v_t, z0, z0 + BLOCO))                   # bloco
    # fundo/placa de apoio (fica no plano do mastro) ate o topo
    partes.append(caixa(-hu, hu, -e2, e2, z0 + BLOCO, z_top))
    # paredes laterais
    for su in (-1, 1):
        a, b = sorted((su * (pw / 2), su * hu))
        partes.append(caixa(a, b, -e2, v_t, z0 + BLOCO, zt + 0.5))
        # labios
        a, b = sorted((su * (pw / 2 - LABIO), su * (pw / 2)))
        partes.append(caixa(a, b, v_f, v_t, zs, zt + 0.5))
        # assento: pe sob a placa, dos dois lados da cavidade
        a, b = sorted((su * (CAV_L / 2), su * (pw / 2)))
        partes.append(caixa(a, b, e2, v_f, z0 + BLOCO, zs))
    # lingueta com gancho: perfil em (v, z) extrudado em u
    zg = zt + 0.5                                           # face de baixo do gancho
    perfil = Polygon([(e2, zg), (e2 + GANCHO, zg), (e2 + GANCHO, zg + 0.5),
                      (e2, zg + 0.5 + GANCHO)])
    g = trimesh.creation.extrude_polygon(perfil, ARM_L)
    g = trimesh.Trimesh(np.c_[g.vertices[:, 2] - ARM_L / 2, g.vertices[:, 0], g.vertices[:, 1]], g.faces)
    partes.append(g)

    # ---------- unir e cortar ----------
    corpo = trimesh.boolean.union(partes, engine='manifold')
    cortes = []
    # fendas que soltam a lingueta
    z_f0 = z_top - ARM_COMP
    for su in (-1, 1):
        a, b = sorted((su * ARM_L / 2, su * (ARM_L / 2 + ARM_FENDA)))
        cortes.append(caixa(a, b, -e2 - 1, e2 + 0.01, z_f0, z_top + 1))
    # furo lateral do cabo: da cavidade (u=0) ate fora, no lado +u
    zc = z0 + FIO_Z
    vc = (-e2 + v_t) / 2
    fio = trimesh.creation.cylinder(radius=FIO_D / 2, height=hu + 1, sections=48)
    fio.apply_transform(trimesh.transformations.rotation_matrix(np.pi / 2, [0, 1, 0]))
    fio.apply_translation([(hu + 1) / 2, vc, zc])
    cortes.append(fio)
    corpo = trimesh.boolean.difference([corpo] + cortes, engine='manifold')
    corpo.apply_transform(T)

    final = trimesh.boolean.union([base, corpo], engine='manifold')
    final.update_faces(final.nondegenerate_faces())   # a uniao deixa 2 triangulos sem area
    final.remove_unreferenced_vertices()
    final.merge_vertices()
    os.makedirs(IMPRIMIR, exist_ok=True)
    final.export(SAIDA)
    b = final.bounds
    print(f'{SAIDA}\n  caixa {np.round(b[1] - b[0], 1)}  volume {final.volume:.0f} mm3  e volume valido {final.is_volume}')
    # confere com uma placa virtual (folga de 0,15 mm de cada lado, encostada em cada posicao do bolso)
    for v0 in (e2, e2 + FOLGA / 2, e2 + FOLGA):
        caixa_pl = trimesh.creation.box(bounds=[[-PLACA_L / 2, v0, zs + 0.1], [PLACA_L / 2, v0 + PLACA_E, zs + PLACA_A + 0.1]])
        caixa_pl.apply_transform(T)
        inter = trimesh.boolean.intersection([final, caixa_pl], engine='manifold')
        vol = inter.volume if len(inter.faces) else 0.0
        assert vol < 0.5, f'placa interfere com o berco ({vol:.2f} mm3)'
    print('  placa virtual cabe no bolso sem interferencia')
    print(f'  bolso da placa {pw:.2f} x {PLACA_A + FOLGA:.2f} x {bolso:.2f}; placa entre z={zs:.1f} e {zt:.1f}; topo z={z_top:.1f}')


if __name__ == '__main__':
    main()
