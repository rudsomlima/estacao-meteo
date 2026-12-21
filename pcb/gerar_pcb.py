#!/usr/bin/env python3
"""Gera a placa de circuito impresso da estação: Gerbers, furação, lista de peças e prévias.

    python pcb/gerar_pcb.py

Tudo sai deste arquivo: o esquema (lista de ligações), as pegadas, a posição das peças, o roteamento das trilhas (busca A* em duas
camadas), o plano de GND, a conferência das regras de fabricação e os arquivos para a fábrica. Requer numpy, shapely e matplotlib.
Unidades em milímetros, origem no canto inferior esquerdo, y para cima.
"""
from __future__ import annotations

import csv
import heapq
import itertools
import math
import random
import sys
import zipfile
from pathlib import Path

import numpy as np
from shapely import affinity
from shapely.geometry import LineString, Point, Polygon, box
from shapely.ops import unary_union
from shapely.strtree import STRtree

HERE = Path(__file__).resolve().parent
OUT = HERE / "fabricacao"
NAME = "estacao-meteo"

# ------------------------------------------------------------------ placa e regras
W, H, CORNER = 80.0, 60.0, 2.5
CLEAR = 0.25          # folga mínima entre redes (PCBWay padrão: 0,15)
EDGE = 0.5            # cobre até a borda
SIGNAL_W, POWER_W = 0.35, 0.6
VIA_D, VIA_DRILL = 0.8, 0.4
GRID = 0.25
TOP, BOT = 0, 1
POWER_NETS = {"GND", "BAT_IN", "VBAT_SW", "VBAT", "LDO_OUT", "3V3"}


# ------------------------------------------------------------------ pegadas
class Pad:
    def __init__(self, num, x, y, w, h, shape="circle", drill=None, npth=False):
        self.num, self.x, self.y, self.w, self.h = str(num), x, y, w, h
        self.shape, self.drill, self.npth = shape, drill, npth
        self.net = None
        self.ref = ""

    def layers(self):
        return (TOP, BOT) if self.drill else (TOP,)

    def geom(self, grow=0.0):
        w, h = self.w + 2 * grow, self.h + 2 * grow
        if self.shape == "rect":
            return box(self.x - w / 2, self.y - h / 2, self.x + w / 2, self.y + h / 2)
        if self.shape == "oval" and abs(w - h) > 1e-6:
            r = min(w, h) / 2
            dx, dy = max(0.0, w / 2 - r), max(0.0, h / 2 - r)
            return LineString([(self.x - dx, self.y - dy), (self.x + dx, self.y + dy)]).buffer(r, 24)
        return Point(self.x, self.y).buffer(w / 2, 24)


def rot(p, deg):
    x, y = p
    return {0: (x, y), 90: (-y, x), 180: (-x, -y), 270: (y, -x)}[deg]


class Part:
    def __init__(self, ref, value, pads, silk, x, y, angle=0, label=None, desc="", buy="", pkg="", dnp=False):
        self.ref, self.value, self.desc, self.buy, self.pkg, self.dnp = ref, value, desc, buy, pkg, dnp
        self.x, self.y, self.angle = x, y, angle
        self.pads = []
        for p in pads:
            px, py = rot((p.x, p.y), angle)
            w, h = (p.h, p.w) if angle in (90, 270) else (p.w, p.h)
            q = Pad(p.num, x + px, y + py, w, h, p.shape, p.drill, p.npth)
            q.ref = ref
            self.pads.append(q)
        self.silk = [[(x + rot(pt, angle)[0], y + rot(pt, angle)[1]) for pt in line] for line in silk]
        self.label = label  # (x, y, texto, altura) em coordenadas da placa

    def pad(self, num):
        return next(p for p in self.pads if p.num == str(num))


def rect_line(x0, y0, x1, y1):
    return [(x0, y0), (x1, y0), (x1, y1), (x0, y1), (x0, y0)]


def circle_line(cx, cy, r, n=40):
    return [(cx + r * math.cos(2 * math.pi * i / n), cy + r * math.sin(2 * math.pi * i / n)) for i in range(n + 1)]


def fp_header(n):
    pads = [Pad(i + 1, 2.54 * i, 0, 1.7, 1.7, "rect" if i == 0 else "circle", drill=1.0) for i in range(n)]
    return pads, [rect_line(-1.3, -1.3, 2.54 * (n - 1) + 1.3, 1.3)]


def fp_xh(n):
    pads = [Pad(i + 1, 2.5 * i, 0, 1.7, 2.0, "rect" if i == 0 else "oval", drill=1.0) for i in range(n)]
    x0, x1 = -2.45, 2.5 * (n - 1) + 2.45
    # corpo do B*B-XH-A: a trava fica do lado -y
    return pads, [rect_line(x0, -3.4, x1, 2.35), [(x0 + 0.8, -3.4), (x0 + 0.8, -2.6), (x1 - 0.8, -2.6), (x1 - 0.8, -3.4)]]


def fp_0805():
    pads = [Pad(1, -0.975, 0, 1.05, 1.4, "rect"), Pad(2, 0.975, 0, 1.05, 1.4, "rect")]
    return pads, [[(-0.35, 0.8), (0.35, 0.8)], [(-0.35, -0.8), (0.35, -0.8)]]


def fp_sot23():
    pads = [Pad(1, -0.95, -1.05, 0.9, 1.25, "rect"), Pad(2, 0.95, -1.05, 0.9, 1.25, "rect"), Pad(3, 0, 1.05, 0.9, 1.25, "rect")]
    return pads, [[(-1.6, -0.2), (-1.6, 0.75), (-0.75, 0.75)], [(1.6, -0.2), (1.6, 0.75), (0.75, 0.75)]]


def fp_sot23_5():
    pos = [(-0.95, -1.3), (0, -1.3), (0.95, -1.3), (0.95, 1.3), (-0.95, 1.3)]
    pads = [Pad(i + 1, x, y, 0.6, 1.2, "rect") for i, (x, y) in enumerate(pos)]
    return pads, [[(-1.55, -0.7), (-1.55, 0.7)], [(1.55, -0.7), (1.55, 0.7)], circle_line(-1.9, -1.5, 0.15, 10)]


def fp_elec(diameter=8.0, pitch=3.5):
    pads = [Pad(1, 0, 0, 1.8, 1.8, "rect", drill=0.9), Pad(2, pitch, 0, 1.8, 1.8, "circle", drill=0.9)]
    return pads, [circle_line(pitch / 2, 0, diameter / 2 + 0.1)]


def fp_tp():
    return [Pad(1, 0, 0, 2.0, 2.0, "circle", drill=1.0)], []


def fp_hole():
    return [Pad("H", 0, 0, 3.2, 3.2, "circle", drill=3.2, npth=True)], [circle_line(0, 0, 3.0)]


# ESP32-C3 SuperMini vista de cima com a USB para cima: fileiras a 15,24 mm, passo 2,54 mm.
ESP_LEFT = ["5", "6", "7", "8", "9", "10", "20", "21"]
ESP_RIGHT = ["5V", "GND", "3V3", "4", "3", "2", "1", "0"]


def fp_supermini():
    pads = []
    for i, name in enumerate(ESP_LEFT):
        pads.append(Pad(name, -7.62, 8.89 - 2.54 * i, 1.7, 1.7, "circle", drill=1.0))
    for i, name in enumerate(ESP_RIGHT):
        pads.append(Pad(name, 7.62, 8.89 - 2.54 * i, 1.7, 1.7, "circle", drill=1.0))
    silk = [rect_line(-9.0, -12.2, 9.0, 10.3), rect_line(-4.5, 6.3, 4.5, 11.4)]  # contorno do módulo e conector USB
    return pads, silk


# ------------------------------------------------------------------ peças e posições
def build():
    P = []

    def add(ref, value, fp, x, y, angle=0, **kw):
        pads, silk = fp
        P.append(Part(ref, value, pads, silk, x, y, angle, **kw))

    for i, (x, y) in enumerate([(3.5, 3.5), (76.5, 3.5), (3.5, 56.5), (76.5, 56.5)], 1):
        add(f"H{i}", "M3", fp_hole(), x, y, desc="Furo de fixação M3", pkg="3,2 mm")

    add("U1", "ESP32-C3 SuperMini", fp_supermini(), 14.0, 42.0, 90,
        desc="Módulo ESP32-C3 SuperMini em 2 barras fêmea 1x8", pkg="2x8, 15,24 mm", buy="ESP32-C3 SuperMini development board")

    xh = lambda n: f"JST XH 2,5 mm {n} vias, vertical (B{n}B-XH-A)"
    add("J3", "BME280", fp_xh(4), 10.0, 6.5, desc="Conector do BME280", pkg=xh(4), buy="XH2.54 4P connector PCB + pre-crimped cable")
    add("J4", "AS5600", fp_xh(4), 24.0, 6.5, desc="Conector do AS5600 (biruta)", pkg=xh(4), buy="XH2.54 4P connector PCB + pre-crimped cable")
    add("J5", "ANEMOMETRO", fp_xh(3), 40.0, 6.5, desc="Conector do Hall do anemômetro", pkg=xh(3), buy="XH2.54 3P connector PCB + pre-crimped cable")
    add("J6", "PLUVIOMETRO", fp_xh(3), 54.0, 6.5, desc="Conector do Hall do pluviômetro", pkg=xh(3), buy="XH2.54 3P connector PCB + pre-crimped cable")
    add("J1", "BATERIA", fp_xh(2), 73.0, 43.0, 90, desc="Entrada da bateria (OUT+ e OUT- do módulo carregador)", pkg=xh(2),
        buy="XH2.54 2P connector PCB + pre-crimped cable")
    hdr = lambda n: f"Barra de pinos 1x{n}, 2,54 mm"
    add("J2", "CHAVE", fp_header(2), 58.0, 52.0, desc="Chave liga/desliga (ou um jumper)", pkg=hdr(2), buy="2.54mm male pin header + jumper cap")
    add("J7", "MODO", fp_header(2), 66.0, 11.5, desc="Botão externo de modo (em paralelo com o BOOT)", pkg=hdr(2), buy="2.54mm male pin header")
    add("JP1", "VCC I2C", fp_header(3), 9.0, 19.0, desc="Jumper: VCC dos módulos I2C pelo 3V3 ou pelo GPIO10", pkg=hdr(3), buy="2.54mm male pin header + jumper cap")
    add("JP2", "VCC BIRUTA", fp_header(3), 26.0, 19.0, desc="Jumper: VCC do AS5600 pelo barramento ou pelo GPIO5", pkg=hdr(3), buy="2.54mm male pin header + jumper cap")
    add("JP3", "3V3", fp_header(2), 39.0, 52.0, desc="Jumper entre o regulador e a placa (tirar para medir corrente ou usar a USB)", pkg=hdr(2), buy="2.54mm male pin header + jumper cap")

    add("U2", "RT9080-33GJ5", fp_sot23_5(), 50.0, 44.0, desc="Regulador 3,3 V 600 mA, Iq 2 uA", pkg="TSOT-23-5", buy="RT9080-33GJ5 SOT23-5 (LCSC C841192)")
    sot = "SOT-23"
    add("Q1", "AO3401", fp_sot23(), 45.0, 33.0, desc="MOSFET canal P: liga o divisor", pkg=sot, buy="AO3401A SOT-23 (ou SI2301)")
    add("Q2", "2N7002", fp_sot23(), 45.0, 26.0, desc="MOSFET canal N: comanda Q1", pkg=sot, buy="2N7002 SOT-23")
    add("Q3", "AO3401", fp_sot23(), 66.0, 44.0, desc="MOSFET canal P: proteção contra bateria invertida", pkg=sot, buy="AO3401A SOT-23 (ou SI2301)")

    r = "0805 (aceita 0603)"

    def res(ref, value, x, y, angle=0, desc="", dnp=False):
        add(ref, value, fp_0805(), x, y, angle, desc=desc, pkg=r, buy=f"SMD resistor 0805 {value} 1%", dnp=dnp)

    def cap(ref, value, x, y, angle=0, desc=""):
        add(ref, value, fp_0805(), x, y, angle, desc=desc, pkg="0805", buy=f"MLCC 0805 {value} 16V X7R")

    res("R1", "100k", 45.0, 37.5, desc="Gate de Q1 para a bateria")
    res("R2", "100k", 45.0, 21.75, desc="Gate de Q2 para o GND (chave desligada no boot e no sono)")
    res("R3", "10k", 32.0, 35.5, 90, desc="Divisor da bateria, lado de cima")
    res("R4", "10k", 32.0, 30.0, 90, desc="Divisor da bateria, lado do GND")
    cap("C5", "100nF", 28.5, 30.0, 90, "Filtro do ADC da bateria")
    cap("C1", "1uF", 50.0, 39.75, 0, "Entrada do regulador")
    cap("C2", "10uF", 50.0, 48.25, 0, "Saída do regulador")
    add("C3", "470uF 10V", fp_elec(), 35.5, 44.5, desc="Reserva para os picos do Wi-Fi", pkg="Eletrolítico radial 8 mm, passo 3,5 mm",
        buy="470uF 10V electrolytic capacitor 8x12 low ESR")
    cap("C4", "100nF", 10.25, 53.75, 0, "Desacoplamento do 3V3 junto do ESP32")

    res("R5", "1k", 43.0, 14.5, 90, desc="Série na linha do anemômetro (ou um fio)")
    cap("C6", "10nF", 46.5, 14.5, 90, "Filtro da linha do anemômetro")
    res("R6", "1k", 57.0, 14.5, 90, desc="Série na linha do pluviômetro (ou um fio)")
    cap("C7", "10nF", 60.5, 14.5, 90, "Filtro da linha do pluviômetro")
    res("R7", "1M", 39.5, 14.5, 90, desc="Opcional: pull-up se o cabo do anemômetro romper", dnp=True)
    res("R8", "1M", 53.5, 14.5, 90, desc="Opcional: pull-up se o cabo do pluviômetro romper", dnp=True)
    res("R9", "4k7", 19.0, 14.5, 90, desc="Opcional: pull-up de SCL (só com cabo longo)", dnp=True)
    res("R10", "4k7", 22.0, 14.5, 90, desc="Opcional: pull-up de SDA (só com cabo longo)", dnp=True)

    for ref, value, x, y in [("TP1", "GND", 68.0, 28.0), ("TP2", "3V3", 68.0, 32.0), ("TP3", "VBAT", 68.0, 36.0), ("TP4", "ADC", 25.0, 30.0)]:
        add(ref, value, fp_tp(), x, y, desc="Ponto de teste", pkg="furo 1 mm")

    netlist = {
        "GND": ["U1.GND", "J1.2", "Q3.1", "U2.2", "C1.2", "C2.2", "C3.2", "C4.2", "Q2.2", "R2.2", "R4.1", "C5.1",
                "J3.2", "J4.2", "J5.2", "J6.2", "J7.2", "C6.2", "C7.2", "TP1.1"],
        "BAT_IN": ["J1.1", "Q3.3"],
        "VBAT_SW": ["Q3.2", "J2.1"],
        "VBAT": ["J2.2", "U2.1", "U2.3", "C1.1", "Q1.2", "R1.1", "TP3.1"],
        "LDO_OUT": ["U2.5", "C2.1", "JP3.1"],
        "3V3": ["JP3.2", "C3.1", "C4.1", "U1.3V3", "JP1.1", "J5.1", "J6.1", "R7.1", "R8.1", "TP2.1"],
        "Q1_G": ["Q1.1", "R1.2", "Q2.3"],
        "VBAT_EN": ["U1.1", "Q2.1", "R2.1"],
        "DIV_TOP": ["Q1.3", "R3.2"],
        "VSENSE": ["R3.1", "R4.2", "C5.2", "U1.0", "TP4.1"],
        "SDA": ["U1.6", "J3.4", "J4.4", "R10.1"],
        "SCL": ["U1.7", "J3.3", "J4.3", "R9.1"],
        "VI2C": ["JP1.2", "JP2.1", "J3.1", "R9.2", "R10.2"],
        "IO10": ["U1.10", "JP1.3"],
        "VVANE": ["JP2.2", "J4.1"],
        "IO5": ["U1.5", "JP2.3"],
        "WIND_IN": ["J5.3", "R5.1", "R7.2"],
        "WIND": ["R5.2", "C6.1", "U1.4"],
        "RAIN_IN": ["J6.3", "R6.1", "R8.2"],
        "RAIN": ["R6.2", "C7.1", "U1.3"],
        "BOOT": ["U1.9", "J7.1"],
    }
    parts = {p.ref: p for p in P}
    for net, pins in netlist.items():
        for s in pins:
            ref, num = s.split(".", 1)
            pad = parts[ref].pad(num)
            if pad.net not in (None, net):
                sys.exit(f"pino {s} em duas redes: {pad.net} e {net}")
            pad.net = net
    n = 0
    for p in P:
        for pad in p.pads:
            if pad.net is None and not pad.npth:  # pino sem ligação: rede própria, para a folga valer
                n += 1
                pad.net = f"NC{n}"
    return P, netlist


# antena do SuperMini (ponta oposta à USB): sem cobre em nenhuma camada embaixo dela
KEEPOUT = box(20.5, 36.0, 27.0, 48.0)

OUTLINE = box(CORNER, CORNER, W - CORNER, H - CORNER).buffer(CORNER, 16)


# ------------------------------------------------------------------ roteador
class Router:
    def __init__(self, parts):
        self.pads = [p for part in parts for p in part.pads]
        self.nx, self.ny = int(round(W / GRID)) + 1, int(round(H / GRID)) + 1
        xs, ys = np.meshgrid(np.arange(self.nx) * GRID, np.arange(self.ny) * GRID, indexing="ij")
        self.xs, self.ys = xs, ys
        self.tracks = []  # (net, layer, (x0,y0), (x1,y1), w)
        self.vias = []    # (net, x, y)

    # ---- máscaras
    def _window(self, x0, y0, x1, y1):
        i0, i1 = max(0, int(math.floor(x0 / GRID))), min(self.nx, int(math.ceil(x1 / GRID)) + 1)
        j0, j1 = max(0, int(math.floor(y0 / GRID))), min(self.ny, int(math.ceil(y1 / GRID)) + 1)
        return slice(i0, i1), slice(j0, j1)

    def _mark_rect(self, m, cx, cy, w, h, d):
        """células a menos de `d` de um retângulo"""
        s = self._window(cx - w / 2 - d, cy - h / 2 - d, cx + w / 2 + d, cy + h / 2 + d)
        dx = np.maximum(np.abs(self.xs[s] - cx) - w / 2, 0)
        dy = np.maximum(np.abs(self.ys[s] - cy) - h / 2, 0)
        m[s] |= dx * dx + dy * dy < d * d - 1e-9

    def _mark_seg(self, m, a, b, d):
        s = self._window(min(a[0], b[0]) - d, min(a[1], b[1]) - d, max(a[0], b[0]) + d, max(a[1], b[1]) + d)
        px, py = self.xs[s] - a[0], self.ys[s] - a[1]
        vx, vy = b[0] - a[0], b[1] - a[1]
        L2 = vx * vx + vy * vy
        t = np.clip((px * vx + py * vy) / L2, 0, 1) if L2 > 0 else 0
        dx, dy = px - t * vx, py - t * vy
        m[s] |= dx * dx + dy * dy < d * d - 1e-9

    def _mark_pad(self, m, p, d):
        if p.shape == "rect":
            self._mark_rect(m, p.x, p.y, p.w, p.h, d)
        else:
            r = min(p.w, p.h) / 2
            dx, dy = max(0.0, p.w / 2 - r), max(0.0, p.h / 2 - r)
            self._mark_seg(m, (p.x - dx, p.y - dy), (p.x + dx, p.y + dy), r + d)

    def blocked(self, net, half):
        """células proibidas (uma máscara por camada) para o centro de uma trilha de meia largura `half` da rede `net`"""
        out = []
        for layer in (TOP, BOT):
            m = np.zeros((self.nx, self.ny), bool)
            e = EDGE + half
            m |= (self.xs < e) | (self.xs > W - e) | (self.ys < e) | (self.ys > H - e)
            kx0, ky0, kx1, ky1 = KEEPOUT.bounds
            self._mark_rect(m, (kx0 + kx1) / 2, (ky0 + ky1) / 2, kx1 - kx0, ky1 - ky0, half + 0.01)
            for p in self.pads:
                if p.npth:
                    self._mark_seg(m, (p.x, p.y), (p.x, p.y), p.drill / 2 + 1.4 + half)  # cabeça do parafuso
                elif p.net != net and layer in p.layers():
                    self._mark_pad(m, p, CLEAR + half + 0.02)
            for n, ly, a, b, w in self.tracks:
                if n != net and ly == layer:
                    self._mark_seg(m, a, b, CLEAR + half + w / 2 + 0.02)
            for n, x, y in self.vias:
                if n != net:
                    self._mark_seg(m, (x, y), (x, y), CLEAR + half + VIA_D / 2 + 0.02)
            out.append(m)
        return out

    def via_blocked(self, net):
        a = self.blocked(net, VIA_D / 2)
        m = a[0] | a[1]
        for p in self.pads:  # via não vai em cima de pad nenhum, nem da própria rede (a solda escorreria pelo furo)
            if not p.npth:
                self._mark_pad(m, p, VIA_D / 2 + 0.1)
        for n, x, y in self.vias:
            self._mark_seg(m, (x, y), (x, y), VIA_D + 0.15)
        return m

    def cells(self, pad, layer_blocked):
        """nós da grade dentro do pad (bem dentro, para a trilha encostar de verdade)"""
        out = []
        rx, ry = max(pad.w / 2 - 0.15, GRID / 2 + 1e-6), max(pad.h / 2 - 0.15, GRID / 2 + 1e-6)
        s = self._window(pad.x - rx, pad.y - ry, pad.x + rx, pad.y + ry)
        for i in range(s[0].start, s[0].stop):
            for j in range(s[1].start, s[1].stop):
                if abs(i * GRID - pad.x) <= rx and abs(j * GRID - pad.y) <= ry:
                    for ly in pad.layers():
                        if not layer_blocked[ly][i, j]:
                            out.append((i, j, ly))
        return out

    def route_net(self, net, width):
        pads = [p for p in self.pads if p.net == net]
        if len(pads) < 2:
            return True
        half = width / 2
        blk = self.blocked(net, half)
        vblk = self.via_blocked(net)
        pcells = []
        for p in pads:
            c = self.cells(p, blk)
            if not c:
                return f"{p.ref}.{p.num} sem acesso"
            pcells.append(c)
        connected = set(pcells[0])
        todo = list(range(1, len(pads)))
        nx, ny = self.nx, self.ny
        moves = [(1, 0, 1.0), (-1, 0, 1.0), (0, 1, 1.0), (0, -1, 1.0), (1, 1, 1.414), (1, -1, 1.414), (-1, 1, 1.414), (-1, -1, 1.414)]
        bl = [blk[0].tolist(), blk[1].tolist()]
        vb = vblk.tolist()
        while todo:
            targets = {c: k for k in todo for c in pcells[k]}
            dist = {c: 0.0 for c in connected}
            prev = {}
            q = [(0.0, c) for c in connected]
            heapq.heapify(q)
            found = None
            while q:
                d, cur = heapq.heappop(q)
                if d > dist[cur]:
                    continue
                if cur in targets:
                    found = cur
                    break
                i, j, ly = cur
                came = prev.get(cur)
                for di, dj, c in moves:
                    a, b = i + di, j + dj
                    if not (0 <= a < nx and 0 <= b < ny) or bl[ly][a][b]:
                        continue
                    if came and came[2] == ly and (i - came[0], j - came[1]) != (di, dj):
                        c += 0.2  # menos curvas
                    nd = d + c
                    node = (a, b, ly)
                    if nd < dist.get(node, 1e18):
                        dist[node], prev[node] = nd, cur
                        heapq.heappush(q, (nd, node))
                other = 1 - ly
                if not vb[i][j] and not bl[other][i][j]:
                    nd = d + 12.0
                    node = (i, j, other)
                    if nd < dist.get(node, 1e18):
                        dist[node], prev[node] = nd, cur
                        heapq.heappush(q, (nd, node))
            if found is None:
                k = todo[0]
                return f"sem caminho até {pads[k].ref}.{pads[k].num}"
            k = targets[found]
            path = [found]
            while path[-1] in prev:
                path.append(prev[path[-1]])
            path.reverse()
            self._emit(net, path, width, pads, pcells)
            connected |= set(path) | set(pcells[k])
            todo.remove(k)
        return True

    def _emit(self, net, path, width, pads, pcells):
        pt = lambda c: (round(c[0] * GRID, 4), round(c[1] * GRID, 4))
        # ponta dentro de um pad: completa até o centro dele
        for end in (path[0], path[-1]):
            for k, cl in enumerate(pcells):
                if end in cl:
                    c = (pads[k].x, pads[k].y)
                    if math.dist(c, pt(end)) > 1e-6:
                        self.tracks.append((net, end[2], pt(end), c, width))
                    break
        start = 0
        for n in range(1, len(path)):
            a, b = path[n - 1], path[n]
            turn = n + 1 < len(path) and path[n + 1][2] == b[2] and (path[n + 1][0] - b[0], path[n + 1][1] - b[1]) == (b[0] - a[0], b[1] - a[1])
            if a[2] != b[2]:
                self.vias.append((net, *pt(a)))
                start = n
            elif not turn:
                self.tracks.append((net, a[2], pt(path[start]), pt(b), width))
                start = n


def route(parts, netlist):
    order = sorted(netlist, key=lambda n: (n == "GND", n == "3V3", n in ("VI2C", "SDA", "SCL"), len(netlist[n])))
    rnd = random.Random(1)
    for attempt in range(40):
        rt = Router(parts)
        failed = None
        for net in order:
            res = rt.route_net(net, POWER_W if net in POWER_NETS else SIGNAL_W)
            if res is not True:
                failed = net
                print(f"  tentativa {attempt + 1}: rede {net}: {res}")
                break
        if failed is None:
            return rt
        order.remove(failed)
        order.insert(rnd.randrange(0, 3), failed)
    sys.exit("roteamento falhou")


# ------------------------------------------------------------------ geometria do cobre, plano de GND e conferência
def copper(parts, rt, layer, pour=None):
    """lista de (rede, forma) de uma camada"""
    out = [(p.net, p.geom()) for part in parts for p in part.pads if not p.npth and layer in p.layers()]
    out += [(n, LineString([a, b]).buffer(w / 2, 12)) for n, ly, a, b, w in rt.tracks if ly == layer]
    out += [(n, Point(x, y).buffer(VIA_D / 2, 24)) for n, x, y in rt.vias]
    if pour:
        out += [("GND", g) for g in pour[layer]]
    return out


def polys(g):
    if g.is_empty:
        return []
    return [g] if g.geom_type == "Polygon" else [q for h in g.geoms for q in polys(h)]


def make_pour(parts, rt):
    pads = [p for part in parts for p in part.pads]
    result = []
    for layer in (TOP, BOT):
        area = OUTLINE.buffer(-EDGE)
        forbid = [KEEPOUT]
        forbid += [Point(p.x, p.y).buffer(p.drill / 2 + 1.4) for p in pads if p.npth]
        other = [g.buffer(0.3, 12) for n, g in copper(parts, rt, layer) if n != "GND"]
        gnd_pads = [p for p in pads if p.net == "GND" and layer in p.layers()]
        thermal = [p.geom(0.35) for p in gnd_pads]  # anel em volta do pad de GND: facilita soldar
        fb = unary_union(forbid + other)
        pour = area.difference(unary_union([fb] + thermal))
        pour = pour.buffer(-0.15, 8).buffer(0.15, 8)  # tira lascas finas
        spokes = []
        for p in gnd_pads:
            for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                reach = (p.w if dx else p.h) / 2 + 0.6
                s = LineString([(p.x, p.y), (p.x + dx * reach, p.y + dy * reach)]).buffer(0.2, 8)
                if s.intersection(fb).area < 1e-6:
                    spokes.append(s)
        pour = unary_union([pour] + spokes).intersection(area).difference(fb)
        anchors = unary_union([g for n, g in copper(parts, rt, layer) if n == "GND"])
        keep = [q.simplify(0.005) for q in polys(pour) if q.intersects(anchors) and q.area > 0.5]
        result.append(keep)
    return result


def check(parts, netlist, rt, pour):
    errors = []
    pads = [p for part in parts for p in part.pads]
    for layer in (TOP, BOT):
        items = copper(parts, rt, layer, pour)
        tree = STRtree([g for _, g in items])
        for i, (n, g) in enumerate(items):
            for j in tree.query(g.buffer(CLEAR + 0.01)):
                m, h = items[j]
                if j > i and m != n:
                    d = g.distance(h)
                    if d < CLEAR - 0.012:  # 12 µm: arredondamento das curvas
                        c = g.centroid if g.area < h.area else h.centroid
                        errors.append(f"folga {d:.3f} mm entre {n} e {m} na camada {layer} perto de ({c.x:.1f}; {c.y:.1f})")
            if not OUTLINE.buffer(-EDGE + 0.02).contains(g):
                errors.append(f"cobre de {n} perto da borda")
            if g.intersection(KEEPOUT).area > 0.01:
                errors.append(f"cobre de {n} embaixo da antena")
    # cada rede é uma peça só: cobre que se toca, ligado entre camadas por vias e furos metalizados
    for net in netlist:
        nodes = []
        for layer in (TOP, BOT):
            u = unary_union([g for n, g in copper(parts, rt, layer, pour) if n == net])
            nodes += [(layer, q) for q in polys(u)]
        parent = list(range(len(nodes)))

        def find(a):
            while parent[a] != a:
                parent[a] = parent[parent[a]]
                a = parent[a]
            return a

        joints = [Point(p.x, p.y) for p in pads if p.net == net and p.drill and not p.npth]
        joints += [Point(x, y) for n, x, y in rt.vias if n == net]
        for j in joints:
            hit = [i for i, (_, q) in enumerate(nodes) if q.intersects(j)]
            for i in hit[1:]:
                parent[find(i)] = find(hit[0])
        for p in pads:
            if p.net == net and not any(ly in p.layers() and q.intersects(Point(p.x, p.y)) for ly, q in nodes):
                errors.append(f"{p.ref}.{p.num} fora do cobre da rede {net}")
        groups = {find(i) for i in range(len(nodes))}
        if len(groups) != 1:
            errors.append(f"rede {net} partida em {len(groups)} pedaços")
    # pegadas que não podem se sobrepor: furos
    drills = [(p.x, p.y, p.drill, f"{p.ref}.{p.num}") for p in pads if p.drill] + [(x, y, VIA_DRILL, "via") for _, x, y in rt.vias]
    for a, b in itertools.combinations(drills, 2):
        if math.dist(a[:2], b[:2]) - (a[2] + b[2]) / 2 < 0.25:
            errors.append(f"furos muito juntos: {a[3]} e {b[3]}")
    for a, b in itertools.combinations(pads, 2):
        if a.net != b.net and a.ref != b.ref and set(a.layers()) & set(b.layers()) and a.geom().distance(b.geom()) < CLEAR:
            errors.append(f"pads sobrepostos: {a.ref}.{a.num} e {b.ref}.{b.num}")
    return errors


# ------------------------------------------------------------------ serigrafia
def text_shape(text, x, y, height, anchor="middle", angle=0):
    from matplotlib.font_manager import FontProperties
    from matplotlib.textpath import TextPath

    fp = FontProperties(family="DejaVu Sans", weight="bold")
    cap = TextPath((0, 0), "H", size=10, prop=fp).get_extents().height
    size = 10 * height / cap
    path = TextPath((0, 0), text, size=size, prop=fp)
    geom = Polygon()
    for ring in path.to_polygons(closed_only=True):
        if len(ring) >= 4:
            geom = geom.symmetric_difference(Polygon(ring).buffer(0))  # par-ímpar: o miolo das letras fica vazado
    if geom.is_empty:
        return geom
    x0, _, x1, _ = geom.bounds
    if angle:  # girado em torno do centro, que fica em (x, y)
        geom = affinity.rotate(geom, angle, origin=((x0 + x1) / 2, height / 2))
        return affinity.translate(geom, x - (x0 + x1) / 2, y - height / 2)
    dx = {"middle": x - (x0 + x1) / 2, "start": x - x0, "end": x - x1}[anchor]
    return affinity.translate(geom, dx, y - height / 2)


def silk_texts(parts):
    T = []  # (texto, x, y, altura, âncora, ângulo)
    part = {p.ref: p for p in parts}

    def t(text, x, y, h=1.0, a="middle", angle=0):
        T.append((text, x, y, h, a, angle))

    t("ESTAÇÃO METEO", 63.0, 23.5, 1.8)
    t("ESP32-C3  v1.0", 63.0, 20.6, 1.2)
    # módulo e pinos: conferir com a serigrafia do SuperMini antes de encaixar
    for i, name in enumerate(ESP_RIGHT):
        p = part["U1"].pad(name)
        t({"GND": "G"}.get(name, name), p.x, p.y + 1.85, 0.8)
    for name in ESP_LEFT:
        p = part["U1"].pad(name)
        t(name, p.x, p.y - 1.85, 0.8)
    t("< USB", 8.2, 42.0, 1.1, "start")
    t("ANTENA >", 24.0, 42.0, 1.0, "end")
    t("SUPERMINI", 11.5, 45.0, 1.2)
    t("COMPONENTES P/ CIMA", 11.5, 39.0, 0.9)

    def pins(ref, names, dy=3.3, angle=0):
        for i, name in enumerate(names, 1):
            p = part[ref].pad(i)
            t(name, p.x, p.y + dy, 0.8, angle=angle)

    pins("J3", ["VCC", "GND", "SCL", "SDA"], 4.0, 90)
    pins("J4", ["VCC", "GND", "SCL", "SDA"], 4.0, 90)
    pins("J5", ["3V3", "GND", "OUT"], 4.0, 90)
    pins("J6", ["3V3", "GND", "OUT"], 4.0, 90)
    for ref, name in (("J3", "J3 BME280"), ("J4", "J4 AS5600"), ("J5", "J5 VENTO"), ("J6", "J6 CHUVA")):
        xs = [p.x for p in part[ref].pads]
        t(name, sum(xs) / len(xs), 1.6, 1.0)
    t("+", 69.2, 43.0, 1.4)
    t("-", 69.2, 45.5, 1.4)
    t("J1 BAT", 73.0, 50.0, 1.0)
    t("J2 CHAVE", 59.3, 54.6, 1.0)
    t("J7 MODO", 67.3, 14.0, 1.0)
    t("JP1 VCC I2C", 11.5, 23.5, 1.0)
    for name, i in (("3V3", 1), ("IO10", 3)):
        t(name, part["JP1"].pad(i).x, 21.4, 0.8)
    t("JP2 BIRUTA", 28.5, 23.5, 1.0)
    for name, i in (("I2C", 1), ("IO5", 3)):
        t(name, part["JP2"].pad(i).x, 21.4, 0.8)
    t("JP3 3V3", 40.3, 54.6, 1.0)
    t("C3 470u", 37.25, 49.8, 0.9)
    t("+", part["C3"].pad(1).x, 46.9, 1.4)  # junto do pino positivo (quadrado)

    labels = {
        "U2": (54.0, 44.0, "U2 3V3"), "Q1": (48.8, 33.0, "Q1 P"), "Q2": (48.8, 26.0, "Q2 N"), "Q3": (66.0, 47.4, "Q3 P"),
        "R1": (50.2, 37.5, "R1 100k"), "R2": (50.2, 21.75, "R2 100k"), "C1": (54.0, 39.75, "C1 1u"), "C2": (54.0, 48.25, "C2 10u"),
        "C4": (15.6, 53.75, "C4 100n"),
        "R3": (36.4, 35.5, "R3 10k"), "R4": (36.4, 30.0, "R4 10k"), "C5": (28.5, 26.9, "C5 100n"),
    }
    for x, y, s in labels.values():
        t(s, x, y, 0.9)
    for ref, name in (("R9", "R9"), ("R10", "R10"), ("R7", "R7"), ("R5", "R5"), ("C6", "C6"), ("R8", "R8"), ("R6", "R6"), ("C7", "C7")):
        p = part[ref]
        t(name, p.x, p.y + 3.0, 0.8)
    for ref in ("TP1", "TP2", "TP3", "TP4"):
        p = part[ref]
        side = -1 if ref == "TP4" else 1
        t(p.value, p.x + 1.7 * side, p.y, 0.9, "start" if side > 0 else "end")
    return T


def make_silk(parts, rt):
    shapes = [LineString(line).buffer(0.075, 6) for p in parts for line in p.silk]
    T = silk_texts(parts)
    texts = [text_shape(*item) for item in T]
    mask = unary_union([p.geom(0.15) for part in parts for p in part.pads])
    silk = unary_union(shapes + texts).difference(mask).intersection(OUTLINE.buffer(-0.2))
    # avisa se um texto caiu em cima de pad (perderia letras) ou em cima de outro texto
    for item, g in zip(T, texts):
        if g.intersection(mask).area > 0.02 * g.area:
            print(f"  aviso: texto {item[0]!r} cortado por pad")
    for (i, a), (j, b) in itertools.combinations(enumerate(texts), 2):
        if a.intersection(b).area > 0.05:
            print(f"  aviso: textos sobrepostos: {T[i][0]!r} e {T[j][0]!r}")
    lines = unary_union(shapes)
    for item, g in zip(T, texts):
        if g.intersection(lines).area > 0.05 * g.area:
            print(f"  aviso: texto {item[0]!r} em cima de um contorno")
    return polys(silk)


# ------------------------------------------------------------------ Gerber e Excellon
class Gerber:
    def __init__(self, function):
        self.ap = {}
        self.body = []
        self.function = function

    def aperture(self, kind, *dims):
        key = (kind, tuple(round(d, 4) for d in dims))
        if key not in self.ap:
            self.ap[key] = 10 + len(self.ap)
        return self.ap[key]

    @staticmethod
    def xy(x, y):
        return f"X{int(round(x * 1e6))}Y{int(round(y * 1e6))}"

    def select(self, d):
        self.body.append(f"D{d}*")

    def flash(self, pad, grow=0.0):
        w, h = pad.w + 2 * grow, pad.h + 2 * grow
        if pad.shape == "rect":
            d = self.aperture("R", w, h)
        elif pad.shape == "oval" and abs(w - h) > 1e-6:
            d = self.aperture("O", w, h)
        else:
            d = self.aperture("C", w)
        self.select(d)
        self.body.append(f"{self.xy(pad.x, pad.y)}D03*")

    def circle(self, x, y, d):
        self.select(self.aperture("C", d))
        self.body.append(f"{self.xy(x, y)}D03*")

    def line(self, pts, width):
        self.select(self.aperture("C", width))
        self.body.append(f"{self.xy(*pts[0])}D02*")
        self.body += [f"{self.xy(*p)}D01*" for p in pts[1:]]

    def _region(self, ring):
        c = list(ring.coords)
        self.body.append("G36*")
        self.body.append(f"{self.xy(*c[0])}D02*")
        self.body += [f"{self.xy(*p)}D01*" for p in c[1:]]
        self.body.append("G37*")

    def shapes(self, polygons):
        # maiores primeiro: uma ilha dentro do vazado de outra é desenhada depois de o vazado ser apagado
        for q in sorted(polygons, key=lambda g: -Polygon(g.exterior).area):
            self.body.append("%LPD*%")
            self._region(q.exterior)
            if q.interiors:
                self.body.append("%LPC*%")
                for r in q.interiors:
                    self._region(r)
        self.body.append("%LPD*%")

    def write(self, path):
        head = [f"%TF.GenerationSoftware,estacao-meteo,gerar_pcb.py*%", f"%TF.FileFunction,{self.function}*%", "%FSLAX46Y46*%", "%MOMM*%", "%LPD*%", "G01*"]
        aps = []
        for (kind, dims), d in self.ap.items():
            aps.append(f"%ADD{d}{kind},{'X'.join(f'{v:.4f}' for v in dims)}*%")
        path.write_text("\n".join(head + aps + self.body + ["M02*"]) + "\n", encoding="ascii")


def excellon(path, holes):
    sizes = sorted({d for _, _, d in holes})
    out = ["M48", "METRIC,TZ"] + [f"T{i}C{d:.3f}" for i, d in enumerate(sizes, 1)] + ["%", "G90", "G05"]
    for i, d in enumerate(sizes, 1):
        out.append(f"T{i}")
        out += [f"X{x:.3f}Y{y:.3f}" for x, y, e in holes if e == d]
    out += ["T0", "M30"]
    path.write_text("\n".join(out) + "\n", encoding="ascii")


def export(parts, rt, pour, silk):
    OUT.mkdir(exist_ok=True)
    pads = [p for part in parts for p in part.pads]
    files = []

    def save(g, name):
        g.write(OUT / name)
        files.append(OUT / name)

    for layer, name, fn in ((TOP, "F_Cu.gtl", "Copper,L1,Top"), (BOT, "B_Cu.gbl", "Copper,L2,Bot")):
        g = Gerber(fn)
        g.shapes(pour[layer])
        for n, ly, a, b, w in rt.tracks:
            if ly == layer:
                g.line([a, b], w)
        for p in pads:
            if not p.npth and layer in p.layers():
                g.flash(p)
        for n, x, y in rt.vias:
            g.circle(x, y, VIA_D)
        save(g, f"{NAME}-{name}")
    for layer, name, fn in ((TOP, "F_Mask.gts", "Soldermask,Top"), (BOT, "B_Mask.gbs", "Soldermask,Bot")):
        g = Gerber(fn)
        for p in pads:
            if layer in p.layers():
                g.flash(p, 0.05)
        save(g, f"{NAME}-{name}")  # vias cobertas pela máscara
    g = Gerber("Legend,Top")
    g.shapes(silk)
    save(g, f"{NAME}-F_Silkscreen.gto")
    g = Gerber("Profile,NP")
    g.line(list(OUTLINE.exterior.coords), 0.1)
    save(g, f"{NAME}-Edge_Cuts.gm1")

    pth = [(p.x, p.y, p.drill) for p in pads if p.drill and not p.npth] + [(x, y, VIA_DRILL) for _, x, y in rt.vias]
    npth = [(p.x, p.y, p.drill) for p in pads if p.npth]
    for name, holes in ((f"{NAME}-PTH.drl", pth), (f"{NAME}-NPTH.drl", npth)):
        excellon(OUT / name, holes)
        files.append(OUT / name)

    zpath = HERE / f"{NAME}-gerbers.zip"
    with zipfile.ZipFile(zpath, "w", zipfile.ZIP_DEFLATED) as z:
        for f in files:
            info = zipfile.ZipInfo(f.name, date_time=(2026, 1, 1, 0, 0, 0))  # zip igual a cada geração
            info.compress_type = zipfile.ZIP_DEFLATED
            z.writestr(info, f.read_bytes())
    return zpath


def export_bom(parts):
    groups = {}
    for p in parts:
        if p.ref.startswith(("H", "TP")):
            continue
        key = (p.value if p.ref[0] in "RCQU" else p.ref, p.pkg, p.buy, p.dnp)
        groups.setdefault(key, []).append(p)
    with open(HERE / "lista-de-pecas.csv", "w", newline="", encoding="utf-8-sig") as f:
        w = csv.writer(f, delimiter=";")
        w.writerow(["Referências", "Qtde", "Valor", "Montar?", "Encapsulamento", "Função", "Termo de busca para comprar"])
        for (_, pkg, buy, dnp), ps in groups.items():
            w.writerow([" ".join(p.ref for p in ps), len(ps), ps[0].value, "opcional" if dnp else "sim", pkg,
                        " / ".join(dict.fromkeys(p.desc for p in ps)), buy])
        extra = [("U1 (soquete)", 2, "1x8", "sim", "Barra de pinos FÊMEA 1x8, 2,54 mm", "Soquete do SuperMini", "2.54mm female pin header 8P"),
                 ("JP1 JP2 JP3 J2", 4, "jumper", "sim", "Jumper (shunt) 2,54 mm", "Fecha os jumpers (J2 só sem chave)", "2.54mm jumper cap"),
                 ("-", 1, "TP4056", "fora da placa", "Módulo com proteção (DW01)", "Carregador da célula Li-ion; OUT vai no J1", "TP4056 charger module with protection Type-C")]
        w.writerows(extra)


# ------------------------------------------------------------------ prévias
def preview(parts, rt, pour, silk):
    import matplotlib

    matplotlib.use("Agg")
    import matplotlib.pyplot as plt
    from matplotlib.patches import PathPatch
    from matplotlib.path import Path as MPath

    def draw(ax, g, color, z):
        for q in polys(g):
            verts, codes = [], []
            for ring in [q.exterior, *q.interiors]:
                c = list(ring.coords)
                verts += c
                codes += [MPath.MOVETO] + [MPath.LINETO] * (len(c) - 2) + [MPath.CLOSEPOLY]
            ax.add_patch(PathPatch(MPath(verts, codes), facecolor=color, edgecolor="none", zorder=z))

    pads = [p for part in parts for p in part.pads]
    for layer, fname, title in ((TOP, "previa-frente.png", "Frente"), (BOT, "previa-verso.png", "Verso (visto através da placa)")):
        fig, ax = plt.subplots(figsize=(12, 9.2), dpi=150)
        draw(ax, OUTLINE, "#0b5d3b", 0)
        draw(ax, unary_union([g for _, g in copper(parts, rt, layer, pour)]), "#1f8a5a" if layer == TOP else "#3b7ddd", 1)
        for p in pads:
            if layer in p.layers():
                draw(ax, p.geom(), "#d9b44a", 3)
            if p.drill:
                draw(ax, Point(p.x, p.y).buffer(p.drill / 2), "#111111", 4)
        for _, x, y in rt.vias:
            draw(ax, Point(x, y).buffer(VIA_DRILL / 2), "#111111", 4)
        if layer == TOP:
            draw(ax, unary_union(silk), "#f5f5f0", 5)
        ax.set_xlim(-1, W + 1)
        ax.set_ylim(-1, H + 1)
        ax.set_aspect("equal")
        ax.set_title(f"{title} · {W:.0f} × {H:.0f} mm")
        ax.axis("off")
        fig.tight_layout()
        fig.savefig(HERE / fname)
        plt.close(fig)

    # gabarito em escala 1:1 (folha A4, imprimir a 100%): encoste as peças nele antes de mandar fabricar
    mm = 1 / 25.4
    fig = plt.figure(figsize=(210 * mm, 297 * mm))
    ax = fig.add_axes((0, 0, 1, 1))
    ax.set_xlim(-65, 145)
    ax.set_ylim(-197, 100)
    ax.axis("off")
    ax.plot(*OUTLINE.exterior.xy, color="black", lw=0.6)
    for p in pads:
        for ring in polys(p.geom()):
            ax.plot(*ring.exterior.xy, color="black", lw=0.4)
        if p.drill:
            draw(ax, Point(p.x, p.y).buffer(p.drill / 2), "#000000", 2)
    draw(ax, unary_union(silk), "#555555", 1)
    ax.text(40, 75, "Estação meteo · gabarito 1:1 · imprima a 100% (sem ajustar à página)", ha="center", fontsize=9)
    ax.plot([15, 65], [-12, -12], color="black", lw=1)
    for x in (15, 65):
        ax.plot([x, x], [-13.5, -10.5], color="black", lw=1)
    ax.text(40, -17, "esta linha deve medir 50 mm na folha impressa", ha="center", fontsize=9)
    fig.savefig(HERE / "gabarito-1x1.pdf", metadata={"CreationDate": None})
    plt.close(fig)


def main():
    parts, netlist = build()
    print("roteando...")
    rt = route(parts, netlist)
    pour = make_pour(parts, rt)
    errors = check(parts, netlist, rt, pour)
    if errors:
        print("\n".join(errors[:40]))
        sys.exit(f"{len(errors)} problema(s): arquivos não gerados")
    silk = make_silk(parts, rt)
    z = export(parts, rt, pour, silk)
    export_bom(parts)
    preview(parts, rt, pour, silk)
    print(f"ok: {len(rt.tracks)} trechos de trilha, {len(rt.vias)} vias, {len(netlist)} redes conferidas; {z.name}")


if __name__ == "__main__":
    main()
