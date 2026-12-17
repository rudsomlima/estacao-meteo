# -*- coding: utf-8 -*-
"""Converte imprimir/*.stl em solidos STEP (imprimir/step/), para editar no Fusion 360 ou em outro CAD.

    pip install cadquery-ocp
    python fonte/exportar_step.py        (depois de gerar_pecas.py)

As pecas nascem como malhas, entao o STEP e um solido FACETADO: faces planas saem como uma face so, mas
cilindros e esferas continuam em faixas planas, sem historico nem cotas parametricas.
"""
import glob
import os

import numpy as np
import trimesh
from OCP.BRep import BRep_Builder
from OCP.BRepBuilderAPI import (BRepBuilderAPI_MakeEdge, BRepBuilderAPI_MakeFace, BRepBuilderAPI_MakeSolid,
                                BRepBuilderAPI_MakeVertex, BRepBuilderAPI_MakeWire)
from OCP.BRepCheck import BRepCheck_Analyzer
from OCP.BRepGProp import BRepGProp
from OCP.gp import gp_Pnt
from OCP.GProp import GProp_GProps
from OCP.IFSelect import IFSelect_RetDone
from OCP.Interface import Interface_Static
from OCP.Message import Message, Message_Gravity
from OCP.ShapeUpgrade import ShapeUpgrade_UnifySameDomain
from OCP.STEPControl import STEPControl_AsIs, STEPControl_Writer
from OCP.TopAbs import TopAbs_FACE
from OCP.TopExp import TopExp_Explorer
from OCP.TopoDS import TopoDS, TopoDS_Shell

from comum import IMPRIMIR, M

TOL = 0.02          # mm: quanto a malha pode ser simplificada antes de virar faces
TOL_COPO = 0.08     # os copos sao quase so superficie curva: sem isso o arquivo passa de 30 MB


def solido(corpo, tol):
    """um corpo do manifold -> solido do OpenCascade, com vertices e arestas compartilhados pelos indices."""
    q = corpo.simplify(tol).to_mesh()
    pontos = np.array(q.vert_properties, float)[:, :3]
    verts = [BRepBuilderAPI_MakeVertex(gp_Pnt(*p)).Vertex() for p in pontos]
    arestas = {}

    def aresta(a, b):
        chave = (min(a, b), max(a, b))
        if chave not in arestas:
            arestas[chave] = BRepBuilderAPI_MakeEdge(verts[chave[0]], verts[chave[1]]).Edge()
        e = arestas[chave]
        return e if a < b else TopoDS.Edge(e.Reversed())

    montador, casca = BRep_Builder(), TopoDS_Shell()
    montador.MakeShell(casca)
    for a, b, c in np.array(q.tri_verts).tolist():
        fio = BRepBuilderAPI_MakeWire(aresta(a, b), aresta(b, c), aresta(c, a)).Wire()
        montador.Add(casca, BRepBuilderAPI_MakeFace(fio, True).Face())
    casca.Closed(True)
    s = BRepBuilderAPI_MakeSolid(casca).Solid()
    une = ShapeUpgrade_UnifySameDomain(s, True, True, False)
    une.Build()
    return une.Shape()


def volume(forma):
    p = GProp_GProps()
    BRepGProp.VolumeProperties_s(forma, p)
    return p.Mass()


def faces(forma):
    e, n = TopExp_Explorer(forma, TopAbs_FACE), 0
    while e.More():
        n += 1
        e.Next()
    return n


def main():
    destino = os.path.join(IMPRIMIR, 'step')
    os.makedirs(destino, exist_ok=True)
    for p in Message.DefaultMessenger_s().Printers():          # cala o relatorio do OpenCascade
        p.SetTraceLevel(Message_Gravity.Message_Fail)
    Interface_Static.SetCVal_s('write.step.unit', 'MM')
    falhas = []
    for stl in sorted(glob.glob(os.path.join(IMPRIMIR, '*.stl'))):
        nome = os.path.splitext(os.path.basename(stl))[0]
        malha = M(trimesh.load(stl))
        escritor = STEPControl_Writer()
        corpos, tol, total = malha.decompose(), TOL, malha.volume()
        if nome == '07_anemometro_copos_x3':            # os tres sao iguais: sai um so, mais facil de editar
            nome, corpos, tol = '07_anemometro_copo', corpos[:1], TOL_COPO
            total = corpos[0].volume()
        ok, n_faces, vol = True, 0, 0.0
        for corpo in corpos:
            s = solido(corpo, tol)
            escritor.Transfer(s, STEPControl_AsIs)
            ok = ok and BRepCheck_Analyzer(s).IsValid()
            n_faces += faces(s)
            vol += volume(s)
        ok = ok and escritor.Write(os.path.join(destino, nome + '.step')) == IFSelect_RetDone
        desvio = 100 * (vol / total - 1)
        ok = ok and abs(desvio) < 0.5
        if not ok:
            falhas.append(nome)
        print('  [%s] %-40s %d solido(s) %6d faces  volume %+.3f%%'
              % ('ok' if ok else 'FALHA', nome + '.step', len(corpos), n_faces, desvio))
    if falhas:
        raise SystemExit('FALHAS: %s' % ', '.join(falhas))


if __name__ == '__main__':
    main()
