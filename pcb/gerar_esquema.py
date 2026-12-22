#!/usr/bin/env python3
"""Desenha o esquema elétrico da estação em docs/img/esquema.svg. Uso: python pcb/gerar_esquema.py

O desenho é conferido contra a lista de ligações da placa (gerar_pcb.py): a partir dos fios e
dos rótulos desenhados, o programa descobre quais pinos ficaram ligados e só grava o arquivo se o
resultado for o mesmo da placa (e dos módulos externos esperados). Precisa de numpy e shapely.
"""
from __future__ import annotations

import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import gerar_pcb  # noqa: E402

OUT = Path(__file__).resolve().parent.parent / "docs" / "img" / "esquema.svg"
W, H = 1800, 1330
INK, MUTE, WIRE, SYM, EDGE = "#0f172a", "#64748b", "#15803d", "#7f1d1d", "#94a3b8"
V33, GND_C, BODY = "#d62828", "#1f2933", "#fffbeb"
SANS = "font-family=\"'Helvetica Neue', Arial, sans-serif\""
MONO = "font-family=\"ui-monospace, 'SFMono-Regular', Menlo, Consolas, monospace\""


class Sch:
    def __init__(self, parts):
        self.part = {p.ref: p for p in parts}
        self.bg: list[str] = []
        self.fg: list[str] = []
        self.pins: dict[str, tuple[int, int]] = {}
        self.wires: list[tuple[tuple[int, int], tuple[int, int]]] = []
        self.labels: list[tuple[str, tuple[int, int]]] = []

    # ---- primitivas ----
    def text(self, x, y, s, size=12, fill=INK, anchor="start", weight="400", mono=False):
        fam = MONO if mono else SANS
        self.fg.append(f'<text x="{x}" y="{y}" font-size="{size}" fill="{fill}" text-anchor="{anchor}" font-weight="{weight}" {fam}>{s}</text>')

    def path(self, d, color=SYM, sw=1.8, fill="none", dash=None):
        da = f' stroke-dasharray="{dash}"' if dash else ""
        self.fg.append(f'<path d="{d}" fill="{fill}" stroke="{color}" stroke-width="{sw}" stroke-linejoin="round" stroke-linecap="round"{da}/>')

    def box(self, x, y, w, h, fill=BODY, stroke=SYM, sw=1.6, dash=None, back=False):
        da = f' stroke-dasharray="{dash}"' if dash else ""
        (self.bg if back else self.fg).append(f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="6" fill="{fill}" stroke="{stroke}" stroke-width="{sw}"{da}/>')

    def frame(self, x, y, w, h, title, dash=None, fill="#ffffff"):
        self.box(x, y, w, h, fill=fill, stroke=EDGE, sw=1.2, dash=dash, back=True)
        self.text(x + 12, y + 20, title, 14, INK, weight="700")

    def pin(self, name, x, y, num=None, dx=0, dy=-7):
        assert name not in self.pins, f"pino repetido {name}"
        self.pins[name] = (x, y)
        self.fg.append(f'<circle cx="{x}" cy="{y}" r="3" fill="#fff" stroke="{SYM}" stroke-width="1.5"/>')
        if num is not None:
            self.text(x + dx, y + dy, num, 10, MUTE, "middle", mono=True)

    def wire(self, *pts):
        for a, b in zip(pts, pts[1:]):
            assert a != b and (a[0] == b[0] or a[1] == b[1]), f"fio torto {a} {b}"
            self.wires.append((a, b))

    # ---- rótulos de rede ----
    def gnd(self, x, y):
        self.labels.append(("GND", (x, y)))
        self.path(f"M{x},{y} V{y + 8} M{x - 11},{y + 8} H{x + 11} M{x - 7},{y + 13} H{x + 7} M{x - 3},{y + 18} H{x + 3}", GND_C, 2)

    def v33(self, x, y):
        self.labels.append(("3V3", (x, y)))
        self.path(f"M{x},{y} V{y - 10} M{x - 10},{y - 10} H{x + 10}", V33, 2.2)
        self.text(x, y - 15, "3V3", 11, V33, "middle", "700", True)

    def label(self, net, x, y, side):
        """Bandeira de rede: rótulos com o mesmo nome são o mesmo nó. side: para onde a bandeira aponta."""
        self.labels.append((net, (x, y)))
        w = 14 + 7 * len(net)
        if side == "r":
            d, tx = f"M{x},{y} l8,-9 h{w} v18 h-{w} Z", x + 8 + w / 2
        else:
            d, tx = f"M{x},{y} l-8,-9 h-{w} v18 h{w} Z", x - 8 - w / 2
        self.path(d, "#1d4ed8", 1.4, "#eff6ff")
        self.text(tx, y + 4, net, 11, "#1e3a8a", "middle", "700", True)

    def nc(self, name):
        x, y = self.pins[name]
        self.path(f"M{x - 5},{y - 5} l10,10 M{x + 5},{y - 5} l-10,10", MUTE, 1.6)

    # ---- componentes ----
    def two_pin(self, ref, na, a, nb, b, kind):
        """Resistor ('r') ou capacitor ('c', 'cp') entre os pontos a e b (na vertical ou na horizontal)."""
        p = self.part[ref]
        self.pin(f"{ref}.{na}", *a)
        self.pin(f"{ref}.{nb}", *b)
        (x1, y1), (x2, y2) = a, b
        mx, my = (x1 + x2) // 2, (y1 + y2) // 2
        vert = x1 == x2
        dash = "3 3" if p.dnp else None
        if kind == "r":
            if vert:
                self.path(f"M{x1},{y1} L{mx},{my - 15} M{mx},{my + 15} L{x2},{y2}")
                self.path(f"M{mx - 6},{my - 15} h12 v30 h-12 Z", dash=dash)
            else:
                lo, hi = sorted((x1, x2))
                self.path(f"M{lo},{y1} H{mx - 15} M{mx + 15},{y1} H{hi}")
                self.path(f"M{mx - 15},{my - 6} h30 v12 h-30 Z", dash=dash)
        else:
            if vert:
                lo, hi = sorted((y1, y2))
                self.path(f"M{mx},{lo} V{my - 4} M{mx},{my + 4} V{hi}")
                self.path(f"M{mx - 10},{my - 4} h20 M{mx - 10},{my + 4} h20", sw=2.6)
                if kind == "cp":
                    self.text(mx - 15, my - 7 if y1 < y2 else my + 14, "+", 14, SYM, "middle", "700")
            else:
                lo, hi = sorted((x1, x2))
                self.path(f"M{lo},{my} H{mx - 4} M{mx + 4},{my} H{hi}")
                self.path(f"M{mx - 4},{my - 10} v20 M{mx + 4},{my - 10} v20", sw=2.6)
        value = p.value + (" (opc.)" if p.dnp else "")
        if vert:
            self.text(mx + 15, my - 2, ref, 12, INK, weight="700")
            self.text(mx + 15, my + 12, value, 11, MUTE, mono=True)
        else:
            self.text(mx, my - 12, f"{ref} {value}", 11, INK, "middle", "700")

    def connector(self, ref, title, pins, x, sub=None):
        """Conector/barra: pins = [(número, y, nome)]. O fio chega de um lado e sai do outro no mesmo ponto."""
        ys = [y for _, y, _ in pins]
        self.box(x - 17, min(ys) - 20, 34, max(ys) - min(ys) + 40, fill="#fef3c7")
        self.text(x, min(ys) - 40, ref, 13, INK, "middle", "700")
        self.text(x, min(ys) - 26, title, 11, MUTE, "middle")
        for num, y, name in pins:
            self.pin(f"{ref}.{num}", x, y, f"{num} {name}" if name else str(num), 0, -7)

    def module(self, x, y, w, h, title, pins, side, sub=None):
        """Módulo fora da placa. pins = [(chave, texto, y)] na borda esquerda ('l') ou direita ('r')."""
        self.box(x, y, w, h, fill="#f8fafc", stroke=EDGE)
        self.text(x + w / 2, y + 18, title, 12, INK, "middle", "700")
        if sub:
            self.text(x + w / 2, y + h - 9, sub, 10, MUTE, "middle")
        for key, txt, py in pins:
            px = x if side == "l" else x + w
            self.pin(f"X:{key}", px, py)
            self.text(px + 8 if side == "l" else px - 8, py + 4, txt, 11, INK, "start" if side == "l" else "end", mono=True)

    def mosfet(self, ref, x, y, kind, horizontal=False):
        """MOSFET SOT-23 (1 = G, 2 = S, 3 = D) com o diodo do corpo. Centro em (x, y)."""
        p = self.part[ref]
        if horizontal:  # canal P: D à esquerda, S à direita, G embaixo (proteção de polaridade)
            self.pin(f"{ref}.3", x - 45, y, "3 D", -2, 17)
            self.pin(f"{ref}.2", x + 45, y, "2 S", 2, 17)
            self.pin(f"{ref}.1", x, y + 50, "1 G", 14, 3)
            self.path(f"M{x - 45},{y} H{x - 25} V{y + 16} M{x + 45},{y} H{x + 25} V{y + 16} M{x - 30},{y + 16} h16 m8,0 h12 m8,0 h16")
            self.path(f"M{x - 24},{y + 25} H{x + 24} M{x},{y + 25} V{y + 50}")
            # diodo do corpo: ânodo no dreno, cátodo na fonte
            self.path(f"M{x - 25},{y} V{y - 18} H{x - 8} M{x + 8},{y - 18} H{x + 25} V{y} M{x + 8},{y - 26} v16")
            self.path(f"M{x - 8},{y - 26} L{x + 8},{y - 18} L{x - 8},{y - 10} Z", fill=SYM)
            self.text(x, y - 34, f"{ref} {p.value} (canal P)", 12, INK, "middle", "700")
            return
        top, bot = ((("2", "S"), ("3", "D")) if kind == "p" else (("3", "D"), ("2", "S")))
        self.pin(f"{ref}.{top[0]}", x, y - 45, f"{top[0]} {top[1]}", -18, 8)
        self.pin(f"{ref}.{bot[0]}", x, y + 45, f"{bot[0]} {bot[1]}", -18, 0)
        self.pin(f"{ref}.1", x - 50, y, "1 G", 4, -8)
        self.path(f"M{x},{y - 45} V{y - 22} H{x - 16} M{x},{y + 45} V{y + 22} H{x - 16} M{x - 16},{y - 28} v14 m0,7 v14 m0,7 v14")
        self.path(f"M{x - 25},{y - 24} V{y + 24} M{x - 25},{y} H{x - 50}")
        # o diodo do corpo aponta para cima nos dois casos aqui: P com S em cima, N com D em cima
        self.path(f"M{x},{y - 22} H{x + 18} V{y - 8} M{x + 18},{y + 8} V{y + 22} H{x} M{x + 10},{y - 8} h16")
        self.path(f"M{x + 10},{y + 8} L{x + 18},{y - 8} L{x + 26},{y + 8} Z", fill=SYM)
        self.text(x + 34, y - 4, ref, 13, INK, weight="700")
        self.text(x + 34, y + 11, p.value, 11, MUTE, mono=True)
        self.text(x + 34, y + 25, f"canal {'P' if kind == 'p' else 'N'}", 11, MUTE)

    def testpoint(self, ref, x, y, side="t"):
        self.pin(f"{ref}.1", x, y)
        self.fg.append(f'<circle cx="{x}" cy="{y}" r="7" fill="none" stroke="{SYM}" stroke-width="1.6"/>')
        self.text(x, y - 13 if side == "t" else y + 22, f"{ref} {self.part[ref].value}", 10, MUTE, "middle", mono=True)

    # ---- conectividade ----
    def groups(self):
        """Conjuntos de pinos ligados pelo desenho, e os rótulos de cada um."""
        parent: dict = {}

        def find(a):
            parent.setdefault(a, a)
            while parent[a] != a:
                parent[a] = parent[parent[a]]
                a = parent[a]
            return a

        def union(a, b):
            parent[find(a)] = find(b)

        ends = {p for w in self.wires for p in w}
        marks = set(self.pins.values()) | {p for _, p in self.labels}
        for a, b in self.wires:
            union(a, b)
            for p in ends | marks:
                inside = ((a[0] == b[0] == p[0] and min(a[1], b[1]) < p[1] < max(a[1], b[1])) or
                          (a[1] == b[1] == p[1] and min(a[0], b[0]) < p[0] < max(a[0], b[0])))
                if inside:
                    if p not in ends:
                        raise SystemExit(f"pino ou rótulo no meio de um fio, sem ligação desenhada: {p}")
                    union(a, p)
        first: dict = {}
        for net, p in self.labels:
            find(p)
            if net in first:
                union(p, first[net])
            else:
                first[net] = p
        pins: dict = {}
        names: dict = {}
        for name, p in self.pins.items():
            pins.setdefault(find(p), set()).add(name)
        for net, p in self.labels:
            names.setdefault(find(p), set()).add(net)
        return pins, names

    def dots(self):
        """Ponto de junção onde três ou mais pontas se encontram."""
        count: dict = {}
        ends = {p for w in self.wires for p in w}
        for a, b in self.wires:
            for p in (a, b):
                count[p] = count.get(p, 0) + 1
            for p in ends:
                if ((a[0] == b[0] == p[0] and min(a[1], b[1]) < p[1] < max(a[1], b[1])) or
                        (a[1] == b[1] == p[1] and min(a[0], b[0]) < p[0] < max(a[0], b[0]))):
                    count[p] = count.get(p, 0) + 2
        for p in list(self.pins.values()) + [p for _, p in self.labels]:
            if p in count:
                count[p] += 1
        return [p for p, n in count.items() if n >= 3]

    def svg(self):
        title = "Esquema elétrico da estação meteorológica"
        wires = [f'<path d="M{a[0]},{a[1]} L{b[0]},{b[1]}" stroke="{WIRE}" stroke-width="2" fill="none" stroke-linecap="round"/>' for a, b in self.wires]
        dots = [f'<circle cx="{x}" cy="{y}" r="4.2" fill="{WIRE}"/>' for x, y in self.dots()]
        return "\n".join([
            f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {W} {H}" width="{W}" height="{H}" role="img" aria-label="{title}">',
            f"<title>{title}</title>",
            f'<rect width="{W}" height="{H}" fill="#ffffff"/>',
            *self.bg, *wires, *self.fg, *dots, "</svg>", "",
        ])


def draw(parts) -> Sch:
    s = Sch(parts)
    part = s.part
    s.text(20, 30, "Estação Meteo · esquema elétrico", 22, weight="700")
    s.text(20, 52, "Placa de pcb/ com o ESP32-C3 SuperMini, sensores e alimentação. Rótulos azuis com o mesmo nome estão ligados entre si; ligações só onde há ponto de junção.", 13, MUTE)

    # ===== 1. alimentação =====
    s.frame(15, 68, 1300, 372, "1. Alimentação")
    s.frame(28, 98, 410, 330, "Fora da placa", dash="6 5", fill="#f8fafc")
    s.module(45, 145, 90, 90, "Painel solar", [("SOL.+", "+", 170), ("SOL.-", "−", 210)], "r", "5 a 6 V")
    s.module(200, 130, 140, 200, "TP4056 com proteção", [("TP.IN+", "IN+", 170), ("TP.IN-", "IN−", 210)], "l")
    s.pin("X:TP.OUT+", 340, 170); s.text(332, 174, "OUT+", 11, anchor="end", mono=True)
    s.pin("X:TP.OUT-", 340, 260); s.text(332, 264, "OUT−", 11, anchor="end", mono=True)
    s.pin("X:TP.B+", 230, 330); s.text(230, 318, "B+", 11, anchor="middle", mono=True)
    s.pin("X:TP.B-", 310, 330); s.text(310, 318, "B−", 11, anchor="middle", mono=True)
    s.wire((135, 170), (200, 170))
    s.wire((135, 210), (200, 210))
    s.pin("X:CEL.+", 230, 370)
    s.pin("X:CEL.-", 310, 370)
    s.wire((230, 330), (230, 370))
    s.wire((310, 330), (310, 370))
    s.path("M230,370 H262 M262,356 v28 M278,362 v16 M278,370 H310", sw=2.2)
    s.text(256, 358, "+", 14, SYM, "end", "700")
    s.text(270, 402, "célula Li-ion (1S)", 11, MUTE, "middle")

    s.connector("J1", "bateria", [("1", 170, "+"), ("2", 260, "−")], 480)
    s.wire((340, 170), (480, 170))
    s.wire((340, 260), (480, 260))
    s.wire((480, 260), (480, 300))
    s.gnd(480, 300)

    s.mosfet("Q3", 590, 170, "p", horizontal=True)
    s.wire((480, 170), (545, 170))
    s.wire((590, 220), (590, 240))
    s.gnd(590, 240)
    s.text(590, 285, "protege contra bateria invertida em J1", 10, MUTE, "middle")

    s.pin("J2.1", 690, 170, "1", -4, 18)
    s.pin("J2.2", 740, 170, "2", 4, 18)
    s.path("M690,170 L734,152", sw=2.2)
    s.text(715, 135, "J2 chave", 12, INK, "middle", "700")
    s.wire((635, 170), (690, 170))

    s.wire((740, 170), (880, 170))
    s.testpoint("TP3", 775, 130)
    s.wire((775, 130), (775, 170))
    s.wire((815, 170), (815, 110))
    s.label("VBAT", 815, 110, "r")
    s.two_pin("C1", "1", (800, 220), "2", (800, 270), "c")
    s.wire((800, 170), (800, 220))
    s.wire((800, 270), (800, 285))
    s.gnd(800, 285)

    s.box(880, 140, 100, 110)
    s.text(930, 126, "U2 " + part["U2"].value, 12, INK, "middle", "700")
    s.text(930, 265, "regulador 3,3 V", 10, MUTE, "middle")
    s.pin("U2.1", 880, 170); s.text(888, 174, "1 VIN", 10, mono=True)
    s.pin("U2.3", 880, 220); s.text(888, 224, "3 EN", 10, mono=True)
    s.pin("U2.5", 980, 170); s.text(972, 174, "OUT 5", 10, anchor="end", mono=True)
    s.pin("U2.4", 980, 220); s.text(972, 224, "NC 4", 10, anchor="end", mono=True)
    s.nc("U2.4")
    s.pin("U2.2", 930, 250); s.text(930, 241, "2 GND", 10, anchor="middle", mono=True)
    s.wire((850, 170), (850, 220), (880, 220))
    s.wire((930, 250), (930, 285))
    s.gnd(930, 285)

    s.wire((980, 170), (1070, 170))
    s.two_pin("C2", "1", (1020, 220), "2", (1020, 270), "c")
    s.wire((1020, 170), (1020, 220))
    s.wire((1020, 270), (1020, 285))
    s.gnd(1020, 285)
    s.pin("JP3.1", 1070, 170, "1", 0, 18)
    s.pin("JP3.2", 1110, 170, "2", 0, 18)
    s.path("M1070,170 Q1090,150 1110,170", sw=2.2)
    s.text(1090, 138, "JP3", 12, INK, "middle", "700")
    s.text(1090, 152, "fechado", 10, MUTE, "middle")
    s.wire((1110, 170), (1280, 170))
    s.two_pin("C3", "1", (1140, 220), "2", (1140, 270), "cp")
    s.two_pin("C4", "1", (1220, 220), "2", (1220, 270), "c")
    for x in (1140, 1220):
        s.wire((x, 170), (x, 220))
        s.wire((x, 270), (x, 285))
        s.gnd(x, 285)
    s.testpoint("TP2", 1185, 130)
    s.wire((1185, 130), (1185, 170))
    s.wire((1280, 170), (1280, 135))
    s.v33(1280, 135)
    s.text(690, 345, "A célula carrega pelo módulo TP4056, que fica fora da placa. Nunca ligue o painel direto em J1:", 12, MUTE)
    s.text(690, 363, "o regulador aguenta no máximo 5,5 V. JP3 aberto para usar a USB do SuperMini ou medir a corrente.", 12, MUTE)

    # ===== 2. divisor da bateria =====
    s.frame(1330, 68, 455, 520, "2. Divisor da bateria (ligado só ao medir)")
    s.label("VBAT", 1480, 120, "l")
    s.wire((1480, 120), (1480, 150), (1590, 150), (1590, 195))
    s.mosfet("Q1", 1590, 240, "p")
    s.two_pin("R1", "1", (1480, 165), "2", (1480, 225), "r")
    s.wire((1480, 150), (1480, 165))
    s.wire((1480, 225), (1480, 240), (1540, 240))
    s.mosfet("Q2", 1480, 345, "n")
    s.wire((1480, 240), (1480, 300))
    s.wire((1480, 390), (1480, 405))
    s.gnd(1480, 405)
    s.label("VBAT_EN", 1400, 345, "l")
    s.wire((1400, 345), (1430, 345))
    s.two_pin("R2", "1", (1410, 385), "2", (1410, 445), "r")
    s.wire((1410, 345), (1410, 385))
    s.wire((1410, 445), (1410, 455))
    s.gnd(1410, 455)
    s.two_pin("R3", "2", (1590, 310), "1", (1590, 375), "r")
    s.wire((1590, 285), (1590, 310))
    s.wire((1590, 375), (1590, 420))
    s.two_pin("R4", "2", (1590, 455), "1", (1590, 515), "r")
    s.wire((1590, 420), (1590, 455))
    s.two_pin("C5", "2", (1680, 455), "1", (1680, 515), "c")
    s.wire((1590, 420), (1710, 420), (1740, 420))
    s.wire((1680, 420), (1680, 455))
    s.wire((1590, 515), (1590, 530))
    s.gnd(1590, 530)
    s.wire((1680, 515), (1680, 530))
    s.gnd(1680, 530)
    s.testpoint("TP4", 1710, 420)
    s.wire((1740, 420), (1740, 385))
    s.label("VSENSE", 1740, 385, "l")
    s.text(1345, 570, "VSENSE = metade da bateria (GPIO0). Sem VBAT_EN, o nó fica em 0 V.", 11, MUTE)

    # ===== 3. ESP32-C3 =====
    s.frame(560, 455, 430, 575, "3. ESP32-C3 SuperMini (soquete)")
    s.box(680, 500, 190, 500, fill="#e0f2fe", stroke="#0369a1")
    s.text(775, 525, "U1", 14, INK, "middle", "700")
    s.text(775, 542, "ESP32-C3 SuperMini", 12, INK, "middle")

    def u1(num, txt, y, side):
        x = 680 if side == "l" else 870
        s.pin(f"U1.{num}", x, y)
        s.text(x + 8 if side == "l" else x - 8, y + 4, txt, 11, INK, "start" if side == "l" else "end", mono=True)
        return x

    u1("5V", "5V", 580, "l"); s.nc("U1.5V"); s.text(665, 584, "USB", 10, MUTE, "end")
    u1("3V3", "3V3", 640, "l")
    s.wire((680, 640), (640, 640), (640, 620)); s.v33(640, 620)
    u1("GND", "G (GND)", 700, "l")
    s.wire((680, 700), (640, 700), (640, 715)); s.gnd(640, 715)
    for num, y, net in (("0", 780, "VSENSE"), ("1", 840, "VBAT_EN")):
        u1(num, f"GPIO{num}", y, "l")
        s.wire((680, y), (660, y))
        s.label(net, 660, y, "l")
    u1("2", "GPIO2", 900, "l"); s.nc("U1.2")
    right = (("3", "RAIN"), ("4", "WIND"), ("5", "IO5"), ("6", "SDA"), ("7", "SCL"), ("8", None), ("9", "BOOT"), ("10", "IO10"), ("20", None), ("21", None))
    for i, (num, net) in enumerate(right):
        y = 565 + i * 44
        u1(num, f"GPIO{num}", y, "r")
        if net:
            s.wire((870, y), (895, y))
            s.label(net, 895, y, "r")
        else:
            s.nc(f"U1.{num}")
    s.text(885, 789, "LED da placa", 10, MUTE)

    # ===== 4. anemômetro, pluviômetro e botão =====
    s.frame(15, 455, 530, 860, "4. Anemômetro, pluviômetro e botão de modo")

    def hall(y0, jref, key, title, rp, rs, cap, net_in, net_out):
        s.module(30, y0 + 10, 100, 170, title, [(f"{key}.VCC", "VCC", y0 + 50), (f"{key}.GND", "GND", y0 + 105), (f"{key}.OUT", "OUT", y0 + 160)], "r")
        s.text(80, y0 + 196, "DRV5032 + 100 nF", 10, MUTE, "middle")
        s.connector(jref, "XH 3 vias", [("1", y0 + 50, "3V3"), ("2", y0 + 105, "GND"), ("3", y0 + 160, "OUT")], 195)
        for dy in (50, 105, 160):
            s.wire((130, y0 + dy), (195, y0 + dy))
        s.wire((195, y0 + 50), (235, y0 + 50), (235, y0 + 35)); s.v33(235, y0 + 35)
        s.wire((195, y0 + 105), (235, y0 + 105)); s.gnd(235, y0 + 105)
        s.two_pin(rp, "1", (290, y0 + 70), "2", (290, y0 + 130), "r")
        s.wire((290, y0 + 70), (290, y0 + 55)); s.v33(290, y0 + 55)
        s.wire((290, y0 + 130), (290, y0 + 160))
        s.two_pin(rs, "1", (340, y0 + 160), "2", (400, y0 + 160), "r")
        s.wire((195, y0 + 160), (340, y0 + 160))
        s.wire((400, y0 + 160), (475, y0 + 160))
        s.two_pin(cap, "1", (435, y0 + 190), "2", (435, y0 + 240), "c")
        s.wire((435, y0 + 160), (435, y0 + 190))
        s.wire((435, y0 + 240), (435, y0 + 250)); s.gnd(435, y0 + 250)
        s.label(net_out, 475, y0 + 160, "r")
        s.text(250, y0 + 178, net_in, 10, MUTE, "middle", mono=True)

    hall(525, "J5", "ANEM", "Anemômetro", "R7", "R5", "C6", "WIND_IN", "WIND")
    hall(825, "J6", "RAIN", "Pluviômetro", "R8", "R6", "C7", "RAIN_IN", "RAIN")

    s.connector("J7", "botão (opcional)", [("1", 1180, "IO9"), ("2", 1245, "GND")], 195)
    s.pin("X:BTN.1", 90, 1180)
    s.pin("X:BTN.2", 90, 1245)
    s.wire((90, 1180), (195, 1180))
    s.wire((90, 1245), (195, 1245))
    s.path("M90,1180 V1198 M90,1245 V1227 M90,1198 l-16,24 M70,1212 h-14 M56,1202 v20", sw=2.2)
    s.text(80, 1280, "botão externo", 10, MUTE, "middle")
    s.wire((195, 1180), (300, 1180)); s.label("BOOT", 300, 1180, "r")
    s.wire((195, 1245), (260, 1245)); s.gnd(260, 1245)
    s.testpoint("TP1", 440, 1215)
    s.wire((440, 1215), (440, 1240)); s.gnd(440, 1240)

    # ===== 5. barramento I²C =====
    s.frame(1005, 605, 780, 710, "5. Alimentação dos módulos e barramento I²C (BME280 e biruta)")

    def jumper(ref, x, y, names):
        for i, n in enumerate(("1", "2", "3")):
            s.pin(f"{ref}.{n}", x + i * 60, y, f"{n} {names[i]}", 0, -10)
        s.box(x - 18, y - 30, 156, 44, fill="none", dash="4 3")
        s.path(f"M{x},{y + 6} Q{x + 30},{y + 28} {x + 60},{y + 6}", sw=2.4)
        s.text(x + 60, y - 38, f"{ref} · {part[ref].value}", 12, INK, "middle", "700")
        s.wire((x, y), (x - 45, y), (x - 45, y + 40))
        s.wire((x + 60, y), (x + 60, y + 55))
        s.wire((x + 120, y), (x + 165, y), (x + 165, y + 40))
        return (x - 45, y + 40), (x + 60, y + 55), (x + 165, y + 40)

    a, b, c = jumper("JP1", 1130, 690, ("3V3", "COM", "IO10"))
    s.labels.append(("3V3", a))
    s.path(f"M{a[0] - 10},{a[1]} h20", V33, 2.2); s.text(a[0], a[1] + 16, "3V3", 11, V33, "middle", "700", True)
    s.label("VI2C", b[0], b[1], "r")
    s.label("IO10", c[0], c[1], "r")
    a, b, c = jumper("JP2", 1470, 690, ("VI2C", "COM", "IO5"))
    s.label("VI2C", a[0], a[1], "l")
    s.label("VVANE", b[0], b[1], "r")
    s.label("IO5", c[0], c[1], "r")
    s.text(1035, 775, "Ligação desenhada nos jumpers: posição inicial (1–2). Em 2–3, o firmware liga e desliga a alimentação pelo GPIO.", 11, MUTE)

    for x, ref, net in ((1055, "R9", "SCL"), (1165, "R10", "SDA")):
        s.label("VI2C", x, 830, "r")
        s.two_pin(ref, "2", (x, 870), "1", (x, 935), "r")
        s.wire((x, 830), (x, 870))
        s.wire((x, 935), (x, 965))
        s.label(net, x, 965, "r")

    def i2c(y0, jref, key, title, vcc):
        rows = (("1", "VCC", vcc), ("2", "GND", "GND"), ("3", "SCL", "SCL"), ("4", "SDA", "SDA"))
        ys = [y0 + i * 45 for i in range(4)]
        s.connector(jref, f"{part[jref].value} · XH 4 vias", [(n, y, t) for (n, t, _), y in zip(rows, ys)], 1450)
        extra = [("AS.DIR", "DIR", y0 + 180)] if key == "AS" else []
        s.module(1610, y0 - 40, 140, 195 + (45 if extra else 0), title,
                 [(f"{key}.{t}", t, y) for (_, t, _), y in zip(rows, ys)] + extra, "l")
        for (num, _, net), y in zip(rows, ys):
            s.wire((1450, y), (1610, y))
            if net == "GND":
                s.wire((1450, y), (1370, y)); s.gnd(1370, y)
            else:
                s.wire((1450, y), (1380, y)); s.label(net, 1380, y, "l")

    i2c(860, "J3", "BME", "Módulo BME280", "VI2C")
    i2c(1080, "J4", "AS", "Módulo AS5600", "VVANE")
    s.wire((1610, 1260), (1570, 1260), (1570, 1265)); s.gnd(1570, 1265)
    s.text(1028, 1030, "R9 e R10 (4k7) ficam vazios se os", 11, MUTE)
    s.text(1028, 1046, "módulos já trazem pull-up.", 11, MUTE)
    s.text(1028, 1076, "AS5600: DIR ligado ao GND no próprio", 11, MUTE)
    s.text(1028, 1092, "módulo (ângulo cresce no sentido horário).", 11, MUTE)
    return s


def expected(netlist, parts):
    """Partição esperada dos pinos: as redes da placa, mais os fios dos módulos externos."""
    nets = {k: set(v) for k, v in netlist.items()}
    on_board = {
        "J1.1": "TP.OUT+", "J1.2": "TP.OUT-",
        "J3.1": "BME.VCC", "J3.2": "BME.GND", "J3.3": "BME.SCL", "J3.4": "BME.SDA",
        "J4.1": "AS.VCC", "J4.2": "AS.GND", "J4.3": "AS.SCL", "J4.4": "AS.SDA",
        "J5.1": "ANEM.VCC", "J5.2": "ANEM.GND", "J5.3": "ANEM.OUT",
        "J6.1": "RAIN.VCC", "J6.2": "RAIN.GND", "J6.3": "RAIN.OUT",
        "J7.1": "BTN.1", "J7.2": "BTN.2",
    }
    for pin, ext in on_board.items():
        next(v for v in nets.values() if pin in v).add(f"X:{ext}")
    nets["GND"].add("X:AS.DIR")
    groups = list(nets.values())
    groups += [{"X:SOL.+", "X:TP.IN+"}, {"X:SOL.-", "X:TP.IN-"}, {"X:CEL.+", "X:TP.B+"}, {"X:CEL.-", "X:TP.B-"}]
    wired = {p for v in netlist.values() for p in v}
    every = {f"{p.ref}.{q.num}" for p in parts if not p.ref.startswith("H") for q in p.pads}
    groups += [{p} for p in every - wired]
    return nets, {frozenset(g) for g in groups}


def main():
    parts, netlist = gerar_pcb.build()[:2]
    s = draw(parts)
    pins, names = s.groups()
    nets, want = expected(netlist, parts)
    got = {frozenset(v) for v in pins.values()}
    errors = [f"faltou no desenho: {sorted(g)}" for g in want - got]
    errors += [f"desenhado a mais: {sorted(g)}" for g in got - want]
    for root, labels in names.items():
        members = pins.get(root, set())
        for net, group in nets.items():
            if members & group and labels != {net}:
                errors.append(f"rótulo {sorted(labels)} na rede {net}")
    if errors:
        raise SystemExit("o esquema não confere com a placa:\n  " + "\n  ".join(errors))
    OUT.write_text(s.svg(), encoding="utf-8")
    board = sum(1 for n in s.pins if not n.startswith("X:"))
    print(f"ok {OUT.name}: {board} pinos da placa e {len(s.pins) - board} dos módulos externos conferidos, {len(netlist)} redes")


if __name__ == "__main__":
    main()
