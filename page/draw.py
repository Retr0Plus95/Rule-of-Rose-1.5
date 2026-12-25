#!/usr/bin/env python3
"""Draws the pictures of the front page that stay as they are: the title, three plates, the divider, the icon and the preview for links.

    python3 page/draw.py
"""

from __future__ import annotations

import re
import shutil
import subprocess

from hand import ROUND, Hand, nib, own_words
from ink import *


def house(x, y, s, c, lit=(1, 4, 6, 9)):
    """An old house on a hill, only its shadow, and some windows with light."""
    d = ("M-92 0 L-92 -58 L-98 -58 L-70 -92 L-42 -58 L-42 -70 L-30 -70 L-30 -96 L-36 -96 L0 -142 L36 -96 L30 -96 L30 -70 L56 -70 L56 -112 L50 -112 L72 -160 L94 -112 L88 -112 L88 0 Z"
         "M-58 -78 L-58 -108 L-48 -108 L-48 -66 Z M14 -118 L14 -148 L24 -148 L24 -104 Z M71 -158 L71 -172 L73 -172 L73 -158 Z")
    out = [fill(place(d, x, y, s), c["near"])]
    spots = [(-80, -44), (-62, -44), (-24, -84), (-6, -112), (-24, -54), (0, -54), (18, -54), (66, -96), (66, -66), (66, -36), (-80, -20), (-24, -24)]
    for i, (wx, wy) in enumerate(spots):
        w, hh = 9 * s, 14 * s
        px, py = x + wx * s, y + wy * s
        shape = f"M{n(px)} {n(py + hh)}L{n(px)} {n(py + 3 * s)}Q{n(px + w / 2)} {n(py - 2 * s)} {n(px + w)} {n(py + 3 * s)}L{n(px + w)} {n(py + hh)}Z"
        out.append(fill(shape, c["window"] if i in lit else c["mid"]))
        if i in lit:
            out.append(stroke(f"M{n(px + w / 2)} {n(py)}L{n(px + w / 2)} {n(py + hh)}M{n(px)} {n(py + 7 * s)}L{n(px + w)} {n(py + 7 * s)}", c["near"], 1.1 * s))
    return "".join(out)


def scene(h, x0, y0, wide, high, c, name="sky"):
    """The picture in the book: a girl and a dog on the way up to a house."""
    x1, y1 = x0 + wide, y0 + high
    u = wide / 330
    X = lambda v: x0 + v * u
    Y = lambda v: y1 - v * u
    out = [f'<rect x="{x0}" y="{y0}" width="{wide}" height="{high}" fill="url(#{name})"/>']
    out.append(f'<circle cx="{n(X(118))}" cy="{n(Y(218))}" r="{n(46 * u)}" fill="{c["sun"]}" opacity=".95"/><circle cx="{n(X(118))}" cy="{n(Y(218))}" r="{n(66 * u)}" fill="{c["sun"]}" opacity=".13"/>')
    for cx, cy, w in ((60, 246, 80), (190, 196, 96), (250, 262, 70)):
        out.append(fill(h.shape(f"M{X(cx - w)} {Y(cy)} C{X(cx - w / 2)} {Y(cy + 12)} {X(cx + w / 2)} {Y(cy + 10)} {X(cx + w)} {Y(cy)} C{X(cx + w / 2)} {Y(cy - 5)} {X(cx - w / 2)} {Y(cy - 5)} {X(cx - w)} {Y(cy)}", 1.5), c["sun"], 'opacity=".22"'))
    out.append(fill(f"M{x0} {n(Y(118))}C{n(X(80))} {n(Y(150))} {n(X(140))} {n(Y(108))} {n(X(200))} {n(Y(126))}C{n(X(260))} {n(Y(146))} {n(X(300))} {n(Y(120))} {x1} {n(Y(136))}L{x1} {y1}L{x0} {y1}Z", c["far"]))
    out.append(fill(h.tree(X(34), Y(92), 150 * u, .06, 6), c["mid"]))
    out.append(fill(f"M{x0} {n(Y(84))}C{n(X(70))} {n(Y(98))} {n(X(150))} {n(Y(96))} {n(X(226))} {n(Y(128))}C{n(X(270))} {n(Y(140))} {n(X(310))} {n(Y(132))} {x1} {n(Y(126))}L{x1} {y1}L{x0} {y1}Z", c["mid"]))
    out.append(house(X(244), Y(126), .82 * u, c))
    out.append(fill(h.tree(X(318), Y(118), 175 * u, -.1, 6), c["near"]))
    # the hill in front, with the way up
    out.append(fill(f"M{x0} {n(Y(62))}C{n(X(60))} {n(Y(76))} {n(X(120))} {n(Y(60))} {n(X(180))} {n(Y(72))}C{n(X(240))} {n(Y(84))} {n(X(290))} {n(Y(110))} {x1} {n(Y(112))}L{x1} {y1}L{x0} {y1}Z", c["near"]))
    gx, gy = X(112), Y(62)
    out.append(f'<circle cx="{n(gx + 17 * u * 1.05)}" cy="{n(gy - 30 * u)}" r="{n(26 * u)}" fill="{c["lamp"]}" opacity=".28"/><circle cx="{n(gx + 17 * u * 1.05)}" cy="{n(gy - 30 * u)}" r="{n(13 * u)}" fill="{c["lamp"]}" opacity=".45"/>')
    out.append(fill(place(GIRL, gx, gy, 1.02 * u), c["near"]) + fill(place(DOG, X(60), Y(65), .95 * u), c["near"]) + fill(place(EAR, X(60), Y(65), .95 * u), c["mid"]))
    out.append(f'<rect x="{n(gx + 14.5 * u)}" y="{n(gy - 34 * u)}" width="{n(7 * u)}" height="{n(9 * u)}" rx="1.5" fill="{c["lamp"]}" stroke="{c["near"]}" stroke-width="{n(1.4 * u)}"/>')
    # a hedge of roses at the bottom
    for i in range(9):
        a = X(-8 + i * 42)
        way = h.shake(flat(f"M{a} {Y(-6)} C{a + 20 * u} {Y(40 + h.r.uniform(-8, 14))} {a + 46 * u} {Y(44)} {a + 66 * u} {Y(-4)}", 6)[0], 2, 3)
        out.append(fill(h.brush(way, 4 * u, .5), "#40342b" if c["dark"] else "#120b09") + fill(h.thorns(way, 6 * u, 3), "#40342b" if c["dark"] else "#120b09"))
    for i in range(8):
        out.append(rose(h, X(18 + i * 43 + h.r.uniform(-8, 8)), Y(16 + h.r.uniform(-6, 14)), h.r.uniform(8, 13) * u, c, h.r.choice([1, 1, .8])))
    return "".join(out)


def title(c, x, y, size):
    """"Rule of Rose" in round hand, in three lines round the middle x."""
    out = [fill(nib(own_words("Rule", x, y, size, ROUND, 22, True), 21 * size), c["ink"])]
    out.append(fill(nib(own_words("of", x, y + 92 * size, size * .52, ROUND, 18, True), 12 * size), c["soft"]))
    out.append(fill(nib(own_words("Rose", x, y + 236 * size, size, ROUND, 22, True), 21 * size), c["ink"]))
    return "".join(out)


def book(c, wide, high):
    """An open book seen from above: cover, a stack of pages, two pages."""
    m, top, bot, r = wide / 2, 34, high - 34, wide - 20
    l = 20
    out = [fill(f"M{l - 12} {top - 4}Q{l - 12} {top - 14} {l} {top - 14}L{m - 16} {top - 8}L{m + 16} {top - 8}L{r} {top - 14}Q{r + 12} {top - 14} {r + 12} {top - 4}L{r + 12} {bot + 8}Q{r + 12} {bot + 18} {r} {bot + 18}L{m + 16} {bot + 24}L{m - 16} {bot + 24}L{l} {bot + 18}Q{l - 12} {bot + 18} {l - 12} {bot + 8}Z", c["cover"], f'stroke="{c["cover2"]}" stroke-width="2.5"')]
    for i in range(4, 0, -1):
        a, b = i * 2.2, i * 2.4
        out.append(f'<path d="M{m} {n(top + 12 + b)}C{n(m - 120)} {n(top - 16 + b)} {n(l + 110)} {n(top - 6 + b)} {n(l + 6 - a)} {n(top + b)}L{n(l + 6 - a)} {n(bot + b)}C{n(l + 110)} {n(bot - 8 + b)} {n(m - 120)} {n(bot - 14 + b)} {m} {n(bot + 14 + b)}C{n(m + 120)} {n(bot - 14 + b)} {n(r - 110)} {n(bot - 8 + b)} {n(r - 6 + a)} {n(bot + b)}L{n(r - 6 + a)} {n(top + b)}C{n(r - 110)} {n(top - 6 + b)} {n(m + 120)} {n(top - 16 + b)} {m} {n(top + 12 + b)}Z" fill="{c["edge"]}" stroke="{c["cover2"]}" stroke-opacity=".35" stroke-width=".8"/>')
    lp = f"M{m} {top + 12}C{m - 120} {top - 16} {l + 110} {top - 6} {l + 6} {top}L{l + 6} {bot}C{l + 110} {bot - 8} {m - 120} {bot - 14} {m} {bot + 14}Z"
    rp = f"M{m} {top + 12}C{m + 120} {top - 16} {r - 110} {top - 6} {r - 6} {top}L{r - 6} {bot}C{r - 110} {bot - 8} {m + 120} {bot - 14} {m} {bot + 14}Z"
    out += [f'<path d="{lp}{rp}" fill="{c["page"]}" filter="url(#paper)"/>', fill(lp, "url(#left)"), fill(rp, "url(#right)"), stroke(f"M{m} {top + 12}L{m} {bot + 14}", c["gutter"], 1.4, 'opacity=".5"')]
    return "".join(out)


def arch(x, y, w, hh, r=90):
    return f"M{x} {y + r} Q{x} {y} {x + w / 2} {y} Q{x + w} {y} {x + w} {y + r} L{x + w} {y + hh} L{x} {y + hh} L{x} {y + r}"


def framed(h, x, y, w, hh, c, inside, name, r=90):
    return (f'<clipPath id="{name}"><path d="{arch(x, y, w, hh, r)}Z"/></clipPath><g clip-path="url(#{name})">{inside}</g>'
            + stroke(h.line(arch(x, y, w, hh, r), .6), c["ink"], 2.4) + stroke(h.line(arch(x - 6, y - 6, w + 12, hh + 12, r + 4), .6), c["soft"], 1))


def banner(c):
    h, wide, high = Hand(11), 830, 470
    out = [book(c, wide, high), framed(h, 52, 62, 326, 340, c, scene(h, 52, 62, 326, 340, c), "plate")]
    cx = 600
    out.append(title(c, cx, 160, .62))
    out.append(flourish(h, cx, 348, 290, c, 11, "1.5"))
    out.append(text("a fan mod of the game from 2006", cx, 396, 22, c["ink"], middle=True))
    out.append(vine(h, "M806 452 C770 400 822 330 790 262 C770 210 822 150 786 92 C776 66 760 44 726 40", c, 5,
                    [(.16, 2.6, 26), (.3, -.5, 28), (.44, 2.9, 24), (.6, .2, 24), (.72, 2.7, 24), (.86, -2.2, 22)], [(.24, 17, 1), (.52, 14, 1), (.80, 12, .8), (1, 15, 1)]))
    return picture(wide, high, "".join(out), "Rule of Rose 1.5, a fan mod of the game from 2006", defs(c))


def banner_phone(c):
    h, wide, high = Hand(11), 390, 640
    out = [sheet(c, wide, high), title(c, 200, 124, .55), flourish(h, 200, 294, 250, c, 11, "1.5"), text("a fan mod of the game from 2006", 200, 336, 22, c["ink"], middle=True),
           framed(h, 44, 360, 300, 242, c, scene(h, 44, 360, 300, 242, c), "plate", 70)]
    out.append(vine(h, "M374 636 C348 560 386 500 366 420 C352 350 384 260 364 180 C356 130 372 70 340 30", c, 4,
                    [(.2, 2.6, 22), (.42, 2.9, 22), (.6, .2, 18), (.78, 2.7, 22)], [(.3, 13, 1), (.68, 11, .8), (1, 14, 1)]))
    return picture(wide, high, "".join(out), "Rule of Rose 1.5, a fan mod of the game from 2006", defs(c))


# ---- the plates ----

RUN = ("M2 -46 C-5 -46 -8 -52 -7 -58 C-5 -65 3 -67 8 -64 C14 -62 15 -56 13 -51 C12 -47 9 -45 6 -45 Z M-6 -58 C-14 -58 -18 -54 -22 -50 C-16 -50 -10 -48 -5 -49 Z"
       "M1 -47 C-5 -42 -9 -36 -11 -30 C-18 -28 -22 -24 -26 -19 C-14 -12 0 -12 9 -17 C8 -22 7 -27 6 -31 C8 -37 9 -42 7 -45 Z"
       "M2 -16 L13 -10 L8 1 L13 4 L16 2 L21 -11 L9 -20 Z M-14 -18 L-22 -9 L-35 -12 L-39 -8 L-37 -5 L-21 -2 L-6 -14 Z"
       "M4 -43 L15 -37 L22 -42 L24 -39 L15 -32 L2 -37 Z M-1 -42 L-12 -36 L-16 -27 L-13 -26 L-8 -33 L1 -37 Z")


def plate_run(c):
    h = Hand(21)
    x, y, w, hh = 14, 14, 332, 300
    X, Y = lambda v: x + v, lambda v: y + hh - v
    inside = [f'<rect x="{x}" y="{y}" width="{w}" height="{hh}" fill="url(#sky)"/>', f'<circle cx="{X(236)}" cy="{Y(196)}" r="42" fill="{c["sun"]}"/><circle cx="{X(236)}" cy="{Y(196)}" r="62" fill="{c["sun"]}" opacity=".13"/>']
    inside.append(fill(f"M{x} {Y(120)}C{X(90)} {Y(150)} {X(200)} {Y(96)} {X(w)} {Y(130)}L{X(w)} {Y(0)}L{x} {Y(0)}Z", c["far"]))
    for tx, ty, tall in ((36, 92, 190), (300, 84, 200)):
        inside.append(fill(h.tree(X(tx), Y(ty), tall, .04, 6), c["mid"]))
    inside.append(fill(f"M{x} {Y(70)}C{X(90)} {Y(96)} {X(200)} {Y(60)} {X(w)} {Y(84)}L{X(w)} {Y(0)}L{x} {Y(0)}Z", c["near"]))
    inside.append(fill(place(RUN, X(206), Y(68), 1.45), c["near"]) + fill(place(DOG, X(100), Y(76), 1.25), c["near"]))
    for i in range(26):                                             # leaves in the wind
        a, _ = h.leaf(X(h.r.uniform(0, w)), Y(h.r.uniform(60, 250)), h.r.uniform(6, 11), h.r.uniform(-.8, .8), 2)
        inside.append(fill(a, h.r.choice([c["red"], c["near"], c["red2"]])))
    return picture(360, 328, framed(h, x, y, w, hh, c, "".join(inside), "p1", 80), "A girl runs through the leaves, a dog behind her", defs(c))


def plate_door(c):
    h = Hand(22)
    x, y, w, hh = 14, 14, 332, 300
    wall, floor_, light = c["mid"], c["near"], c["lamp"]
    inside = [f'<rect x="{x}" y="{y}" width="{w}" height="{hh}" fill="{wall}"/>']
    for i in range(11):                                             # wallpaper
        inside.append(f'<rect x="{x + 6 + i * 31}" y="{y}" width="14" height="{hh}" fill="{c["far"]}" opacity=".28"/>')
    inside.append(f'<rect x="{x}" y="{y + 238}" width="{w}" height="70" fill="{floor_}"/><rect x="{x}" y="{y + 230}" width="{w}" height="9" fill="{floor_}"/>')
    inside.append(f'<path d="M142 74L238 74L238 250L142 250Z" fill="{light}"/><path d="M142 250L238 250L300 316L60 316Z" fill="{light}" opacity=".42"/>')
    inside.append(f'<path d="M238 74L292 52L292 282L238 250Z" fill="{floor_}" stroke="{c["ink"] if c["dark"] else c["near"]}" stroke-width="1.5"/><path d="M248 90L282 78L282 146L248 148Z M248 164L282 164L282 252L248 238Z" fill="none" stroke="{wall}" stroke-width="2.4"/><circle cx="286" cy="166" r="4" fill="{light}"/>')
    inside.append(f'<path d="M134 254L134 66L246 66L246 74L142 74L142 254Z" fill="{floor_}"/>')
    inside.append(f'<path d="M154 250L154 180L190 132L226 180L226 250Z" fill="{c["sky1"]}" opacity=".0"/>')
    inside.append(fill(place(GIRL, 186, 272, 1.75), floor_) + fill(place("M170 272 L206 272 L236 316 L150 316 Z", 0, 0), floor_, 'opacity=".55"'))
    return picture(360, 328, framed(h, x, y, w, hh, c, "".join(inside), "p2", 80), "A girl stands in a door, light falls out of the room behind it", defs(c))


def plate_rose(c):
    h = Hand(27)
    x, y, w, hh = 14, 14, 332, 300
    inside = [f'<rect x="{x}" y="{y}" width="{w}" height="{hh}" fill="{c["page"]}" filter="url(#paper)"/>']
    out = [vine(h, "M178 306 C190 260 164 226 180 170", c, 7, [(.25, -.35, 58), (.5, 3.4, 60)])]
    big = Hand(5)
    out.append(rose(big, 180, 128, 76, c))
    for px, py, t in ((74, 214, .5), (262, 236, -.6), (112, 272, 1.4), (284, 170, .2)):
        d = "M-14 0 C-14 -12 8 -14 15 -3 C17 5 4 11 -5 9 C-11 8 -14 5 -14 0 Z"
        out.append(fill(h.shape(d, .5, 4, x=px, y=py, turn=t, size=1.15), c["red"], f'stroke="{c["near"]}" stroke-width="1.6"') + stroke(h.line("M-9 0 C-2 -4 6 -3 11 0", .3, 4, x=px, y=py, turn=t, size=1.15), c["red2"], 1.4))
    return picture(360, 328, framed(h, x, y, w, hh, c, "".join(inside + out), "p3", 80), "A rose that loses its petals", defs(c))


def divider(c):
    h = Hand(51)
    return picture(830, 34, flourish(h, 415, 17, 420, c, 13), "", defs(c))


def icon(c):
    """The small picture in the browser's tab: one rose, on nothing."""
    h = Hand(52)
    return picture(64, 64, rose(h, 32, 32, 27, c), "A rose", "")


def social(c):
    """What other pages show when somebody links to us: the open book on a dark table, 1280 x 640. GitHub wants it as a PNG, uploaded by hand."""
    inside = re.search(r"<svg[^>]*>(.*)</svg>", banner(c), re.S)[1]
    return (f'<svg xmlns="http://www.w3.org/2000/svg" width="1280" height="640" viewBox="0 0 1280 640"><title>Rule of Rose 1.5, a fan mod of the game from 2006</title><rect width="1280" height="640" fill="#1d1512"/>'
            f'<g transform="translate(94 11) scale(1.316)">{inside}</g></svg>')


def one(name: str, svg: str) -> bool:
    """A picture that is the same by day and by night. Says whether it is new."""
    file = PICTURES / name
    if file.is_file() and file.read_text(encoding="utf-8") == svg:
        return False
    file.write_text(svg, encoding="utf-8")
    return True


def main() -> None:
    for name, drawer in (("title", banner), ("title-phone", banner_phone), ("run", plate_run), ("door", plate_door), ("rose", plate_rose), ("divider", divider)):
        save(name, drawer(LIGHT), drawer(DARK))
    one("icon.svg", icon(LIGHT))
    if one("social-preview.svg", social(LIGHT)) and shutil.which("rsvg-convert"):
        subprocess.run(["rsvg-convert", "-o", str(PICTURES / "social-preview.png"), str(PICTURES / "social-preview.svg")], check=True)


if __name__ == "__main__":
    main()
