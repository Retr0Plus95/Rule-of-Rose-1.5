#!/usr/bin/env python3
"""Draws the pictures that stand at the top of single pages: the questions, the guide to the code, the credits, how to help, the app, the diary, and what has changed. Wide ones, and narrow ones for phones.
And one plate for the front page, the yard, because she has her lantern there.

    python3 page/heads.py
"""

from __future__ import annotations

import math

from draw import framed, house
from ink import *

# A dog that sits, his paws at 0,0. He looks to the right.
SITS = ("M-16 0 C-23 -4 -21 -16 -13 -24 C-7 -31 0 -34 3 -39 C5 -47 11 -51 17 -50 C22 -49 25 -45 32 -43 C33 -39 28 -38 23 -38 C18 -36 16 -32 15 -27 C16 -18 14 -8 14 -2 L18 0 L9 0 L8 -14 C6 -10 6 -6 5 -3 L8 0 Z"
        "M-13 -1 C-22 0 -30 -3 -35 -10 C-29 -6 -23 -6 -15 -8 Z")
SITS_EAR = "M13 -49 C8 -46 7 -39 9 -35 C13 -37 16 -42 16 -47 Z"
# He sleeps, rolled up, his nose to the right.
SLEEPS = ("M-24 2 C-33 -3 -32 -14 -22 -18 C-13 -22 0 -21 8 -16 C12 -20 19 -21 24 -17 C29 -14 36 -10 37 -6 C37 -3 32 -2 28 -2 L20 2 Z"
          "M-24 2 C-34 3 -39 -3 -36 -9 C-34 -5 -30 -3 -24 -4 Z")
SLEEPS_EAR = "M17 -18 C11 -16 9 -8 13 -3 C18 -5 21 -12 20 -18 Z"
# The girl again, on a stool and bent over what she writes: head, dress, legs, arm.
WRITES = ("M2 -43 C-4 -42 -8 -47 -7 -53 C-7 -60 0 -63 6 -61 C12 -60 14 -54 13 -49 C12 -45 9 -42 5 -42 Z", "M-1 -44 C-7 -38 -12 -28 -13 -15 L12 -15 C17 -15 18 -20 15 -22 C10 -24 7 -26 7 -30 C7 -36 8 -40 6 -44 Z",
          "M5 -17 L8 -3 L7 1 L17 1 C17 -1 14 -2 13 -3 L12 -17 Z", "M2 -41 L13 -33 L22 -36 L23 -33 L13 -29 L-1 -36 Z")
# Other children, as big as the girl: one with braids, one with a cap. Each part is a shape of its own.
ARMS = ("M3 -42 L16 -35 L18 -36 L18 -33 L15 -32 L2 -37 Z", "M-6 -42 L-12 -30 L-10 -28 L-4 -36 Z")
BRAIDS = (GIRL, "M-8 -54 C-15 -52 -17 -43 -15 -36 L-11 -37 C-12 -43 -11 -47 -6 -50 Z")
CAP = ("M-4 -45 C-10 -47 -11 -54 -10 -58 C-8 -65 5 -66 8 -60 C10 -55 9 -48 5 -45 Z", "M5 -61 L15 -58 L15 -56 L5 -56 Z", "M-5 -46 C-8 -42 -9 -32 -9 -20 L8 -20 C8 -32 7 -42 3 -46 Z",
       "M-9 -22 L-10 -11 L-2 -11 L0 -18 L2 -11 L9 -11 L8 -22 Z", "M-8 -12 L-8 -2 L-10 0 L-3 0 L-3 -12 Z", "M3 -12 L5 -2 L4 0 L11 0 L9 -2 L8 -12 Z", *ARMS)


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


def small_rose(h, x, y, size, c, turn):
    """A cut rose that lies or is held: a stem away from the flower, and one leaf."""
    ex, ey = x + math.cos(turn) * size * 3.2, y + math.sin(turn) * size * 3.2
    a, _ = h.leaf(x + math.cos(turn) * size * 1.7, y + math.sin(turn) * size * 1.7, size * 1.3, turn - .8, 4)
    return stroke(h.line(f"M{x} {y} L{ex} {ey}", .5, 4), c["green"], max(1.4, size * .22)) + fill(a, c["green"]) + rose(h, x, y, size, c)


def curtain(c, x, y, wide, tall, side):
    """Half a curtain, tied back. side 1 hangs on the left, -1 on the right."""
    out, folds, tie = [], 7, .60
    at = lambda part, room: x + side * wide * part * room
    for i in range(folds):
        a, b = i / folds, (i + 1) / folds + .01
        d = (f"M{n(at(a, 1))} {y} C{n(at(a, 1))} {n(y + tall * .3)} {n(at(a, .5))} {n(y + tall * .4)} {n(at(a, .42))} {n(y + tall * tie)} C{n(at(a, .5))} {n(y + tall * .75)} {n(at(a, .56))} {n(y + tall * .9)} {n(at(a, .56))} {n(y + tall)}"
             f"L{n(at(b, .56))} {n(y + tall)} C{n(at(b, .56))} {n(y + tall * .9)} {n(at(b, .5))} {n(y + tall * .75)} {n(at(b, .42))} {n(y + tall * tie)} C{n(at(b, .5))} {n(y + tall * .4)} {n(at(b, 1))} {n(y + tall * .3)} {n(at(b, 1))} {y}Z")
        out.append(fill(d, c["red"] if i % 2 else c["red2"]))
    ty = y + tall * tie
    return "".join(out) + stroke(f"M{x} {n(ty - 5)} Q{n(at(.5, .42))} {n(ty + 9)} {n(at(1.03, .42))} {n(ty - 3)}", c["window"], 5)


def thanks(c, wide, high):
    """The last picture of a play: she holds out a rose, the dog has one too, and roses lie on the stage."""
    h = Hand(33)
    x, y, w, hh = 14, 14, wide - 28, high - 28
    m, big = x + w / 2, wide > 600
    floor_, front = y + hh - 74, y + hh - 24
    inside = [f'<rect x="{x}" y="{y}" width="{w}" height="{hh}" fill="url(#sky)"/>']
    inside.append(fill(f"M{x} {floor_ - 34}C{n(x + w * .3)} {floor_ - 62} {n(x + w * .6)} {floor_ - 14} {x + w} {floor_ - 44}L{x + w} {floor_ + 4}L{x} {floor_ + 4}Z", c["far"]))
    inside.append(f'<rect x="{x}" y="{floor_}" width="{w}" height="{front - floor_}" fill="{c["mid"]}"/>')
    inside.append(stroke("".join(f"M{n(m + (i - 8) * w / 17)} {floor_}L{n(m + (i - 8) * w / 13)} {front}" for i in range(17)) + f"M{x} {floor_}L{x + w} {floor_}", c["near"], 1.2, 'opacity=".6"'))
    inside.append(f'<circle cx="{n(m)}" cy="{floor_ - 44}" r="92" fill="{c["lamp"]}" opacity=".62"/><ellipse cx="{n(m)}" cy="{floor_ + 26}" rx="112" ry="17" fill="{c["lamp"]}" opacity=".5"/>')
    wing = w * (.26 if big else .24)
    inside += [curtain(c, x, y, wing, front - y, 1), curtain(c, x + w, y, wing, front - y, -1)]
    many = 9 if big else 5                                          # the short curtain above
    for i in range(many):
        a, b = x + w * i / many, x + w * (i + 1) / many
        d = f"M{n(a)} {y} L{n(a)} {y + 30} Q{n((a + b) / 2)} {y + 62} {n(b)} {y + 30} L{n(b)} {y}Z"
        inside.append(fill(d, c["red2"] if i % 2 else c["red"]) + stroke(f"M{n(a)} {y + 30} Q{n((a + b) / 2)} {y + 62} {n(b)} {y + 30}", c["window"], 2.6))
    long = FONT.length("Thank you", 30) + 40
    inside.append(stroke(f"M{n(m - long * .36)} {y + 30} V{y + 62} M{n(m + long * .36)} {y + 30} V{y + 62}", c["near"], 1.8))
    inside.append(f'<path d="{h.shape(f"M{m - long / 2} {y + 58} L{m + long / 2} {y + 58} L{m + long / 2} {y + 98} L{m - long / 2} {y + 98} Z", .8)}" fill="{LIGHT["page"]}" stroke="{c["near"]}" stroke-width="1.8"/>' + text("Thank you", m, y + 87, 30, LIGHT["red"], middle=True))
    size, gx, dx = 1.45, m + 34, m - 58
    inside.append(fill(place(SITS, dx, floor_ + 28, 1.3), c["near"]) + fill(place(SITS_EAR, dx, floor_ + 28, 1.3), c["mid"]) + small_rose(h, dx + 43, floor_ - 26, 7, c, 2.6))
    inside.append(fill(place(GIRL, gx, floor_ + 28, size), c["near"]) + small_rose(h, gx + 27, floor_ + 28 - 47 * size, 9, c, 1.75))
    spots = ((-.29, 14, .3), (-.21, 28, 2.8), (.19, 14, .2), (.25, 30, 2.9), (.32, 16, 3.4), (-.34, 30, -.1)) if big else ((-.36, 14, .5), (.36, 12, 2.7))
    inside += [small_rose(h, m + v * w, floor_ + up, h.r.uniform(7, 9), c, turn) for v, up, turn in spots]
    inside.append(f'<rect x="{x}" y="{front}" width="{w}" height="{y + hh - front}" fill="{c["near"]}"/>')
    for i in range(many + 2):                                       # the lamps along the edge
        a = x + w * (i + .5) / (many + 2)
        inside.append(f'<circle cx="{n(a)}" cy="{front + 1}" r="15" fill="{c["lamp"]}" opacity=".25"/>' + fill(f"M{n(a - 7)} {front + 4} A7 7 0 0 1 {n(a + 7)} {front + 4}Z", c["lamp"]))
    return picture(wide, high, framed(h, x, y, w, hh, c, "".join(inside), "frame", 70), "A girl on a stage holds out a rose, a dog beside her", defs(c))


def helpers(c, wide, high):
    """Others come up the hill to her, and everybody brings something else."""
    h = Hand(34)
    x, y, w, hh = 14, 14, wide - 28, high - 28
    big = wide > 600
    X, Y = lambda v: x + v * w, lambda v: y + hh - v
    way = lambda v: 38 + 24 * v + 4 * math.sin(v * 7)               # how high the hill is there
    inside = [f'<rect x="{x}" y="{y}" width="{w}" height="{hh}" fill="url(#sky)"/>']
    inside += [f'<circle cx="{n(X(.36))}" cy="{n(Y(168))}" r="{r}" fill="{c["sun"]}" opacity="{o}"/>' for r, o in ((82, .13), (58, .95))]
    inside.append(fill(f"M{x} {Y(74)}C{n(X(.25))} {Y(112)} {n(X(.45))} {Y(70)} {n(X(.68))} {Y(98)}C{n(X(.8))} {Y(112)} {n(X(.92))} {Y(104)} {x + w} {Y(98)}L{x + w} {y + hh}L{x} {y + hh}Z", c["far"]))
    for at, foot, tall, lean in ((.04, 50, 205, .07), (.60, 84, 105, -.05), (.985, 70, 190, -.1)) if big else ((.03, 50, 160, .02),):
        inside.append(fill(h.tree(X(at), Y(foot), tall, lean, 6), c["mid"]))
    inside.append(house(X(.87), Y(98), .78, c, (1, 3, 4, 6, 7, 9)) if big else house(X(.82), Y(98), .62, c | dict(near=c["mid"], mid=c["far"]), (1, 3, 4, 6, 7, 9)))
    inside.append(fill(f"M{x} {y + hh}" + "".join(f"L{n(X(i / 40))} {n(Y(way(i / 40)))}" for i in range(41)) + f"L{x + w} {y + hh}Z", c["near"]))
    size = 1.45 if big else 1.2

    def comes(at, parts, thing):
        px, py, s = X(at), Y(way(at)) + 3, size * h.r.uniform(.88, 1.0)
        on = lambda d, colour, more="": fill(place(d, px, py, s), colour, more)
        hx, hy, line = px + 18 * s, py - 34 * s, f'stroke="{c["near"]}" stroke-width="{n(1.1 * s)}"'
        body = "".join(on(d, c["near"]) for d in parts)
        if thing == "pencil":                                       # as long as he is tall, held upright
            return on("M15 -4 L21 -4 L21 -64 L15 -64 Z", c["red"], line) + on("M15 -64 L21 -64 L18 -75 Z", LIGHT["page"], line) + on("M17 -71 L19 -71 L18 -75 Z", c["near"]) + on("M15 -4 L21 -4 L21 1 L15 1 Z", c["red3"], line) + body
        if thing == "glass":
            return body + stroke(f"M{n(hx)} {n(hy + 4 * s)} L{n(hx + 5 * s)} {n(hy - 11 * s)}", c["near"], 3 * s) + f'<circle cx="{n(hx + 8 * s)}" cy="{n(hy - 19 * s)}" r="{n(9 * s)}" fill="{c["sun"]}" fill-opacity=".7" stroke="{c["near"]}" stroke-width="{n(2.4 * s)}"/>'
        if thing == "book":
            return on("M12 -47 L29 -44 L27 -26 L10 -29 Z", c["red"], line) + on("M27 -44 L29 -44 L27 -26 L25 -27 Z", LIGHT["page"], line) + body
        return girl(c, px, py, s) + body

    line_up = ((.13, BRAIDS, "lantern"), (.25, CAP, "pencil"), (.37, BRAIDS, "book"), (.49, CAP, "glass")) if big else ((.12, CAP, "pencil"), (.31, BRAIDS, "book"), (.49, CAP, "glass"))
    inside += [comes(*one) for one in line_up]
    gx, dx = (.665, .75) if big else (.71, .87)
    inside.append(girl(c, X(gx), Y(way(gx)) + 3, size, True))
    inside.append(fill(place(SITS, X(dx), Y(way(dx)) + 3, size * .9, True), c["near"]) + fill(place(SITS_EAR, X(dx), Y(way(dx)) + 3, size * .9, True), c["mid"]))
    return picture(wide, high, framed(h, x, y, w, hh, c, "".join(inside), "frame", 70), "Children come up a hill to a girl with a lantern, and bring things", defs(c))


def ring(h, x, y, wide, high, colour, thick):
    """A ring as one draws it by hand: round it once and a little further, never quite the same way."""
    way = [(x + wide * math.cos(-2.2 + i * .115) * (1 + i * .0022), y + high * math.sin(-2.2 + i * .115) * (1 + i * .0022)) for i in range(66)]
    return fill(h.brush(way, thick, .35, both=False), colour)


def note(h, x, y, wide, c, done):
    """A sheet on the line: what was ringed on it, and a tick when it is mended."""
    lean, high = h.r.uniform(-4, 4), wide * .78
    corner = lambda a, b: f"{n(x + a * wide / 2 + lean * b)} {n(y + b * high)}"
    out = [fill(f"M{corner(-1, 0)}L{corner(1, .02)}L{corner(.98, 1)}L{corner(-1, .97)}Z", c["page"], f'stroke="{c["near"]}" stroke-width="1.2"')]
    out.append(fill(f"M{corner(-.9, .92)}C{corner(-.3, .5)} {corner(.2, .74)} {corner(.9, .6)}L{corner(.9, .92)}Z", c["far"]))
    out.append(ring(h, x + lean * .4, y + high * .42, wide * .2, wide * .17, c["red"], 2.2))
    if done:
        out.append(fill(h.brush([(x - wide * .02, y + high * .72), (x + wide * .10, y + high * .9), (x + wide * .42, y + high * .34)], 4.6, .4, both=False), c["green"]))
    out += [f'<rect x="{n(x + s * wide * .32 - 1.6)}" y="{n(y - 5)}" width="3.2" height="10" fill="{c["mid"]}"/>' for s in (-1, 1)]
    return "".join(out)


def testing(c, wide, high):
    """She has found what is wrong in the picture and rings it. What is mended already hangs on the line behind her."""
    h = Hand(35)
    x, y, w, hh = 14, 14, wide - 28, high - 28
    big = wide > 600
    X, Y = lambda v: x + v * w, lambda v: y + hh - v
    inside = [f'<rect x="{x}" y="{y}" width="{w}" height="{hh}" fill="url(#sky)"/>']
    inside += [f'<circle cx="{n(X(.17 if big else .16))}" cy="{n(Y(186 if big else 212))}" r="{r}" fill="{c["sun"]}" opacity="{o}"/>' for r, o in ((60, .13), (40, .95))]
    inside.append(fill(f"M{x} {Y(80)}C{n(X(.2))} {Y(106)} {n(X(.4))} {Y(66)} {n(X(.62))} {Y(88)}C{n(X(.78))} {Y(104)} {n(X(.9))} {Y(80)} {x + w} {Y(92)}L{x + w} {y + hh}L{x} {y + hh}Z", c["far"]))
    for at, foot, tall, lean in ((.045, 46, 210, .06), (.965, 44, 225, -.05), (.665, 52, 205, .04)) if big else ((.03, 46, 170, .03),):
        inside.append(fill(h.tree(X(at), Y(foot), tall, lean, 6), c["mid"]))
    inside.append(fill(f"M{x} {Y(46)}C{n(X(.25))} {Y(60)} {n(X(.45))} {Y(38)} {n(X(.62))} {Y(44)}C{n(X(.78))} {Y(50)} {n(X(.9))} {Y(40)} {x + w} {Y(52)}L{x + w} {y + hh}L{x} {y + hh}Z", c["near"]))
    if big:                                                         # the line between two trees
        a, b = (X(.675), Y(176)), (X(.95), Y(182))
        sag = lambda t: (a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t + 40 * t * (1 - t))
        inside.append(stroke("M" + "L".join(f"{n(px)} {n(py)}" for px, py in (sag(i / 16) for i in range(17))), c["near"], 1.6))
        inside += [note(h, *sag(t), 50, c, done) for t, done in ((.19, True), (.5, True), (.81, False))]
    ex, foot, cw, ch = X(.455 if big else .60), Y(42), 176 if big else 158, 122 if big else 110
    top = foot - 56 - ch
    for d in (f"M{n(ex - 14)} {n(top - 18)}L{n(ex - cw * .42)} {n(foot + 3)}", f"M{n(ex + 14)} {n(top - 18)}L{n(ex + cw * .42)} {n(foot + 3)}", f"M{n(ex)} {n(top - 14)}L{n(ex + 6)} {n(foot - 4)}"):
        inside.append(stroke(d, c["near"], 5.5))
    inside.append(fill(f"M{n(ex - cw / 2 - 5)} {n(top + ch)}L{n(ex + cw / 2 + 5)} {n(top + ch)}L{n(ex + cw / 2 + 5)} {n(top + ch + 7)}L{n(ex - cw / 2 - 5)} {n(top + ch + 7)}Z", c["near"]))
    left = ex - cw / 2                                              # the picture: a house on a hill, and its moon hangs before the roof
    inside.append(f'<rect x="{n(left)}" y="{n(top)}" width="{cw}" height="{ch}" fill="{c["page"]}" stroke="{c["near"]}" stroke-width="3"/>')
    inside.append(fill(f"M{n(left + 6)} {n(top + ch - 6)}L{n(left + 6)} {n(top + ch - 24)}C{n(left + cw * .3)} {n(top + ch - 40)} {n(left + cw * .6)} {n(top + ch - 20)} {n(left + cw - 6)} {n(top + ch - 32)}L{n(left + cw - 6)} {n(top + ch - 6)}Z", c["far"]))
    inside.append(house(left + cw * .64, top + ch - 27, .44, c | dict(near=c["mid"] if not c["dark"] else c["far"]), (1, 3, 4, 6, 7, 9)))
    mx, my = left + cw * .25, top + ch * .38
    inside.append(f'<circle cx="{n(mx)}" cy="{n(my)}" r="11" fill="{c["lamp"] if c["dark"] else c["red3"]}" opacity=".9"/>' + f'<circle cx="{n(mx + 5)}" cy="{n(my - 3)}" r="9.5" fill="{c["page"]}"/>')
    inside.append(ring(h, mx, my, 25, 22, c["red"], 4.2))
    size = 1.5 if big else 1.32
    gx, gy = left - (34 if big else 26), Y(43)
    hand_, tip = (gx + 18 * size, gy - 34 * size), (mx - 22, my + 11)
    inside.append(stroke(f"M{n(hand_[0] - 8)} {n(hand_[1] + 9)}L{n(tip[0])} {n(tip[1])}", c["near"], 3.4) + stroke(f"M{n(tip[0] - 5)} {n(tip[1] + 6)}L{n(tip[0])} {n(tip[1])}", c["red"], 5))
    inside.append(fill(place(GIRL, gx, gy, size), c["near"]))
    dx, dy, ds = (X(.622), Y(41), 1.2) if big else (X(.93), Y(42), 1.05)
    inside.append(fill(place(SITS, dx, dy, ds, True), c["near"]) + fill(place(SITS_EAR, dx, dy, ds, True), c["mid"]))
    return picture(wide, high, framed(h, x, y, w, hh, c, "".join(inside), "frame", 70), "A girl rings something in a picture on an easel, a dog watches, and three sheets hang on a line", defs(c))


def writing(c, wide, high):
    """She writes the day down by the light of her lantern. Her dog has heard it all and sleeps."""
    h = Hand(39)
    x, y, w, hh = 14, 14, wide - 28, high - 28
    big = wide > 600
    X, Y = lambda v: x + v * w, lambda v: y + hh - v
    inside = [f'<rect x="{x}" y="{y}" width="{w}" height="{hh}" fill="url(#sky)"/>']
    inside += [f'<circle cx="{n(X(.80 if big else .82))}" cy="{n(Y(190 if big else 214))}" r="{r}" fill="{c["sun"]}" opacity="{o}"/>' for r, o in ((58, .13), (38, .95))]
    inside.append(fill(f"M{x} {Y(88)}C{n(X(.2))} {Y(70)} {n(X(.4))} {Y(108)} {n(X(.62))} {Y(84)}C{n(X(.78))} {Y(68)} {n(X(.9))} {Y(98)} {x + w} {Y(84)}L{x + w} {y + hh}L{x} {y + hh}Z", c["far"]))
    if big:
        inside.append(house(X(.20), Y(76), .74, c | dict(near=c["mid"]), (4,)))      # one window still has light
    for at, foot, tall, lean in ((.045, 50, 205, .07), (.955, 50, 220, -.07), (.345, 56, 150, .05)) if big else ((.96, 50, 190, -.06),):
        inside.append(fill(h.tree(X(at), Y(foot), tall, lean, 6), c["mid"]))
    inside.append(fill(f"M{x} {Y(46)}C{n(X(.25))} {Y(58)} {n(X(.42))} {Y(42)} {n(X(.62))} {Y(43)}C{n(X(.78))} {Y(44)} {n(X(.9))} {Y(40)} {x + w} {Y(52)}L{x + w} {y + hh}L{x} {y + hh}Z", c["near"]))
    gx, gy, s = X(.47 if big else .25), Y(44), 2.05 if big else 1.8
    at = lambda px, py: (gx + px * s, gy + py * s)
    lx, ly = at(54, -40)
    inside += [f'<circle cx="{n(lx)}" cy="{n(ly)}" r="{n(r * s)}" fill="{c["lamp"]}" opacity="{o}"/>' for r, o in ((44, .20), (25, .34), (12, .5))]
    inside.append(fill(place("M14 -31 L68 -31 L68 -27.5 L14 -27.5 Z M18 -28 L21 -28 L19.5 2 L17 2 Z M62 -28 L65 -28 L66 2 L63.5 2 Z M44 -28 L62 -28 L62 -20 L44 -20 Z", gx, gy, s), c["near"]))      # the desk
    inside.append(fill(place("M-17 -16 L5 -16 L5 -13.5 L-17 -13.5 Z M-15 -14 L-12.5 -14 L-14 2 L-16.5 2 Z M1 -14 L3.5 -14 L5 2 L2.5 2 Z", gx, gy, s), c["near"]))                               # and the stool
    inside.append(fill(place("M23 -32.5 L40 -33.5 L42 -31 L25 -31 Z", gx, gy, s), c["page"]))
    inside.append(f'<rect x="{n(lx - 4 * s)}" y="{n(ly - 4 * s)}" width="{n(8 * s)}" height="{n(13 * s)}" rx="2" fill="{c["lamp"]}" stroke="{c["near"]}" stroke-width="{n(1.5 * s)}"/>'
                  + stroke(f"M{n(lx - 4 * s)} {n(ly - 4 * s)}C{n(lx - 3 * s)} {n(ly - 12 * s)} {n(lx + 3 * s)} {n(ly - 12 * s)} {n(lx + 4 * s)} {n(ly - 4 * s)}", c["near"], 1.2 * s))
    inside.append(stroke("M{} {}L{} {}".format(*map(n, (*at(21, -36), *at(29, -32.5)))), c["red"], 1.7 * s))              # the pencil: red, like all that is written here
    for part in WRITES:
        inside.append(fill(place(part, gx, gy, s), c["near"]))
    for px, turn in ((-34, .5), (-48, -.3), (76, .2)) if big else ((78, .2),):                                          # what is finished lies about
        fx, fy = at(px, 6)
        inside.append(fill(f"M{n(fx - 13)} {n(fy + 3 * turn)}L{n(fx + 9)} {n(fy - 4)}L{n(fx + 17)} {n(fy + 3)}L{n(fx - 6)} {n(fy + 8 + 3 * turn)}Z", c["page"], 'opacity=".9"'))
        inside.append(stroke(f"M{n(fx - 5)} {n(fy + 2)}L{n(fx + 7)} {n(fy - 1)}M{n(fx - 2)} {n(fy + 5)}L{n(fx + 10)} {n(fy + 1.5)}", c["red"], 1.2))
    dx, dy, ds = X(.775 if big else .84), Y(41), 1.7 if big else 1.25
    inside.append(fill(place(SLEEPS, dx, dy, ds, True), c["near"]) + fill(place(SLEEPS_EAR, dx, dy, ds, True), c["mid"]))
    for k, (zx, zy, size) in enumerate(((-34, -30, 15), (-27, -42, 19), (-37, -56, 24)) if big else ((-26, -30, 14), (-19, -42, 18))):
        inside.append(text("z", dx + zx * ds, dy + zy * ds, size, c["near"]))
    return picture(wide, high, framed(h, x, y, w, hh, c, "".join(inside), "frame", 70), "A girl writes at a desk by the light of a lantern, and a dog sleeps beside her", defs(c))


def yard(c):
    """The backyard, and hide and seek: she looks round with her lantern, and somebody stands behind the washing. A plate for the front page."""
    h = Hand(36)
    x, y, w, hh = 14, 14, 332, 300
    X, Y = lambda v: x + v, lambda v: y + hh - v
    inside = [f'<rect x="{x}" y="{y}" width="{w}" height="{hh}" fill="url(#sky)"/>']
    inside += [f'<circle cx="{X(82)}" cy="{Y(222)}" r="{r}" fill="{c["sun"]}" opacity="{o}"/>' for r, o in ((56, .13), (37, .95))]
    inside.append(fill(h.tree(X(318), Y(80), 215, -.08, 6), c["mid"]))
    for i in range(22):                                             # the fence
        a, top = X(-4 + i * 16), Y(134 + h.r.uniform(-4, 4))
        inside.append(fill(f"M{n(a)} {Y(60)}L{n(a)} {n(top + 7)}L{n(a + 6.5)} {n(top)}L{n(a + 13)} {n(top + 7)}L{n(a + 13)} {Y(60)}Z", c["far"]))
    inside.append(f'<rect x="{x}" y="{Y(112)}" width="{w}" height="6" fill="{c["far"]}"/>')
    inside.append(fill(f"M{x} {Y(66)}C{X(90)} {Y(78)} {X(210)} {Y(62)} {X(w)} {Y(74)}L{X(w)} {Y(0)}L{x} {Y(0)}Z", c["near"]))
    rope = lambda v: 196 - 22 * (1 - ((v - 212) / 92) ** 2)         # how high the line hangs there, between its two posts
    inside.append(stroke(f"M{X(120)} {Y(60)}V{Y(202)}M{X(110)} {Y(196)}H{X(130)}M{X(304)} {Y(60)}V{Y(202)}M{X(294)} {Y(196)}H{X(314)}", c["near"], 4.5))
    inside.append(stroke("M" + "L".join(f"{X(v)} {n(Y(rope(v)))}" for v in range(120, 305, 8)), c["near"], 1.6))
    inside.append("".join(fill(place(d, X(214), Y(64), 1.45, True), c["near"]) for d in CAP))   # who hides there: his feet can be seen
    for a, b, low in ((168, 258, 84), (268, 294, 132), (132, 158, 140)):
        d = h.shape(f"M{X(a)} {n(Y(rope(a)))} L{X((a + b) / 2)} {n(Y(rope((a + b) / 2)))} L{X(b)} {n(Y(rope(b)))} L{X(b + 2)} {Y(low)} L{X((a + b) / 2)} {Y(low - 4)} L{X(a - 2)} {Y(low + 1)} Z", 1.1, 7)
        inside.append(f'<path d="{d}" fill="{c["sun"]}" stroke="{c["near"]}" stroke-width="1.6"/>')
        inside += [f'<rect x="{n(X(v) - 1.5)}" y="{n(Y(rope(v)) - 5)}" width="3" height="9" fill="{c["mid"]}"/>' for v in (a + 5, b - 5)]
        if low == 84:                                               # and his shadow on the sheet
            inside.append("".join(fill(place(part, X(214), Y(64), 1.45, True), c["far"] if not c["dark"] else c["soft"]) for part in CAP[:4]))
    inside.append(girl(c, X(62), Y(66), 1.55))
    return picture(360, 328, framed(h, x, y, w, hh, c, "".join(inside), "p4", 80), "A girl with a lantern in a yard, and a child hides behind the washing", defs(c))


def changed(c, wide, high):
    """The same house twice: as it was, and with light in it. A stem with roses grows between the two."""
    h = Hand(37)
    x, y, w, hh = 14, 14, wide - 28, high - 28
    big = wide > 600
    half, Y = w / 2, lambda v: y + hh - v
    inside = [f'<rect x="{x}" y="{y}" width="{w}" height="{hh}" fill="url(#sky)"/>']
    for side in (0, 1):
        a = x + side * half
        X = lambda v: a + v * half
        now = side == 1
        seed = Hand(38)                                             # both sides are drawn by the same hand
        inside.append(f'<clipPath id="side{side}"><rect x="{n(a)}" y="{y}" width="{n(half)}" height="{hh}"/></clipPath><g clip-path="url(#side{side})">')
        inside += [f'<circle cx="{n(X(.20))}" cy="{n(Y(196))}" r="{r}" fill="{c["sun"]}" opacity="{o if now else o * .55}"/>' for r, o in ((50, .13), (32, .95))]
        inside.append(fill(f"M{n(a)} {Y(86)}C{n(X(.3))} {Y(112)} {n(X(.6))} {Y(80)} {n(a + half)} {Y(102)}L{n(a + half)} {y + hh}L{n(a)} {y + hh}Z", c["far"]))
        inside.append(house(X(.56), Y(74), .82 if big else .58, c, (0, 1, 3, 4, 6, 7, 8, 9) if now else ()))
        inside.append(fill(seed.tree(X(.92 if big else .95), Y(60), 170 if big else 130, -.06, 6), c["mid"]))
        inside.append(fill(f"M{n(a)} {Y(58)}C{n(X(.3))} {Y(78)} {n(X(.7))} {Y(84)} {n(a + half)} {Y(58)}L{n(a + half)} {y + hh}L{n(a)} {y + hh}Z", c["near"]))
        if now:
            spots = (.10, .19, .28, .37, .63, .72, .81, .90) if big else (.16, .28, .74, .87)
            for v in spots:                                         # and in front of it everything blooms
                inside.append(small_rose(h, X(v), Y(36 + h.r.uniform(-4, 12)), h.r.uniform(8, 10), c, 1.57 + h.r.uniform(-.2, .2)))
            at = .17 if big else .20
            inside.append(girl(c, X(at), Y(66), 1.15 if big else 1.0))
        else:
            inside.append(f'<rect x="{n(a)}" y="{y}" width="{n(half)}" height="{hh}" fill="{c["near"]}" opacity=".30"/>')
        inside.append("</g>")
        word = "1.5" if now else "2006"
        long, mid = FONT.length(word, 21) + 24, X(.5)
        inside.append(f'<rect x="{n(mid - long / 2)}" y="{Y(36)}" width="{n(long)}" height="25" rx="2" fill="{LIGHT["page"]}" stroke="{c["near"]}" stroke-width="1.4"/>' + text(word, mid, Y(36) + 19, 21, LIGHT["red"] if now else LIGHT["ink"], middle=True))
    m = x + half
    inside.append(vine(h, f"M{n(m)} {y + hh + 4} C{n(m - 16)} {Y(200)} {n(m + 16)} {Y(120)} {n(m)} {y - 4}", c, 8, [(.16, .3, 24), (.34, 3.4, 24), (.52, -.3, 22), (.70, 3.6, 20), (.86, -.4, 18)], [(.25, 11, 1), (.60, 13, 1), (.80, 9, .8)]))
    return picture(wide, high, framed(h, x, y, w, hh, c, "".join(inside), "frame", 70), "The same house twice, dark and with light in it", defs(c))


def playing(c, wide, high):
    """The first version: the door of the old house stands open at last, light falls out on the way, and the two go in."""
    h = Hand(41)
    x, y, w, hh = 14, 14, wide - 28, high - 28
    big = wide > 600
    X, Y = lambda v: x + v * w, lambda v: y + hh - v
    inside = [f'<rect x="{x}" y="{y}" width="{w}" height="{hh}" fill="url(#sky)"/>']
    inside += [f'<circle cx="{n(X(.15))}" cy="{n(Y(190 if big else 216))}" r="{r}" fill="{c["sun"]}" opacity="{o}"/>' for r, o in ((56, .13), (37, .95))]
    inside.append(fill(f"M{x} {Y(84)}C{n(X(.2))} {Y(110)} {n(X(.4))} {Y(70)} {n(X(.62))} {Y(92)}L{x + w} {Y(96)}L{x + w} {y + hh}L{x} {y + hh}Z", c["far"]))
    for at, foot, tall, lean in ((.05, 46, 200, .06), (.33, 50, 150, -.04)) if big else ((.06, 46, 170, .03),):
        inside.append(fill(h.tree(X(at), Y(foot), tall, lean, 6), c["mid"]))
    ground = Y(46)
    inside.append(fill(f"M{x} {Y(46)}C{n(X(.2))} {Y(56)} {n(X(.4))} {Y(44)} {n(X(.5))} {ground}L{x + w} {ground}L{x + w} {y + hh}L{x} {y + hh}Z", c["near"]))
    dx, dw, dh = X(.68 if big else .66), 78 if big else 70, 142 if big else 134                    # the front of the house, and its door
    wall = X(.5 if big else .38)
    inside.append(fill(f"M{n(wall)} {ground}L{n(wall)} {y - 4}L{x + w} {y - 4}L{x + w} {ground}Z", c["mid"]))
    top = ground - dh
    door = lambda a, b, up: f"M{n(a)} {n(ground)}L{n(a)} {n(up + 26)}Q{n((a + b) / 2)} {n(up - 12)} {n(b)} {n(up + 26)}L{n(b)} {n(ground)}Z"
    inside.append(fill(door(dx - dw / 2 - 9, dx + dw / 2 + 9, top - 9), c["near"]) + fill(door(dx - dw / 2, dx + dw / 2, top), c["window"]))
    inside.append(f'<circle cx="{n(dx)}" cy="{n(ground - dh * .5)}" r="{n(dh * .85)}" fill="{c["lamp"]}" opacity=".10"/>')
    inside.append(fill(f"M{n(dx + dw / 2)} {n(ground)}L{n(dx + dw / 2)} {n(top + 26)}L{n(dx + dw / 2 + 34)} {n(top + 12)}L{n(dx + dw / 2 + 34)} {n(ground + 12)}Z", c["near"]))
    inside.append(f'<circle cx="{n(dx + dw / 2 + 27)}" cy="{n(ground - dh * .42)}" r="3" fill="{c["lamp"]}"/>')
    inside.append(f'<path d="M{n(dx - dw / 2)} {n(ground)}L{n(dx + dw / 2)} {n(ground)}L{n(dx - dw * .3)} {y + hh}L{n(dx - dw * 2.5)} {y + hh}Z" fill="{c["lamp"]}" opacity=".30"/>')
    for i, wx in enumerate((X(.555), X(.86), X(.94)) if big else (X(.95),)):                       # windows, one of them lit
        lit = i != 1
        inside.append(f'<rect x="{n(wx - 11)}" y="{n(top + 14)}" width="22" height="36" rx="3" fill="{c["window"] if lit else c["near"]}"/>'
                      + stroke(f"M{n(wx)} {n(top + 14)}L{n(wx)} {n(top + 50)}M{n(wx - 11)} {n(top + 31)}L{n(wx + 11)} {n(top + 31)}", c["near"], 2.4))
    inside.append(fill(place(GIRL, dx - 4, ground + 3, 1.5 if big else 1.4), c["near"]))         # in the middle of the light
    a, b, ds = dx - dw * (1.35 if big else 1.3), ground + 6, 1.4 if big else 1.2
    inside.append(fill(place(DOG, a, b, ds), c["near"]) + fill(place(EAR, a, b, ds), c["mid"]))
    for i in range(3 if big else 2):                                # roses beside the door
        inside.append(rose(h, dx + dw * (1.35 + i * .5) if big else dx + dw * (.95 + i * .3), ground - 8 + (i % 2) * 7, 12, c, 1))
    return picture(wide, high, framed(h, x, y, w, hh, c, "".join(inside), "frame", 70), "The door of the old house stands open", defs(c))


# Four dresses, hung up at 0,0: each part is a shape of its own, and the name of its colour.
CUT = "M-11 6 L11 6 L25 24 L17 31 L12 25 L25 78 L-25 78 L-12 25 L-17 31 L-25 24 Z"
DRESSES = (
    ((CUT, "soft"), ("M-3 6 L3 6 L2 12 L-2 12 Z", "red")),
    ((CUT, "near"), ("M-18 52 L18 52 L19 56 L-19 56 Z", "white"), ("M-21 64 L21 64 L22 68 L-22 68 Z", "white")),
    ((CUT, "red2"), ("M-14 36 L14 36 L25 78 L-25 78 Z", "green")),
    ((CUT, "white"), ("M-2 34 L2 34 L2 38 L6 38 L6 42 L2 42 L2 46 L-2 46 L-2 42 L-6 42 L-6 38 L-2 38 Z", "red")),
)


def outfits(c, wide, high):
    """What she can wear, on a line between two trees. She looks up at it, and he has got hold of a sleeve."""
    h = Hand(43)
    x, y, w, hh = 14, 14, wide - 28, high - 28
    big = wide > 600
    X, Y = lambda v: x + v * w, lambda v: y + hh - v
    inside = [f'<rect x="{x}" y="{y}" width="{w}" height="{hh}" fill="url(#sky)"/>']
    inside += [f'<circle cx="{n(X(.86))}" cy="{n(Y(196 if big else 222))}" r="{r}" fill="{c["sun"]}" opacity="{o}"/>' for r, o in ((52, .13), (34, .95))]
    inside.append(fill(f"M{x} {Y(80)}C{n(X(.2))} {Y(104)} {n(X(.4))} {Y(68)} {n(X(.62))} {Y(90)}C{n(X(.78))} {Y(104)} {n(X(.9))} {Y(82)} {x + w} {Y(94)}L{x + w} {y + hh}L{x} {y + hh}Z", c["far"]))
    inside.append(house(X(.90 if big else .86), Y(88), .5, c | dict(near=c["mid"]), (1, 4, 6)))
    for at, tall, lean in ((.035, 215, .04), (.73 if big else .97, 205, -.04)):
        inside.append(fill(h.tree(X(at), Y(44), tall, lean, 6), c["mid"]))
    inside.append(fill(f"M{x} {Y(46)}C{n(X(.25))} {Y(58)} {n(X(.45))} {Y(40)} {n(X(.62))} {Y(46)}C{n(X(.78))} {Y(52)} {n(X(.9))} {Y(42)} {x + w} {Y(52)}L{x + w} {y + hh}L{x} {y + hh}Z", c["near"]))
    a, b = (X(.045), Y(196)), (X(.72 if big else .96), Y(200))
    sag = lambda t: (a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t + 60 * t * (1 - t))
    inside.append(stroke("M" + "L".join(f"{n(px)} {n(py)}" for px, py in (sag(i / 20) for i in range(21))), c["near"], 1.8))
    size = 1.22 if big else 1.02
    for i, t in enumerate((.13, .32, .51, .70) if big else (.13, .37, .62, .86)):
        px, py = sag(t)
        inside.append(stroke(f"M{n(px - 13 * size)} {n(py + 8 * size)}L{n(px)} {n(py + 1)}L{n(px + 13 * size)} {n(py + 8 * size)}", c["near"], 2))
        for d, colour in DRESSES[i]:
            inside.append(f'<path d="{place(d, px, py + 2, size)}" fill="{(c["ink"] if c["dark"] else c["page"]) if colour == "white" else c[colour]}" stroke="{c["near"]}" stroke-width="1.6" stroke-linejoin="round"/>')
    gx = X(.62 if big else .74)
    inside.append(fill(place(GIRL, gx, Y(44), 1.35 if big else 1.0, True), c["near"]))
    dx = X(.82) if big else X(.30)
    inside.append("".join(fill(place(d, dx, Y(45), 1.2 if big else 1.0, True), c["near"]) for d in (SITS, SITS_EAR)))
    return picture(wide, high, framed(h, x, y, w, hh, c, "".join(inside), "frame", 70), "What she can wear, on a line", defs(c))


SHELVES = [["Combat", "Movement", "Enemies", "Doors", "Models", "Tools"], [""] * 6]
HEADS = {
    "questions": lambda c: questions(c, 830, 290), "questions-phone": lambda c: questions(c, 390, 300),
    "code": lambda c: code(c, 830, 290, SHELVES), "code-phone": lambda c: code(c, 390, 320, [["Combat", "Movement", "Doors"], ["Enemies", "Models", "Tools"], [""] * 3]),
    "thanks": lambda c: thanks(c, 830, 290), "thanks-phone": lambda c: thanks(c, 390, 300),
    "helpers": lambda c: helpers(c, 830, 290), "helpers-phone": lambda c: helpers(c, 390, 300),
    "testing": lambda c: testing(c, 830, 290), "testing-phone": lambda c: testing(c, 390, 300),
    "changed": lambda c: changed(c, 830, 290), "changed-phone": lambda c: changed(c, 390, 300),
    "writing": lambda c: writing(c, 830, 290), "writing-phone": lambda c: writing(c, 390, 300),
    "playing": lambda c: playing(c, 830, 290), "playing-phone": lambda c: playing(c, 390, 300),
    "outfits": lambda c: outfits(c, 830, 290), "outfits-phone": lambda c: outfits(c, 390, 300),
    "yard": yard,
}


def main() -> None:
    for name, drawer in HEADS.items():
        save(name, drawer(LIGHT), drawer(DARK))


if __name__ == "__main__":
    main()
