#!/usr/bin/env python3
"""The cards of "What is new" in the game: the drawings of these pages, and four that only the game has. Light: new. Dark: as in 2006.

    python3 page/cards.py FOLDER            # mods/ror15/news of the tools: card-NAME.png, card-NAME-old.png, wide-NAME.png. Needs rsvg-convert
"""

from __future__ import annotations

import subprocess
import sys
from pathlib import Path

import topics
from heads import girl
from ink import *
from topics import at


def views(h, c, x, foot, size):
    """An eye as large as the moon, and in it she stands."""
    shape, line = at(x, foot, size)
    lashes = "M-88 -108 L-104 -124 M-58 -132 L-68 -152 M-20 -146 L-23 -168 M20 -146 L23 -168 M58 -132 L68 -152 M88 -108 L104 -124"
    return "".join([shape("M-108 -84 C-70 -146 70 -146 108 -84 C70 -26 -70 -26 -108 -84 Z", c["page"], f'stroke="{c["near"]}" stroke-width="{n(4 * size)}"'),
                    f'<circle cx="{n(x)}" cy="{n(foot - 86 * size)}" r="{n(47 * size)}" fill="{c["red"]}"/>', f'<circle cx="{n(x)}" cy="{n(foot - 86 * size)}" r="{n(36 * size)}" fill="{c["window"]}"/>',
                    fill(place(GIRL, x, foot - 56 * size, .72 * size), c["near"]), line(lashes, c["near"], 5)])


def seek(h, c, x, foot, size):
    """One counts at the tree, and behind it somebody looks out."""
    shape, line = at(x, foot, size)
    out = [shape("M-18 4 C-10 -40 -14 -90 -34 -168 L34 -168 C16 -100 14 -40 26 4 Z", c["mid"], f'stroke="{c["near"]}" stroke-width="{n(2.4 * size)}"'), line("M-4 -20 L-6 -70 M8 -40 L6 -110 M-12 -100 L-18 -140", c["near"], 2)]
    out.append(shape("M22 -58 C22 -84 62 -84 62 -58 L58 -30 L26 -30 Z", c["page"], f'stroke="{c["near"]}" stroke-width="{n(2.2 * size)}"') + shape("M26 -30 L58 -30 L70 4 L22 4 Z", c["red"]))
    out += [f'<circle cx="{n(x + v * size)}" cy="{n(foot - 58 * size)}" r="{n(4 * size)}" fill="{c["near"]}"/>' for v in (38, 52)]
    out.append(line("M40 -44 C44 -41 48 -41 52 -44", c["near"], 2))
    out.append(fill(place(GIRL, x - 42 * size, foot + 2 * size, 1.3 * size), c["near"]))
    return "".join(out)


def yard(h, c, x, foot, size):
    """The gate stands open. A spade, fresh earth, and a rose on it."""
    shape, line = at(x, foot, size)
    bars = "".join(f"M{v} 2 L{v} {-118 - (18 if abs(v) < 60 else 8)} " for v in (-92, -78, -64, 64, 78, 92))
    return "".join([line("M-104 4 L-104 -140 M-52 4 L-52 -140 M52 4 L52 -140 M104 4 L104 -140", c["near"], 9), line(bars + "M-104 -100 L-52 -100 M52 -100 L104 -100 M-104 -26 L-52 -26 M52 -26 L104 -26", c["near"], 3.6),
                    line("M-52 -138 C-40 -178 40 -178 52 -138", c["near"], 5), shape("M-44 4 C-34 -26 24 -30 40 4 Z", c["mid"], f'stroke="{c["near"]}" stroke-width="{n(2 * size)}"'),
                    line("M20 -18 L34 -112 M24 -112 L45 -109", c["near"], 6), shape("M8 -26 L30 -23 L24 8 C16 14 6 10 4 4 Z", c["soft"], f'stroke="{c["near"]}" stroke-width="{n(2 * size)}"'), rose(h, x - 14 * size, foot - 28 * size, 13 * size, c)])


def outfits(h, c, x, foot, size):
    """Three dresses on a line."""
    shape, line = at(x, foot, size)
    out = [line("M-118 -142 C-60 -126 60 -126 118 -142", c["near"], 2.6)]
    for dx, colour, more in ((-70, c["page"], "red"), (0, c["red"], "page"), (70, c["mid"], "page")):
        out.append(shape(f"M{dx - 12} -132 L{dx + 12} -132 L{dx + 28} -112 L{dx + 20} -100 L{dx + 13} -106 L{dx + 13} -84 L{dx + 32} -28 C{dx + 12} -20 {dx - 12} -20 {dx - 32} -28 L{dx - 13} -84 L{dx - 13} -106 L{dx - 20} -100 L{dx - 28} -112 Z",
                         colour, f'stroke="{c["near"]}" stroke-width="{n(2.4 * size)}"') + line(f"M{dx - 13} -84 L{dx + 13} -84 M{dx - 26} -40 C{dx - 10} -34 {dx + 10} -34 {dx + 26} -40", c[more], 3)
                   + line(f"M{dx - 9} -138 L{dx - 9} -126 M{dx + 9} -138 L{dx + 9} -126", c["near"], 3.4))
    return "".join(out)


topics.TOPICS |= {"views": (views, "An eye, and a girl in it"), "seek": (seek, "A girl counts at a tree, a child looks out behind it"), "yard": (yard, "An open gate, a spade and a rose"), "outfits": (outfits, "Three dresses on a line")}
CARDS = {"doors": "doors-and-rooms", "fights": "combat", "views": "views", "moves": "movement", "seek": "seek", "yard": "yard", "brown": "brown", "outfits": "outfits", "follow": "enemies"}

if __name__ == "__main__":
    out = Path(sys.argv[1])
    for name, topic in CARDS.items():
        for kind, svg, wide in (("card-%s", topics.small(LIGHT, topic), 420), ("card-%s-old", topics.small(DARK, topic), 420), ("wide-%s", topics.wide_one(LIGHT, topic), 1000)):
            subprocess.run(["rsvg-convert", "-w", str(wide), "-o", str(out / f"{kind % name}.png")], input=svg.encode(), check=True)
