"""Gera a fonte 5x8 (Latin-1) da EPD_Graphics.

Cada glifo tem 5 colunas; bit 0 = linha de cima, bit 7 = linha 7 (descendente).
ASCII 0x20-0x7E vem da fonte classica; os acentuados sao compostos:
minusculas (linhas 2-6) e maiusculas reduzidas (linhas 2-6) + acento nas linhas 0-1.
"""
import re, sys

SRC = sys.argv[1]
OUT = sys.argv[2]

src = open(SRC, encoding="utf-8", errors="replace").read()
body = src[src.index("font5x7[][5]"):src.index("};", src.index("font5x7[][5]"))]
rows = re.findall(r"\{\s*(0x[0-9A-Fa-f]{2}),\s*(0x[0-9A-Fa-f]{2}),\s*(0x[0-9A-Fa-f]{2}),\s*(0x[0-9A-Fa-f]{2}),\s*(0x[0-9A-Fa-f]{2})\s*\}", body)
base = [[int(v, 16) for v in r] for r in rows[:91]]  # 0x20..0x7A
assert len(base) == 91

glyph = {}
for i, g in enumerate(base):
    glyph[0x20 + i] = g


def from_rows(lines, top=0):
    cols = [0] * 5
    for r, line in enumerate(lines):
        for c, ch in enumerate(line.ljust(5, ".")):
            if ch == "#":
                cols[c] |= 1 << (top + r)
    return cols


def merge(a, b):
    return [x | y for x, y in zip(a, b)]


# Caracteres ASCII que estavam vazios ou faltando
fix = {
    "[": ["###", "#", "#", "#", "#", "#", "###"],
    "\\": ["#", "#", ".#", "..#", "...#", "....#", "....#"],
    "]": ["###", "..#", "..#", "..#", "..#", "..#", "###"],
    "^": ["..#", ".#.#", "#...#"],
    "_": ["", "", "", "", "", "", "", "#####"],
    "`": [".#", "..#"],
    "{": ["..##", ".#", ".#", "#", ".#", ".#", "..##"],
    "|": ["..#"] * 7,
    "}": ["##", "..#", "..#", "...#", "..#", "..#", "##"],
    "~": ["", "", ".#..#", "#.##", "", "", ""],
}
fix["["] = ["###.", "#...", "#...", "#...", "#...", "#...", "###."]
fix["]"] = [".###", "...#", "...#", "...#", "...#", "...#", ".###"]
fix["\\"] = ["#....", "#....", ".#...", "..#..", "...#.", "....#", "....#"]
fix["~"] = ["", "", "", ".#...", "#.#.#", "...#.", ""]
for ch, lines in fix.items():
    glyph[ord(ch)] = from_rows(lines)

# Minusculas que faltavam na tabela original (nao havia nenhuma depois de 'z')
# Acentos (linhas 0-1)
ACC = {
    "acute": ["...#", "..#"],
    "grave": [".#", "..#"],
    "circ": ["..#", ".#.#"],
    "tilde": [".#.#", "#.#"],
    "diaer": ["", ".#.#"],
    "ring": ["..#", ".#.#"],  # nao usado
}
ACC["tilde"] = [".##.#", "#..#."]
ACC["diaer"] = [".#.#.", ""]

# Maiusculas reduzidas (5 linhas, linhas 2-6)
CAP5 = {
    "A": [".###.", "#...#", "#####", "#...#", "#...#"],
    "E": ["#####", "#....", "####.", "#....", "#####"],
    "I": [".###.", "..#..", "..#..", "..#..", ".###."],
    "O": [".###.", "#...#", "#...#", "#...#", ".###."],
    "U": ["#...#", "#...#", "#...#", "#...#", ".###."],
    "N": ["#...#", "##..#", "#.#.#", "#..##", "#...#"],
    "Y": ["#...#", ".#.#.", "..#..", "..#..", "..#.."],
}
dotless_i = [0x00, 0x44, 0x7C, 0x40, 0x00]


def low(ch):
    return dotless_i if ch == "i" else glyph[ord(ch)]


def cap(ch):
    return from_rows(CAP5[ch], top=2)


def acc(name):
    return from_rows(ACC[name], top=0)


latin = {
    0xC0: ("A", "grave"), 0xC1: ("A", "acute"), 0xC2: ("A", "circ"), 0xC3: ("A", "tilde"), 0xC4: ("A", "diaer"),
    0xC8: ("E", "grave"), 0xC9: ("E", "acute"), 0xCA: ("E", "circ"), 0xCB: ("E", "diaer"),
    0xCC: ("I", "grave"), 0xCD: ("I", "acute"), 0xCE: ("I", "circ"), 0xCF: ("I", "diaer"),
    0xD1: ("N", "tilde"),
    0xD2: ("O", "grave"), 0xD3: ("O", "acute"), 0xD4: ("O", "circ"), 0xD5: ("O", "tilde"), 0xD6: ("O", "diaer"),
    0xD9: ("U", "grave"), 0xDA: ("U", "acute"), 0xDB: ("U", "circ"), 0xDC: ("U", "diaer"),
    0xDD: ("Y", "acute"),
}
for cp, (b, a) in latin.items():
    glyph[cp] = merge(cap(b), acc(a))
    lc = b.lower()
    glyph[cp + 0x20] = merge(low(lc), acc(a))

# Cedilha (linha 7)
ced = from_rows([".##.."], top=7)
glyph[0xC7] = merge(glyph[ord("C")], ced)
glyph[0xE7] = merge(glyph[ord("c")], ced)
glyph[0xFF] = merge(glyph[ord("y")], acc("diaer"))
glyph[0xC5] = glyph[ord("A")]
glyph[0xE5] = glyph[ord("a")]

# Simbolos
glyph[0xA0] = glyph[0x20]
glyph[0xB0] = from_rows([".##.", "#..#", ".##."])               # °
glyph[0xBA] = from_rows([".##.", "#..#", ".##.", "", "####"])   # º
glyph[0xAA] = from_rows([".##.", "#.##", ".#.#", "", "####"])   # ª
glyph[0xD7] = from_rows(["", "#...#", ".#.#.", "..#..", ".#.#.", "#...#"])  # ×
glyph[0xF7] = from_rows(["", "..#..", "", "#####", "", "..#.."])         # ÷
glyph[0xB7] = from_rows(["", "", "", "..#.."])                          # ·
glyph[0xAB] = from_rows(["", "..#.#", ".#.#.", "#.#..", ".#.#.", "..#.#"])  # «
glyph[0xBB] = from_rows(["", "#.#..", ".#.#.", "..#.#", ".#.#.", "#.#.."])  # »
glyph[0xA7] = from_rows([".###", "#...", ".##.", "#..#", ".##.", "...#", "###."])  # §
glyph[0xA9] = from_rows([".###.", "#...#", "#.#.#", "##..#", "#.#.#", "#...#", ".###."])  # ©
glyph[0xA1] = from_rows(["..#..", "", "..#..", "..#..", "..#..", "..#..", "..#.."])  # ¡
glyph[0xBF] = from_rows(["..#..", "", "..#..", "...#.", "....#", "#...#", ".###."])  # ¿ (aprox)
glyph[0xBF] = from_rows(["..#..", "", "..#..", ".#...", "#....", "#...#", ".###."])

QMARK = glyph[ord("?")]


def render(cps):
    out = []
    for r in range(8):
        line = ""
        for cp in cps:
            g = glyph.get(cp, QMARK)
            line += "".join("#" if g[c] >> r & 1 else "." for c in range(5)) + " "
        out.append(line)
    return "\n".join(out)


if "--show" in sys.argv:
    for s in ["AÁÀÂÃÄ aáàâãä", "EÉÊ eéê IÍ iíî", "OÓÔÕÖ oóôõö", "UÚÜ uúü Çç Ññ", "[\\]^_`{|}~", "°ºª×÷§©¡¿«»",
              "MARÇO Paixão", "Proclamação"]:
        print(s)
        print(render([ord(c) for c in s]))
        print()

lines = []
lines.append("// Gerado por genfont.py: fonte 5x8, colunas, bit0 = linha de cima.")
lines.append("// Indices: 0x20-0x7E (ASCII) e 0xA0-0xFF (Latin-1). Ausentes = '?'.")
lines.append("#pragma once")
lines.append("#include <stdint.h>")
lines.append("")
lines.append("static const uint8_t EPD_FONT5X8[][5] = {")
for cp in list(range(0x20, 0x7F)) + list(range(0xA0, 0x100)):
    g = glyph.get(cp, QMARK)
    name = chr(cp) if cp != 0x5C else "backslash"
    if cp == 0xA0:
        name = "nbsp"
    lines.append("  {%s}, // 0x%02X %s" % (", ".join("0x%02X" % v for v in g), cp, name))
lines.append("};")
open(OUT, "w", encoding="utf-8", newline="\n").write("\n".join(lines) + "\n")
print("ok", OUT)
