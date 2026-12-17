# -*- coding: utf-8 -*-
"""Pastas, formas basicas e o encaixe do rolamento 608ZZ (8 x 22 x 7 mm), comuns a todas as pecas.

Os assentos usam NERVURAS DE ESMAGAMENTO: o furo e o poste tem folga, e so as nervuras tocam o rolamento.
Elas amassam ao montar, o que absorve a variacao da impressora. Se o gabarito (make_gabarito_608.py) ficar
duro demais, diminua INTERF_*; se ficar folgado, aumente. Depois gere as pecas de novo.
"""
import glob
import os
import numpy as np
import trimesh
import manifold3d
from trimesh import creation

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ORIGEM = os.path.join(RAIZ, 'origem')        # modelos de partida (nao imprima daqui)
IMPRIMIR = os.path.join(RAIZ, 'imprimir')    # o que vai para a impressora

# ---- rolamento e encaixe (mm) ----
BRG_D, BRG_d, BRG_B = 22.0, 8.30, 7.0    # furo de 8,30 medido no 608 usado (o nominal e 8,00)
INTERF_EXT = 0.10                  # interferencia no diametro, pista externa x nervuras do furo
INTERF_INT = 0.12                  # interferencia no diametro, furo do rolamento x nervuras do poste
FURO_D = BRG_D + 0.30              # furo do assento (entre nervuras)
PONTA_EXT_D = BRG_D - INTERF_EXT   # diametro que passa pelo topo das nervuras do furo
POSTE_D = BRG_d - 0.15             # corpo do poste
PONTA_INT_D = BRG_d + INTERF_INT   # diametro pelo topo das nervuras do poste


# ---- pecas do modelo do autor, achadas pela geometria (funciona com o download de qualquer pessoa) ----
#            nome        (medidas x, y, z)        volume   separar em corpos
PECAS = {
    'copo_base': ((50.4, 50.4, 45.0), 18153, False),   # cilindro rotante
    'cabecote':  ((42.4, 42.35, 40.0), 16277, False),  # Cilindro fisso
    'flecha':    ((239.8, 14.0, 66.0), 16182, True),   # Banderuola
    'tampa':     ((41.6, 41.6, 4.0), 4986, False),     # anemometro tappo
    'rotor':     ((48.0, 48.0, 55.0), None, False),    # anemometro_cil_rot
    'fixo':      ((41.6, 41.6, 39.0), 12186, False),   # anemometro_cil_fisso
    'pa':        ((90.0, 40.0, 16.0), 4535, False),    # anemometro pala (copo com haste)
    # pluviometro: "Rain Gauge", de laisch (MakerWorld)
    'base':      ((140.0, 90.0, 68.0), None, False),   # Base
    'bascula':   ((88.42, 38.0, 60.72), None, False),  # Bucket_V3
    'funil':     ((142.0, 92.0, 120.0), None, False),  # Funnel
    'tela':      ((139.3, 89.3, 10.0), None, False),   # Mesh
    'tampa_eletronica': ((55.6, 28.1, 7.4), None, False),  # Electronics_Lid
}
_CENAS = []


def _limpa(g):
    m = g.copy()
    m.merge_vertices()
    m.update_faces(m.nondegenerate_faces())
    m.update_faces(m.unique_faces())
    m.remove_unreferenced_vertices()
    return m


def _cenas():
    if not _CENAS:
        arquivos = sorted(glob.glob(os.path.join(ORIGEM, '*.3mf')))
        if not arquivos:
            raise SystemExit('Coloque em %s os .3mf dos dois modelos (PeppeBytes e laisch, no MakerWorld)' % ORIGEM)
        _CENAS.extend(trimesh.load(a) for a in arquivos)
    return _CENAS


def peca(nome, posicionada=False):
    """malha do autor. Padrao: centrada em x,y e apoiada em z=0. posicionada=True: como na mesa do 3mf."""
    ext, vol, corpos = PECAS[nome]
    for cena in _cenas():
        for chave, g in cena.geometry.items():
            if not corpos and not np.allclose(np.sort(g.extents), np.sort(ext), atol=0.4):
                continue
            m = _limpa(g)
            for c in (m.split(only_watertight=False) if corpos else [m]):
                if np.allclose(c.extents, ext, atol=0.4) and (vol is None or abs(c.volume - vol) < vol * 0.004):
                    c = c.copy()
                    if posicionada:
                        T = [cena.graph[n][0] for n in cena.graph.nodes_geometry if cena.graph[n][1] == chave][0]
                        c.apply_transform(T)
                    else:
                        c.apply_translation(-np.r_[c.bounds.mean(0)[:2], c.bounds[0, 2]])
                    return c
    raise SystemExit('Peca "%s" %s nao encontrada no 3mf em %s' % (nome, ext, ORIGEM))


def M(m):
    """trimesh -> manifold (aceita as malhas do autor que o trimesh considera abertas)."""
    s = manifold3d.Manifold(manifold3d.Mesh(np.array(m.vertices, np.float32), np.array(m.faces, np.uint32)))
    assert s.status() == manifold3d.Error.NoError, s.status()
    return s


def T(s):
    q = s.to_mesh()
    return trimesh.Trimesh(np.array(q.vert_properties)[:, :3], np.array(q.tri_verts))


def salva(m, nome):
    os.makedirs(IMPRIMIR, exist_ok=True)
    destino = os.path.join(IMPRIMIR, nome)
    m.export(destino)
    c = M(trimesh.load(destino))
    print('  %-44s %6.1f cm3  %d corpo(s)' % (nome, c.volume() / 1000, len(c.decompose())))
    return destino


SOBRE = 0.01                          # as duas metades se sobrepoem isto, para fundir sem costura


def encurtar(m, z0, z1):
    """tira a fatia z0..z1 (so em trecho de secao constante) e desce o que esta acima."""
    s = M(m)
    baixo = s.trim_by_plane((0, 0, -1), -z0)
    cima = s.trim_by_plane((0, 0, 1), z1).translate((0, 0, z0 - z1 - SOBRE))
    return T(baixo + cima)


def B(op, *m):
    return getattr(trimesh.boolean, op)(list(m), engine='manifold')


def cyl(r, z0, z1, x=0, y=0, n=96):
    c = creation.cylinder(radius=r, height=z1 - z0, sections=n)
    c.apply_translation([x, y, (z0 + z1) / 2])
    return c


def box(x0, x1, y0, y1, z0, z1):
    b = creation.box(extents=[x1 - x0, y1 - y0, z1 - z0])
    b.apply_translation([(x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2])
    return b


def at(m, c):
    m = m.copy()
    m.apply_translation([c[0], c[1], 0])
    return m


def perfil(pontos, n=96):
    """solido de revolucao em torno de Z a partir de uma lista (raio, z) com z crescente."""
    th = np.linspace(0, 2 * np.pi, n, endpoint=False)
    v = [[r * np.cos(t), r * np.sin(t), z] for r, z in pontos for t in th]
    v += [[0, 0, pontos[0][1]], [0, 0, pontos[-1][1]]]
    f, k = [], len(pontos)
    for i in range(k - 1):
        for j in range(n):
            a, b = i * n + j, i * n + (j + 1) % n
            f += [[a, b, b + n], [a, b + n, a + n]]
    for j in range(n):
        f += [[k * n, (j + 1) % n, j], [k * n + 1, (k - 1) * n + j, (k - 1) * n + (j + 1) % n]]
    m = trimesh.Trimesh(v, f)
    m.fix_normals()
    return m


def furo_608(z_boca, z_fundo, chanfro=0.6):
    """volume a RETIRAR: furo do assento com chanfro de entrada. A boca fica em z_boca < z_fundo."""
    r = FURO_D / 2
    return perfil([(r + chanfro / 2, z_boca - 1), (r + chanfro / 2, z_boca), (r, z_boca + chanfro), (r, z_fundo)])


CANTO_R = BRG_D / 2 - 0.3            # onde termina o chanfro de 0,3 mm da pista externa do 608


def teto_45(m, z_face, r_fim):
    """troca o teto plano do assento (batente em balanco, que sai como anel solto no ar) por um cone de 45 graus.
    O cone passa pelo chanfro da pista externa: a face do rolamento continua em z_face, apoiada no chanfro, e
    nada imprime no ar. Chamar depois de abrir o furo e somar as nervuras. Sobe ate r_fim, em z_face + CANTO_R - r_fim."""
    r = FURO_D / 2
    z0 = z_face - (r - CANTO_R)
    canto = cyl(r + 0.3, z0, z_face + 0.01)
    cone = perfil([(r, z0), (r_fim, z_face + CANTO_R - r_fim)])
    return T(M(m) + M(canto) - M(cone))


def nervuras_furo(z0, z1, n=8, r_nervura=0.6):
    """nervuras a SOMAR depois de abrir o furo (encostam na pista externa)."""
    rc = PONTA_EXT_D / 2 + r_nervura
    out = []
    for i in range(n):
        a = 2 * np.pi * (i + 0.5) / n
        out.append(cyl(r_nervura, z0, z1, rc * np.cos(a), rc * np.sin(a), n=32))
    return B('union', *out)


def poste_608(z0, z1, n=6, r_nervura=0.5, chanfro=0.8):
    """poste com nervuras e ponta chanfrada, do ressalto (z0) ate z1."""
    rc = PONTA_INT_D / 2 - r_nervura
    partes = [cyl(POSTE_D / 2, z0, z1)]
    for i in range(n):
        a = 2 * np.pi * i / n
        partes.append(cyl(r_nervura, z0, z1, rc * np.cos(a), rc * np.sin(a), n=32))
    molde = perfil([(PONTA_INT_D / 2 + 0.1, z0 - 0.1), (PONTA_INT_D / 2 + 0.1, z1 - chanfro),
                    (POSTE_D / 2 - 0.35, z1)])
    return B('intersection', B('union', *partes), molde)
