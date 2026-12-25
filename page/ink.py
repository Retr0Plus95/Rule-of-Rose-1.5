"""The storybook's look: its colours for day and night, its letters, roses and shadows. Everything is drawn here, nothing is traced."""

from __future__ import annotations

import math
from pathlib import Path

import hand
import letters
from hand import ROUND, Hand, flat, grain, move, n, nib, own_words, paper, slate, smooth

ROOT = Path(__file__).resolve().parent.parent
PICTURES = ROOT / "pictures"
FONT = letters.Font(ROOT / "fonts/PatrickHand-Regular.ttf")

LIGHT = dict(page="#f3e8cd", edge="#d8c49a", ink="#33241a", soft="#7a6549", red="#9b2c2c", red2="#7d1f22", red3="#b9504a", green="#59683c", cover="#5a1f22", cover2="#431518",
             sky1="#e9d3a4", sky2="#c98d5e", sun="#f7ebc8", far="#a97a56", mid="#6b4736", near="#2a1c17", lamp="#ffe6a0", window="#f6d98b", dark=False, gutter="#6b4a2a")
DARK = dict(page="#2c241d", edge="#4a3d2f", ink="#eadfc6", soft="#b29e7e", red="#c4504b", red2="#8f2f30", red3="#dc7a70", green="#8a9a62", cover="#4a1a1d", cover2="#2f1012",
            sky1="#2b3a57", sky2="#111827", sun="#efe6c9", far="#22304a", mid="#141c2d", near="#07090f", lamp="#ffdf8f", window="#f3c866", dark=True, gutter="#000000")


MODES = (("light", LIGHT), ("dark", DARK))


def text(words, x, y, size, fill, seed=0, more="", **how):
    h = Hand(seed or len(words) + int(y))
    return f'<g fill="{fill}"{" " + more if more else ""}>{FONT.set(words, x, y, size, sway=lambda i: h.r.uniform(-.012, .012) * size, **how)}</g>'


def picture(wide, high, body, title, defs=""):
    return hand.picture(wide, high, body, title, FONT.shapes(body) + defs)


def lines(words, x, y, size, room, fill, high=1.25, **how):
    """Wrapped words. Returns (svg, y of the next line)."""
    out = []
    for line in FONT.wrap(words, size, room):
        out.append(text(line, x, y, size, fill, **how))
        y += size * high
    return "".join(out), y


def stroke(d, colour, wide, more=""):
    return f'<path d="{d}" fill="none" stroke="{colour}" stroke-width="{n(wide)}" stroke-linecap="round" stroke-linejoin="round" {more}/>'


def fill(d, colour, more=""):
    return f'<path d="{d}" fill="{colour}" {more}/>'


# ---- figures, drawn as shadows ----
# A girl of about 60 high with a lantern, her feet at 0,0. A dog of about 34 high, his paws at 0,0. Both look to the right.
GIRL = ("M-4 -46 C-10 -46 -12 -52 -11 -57 C-10 -64 -3 -66 2 -64 C8 -62 9 -56 8 -51 C7 -47 4 -45 1 -45 Z"            # head and hair
        "M-4 -46 C-7 -42 -8 -36 -8 -30 C-12 -24 -14 -18 -15 -14 C-7 -11 6 -11 13 -14 C11 -22 8 -28 6 -31 C6 -37 5 -42 2 -45 Z"   # coat
        "M-7 -13 L-8 -2 L-11 0 L-3 0 L-3 -13 Z M3 -13 L5 -2 L4 0 L11 0 L9 -2 L8 -13 Z"                             # legs
        "M3 -42 L16 -35 L18 -36 L18 -33 L15 -32 L2 -37 Z M-6 -42 L-12 -30 L-10 -28 L-4 -36 Z")                      # arms
DOG = ("M-20 -20 C-26 -23 -31 -28 -32 -33 C-28 -31 -24 -26 -18 -25 C-8 -27 2 -27 9 -26 C12 -32 16 -36 21 -36 C26 -35 29 -31 35 -29 C35 -26 31 -25 26 -25"
       " C22 -22 20 -18 18 -15 L18 -2 L21 0 L14 0 L13 -12 L10 -13 L9 0 L4 0 L6 -12 C0 -12 -8 -12 -12 -13 L-15 -7 L-13 0 L-19 0 L-20 -8 L-19 -13 L-22 0 L-27 0 L-25 -10 C-24 -14 -23 -17 -20 -20 Z")
EAR = "M17 -35 C13 -33 13 -27 15 -24 C18 -26 20 -30 20 -34 Z"


def place(d, x, y, size=1, flip=False):
    return "".join("M" + "L".join(f"{n(a)} {n(b)}" for a, b in move(p, x, y, size, flip=flip)) + "Z" for p in flat(d, 2))


def rose(h, x, y, size, c, bud=1.0):
    tones = [c["red2"], c["red"], c["red"], c["red3"]]
    out = [f'<path d="{d}" fill="{tones[ring]}" stroke="{c["near"]}" stroke-width="{n(max(.6, size * .035))}"/>' for d, ring in h.petals(x, y, size, bud)]
    return "".join(out) + stroke(h.heart(x, y, size * min(1, bud + .1)), c["near"], max(.6, size * .045))


def vine(h, d, c, wide=4, leaves=(), roses=(), step=7):
    way = h.shake(flat(d, step)[0], 1.5, 4)
    out = [fill(h.brush(way, wide, .35, both=False), c["ink"] if not c["dark"] else "#8b7a58"), fill(h.thorns(way, wide * 1.7, 5), c["ink"] if not c["dark"] else "#8b7a58")]
    for t, turn, size in leaves:
        x, y = way[int(t * (len(way) - 1))]
        a, b = h.leaf(x, y, size, turn)
        out += [f'<path d="{a}" fill="{c["green"]}" stroke="{c["near"]}" stroke-width=".9"/>', stroke(b, c["near"], .7)]
    for t, size, bud in roses:
        x, y = way[int(t * (len(way) - 1))]
        out.append(rose(h, x, y, size, c, bud))
    return "".join(out)


def defs(c):
    return (paper("paper", 5, .02 if c["dark"] else .045, .05 if c["dark"] else .075, c["dark"]) + grain("ink", .8, .30, .42, 1.2)
            + f'<linearGradient id="sky" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="{c["sky2"]}"/><stop offset=".75" stop-color="{c["sky1"]}"/></linearGradient>'
            f'<linearGradient id="left" x1="0" x2="1"><stop offset=".80" stop-color="{c["gutter"]}" stop-opacity="0"/><stop offset="1" stop-color="{c["gutter"]}" stop-opacity=".45"/></linearGradient>'
            f'<linearGradient id="right" x1="0" x2="1"><stop offset="0" stop-color="{c["gutter"]}" stop-opacity=".40"/><stop offset=".16" stop-color="{c["gutter"]}" stop-opacity="0"/></linearGradient>')


def flourish(h, x, y, wide, c, size=10, words=""):
    """An ornament: a small rose, or words, with a stem to both sides."""
    out, free = [], 46 if words else size
    for s in (-1, 1):
        way = flat(f"M{x + s * free} {y} C{x + s * wide * .18} {y - size * .9} {x + s * wide * .3} {y + size * .9} {x + s * wide / 2} {y}", 5)[0]
        out.append(fill(h.brush(way, 2.6, .3, both=False), c["soft"]))
        for t, turn in ((.28, -.7), (.5, .7), (.72, -.6)):
            px, py = way[int(t * (len(way) - 1))]
            a, _ = h.leaf(px, py, size * 1.25, turn if s > 0 else math.pi - turn)
            out.append(fill(a, c["green"]))
    if words:
        return "".join(out) + fill(nib(own_words(words, x, y + 20, .27, ROUND, 18, True), 7.5), c["red"])
    return "".join(out) + rose(h, x, y, size, c)


def sheet(c, wide, high, spine=True):
    """One page of the book, with the pages below it."""
    out = [fill(f"M4 10Q4 4 12 4L{wide - 10} 4Q{wide - 3} 4 {wide - 3} 12L{wide - 3} {high - 10}Q{wide - 3} {high - 3} {wide - 10} {high - 3}L12 {high - 3}Q4 {high - 3} 4 {high - 10}Z", c["cover"], f'stroke="{c["cover2"]}" stroke-width="2"')]
    for i in range(3, 0, -1):
        out.append(f'<rect x="10" y="10" width="{n(wide - 21 + i * 1.8)}" height="{n(high - 24 + i * 2.2)}" fill="{c["edge"]}" stroke="{c["cover2"]}" stroke-opacity=".35" stroke-width=".8"/>')
    out.append(f'<rect x="10" y="10" width="{wide - 21}" height="{high - 24}" fill="{c["page"]}" filter="url(#paper)"/>')
    if spine:
        out.append(f'<rect x="10" y="10" width="{wide - 21}" height="{high - 24}" fill="url(#right)"/>')
    return "".join(out)


def save(name: str, light: str, dark: str) -> None:
    """Both pictures, and only when they changed: so a commit shows what is really new."""
    for mode, svg in (("light", light), ("dark", dark)):
        file = PICTURES / f"{name}-{mode}.svg"
        file.parent.mkdir(parents=True, exist_ok=True)
        if not file.is_file() or file.read_text(encoding="utf-8") != svg:
            file.write_text(svg, encoding="utf-8")
