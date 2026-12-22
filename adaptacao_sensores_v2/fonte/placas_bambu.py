# -*- coding: utf-8 -*-
"""Monta as placas de impressao para Bambu Lab (mesa 256 x 256: A1, P1P, P1S, X1C) a partir de imprimir/*.stl.

    python fonte/placas_bambu.py [A1|P1P|P1S|X1C]      (padrao: A1)

Cada placa junta pecas que usam as MESMAS configuracoes (veja docs/montagem-3d-impressao.md).
Saida: imprimir/bambu/placa-N_nome.3mf, ja na orientacao e posicao de impressao. Com o Bambu Studio instalado, cada
placa sai como projeto configurado (impressora, PETG HF, processo, mesa, suporte desligado e ajustes por peca);
sem ele, so a geometria. Rode depois de gerar_pecas.py.
"""
import os
import sys
import numpy as np
import trimesh

from comum import IMPRIMIR, M, T
import bambu_projeto

MESA, MARGEM, VAO = 256.0, 4.0, 8.0

# ajustes de todas as placas. Suporte desligado: nenhuma peca tem parede no ar (so pontes), e suporte dentro dos
# assentos do rolamento estragaria o encaixe. Se mudar uma peca, fatie e confira o G-code de novo (veja o manual).
# Torre de purga e prevencao de escorrimento desligadas: com um filamento so, nao ha o que purgar, e ligadas elas
# fazem a A1 ir limpar o bico a cada camada. Os objetos ficam sempre no extrusor/filamento 1.
GERAL = {'enable_support': '0', 'curr_bed_type': 'Textured PEI Plate', 'enable_prime_tower': '0',
         'ooze_prevention': '0', 'timelapse_type': '0', 'print_sequence': 'by layer'}
ESTRUTURA = {'wall_loops': '4', 'sparse_infill_density': '25%', 'sparse_infill_pattern': 'gyroid',
             'top_shell_layers': '5', 'bottom_shell_layers': '4', 'elefant_foot_compensation': '0.15'}
ROTOR = {'wall_loops': '3', 'sparse_infill_density': '10%'}          # ele gira: mais leve e melhor

# (arquivo da placa, [(stl, copias)], perfil de processo, ajustes, {prefixo do objeto: ajustes so dele})
PLACAS = [
    ('placa-1_gabarito-608', [('00_gabarito_608', 1)], '0.20mm Standard', ESTRUTURA, {}),
    ('placa-2_estrutura', [('01_biruta_copo_base', 1), ('03_biruta_cabecote', 1), ('04_biruta_tampa', 2),
                           ('05_anemometro_rotor', 1), ('06_anemometro_cilindro_fixo', 1)],
     '0.20mm Standard', ESTRUTURA, {'05_anemometro_rotor': ROTOR}),
    ('placa-2b_estrutura-copo-base-fino', [('01c_biruta_copo_base_fino', 1), ('03_biruta_cabecote', 1),
                                           ('04_biruta_tampa', 2), ('05_anemometro_rotor', 1),
                                           ('06_anemometro_cilindro_fixo', 1)],
     '0.20mm Standard', ESTRUTURA, {'05_anemometro_rotor': ROTOR}),
    ('placa-3_flecha-e-lastro', [('02_biruta_flecha_e_lastro', 1)], '0.20mm Standard',
     {'wall_loops': '3', 'sparse_infill_density': '10%', 'sparse_infill_pattern': 'gyroid',
      'top_shell_layers': '4', 'bottom_shell_layers': '3'}, {'02_lastro': {'sparse_infill_density': '100%', 'sparse_infill_pattern': 'zig-zag'}}),
    ('placa-4_copos', [('07_anemometro_copos_x3', 1)], '0.16mm Optimal',
     {'wall_loops': '2', 'sparse_infill_density': '50%', 'sparse_infill_pattern': 'gyroid', 'top_shell_layers': '4', 'bottom_shell_layers': '3',
      'detect_thin_wall': '1', 'enable_overhang_speed': '1', 'seam_position': 'back', 'brim_type': 'no_brim', 'brim_width': '0'}, {}),
    ('placa-5_suportes-dos-sensores', [('08_suporte_drv5032_anemometro', 2), ('09_suporte_drv5032_pluviometro', 2)],
     '0.12mm Fine', {'wall_loops': '3', 'sparse_infill_density': '100%', 'sparse_infill_pattern': 'zig-zag'}, {}),
    # lingueta flexivel de 1,2 mm: precisa de PETG e de 3 paredes; sem suporte (o berco nao tem parede no ar)
    ('placa-6_torre-do-sensor-de-ambiente', [('10_torre_sensor_ambiente', 1)], '0.16mm Optimal',
     {'wall_loops': '3', 'sparse_infill_density': '25%', 'sparse_infill_pattern': 'gyroid', 'top_shell_layers': '4',
      'bottom_shell_layers': '4'}, {}),
]


def corpos(stl, m):
    """arquivos com varios corpos viram um objeto por corpo, com nome proprio (cada um pode ter ajuste seu)."""
    if stl.startswith('02'):
        flecha, lastro = sorted((T(c) for c in M(m).decompose()), key=lambda c: -c.volume)
        return [('02_flecha', flecha), ('02_lastro', lastro)]
    if stl.startswith('07'):
        # os 3 copos saem como UM objeto so (tres cascas soltas): sem troca de objeto, a impressora nao para entre eles
        return [(stl, m)]
    return [(stl, m)]


def arrumar(itens):
    """prateleiras simples, maiores primeiro; devolve [(nome, malha posicionada)] centradas na mesa."""
    itens = sorted(itens, key=lambda t: -t[1].extents[1])
    x = y = alt = 0.0
    largura = MESA - 2 * MARGEM
    out = []
    for nome, m in itens:
        w, h = m.extents[:2]
        if w > largura or h > largura:
            raise SystemExit('%s (%.0f x %.0f mm) nao cabe na mesa de %.0f mm' % (nome, w, h, MESA))
        if x + w > largura:
            x, y, alt = 0.0, y + alt + VAO, 0.0
        m = m.copy()
        m.apply_translation([x - m.bounds[0, 0], y - m.bounds[0, 1], -m.bounds[0, 2]])
        out.append((nome, m))
        x += w + VAO
        alt = max(alt, h)
    if y + alt > largura:
        raise SystemExit('as pecas nao cabem numa placa: divida a lista')
    tudo = np.vstack([m.bounds for _, m in out])
    centro = (tudo.min(0)[:2] + tudo.max(0)[:2]) / 2
    for _, m in out:
        m.apply_translation([MESA / 2 - centro[0], MESA / 2 - centro[1], 0])
    return out


def main():
    impressora = (sys.argv[1] if len(sys.argv) > 1 else 'A1').upper()
    if impressora not in bambu_projeto.IMPRESSORAS:
        raise SystemExit('impressora: uma de %s' % ', '.join(bambu_projeto.IMPRESSORAS))
    com_bambu = bambu_projeto.executavel() is not None
    destino = os.path.join(IMPRIMIR, 'bambu')
    os.makedirs(destino, exist_ok=True)
    print('Placas em imprimir/bambu/ (%s):' % ('projetos configurados para ' + impressora if com_bambu
                                               else 'so geometria: Bambu Studio nao encontrado'))
    for placa, lista, processo, ajustes, por_peca in PLACAS:
        itens = []
        for stl, n in lista:
            caminho = os.path.join(IMPRIMIR, stl + '.stl')
            if not os.path.exists(caminho):
                raise SystemExit('falta %s: rode gerar_pecas.py' % caminho)
            for c in range(n):
                for nome, corpo in corpos(stl, trimesh.load(caminho)):
                    itens.append((nome + ('_copia%d' % (c + 1) if n > 1 else ''), corpo))
        cena = trimesh.Scene()
        for nome, m in arrumar(itens):
            cena.add_geometry(m, geom_name=nome, node_name=nome)
        arq = os.path.join(destino, placa + '.3mf')
        cena.export(arq)
        if com_bambu:
            bambu_projeto.configurar(arq, processo, dict(GERAL, **ajustes), por_peca, impressora)
        print('  %-38s %d objeto(s)  %s' % (placa + '.3mf', len(itens), processo))


if __name__ == '__main__':
    main()
