#!/usr/bin/env python3
"""Draws one picture for each part of what's new: a small one for the list, and a wide one for the top of its page. On a phone the page shows the small one.

    python3 page/topics.py

A part is a heading of ROADMAP.md, and it has its page in docs/new. A new one needs a drawing here: its thing stands on the ground at x, foot, and is about 150 high at size 1.
"""

from __future__ import annotations

from draw import RUN, framed, house
from heads import SITS, SITS_EAR, girl, ring
from ink import *


def at(x, foot, size):
    """Shapes and lines around the foot of the thing."""
    return (lambda d, colour, more="": fill(place(d, x, foot, size), colour, more)), \
           (lambda d, colour, wide: stroke("".join("M" + "L".join(f"{n(a)} {n(b)}" for a, b in move(p, x, foot, size)) for p in flat(d, 2)), colour, wide * size))


def lit(c):
    """Paper is light at night as well, or nobody sees it."""
    return c | dict(page="#d9ccaa", soft="#6f6047") if c["dark"] else c


def chapters(h, c, x, foot, size):
    shape, line = at(x, foot, size)
    page = "M0 -8 C-24 -24 -60 -24 -88 -14 L-88 -54 C-60 -64 -24 -64 0 -48 Z"
    out = [house(x, foot - 50 * size, .62 * size, c, (0, 1, 3, 4, 6, 7, 9)), shape("M0 0 C-26 -14 -64 -14 -96 -4 L-96 -50 L96 -50 L96 -4 C64 -14 26 -14 0 0 Z", c["red2"])]
    for side in (page, "M0 -8 C24 -24 60 -24 88 -14 L88 -54 C60 -64 24 -64 0 -48 Z"):
        out.append(shape(side, c["page"], f'stroke="{c["near"]}" stroke-width="{n(1.8 * size)}"'))
    for s in (-1, 1):
        out += [line(f"M{s * 14} {-24 - k * 10} C{s * 32} {-33 - k * 10} {s * 56} {-34 - k * 10} {s * 76} {-28 - k * 10}", c["soft"], 1.8) for k in range(3)]
    return "".join(out) + shape("M-4 -50 L6 -50 L6 -6 L1 -13 L-4 -4 Z", c["red"])


def combat(h, c, x, foot, size):
    """An iron pipe and a kitchen knife, and a rose where they cross."""
    shape, line = at(x, foot, size)
    turned = lambda angle, body: f'<g transform="rotate({angle} {n(x)} {n(foot - 74 * size)})">{body}</g>'
    pipe = shape("M-8 4 L-8 -132 L8 -132 L8 4 Z M-13 -124 L-13 -154 L13 -154 L13 -124 Z M-13 8 L-13 -10 L13 -10 L13 8 Z", c["near"]) + line("M-3 -14 L-3 -120", c["soft"], 2)
    knife = shape("M-9 -48 L-9 -112 C-9 -132 0 -146 10 -154 L10 -48 Z", c["page"], f'stroke="{c["near"]}" stroke-width="{n(2.2 * size)}"') + shape("M-8 -46 L-7 4 C-6 10 7 10 8 4 L9 -46 Z", c["near"]) + "".join(
        f'<circle cx="{n(x)}" cy="{n(foot + v * size)}" r="{n(2 * size)}" fill="{c["soft"]}"/>' for v in (-34, -18, -4))
    leaves = "".join(fill(h.leaf(x + s * 14 * size, foot - 66 * size, 34 * size, a, 5)[0], c["green"], f'stroke="{c["near"]}" stroke-width="1"') for s, a in ((1, .5), (-1, 2.7)))
    return turned(-42, pipe) + turned(42, knife) + leaves + rose(h, x, foot - 74 * size, 23 * size, c)


def movement(h, c, x, foot, size):
    out = [fill(place(RUN, x + 4 * size, foot, 2.0 * size), c["near"])]
    for k in range(3):                                              # the air behind her
        y = foot - (34 + 34 * k) * size
        out.append(fill(h.brush([(x - (104 - 14 * k) * size, y), (x - 84 * size, y - 3 * size), (x - (58 + 6 * k) * size, y)], 3.4 * size, .5), c["near"]))
    for px, py, turn in ((-92, -96, .4), (-70, -14, -.5), (-108, -42, .2), (70, -112, -.7), (92, -58, .5), (78, -20, -.2), (-34, -132, .9)):
        out.append(fill(h.leaf(x + px * size, foot + py * size, 17 * size, turn, 3)[0], c["red"], f'stroke="{c["near"]}" stroke-width=".8"'))
    return "".join(out)


def enemies(h, c, x, foot, size):
    """Three who wear the head of an animal, and look here."""
    out = []
    for dx, much, colour in ((-66, .70, c["mid"]), (66, .70, c["mid"]), (0, 1.0, c["near"])):
        shape, line = at(x + dx * size, foot, size * much)
        out.append(shape("M-50 0 C-50 -34 -28 -46 0 -46 C28 -46 50 -34 50 0 Z M-31 -74 C-33 -102 33 -102 31 -74 C29 -52 14 -42 0 -42 C-14 -42 -29 -52 -31 -74 Z", colour))
        for s in (-1, 1):
            out.append(shape(f"M{s * 24} -88 C{s * 38} -116 {s * 36} -154 {s * 23} -158 C{s * 11} -156 {s * 6} -122 {s * 5} -94 Z", colour) + shape(f"M{s * 20} -100 C{s * 28} -122 {s * 27} -142 {s * 22} -145 C{s * 16} -142 {s * 13} -120 {s * 12} -100 Z", c["red2"]))
            out.append(f'<circle cx="{n(x + (dx + s * 12 * much) * size)}" cy="{n(foot - 75 * much * size)}" r="{n(5 * much * size)}" fill="{c["lamp"]}"/>')
        out.append(line("M-10 -56 L10 -56 M-6 -59 L-6 -53 M0 -59 L0 -53 M6 -59 L6 -53", c["red3"], 1.6))
    return "".join(out)


def doors(h, c, x, foot, size):
    shape, line = at(x, foot, size)
    return "".join([shape("M-38 -2 L38 -2 L84 30 L-66 30 Z", c["window"], 'opacity=".45"'), shape("M-50 0 L-50 -152 L50 -152 L50 0 Z", c["near"]), shape("M-38 0 L-38 -140 L38 -140 L38 0 Z", c["window"]),
                    shape("M-38 0 L-38 -140 L-84 -156 L-84 16 Z", c["mid"], f'stroke="{c["near"]}" stroke-width="{n(2.4 * size)}"'),
                    line("M-46 -126 L-46 -82 L-76 -86 L-76 -136 Z M-46 -64 L-46 -12 L-76 -4 L-76 -66 Z", c["near"], 2),
                    f'<circle cx="{n(x - 77 * size)}" cy="{n(foot - 74 * size)}" r="{n(4 * size)}" fill="{c["window"]}"/>', fill(place(GIRL, x + 4 * size, foot + 8 * size, 1.45 * size), c["near"])])


def puzzles(h, c, x, foot, size):
    """The children's poster with a key on it, and a knitted rabbit that has lost an eye leans against it. Its thread leads away."""
    shape, line = at(x, foot, size)
    edge = f'stroke="{c["near"]}" stroke-width="{n(2.2 * size)}"'
    out = [shape("M-78 -4 L-84 -152 L-30 -148 L34 -154 L38 -40 L22 -34 L26 -6 L-20 -2 Z", c["page"], edge),
           line("M-74 -112 L30 -114 M-76 -76 L32 -78 M-77 -40 L22 -42 M-42 -112 L-40 -6 M-6 -113 L-4 -6", c["soft"], 1.8),
           line("M-52 -131 C-52 -141 -36 -141 -36 -131 C-36 -121 -52 -121 -52 -131 M-36 -131 L4 -132 M-4 -132 L-4 -122 M4 -132 L4 -120", c["near"], 3.6),
           line("M-66 -84 L-66 -100 L-59 -106 L-52 -100 L-52 -84 Z M-32 -84 L-32 -96 L-14 -96 L-14 -84 M-30 -96 L-27 -103 L-19 -103 L-16 -96 M6 -84 L22 -100 M6 -92 L14 -84", c["soft"], 2.2),
           line("M-67 -62 C-67 -70 -52 -70 -52 -62 C-52 -52 -67 -52 -67 -62 M-62 -63 L-61 -62 M-57 -63 L-56 -62 M-63 -58 C-61 -55 -58 -55 -56 -58", c["red"], 2.2),
           line("M-32 -50 L-16 -66 M-32 -66 L-16 -50", c["red"], 3.8), line("M-64 -14 L-64 -28 L-54 -28 L-54 -14 M-32 -16 L-24 -30 L-14 -16 Z", c["soft"], 2.2)]
    wool = c["mid"]
    out += [shape("M46 -92 C36 -116 34 -146 44 -150 C56 -150 58 -118 58 -94 Z M66 -94 C68 -118 78 -142 88 -140 C96 -134 88 -108 78 -90 Z", wool, edge), shape("M36 -78 C36 -104 88 -104 88 -78 C88 -58 76 -52 62 -52 C48 -52 36 -58 36 -78 Z", wool, edge),
            shape("M34 0 C28 -34 42 -52 62 -52 C82 -52 96 -34 90 0 Z", wool, edge), shape("M22 0 C20 -14 44 -16 48 0 Z M78 0 C80 -16 104 -14 102 0 Z", wool, edge), shape("M46 -54 C54 -47 72 -47 78 -54 L80 -47 C70 -40 54 -40 44 -47 Z", c["red"]),
            f'<circle cx="{n(x + 74 * size)}" cy="{n(foot - 79 * size)}" r="{n(6.4 * size)}" fill="{c["window"]}" stroke="{c["near"]}" stroke-width="{n(1.6 * size)}"/>', line("M72 -79 L72 -78 M76 -79 L76 -78", c["near"], 2.2),
            line("M45 -84 L55 -74 M55 -84 L45 -74", c["near"], 2.8), line("M58 -66 L62 -62 L67 -66", c["red"], 2.2), line("M98 -4 C116 -16 122 4 108 6 C96 8 104 -10 128 -6", c["red"], 3)]
    return "".join(out)


def models(h, c, x, foot, size):
    """A lantern, and notes in its light."""
    shape, line = at(x, foot, size)
    out = [f'<circle cx="{n(x)}" cy="{n(foot - 76 * size)}" r="{n(r * size)}" fill="{c["lamp"]}" opacity="{o}"/>' for r, o in ((76, .28), (54, .45))]
    out += [line("M-20 -112 C-34 -160 34 -160 20 -112", c["near"], 4.5), shape("M-24 -28 L-21 -98 L21 -98 L24 -28 Z", c["lamp"]), shape("M0 -36 C-15 -38 -13 -56 -3 -66 C-2 -72 0 -80 3 -86 C5 -72 15 -62 13 -48 C12 -40 7 -36 0 -36 Z", c["red3"]),
            shape("M0 -38 C-7 -40 -6 -50 1 -58 C8 -50 8 -40 0 -38 Z", c["window"]), shape("M-28 -96 L-14 -118 L14 -118 L28 -96 Z M-30 -30 L30 -30 L36 0 L-36 0 Z", c["near"]),
            line("M-24 -30 L-21 -98 M24 -30 L21 -98 M-23 -63 L-21 -63 M23 -63 L21 -63", c["near"], 4)]
    for px, py, two in ((-68, -66, False), (40, -88, True)):
        out.append(shape(f"M{px} {py} C{px - 3} {py - 9} {px + 15} {py - 13} {px + 16} {py - 4} C{px + 16} {py + 5} {px + 3} {py + 8} {px} {py} Z", c["near"]))
        if two:
            out.append(shape(f"M{px + 28} {py - 5} C{px + 25} {py - 14} {px + 43} {py - 18} {px + 44} {py - 9} C{px + 44} {py} {px + 31} {py + 3} {px + 28} {py - 5} Z M{px + 13} {py - 46} L{px + 44} {py - 53} L{px + 44} {py - 43} L{px + 13} {py - 36} Z", c["near"])
                       + line(f"M{px + 14.5} {py - 4} L{px + 14.5} {py - 42} M{px + 42.5} {py - 9} L{px + 42.5} {py - 49}", c["near"], 3))
        else:
            out.append(line(f"M{px + 14.5} {py - 4} L{px + 14.5} {py - 44} C{px + 18} {py - 32} {px + 32} {py - 32} {px + 27} {py - 17}", c["near"], 3))
    return "".join(out)


def bag(h, c, x, foot, size):
    shape, line = at(x, foot, size)
    edge = f'stroke="{c["near"]}" stroke-width="{n(2.2 * size)}"'
    return "".join([line("M-58 -66 C-96 -150 96 -150 58 -66", c["near"], 5), shape("M-42 -70 L-48 -138 L-18 -128 L12 -140 L44 -128 L40 -70 Z", c["page"], edge), line("M-18 -128 L-15 -74 M12 -140 L13 -74", c["soft"], 1.6),
                    line("M-36 -92 L-31 -97 M-24 -103 L-18 -106 M-10 -108 L-3 -109 M5 -110 L11 -113", c["red"], 3), line("M20 -126 L32 -114 M32 -126 L20 -114", c["red"], 3.6),
                    shape("M-60 0 C-70 -4 -68 -68 -60 -80 L60 -80 C68 -68 70 -4 60 0 Z", c["red2"], edge), shape("M-63 -82 L63 -82 L60 -42 C32 -26 -32 -26 -60 -42 Z", c["red"], edge),
                    shape("M-9 -44 L9 -44 L9 -16 L-9 -16 Z", c["window"], edge), line("M0 -36 L0 -24", c["near"], 3)])


def tools(h, c, x, foot, size):
    """The old television: somebody has ringed what was wrong, and it has its tick."""
    shape, line = at(x, foot, size)
    out = [line("M-10 -112 L-46 -156 M8 -112 L38 -158 M-44 -12 L-54 0 M44 -12 L54 0", c["near"], 4), shape("M-74 -14 C-78 -40 -78 -86 -74 -112 L74 -112 C78 -86 78 -40 74 -14 Z", c["mid"], f'stroke="{c["near"]}" stroke-width="{n(4 * size)}"'),
           shape("M-62 -26 C-66 -50 -66 -76 -62 -100 L32 -100 C36 -76 36 -50 32 -26 Z", c["page"], f'stroke="{c["near"]}" stroke-width="{n(2.4 * size)}"'), shape("M-60 -28 C-61 -34 -62 -38 -62 -42 C-40 -52 -8 -36 33 -46 C33 -40 32 -34 31 -28 Z", c["far"]),
           house(x + 6 * size, foot - 43 * size, .27 * size, c | dict(near=c["mid"] if not c["dark"] else c["near"]), (1, 4, 6, 9))]
    out.append(ring(h, x - 40 * size, foot - 78 * size, 13 * size, 11 * size, c["red"], 3.4 * size))
    out += [f'<circle cx="{n(x + 54 * size)}" cy="{n(foot + v * size)}" r="{n(7.5 * size)}" fill="{c["window"]}" stroke="{c["near"]}" stroke-width="{n(2 * size)}"/>' for v in (-88, -64)]
    out.append(line("M46 -44 L62 -44 M46 -36 L62 -36 M46 -28 L62 -28", c["near"], 2.4))
    out.append(fill(h.brush([(x + 40 * size, foot - 130 * size), (x + 56 * size, foot - 112 * size), (x + 88 * size, foot - 156 * size)], 9 * size, .5, both=False), c["green"], f'stroke="{c["near"]}" stroke-width=".8"'))
    return "".join(out)


def release(h, c, x, foot, size):
    shape, line = at(x, foot, size)
    edge = f'stroke="{c["near"]}" stroke-width="{n(2.4 * size)}"'
    leaves = "".join(fill(h.leaf(x + s * 14 * size, foot - 104 * size, 42 * size, a, 5)[0], c["green"], f'stroke="{c["near"]}" stroke-width="1"') for s, a in ((1, .25), (-1, 2.9)))
    return "".join([shape("M-58 0 L-58 -76 L58 -76 L58 0 Z", c["page"], edge), shape("M-11 0 L-11 -76 L11 -76 L11 0 Z", c["red"]), shape("M-66 -72 L-66 -98 L66 -98 L66 -72 Z", c["page"], edge), shape("M-11 -73 L-11 -97 L11 -97 L11 -73 Z", c["red2"]),
                    leaves, rose(h, x, foot - 118 * size, 28 * size, c)])


# The page in docs/new: its drawing, and what is seen on it
TOPICS = {
    "chapters": (chapters, "An open book, and an old house stands on its pages"),
    "combat": (combat, "An iron pipe and a kitchen knife, crossed behind a rose"),
    "movement": (movement, "A girl runs, and leaves fly round her"),
    "enemies": (enemies, "Three children with the heads of rabbits, their eyes alight"),
    "doors-and-rooms": (doors, "A girl stands in an open door, and light falls out of the room behind her"),
    "puzzles": (puzzles, "A poster drawn by children, with a key on it, and a knitted rabbit that has lost an eye"),
    "models-light-and-sound": (models, "A lantern, and notes in its light"),
    "bag-map-and-menus": (bag, "A red bag, and a map with a cross on it looks out"),
    "tools": (tools, "An old television. On its screen the moon has a red ring round it, and beside it is a green tick"),
    "rosepan-and-the-release": (release, "A parcel with a red ribbon, and a rose on top"),
}


def small(c, name):
    draw_it, words = TOPICS[name]
    h, wide, high = Hand(60 + list(TOPICS).index(name)), 300, 262
    x, y, w, hh = 12, 12, wide - 24, high - 24
    Y = lambda v: y + hh - v
    inside = [f'<rect x="{x}" y="{y}" width="{w}" height="{hh}" fill="url(#sky)"/>'] + [f'<circle cx="{n(x + w / 2)}" cy="{Y(122)}" r="{r}" fill="{c["sun"]}" opacity="{o}"/>' for r, o in ((104, .13), (82, .95))]
    inside.append(fill(f"M{x} {Y(56)}C{x + 60} {Y(74)} {x + 170} {Y(44)} {x + w} {Y(62)}L{x + w} {y + hh}L{x} {y + hh}Z", c["far"]))
    inside.append(fill(f"M{x} {Y(38)}C{x + 80} {Y(48)} {x + 190} {Y(46)} {x + w} {Y(36)}L{x + w} {y + hh}L{x} {y + hh}Z", c["near"]))
    inside.append(draw_it(h, lit(c), x + w / 2, Y(40), 1.08))
    return picture(wide, high, framed(h, x, y, w, hh, c, "".join(inside), "frame", 66), words, defs(c))


def wide_one(c, name):
    draw_it, words = TOPICS[name]
    h, wide, high = Hand(80 + list(TOPICS).index(name)), 830, 290
    x, y, w, hh = 14, 14, wide - 28, high - 28
    X, Y, m = lambda v: x + v * w, lambda v: y + hh - v, x + w / 2
    inside = [f'<rect x="{x}" y="{y}" width="{w}" height="{hh}" fill="url(#sky)"/>'] + [f'<circle cx="{n(m)}" cy="{Y(136)}" r="{r}" fill="{c["sun"]}" opacity="{o}"/>' for r, o in ((120, .13), (94, .95))]
    inside.append(fill(f"M{x} {Y(84)}C{n(X(.2))} {Y(108)} {n(X(.36))} {Y(62)} {n(X(.56))} {Y(74)}C{n(X(.74))} {Y(88)} {n(X(.86))} {Y(72)} {x + w} {Y(92)}L{x + w} {y + hh}L{x} {y + hh}Z", c["far"]))
    for spot, foot, tall, lean in ((.05, 52, 205, .08), (.95, 50, 215, -.08), (.165, 56, 130, -.05), (.84, 56, 126, .06)):
        inside.append(fill(h.tree(X(spot), Y(foot), tall, lean, 6), c["mid"]))
    inside.append(fill(f"M{x} {Y(48)}C{n(X(.22))} {Y(62)} {n(X(.38))} {Y(38)} {n(X(.6))} {Y(42)}C{n(X(.76))} {Y(46)} {n(X(.9))} {Y(38)} {x + w} {Y(54)}L{x + w} {y + hh}L{x} {y + hh}Z", c["near"]))
    inside.append(draw_it(h, lit(c), m, Y(42), 1.16))
    if name not in ("movement", "doors-and-rooms"):                 # there she is in it herself
        inside.append(girl(c, X(.27), Y(49), 1.35))
    inside.append(fill(place(SITS, X(.735), Y(42), 1.25, True), c["near"]) + fill(place(SITS_EAR, X(.735), Y(42), 1.25, True), c["mid"]))
    return picture(wide, high, framed(h, x, y, w, hh, c, "".join(inside), "frame", 70), words, defs(c))


def main() -> None:
    for name in TOPICS:
        save(f"new/{name}", small(LIGHT, name), small(DARK, name))
        save(f"new/{name}-wide", wide_one(LIGHT, name), wide_one(DARK, name))


if __name__ == "__main__":
    main()
