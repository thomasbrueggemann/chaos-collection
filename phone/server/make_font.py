"""Builds web/chaos.woff2, the game's own lettering as a web font. Only needed when src/ui/font_gen.cpp changes:

    uv run --no-project --with fonttools --with skia-pathops --with brotli python phone/server/make_font.py

Reads the strokes out of font_gen.cpp, so the letters are the same as in the game; adds umlauts and a few signs.
"""
import math
import pathlib
import re

import pathops
from fontTools.fontBuilder import FontBuilder
from fontTools.pens.cu2quPen import Cu2QuPen
from fontTools.pens.ttGlyphPen import TTGlyphPen

ROOT = pathlib.Path(__file__).resolve().parents[2]
CAP, THICK, SKEW = 700, 0.175 * 700, 0.10


def arc(cx, cy, rx, ry, a0, a1, n=18):
    return [(cx + rx * math.cos(math.radians(a0 + (a1 - a0) * i / n)),
             cy + ry * math.sin(math.radians(a0 + (a1 - a0) * i / n))) for i in range(n + 1)]


def join(a, b):
    return list(a) + list(b)


def dot(x, y):
    return [(x, y), (x + 0.001, y)]


def glyph_table():
    """font_gen.cpp's G(...) lines happen to be nearly Python."""
    table = {}
    for line in (ROOT / "src/ui/font_gen.cpp").read_text().splitlines():
        found = re.match(r"\s*G\('(\\?.|\\x7f)', ([\d.]+)f?, \{(.*)\}\);", line)
        if not found:
            continue
        name = {"\\'": "'", "\\\\": "\\", "\\x7f": "\x7f"}.get(found[1], found[1])
        body = re.sub(r"(?<=\d)f\b", "", found[3]).replace("{", "(").replace("}", ",)")
        table[name] = (float(found[2]), [list(s) for s in eval("(" + body + ",)")])
    return table


def path_of(width, strokes, scale, code):
    wobble = math.fmod(math.sin(code * 12.9898) * 43758.5453, 1) * 0.05
    cs, sn = math.cos(wobble), math.sin(wobble)
    whole = pathops.Path()
    xs = []
    for stroke in strokes:
        path = pathops.Path()
        pen = path.getPen()
        for i, (x, y) in enumerate(stroke):
            x, y = (x - width / 2) * CAP * scale, (y - 0.5) * CAP * scale
            x, y = x * cs - y * sn, x * sn + y * cs
            x += y * SKEW + width / 2 * CAP * scale
            y += 0.5 * CAP * scale
            xs.append(x)
            (pen.moveTo if i == 0 else pen.lineTo)((x, y))
        pen.endPath()
        path.stroke(THICK, pathops.LineCap.ROUND_CAP, pathops.LineJoin.ROUND_JOIN, 4)
        path.convertConicsToQuads()
        whole = pathops.op(whole, path, pathops.PathOp.UNION)
    whole.simplify(fix_winding=True)
    return whole, max(xs) + THICK / 2 + 0.11 * CAP


def main():
    table = glyph_table()
    assert len(table) > 60, "font_gen.cpp changed its format"

    def dots(base, y=1.24):
        width, strokes = table[base]
        return width, strokes + [dot(width * 0.22, y), dot(width * 0.78, y)]
    table["Ä"], table["Ö"], table["Ü"] = dots("A"), dots("O"), dots("U")
    table["ß"] = (0.5, [join([(0, 0), (0, 0.72)], join(arc(0.23, 0.74, 0.23, 0.26, 175, -40, 16),
                                                     join([(0.2, 0.52)], arc(0.24, 0.27, 0.26, 0.27, 75, -120, 14))))])
    table["–"] = (0.5, [[(0, 0.45), (0.5, 0.45)]])
    table["…"] = (0.5, [dot(0, 0.02), dot(0.25, 0.02), dot(0.5, 0.02)])
    table["’"] = table["'"]
    table["·"] = (0.0, [dot(0, 0.5)])

    glyphs, metrics, cmap = {}, {}, {}

    def add(code, name, width, strokes, scale):
        path, advance = path_of(width, strokes, scale, code)
        pen = TTGlyphPen(None)
        path.draw(Cu2QuPen(pen, 1.0))
        glyphs[name] = pen.glyph()
        metrics[name] = advance

    add(0x7F, ".notdef", *table.pop("\x7f"), 1)
    for char, (width, strokes) in table.items():
        name = f"uni{ord(char):04X}"
        add(ord(char), name, width, strokes, 1)
        cmap[ord(char)] = name
        low = char.lower()
        if low != char and len(low) == 1:
            name = f"uni{ord(low):04X}"
            add(ord(low), name, width, strokes, 0.86)
            cmap[ord(low)] = name
    glyphs["space"], metrics["space"] = TTGlyphPen(None).glyph(), 0.36 * CAP
    cmap[32] = cmap[0xA0] = "space"

    font = FontBuilder(1000, isTTF=True)
    font.setupGlyphOrder(sorted(glyphs, key=lambda n: n != ".notdef"))
    font.setupCharacterMap(cmap)
    font.setupGlyf(glyphs)
    shift = THICK / 2 + 15          # left side bearing, so that the round ends stay inside the box
    for name, glyph in glyphs.items():
        if glyph.numberOfContours > 0:
            glyph.coordinates.translate((shift, 0))
            glyph.recalcBounds(font.font["glyf"])
    font.setupHorizontalMetrics({n: (round(a + (shift if glyphs[n].numberOfContours > 0 else 0) * 0.8),
                                     getattr(glyphs[n], "xMin", 0)) for n, a in metrics.items()})
    font.setupHorizontalHeader(ascent=960, descent=-200)
    font.setupNameTable({"familyName": "Chaos Collection", "styleName": "Regular"})
    font.setupOS2(sTypoAscender=960, sTypoDescender=-200, usWinAscent=1050, usWinDescent=250, sCapHeight=CAP)
    font.setupPost()
    font.font.flavor = "woff2"
    target = ROOT / "phone/web/chaos.woff2"
    font.save(target)
    print(target, target.stat().st_size, "bytes,", len(cmap), "characters")


main()
