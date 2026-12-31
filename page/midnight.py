#!/usr/bin/env python3
"""The picture above the countdown: the moon is a clock, five minutes before midnight, and she and Brown wait for it.

    python3 page/midnight.py
"""

from __future__ import annotations

import math

from draw import framed, house
from heads import SITS, SITS_EAR, girl, small_rose
from ink import *

WORDS = "The moon over an old house is a clock, and it is five minutes to midnight. A girl with a lantern and her dog look up at it. A sign on a tree says: 2 January."


def clock(h, c, x, y, r):
    """The moon, with twelve strokes and two hands. In front of it all is dark, by day as well."""
    dark, out = c["near"], [f'<circle cx="{n(x)}" cy="{n(y)}" r="{n(r * k)}" fill="{c["sun"]}" opacity="{o}"/>' for k, o in ((1.52, .10), (1.25, .16), (1.0, .96))]
    for i in range(12):
        a, long = i * math.pi / 6, .20 if i % 3 == 0 else .11
        out.append(stroke(h.line(f"M{n(x + r * .90 * math.sin(a))} {n(y - r * .90 * math.cos(a))} L{n(x + r * (.90 - long) * math.sin(a))} {n(y - r * (.90 - long) * math.cos(a))}", .3), dark, r * (.055 if i % 3 == 0 else .03)))
    for a, long, wide in ((-math.radians(2.5), .46, .085), (-math.radians(30), .70, .055)):
        tip, back = (x + r * long * math.sin(a), y - r * long * math.cos(a)), (x - r * .12 * math.sin(a), y + r * .12 * math.cos(a))
        out.append(stroke(h.line(f"M{n(back[0])} {n(back[1])} L{n(tip[0])} {n(tip[1])}", .3), dark if wide > .06 else c["red"], r * wide))
    return "".join(out) + rose(h, x, y, r * .14, c)


def midnight(c, wide, high):
    h, big = Hand(41), wide > 600
    x, y, w, hh = 14, 14, wide - 28, high - 28
    X, Y = lambda v: x + v * w, lambda v: y + hh - v
    inside = [f'<rect x="{x}" y="{y}" width="{w}" height="{hh}" fill="url(#sky)"/>']
    inside.append(clock(h, c, X(.5), Y(172 if big else 206), 84 if big else 66))
    inside.append(fill(f"M{x} {Y(78)}C{n(X(.2))} {Y(104)} {n(X(.36))} {Y(56)} {n(X(.56))} {Y(66)}C{n(X(.74))} {Y(78)} {n(X(.86))} {Y(92)} {x + w} {Y(84)}L{x + w} {y + hh}L{x} {y + hh}Z", c["far"]))
    inside.append(house(X(.80 if big else .79), Y(46), .86 if big else .56, c, (0, 1, 3, 4, 6, 7, 8, 9)))
    tx, tall = X(.13 if big else .12), 218 if big else 196
    inside.append(fill(h.tree(tx, Y(46), tall, .07, 6), c["mid"]))
    inside.append(fill(h.tree(X(.975), Y(50), 168 if big else 130, -.07, 6), c["mid"]))
    inside.append(fill(f"M{x} {Y(50)}C{n(X(.22))} {Y(66)} {n(X(.38))} {Y(38)} {n(X(.6))} {Y(42)}C{n(X(.76))} {Y(46)} {n(X(.9))} {Y(58)} {x + w} {Y(52)}L{x + w} {y + hh}L{x} {y + hh}Z", c["near"]))
    sx, sy, half = X(.155 if big else .19), Y(104 if big else 98), 66 if big else 50            # the sign, on the tree
    edge = LIGHT["near"]
    board = h.shape(f"M{n(sx - half)} {n(sy - 19)} L{n(sx + half)} {n(sy - 23)} L{n(sx + half + 2)} {n(sy + 15)} L{n(sx - half + 2)} {n(sy + 18)} Z", 1.0, 6)
    inside.append(f'<path d="{board}" fill="{LIGHT["page"]}" stroke="{edge}" stroke-width="2"/>')
    inside.append(text("2 January", sx + 1, sy + (6 if big else 5), 29 if big else 22, LIGHT["red"], middle=True))
    inside.append(girl(c, X(.36 if big else .40), Y(47), 1.55 if big else 1.25))
    inside.append(fill(place(SITS, X(.645 if big else .66), Y(42), 1.35 if big else 1.05, True), c["near"]) + fill(place(SITS_EAR, X(.645 if big else .66), Y(42), 1.35 if big else 1.05, True), c["mid"]))
    for v in (.06, .24, .30, .45, .52, .58, .72, .80, .88, .95) if big else (.08, .26, .52, .80, .92):
        inside.append(small_rose(h, X(v), Y(22 + h.r.uniform(-6, 8)), h.r.uniform(7, 10), c, 1.57 + h.r.uniform(-.2, .2)))
    return picture(wide, high, framed(h, x, y, w, hh, c, "".join(inside), "frame", 70), WORDS, defs(c))


def main() -> None:
    save("midnight", midnight(LIGHT, 830, 320), midnight(DARK, 830, 320))
    save("midnight-phone", midnight(LIGHT, 400, 330), midnight(DARK, 400, 330))


if __name__ == "__main__":
    main()
