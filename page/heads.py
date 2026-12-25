#!/usr/bin/env python3
"""Draws the pictures that stand at the top of single pages: the questions, and the guide to the code. Wide ones, and narrow ones for phones.

    python3 page/heads.py
"""

from __future__ import annotations

from draw import framed
from ink import *

# A dog that sits, his paws at 0,0. He looks to the right.
SITS = ("M-16 0 C-23 -4 -21 -16 -13 -24 C-7 -31 0 -34 3 -39 C5 -47 11 -51 17 -50 C22 -49 25 -45 32 -43 C33 -39 28 -38 23 -38 C18 -36 16 -32 15 -27 C16 -18 14 -8 14 -2 L18 0 L9 0 L8 -14 C6 -10 6 -6 5 -3 L8 0 Z"
        "M-13 -1 C-22 0 -30 -3 -35 -10 C-29 -6 -23 -6 -15 -8 Z")
SITS_EAR = "M13 -49 C8 -46 7 -39 9 -35 C13 -37 16 -42 16 -47 Z"


def girl(c, x, y, size, flip=False):
    """She holds a lantern before her; its light lies on what is behind her."""
    s = -1 if flip else 1
    lx, ly = x + s * 18 * size, y - 30 * size
    out = [f'<circle cx="{n(lx)}" cy="{n(ly)}" r="{n(r * size)}" fill="{c["lamp"]}" opacity="{o}"/>' for r, o in ((26, .28), (13, .45))]
    out.append(fill(place(GIRL, x, y, size, flip), c["near"]))
    out.append(f'<rect x="{n(lx - 3.5 * size)}" y="{n(ly - 4 * size)}" width="{n(7 * size)}" height="{n(9 * size)}" rx="1.5" fill="{c["lamp"]}" stroke="{c["near"]}" stroke-width="{n(1.4 * size)}"/>')
    return "".join(out)


def questions(c, wide, high):
    """She asks, and the dog thinks about it. The question between them has grown there."""
    h = Hand(31)
    x, y, w, hh = 14, 14, wide - 28, high - 28
    X, Y, m = lambda v: x + v * w, lambda v: y + hh - v, x + w / 2
    inside = [f'<rect x="{x}" y="{y}" width="{w}" height="{hh}" fill="url(#sky)"/>']
    inside += [f'<circle cx="{n(m)}" cy="{n(Y(146))}" r="{r}" fill="{c["sun"]}" opacity="{o}"/>' for r, o in ((122, .13), (92, .95))]
    inside.append(fill(f"M{x} {Y(84)}C{n(X(.2))} {Y(112)} {n(X(.35))} {Y(66)} {n(X(.55))} {Y(82)}C{n(X(.72))} {Y(98)} {n(X(.85))} {Y(72)} {x + w} {Y(92)}L{x + w} {y + hh}L{x} {y + hh}Z", c["far"]))
    trees = ((.05, 56, 200, .08), (.95, 50, 215, -.08), (.17, 60, 130, -.05), (.84, 56, 120, .06)) if wide > 600 else ((.05, 56, 165, -.05), (.95, 50, 165, .05))
    for at, foot, tall, lean in trees:
        inside.append(fill(h.tree(X(at), Y(foot), tall, lean, 6), c["mid"]))
    inside.append(fill(f"M{x} {Y(50)}C{n(X(.25))} {Y(66)} {n(X(.4))} {Y(34)} {n(X(.6))} {Y(42)}C{n(X(.75))} {Y(50)} {n(X(.9))} {Y(40)} {x + w} {Y(56)}L{x + w} {y + hh}L{x} {y + hh}Z", c["near"]))
    far = 132 if wide > 600 else 104
    inside.append(girl(c, m - far, Y(45), 1.6))
    inside.append(fill(place(SITS, m + far, Y(40), 1.45, True), c["near"]) + fill(place(SITS_EAR, m + far, Y(40), 1.45, True), c["mid"]))
    day = c | dict(ink=LIGHT["ink"], dark=False)                    # in front of the moon the stem is dark at night as well
    inside.append(vine(h, f"M{n(m)} {Y(90)} L{n(m)} {Y(110)} C{n(m)} {Y(140)} {n(m + 44)} {Y(142)} {n(m + 44)} {Y(178)} C{n(m + 44)} {Y(226)} {n(m - 46)} {Y(226)} {n(m - 44)} {Y(172)}", day, 10,
                       [(.34, .5, 23), (.60, -.6, 23), (.84, 3.7, 21)]))
    inside.append(rose(h, m, Y(62), 17, c))
    return picture(wide, high, framed(h, x, y, w, hh, c, "".join(inside), "frame", 70), "A girl and a dog, and between them a question mark", defs(c))


def code(c, wide, high, tags):
    """She looks for something on the shelves, by the light of her lantern. tags: the words on the boards, one list for each shelf."""
    h = Hand(32)
    x, y, w, hh = 14, 14, wide - 28, high - 28
    foot, board = y + hh - 34, 9
    tall = (foot - y - 14) / len(tags)
    bays, size = len(tags[0]), 1.55
    gx = x + w * ((bays + 1) // 2) / bays                            # between two tags
    inside = [f'<rect x="{x}" y="{y}" width="{w}" height="{hh}" fill="{c["near"]}"/>']
    colours = [c[k] for k in ("red", "red2", "red3", "green", "soft", "edge", "far", "cover")]
    labels = []
    for row, words in enumerate(tags):
        ground = y + 14 + tall * (row + 1) - board
        bay = w / len(words)
        for i, word in enumerate(words):
            a, b = x + bay * i + 6, x + bay * (i + 1) - 4
            inside.append(f'<rect x="{n(a - 2)}" y="{n(ground - tall + board)}" width="{n(b - a + 2)}" height="{n(tall - board)}" fill="{c["mid"]}"/>')
            while a < b - 8:
                thick, long = h.r.uniform(8, 17), h.r.uniform(.58, .82) * tall
                if h.r.random() < .08:                              # one is out
                    a += thick
                    continue
                thick = min(thick, b - a)
                colour = h.r.choice(colours)
                inside.append(f'<rect x="{n(a)}" y="{n(ground - long)}" width="{n(thick - 1)}" height="{n(long)}" rx="1" fill="{colour}" stroke="{c["near"]}" stroke-width="1"/>')
                if h.r.random() < .6:
                    inside.append(stroke(f"M{n(a + 2)} {n(ground - long * .82)}H{n(a + thick - 3)}M{n(a + 2)} {n(ground - long * .22)}H{n(a + thick - 3)}", c["lamp"], 1.1, 'opacity=".55"'))
                a += thick
            long, mid = FONT.length(word, 17) + 18, x + bay * (i + .5)
            if word:
                labels.append(f'<rect x="{n(mid - long / 2)}" y="{n(ground - 5)}" width="{n(long)}" height="20" rx="2" fill="{LIGHT["page"]}" stroke="{c["near"]}" stroke-width="1.2"/>' + text(word, mid, ground + 10.5, 17, LIGHT["ink"], middle=True))
        inside.append(f'<rect x="{x}" y="{n(ground)}" width="{w}" height="{board}" fill="{c["near"]}"/>')
    inside.append(f'<rect x="{x}" y="{y}" width="{w}" height="{hh}" fill="url(#night)"/>')
    inside += labels
    inside.append(f'<rect x="{x}" y="{n(foot)}" width="{w}" height="{n(y + hh - foot)}" fill="{c["near"]}"/>')
    inside.append(girl(c, gx, foot + 8, size) + fill(place(DOG, gx - 76, foot + 9, 1.35), c["near"]) + fill(place(EAR, gx - 76, foot + 9, 1.35), c["mid"]))
    night = (f'<radialGradient id="night" gradientUnits="userSpaceOnUse" cx="{n(gx + 18 * size)}" cy="{n(foot - 30 * size)}" r="{n(w * .56)}"><stop offset="0" stop-color="{c["lamp"]}" stop-opacity=".25"/>'
             f'<stop offset=".25" stop-color="{c["near"]}" stop-opacity=".12"/><stop offset="1" stop-color="{c["near"]}" stop-opacity=".72"/></radialGradient>')
    return picture(wide, high, framed(h, x, y, w, hh, c, "".join(inside), "frame", 70), "A girl with a lantern stands before shelves full of books", defs(c) + night)


SHELVES = [["Combat", "Movement", "Enemies", "Doors", "Models", "Tools"], [""] * 6]
HEADS = {
    "questions": lambda c: questions(c, 830, 290), "questions-phone": lambda c: questions(c, 390, 300),
    "code": lambda c: code(c, 830, 290, SHELVES), "code-phone": lambda c: code(c, 390, 320, [["Combat", "Movement", "Doors"], ["Enemies", "Models", "Tools"], [""] * 3]),
}


def main() -> None:
    for name, drawer in HEADS.items():
        save(name, drawer(LIGHT), drawer(DARK))


if __name__ == "__main__":
    main()
