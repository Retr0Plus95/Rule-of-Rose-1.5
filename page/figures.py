"""The drawn figures of the diary, one for each day that needs one: a function named after the day."""

from __future__ import annotations

import math

from ink import *

WIDE, HIGH = 430, 250


def footprints(h, way, red, size=1.0, every=22):
    """Steps along a way, left and right in turn."""
    line, out, k = flat(way, 2)[0], [], 0
    for i in range(6, len(line) - 1, round(every / 2)):
        (ax, ay), (bx, by) = line[i], line[i + 1]
        t, s = math.atan2(by - ay, bx - ax), 5 if k % 2 else -5
        k += 1
        out.append(fill(h.shape("M-6 0 C-6 -4 -1 -4 1 -3 C5 -4 8 -2 8 0 C8 3 4 4 1 3 C-2 4 -6 4 -6 0 Z", .2, 3, x=ax - s * math.sin(t), y=ay + s * math.cos(t), turn=t, size=size), red))
    return "".join(out)


def wall(h, x1, y1, x2, y2, ink):
    dx, dy = (0, 8) if y1 == y2 else (8, 0)
    return stroke(h.line(f"M{x1} {y1} L{x2} {y2}", .6) + h.line(f"M{x1 + dx} {y1 + dy} L{x2 + dx} {y2 + dy}", .6) + h.line(f"M{x1} {y1} L{x1 + dx} {y1 + dy}", .2) + h.line(f"M{x2} {y2} L{x2 + dx} {y2 + dy}", .2), ink, 1.9)


def open_door(h, x, y, wide, ink):
    """A door in a wall that runs from left to right, seen from above; its leaf stands open."""
    leaf = wide * .98
    a = -1.15
    ex, ey = x + leaf * math.cos(a), y + leaf * math.sin(a)
    out = stroke(h.line(f"M{x} {y + 4} L{ex} {ey}", .4) + h.line(f"M{x + 5} {y + 5} L{ex + 5} {ey + 2} L{ex} {ey}", .4), ink, 1.8)
    return out + stroke(h.line(f"M{x + wide} {y} C{x + wide} {y - wide * .5} {x + wide * .8} {y - wide * .84} {ex + 4} {ey + 1}", .3), ink, 1.2, 'stroke-dasharray="3 5"')


def girl_above(h, x, y, turn, c):
    """Jennifer from above: hair, shoulders, and where her face is."""
    out = fill(h.shape("M-9 -19 C2 -23 10 -14 9 0 C10 14 2 23 -9 19 C-15 10 -15 -10 -9 -19 Z", .4, 3, x=x, y=y, turn=turn), c["red"])
    return out + fill(h.shape("M-9 0 C-9 -12 9 -12 9 0 C9 12 -9 12 -9 0 Z", .3, 3, x=x, y=y, turn=turn), c["ink"]) + fill(h.shape("M8 -3 L14 0 L8 3 Z", .1, 2, x=x, y=y, turn=turn), c["ink"])


def camera(h, x, y, turn, c, far=70, wide=.42):
    body = h.shape("M-12 -8 L8 -8 L8 8 L-12 8 Z", .3, 4, x=x, y=y, turn=turn) + h.shape("M8 -4 L15 -8 L15 8 L8 4 Z", .2, 4, x=x, y=y, turn=turn)
    rays = "".join(h.line(f"M{x + 17 * math.cos(turn)} {y + 17 * math.sin(turn)} L{x + far * math.cos(turn + s * wide)} {y + far * math.sin(turn + s * wide)}", .5) for s in (-1, 1))
    return stroke(rays, c["soft"], 1.4, 'stroke-dasharray="5 6"') + f'<path d="{body}" fill="{c["page"]}" stroke="{c["ink"]}" stroke-width="1.8"/>'


def day_2026_12_23(c):
    """Three ways to see her."""
    h, ink = Hand(23), c["ink"]
    out = [wall(h, 48, 36, 382, 36, ink), wall(h, 374, 44, 374, 214, ink), wall(h, 48, 206, 374, 206, ink), wall(h, 48, 44, 48, 206, ink)]
    out += [camera(h, 84, 68, .52, c, 150, .30), camera(h, 158, 142, -.10, c, 74, .30), girl_above(h, 246, 134, -.10, c)]
    out.append(stroke("".join(h.line(f"M{262} {132} L{352} {132 - 9 + s * 40}", .5) for s in (-1, 1)), c["soft"], 1.4, 'stroke-dasharray="5 6"'))
    for word, x, y in (("a", 70, 106), ("b", 152, 178), ("c", 266, 164)):
        out.append(text(word, x, y, 22, c["red"]))
    return "".join(out)


def day_2026_12_24(c):
    """Where she fell, and where she wakes."""
    h, ink = Hand(24), c["ink"]
    way = "M96 104 C120 136 150 122 190 130 C240 140 262 176 318 172"
    out = [wall(h, 40, 82, 70, 82, ink), wall(h, 130, 82, 390, 82, ink), open_door(h, 70, 82, 60, ink), footprints(h, way, c["red"], 1, 22)]
    # what she held: an iron pipe on the floor, and a petal beside it
    out.append(stroke(h.line("M322 196 L374 158", .5), ink, 6.5) + stroke(h.line("M324 195 L372 159", .3), c["page"], 2.2))
    out.append(fill(h.shape("M-11 0 C-10 -9 7 -11 12 -2 C13 5 3 9 -4 7 C-9 6 -11 4 -11 0 Z", .3, 3, x=338, y=148, turn=-.5), c["red"], f'stroke="{ink}" stroke-width="1.2"'))
    back = "M318 212 C240 238 118 226 86 142"
    out.append(stroke(h.line(back, .8), c["soft"], 1.8, 'stroke-dasharray="7 7"') + stroke(h.line("M78 158 L85 139 L99 153", .4), c["soft"], 1.8))
    out += [text("a", 384, 204, 22, c["red"]), text("b", 56, 128, 22, c["red"])]
    return "".join(out)


def day_2026_12_25(c):
    """Through the door."""
    h, ink = Hand(25), c["ink"]
    out = [wall(h, 56, 128, 168, 128, ink), wall(h, 240, 128, 372, 128, ink), open_door(h, 168, 128, 72, ink)]
    out.append(footprints(h, "M84 206 C140 206 176 178 212 134 C236 100 262 74 338 70", c["red"], 1.05, 23))
    out += [text("A", 70, 180, 24, ink), text("B", 344, 106, 24, ink)]
    return "".join(out)


def day_2026_12_26(c):
    """The child's round, and she behind the end of a bed."""
    h, ink = Hand(26), c["ink"]
    out = [wall(h, 40, 34, 390, 34, ink), wall(h, 40, 34, 40, 214, ink), wall(h, 40, 214, 214, 214, ink), wall(h, 286, 214, 390, 214, ink), wall(h, 382, 34, 382, 214, ink), open_door(h, 214, 214, 72, ink)]
    for x in (84, 292):                                             # two beds, their heads to the wall
        out.append(f'<path d="{h.shape(f"M{x} 48 L{x + 54} 48 L{x + 54} 128 L{x} 128 Z", .8, 5)}" fill="{c["page"]}" stroke="{ink}" stroke-width="1.8"/>')
        out.append(stroke(h.line(f"M{x + 7} 56 L{x + 47} 56 L{x + 47} 72 L{x + 7} 72 L{x + 7} 55", .6) + h.line(f"M{x} 84 L{x + 54} 84", .6), c["soft"], 1.4))
    out.append(footprints(h, "M250 206 C246 170 238 146 214 128 C198 116 186 104 180 88", c["red"], .72, 17))
    rays = "".join(h.line(f"M{176 + 14 * math.cos(a)} {78 + 14 * math.sin(a)} L{176 + 84 * math.cos(a)} {78 + 84 * math.sin(a)}", .5) for a in (-.52, .52))
    out.append(stroke(rays, c["soft"], 1.4, 'stroke-dasharray="5 6"'))
    out.append(fill(h.shape("M-7 -12 C2 -15 7 -9 6 0 C7 9 2 15 -7 12 C-11 6 -11 -6 -7 -12 Z", .3, 3, x=176, y=78), c["soft"]) + fill(h.shape("M-7 0 C-7 -9 7 -9 7 0 C7 9 -7 9 -7 0 Z", .2, 3, x=176, y=78), ink))
    out.append(girl_above(h, 319, 152, -math.pi / 2, c) + text("a", 350, 164, 22, c["red"]))
    return "".join(out)


def shoe(h, x, y, c, lift=0.0, colour=None):
    """A leg and its shoe, from the side."""
    leg = h.line(f"M{x - 6} {y - 118 - lift * .3} L{x - 5} {y - 20 - lift}", .5) + h.line(f"M{x + 9} {y - 118 - lift * .3} L{x + 8} {y - 20 - lift}", .5)
    return stroke(leg, c["ink"], 1.9) + fill(h.shape("M-9 -22 C-3 -25 6 -25 11 -21 C13 -11 24 -11 35 -6 C39 -2 37 1 34 1 L-10 1 C-13 -6 -12 -15 -9 -22 Z", .3, 3, x=x, y=y - lift), colour or c["ink"])


def day_2026_12_27(c):
    """One foot stands, the other taps."""
    h, ink = Hand(27), c["ink"]
    out = [stroke(h.line("M44 206 L388 206", .7) + "".join(h.line(f"M{x} 207 L{x - 12} 220", .4) for x in range(64, 390, 26)), ink, 1.8), shoe(h, 138, 204, c), shoe(h, 268, 204, c, 26, c["red"])]
    out += [stroke("".join(h.line(f"M{x} {204 - k * 9} C{x + 5} {200 - k * 9} {x + 5} {194 - k * 9} {x} {190 - k * 9}", .3) for k in range(3) for x in (318, 330)), c["soft"], 1.7)]
    return "".join(out + [text("a", 96, 188, 22, c["red"]), text("b", 354, 180, 22, c["red"])])


def day_2026_12_28(c):
    """A barrel between two who don't meet."""
    h, ink = Hand(28), c["ink"]
    out = [stroke(h.line("M40 210 L392 210", .7), ink, 1.9), f'<path d="{h.shape("M184 208 C174 180 174 150 184 124 L240 124 C250 150 250 180 240 208 Z", .8, 5)}" fill="{c["page"]}" stroke="{ink}" stroke-width="2"/>',
           stroke(h.line("M178 146 L246 146", .5) + h.line("M178 186 L246 186", .5) + h.line("M203 124 L201 208", .5) + h.line("M222 124 L223 208", .5), c["soft"], 1.5)]
    # she, small behind it: hair, a bent back, a skirt on the floor
    out += [fill(h.shape("M-16 0 C-20 -26 -8 -44 8 -42 C20 -34 22 -14 24 0 Z", .4, 3, x=130, y=208), c["red"]), fill(h.shape("M-11 0 C-11 -14 11 -14 11 0 C11 13 -11 13 -11 0 Z", .3, 3, x=142, y=158), ink)]
    # he, with ears
    out += [fill(h.shape("M-15 0 C-13 -34 -12 -50 0 -52 C12 -50 13 -34 15 0 Z", .4, 3, x=334, y=208), ink), fill(h.shape("M-14 0 C-14 -17 14 -17 14 0 C14 15 -14 15 -14 0 Z", .3, 3, x=334, y=146), ink)]
    out += [fill(h.shape("M-4 0 C-9 -22 -6 -36 0 -38 C6 -34 6 -20 4 0 Z", .2, 3, x=334 + d, y=136, turn=d * .02), ink) for d in (-8, 8)]
    out.append(stroke("".join(h.line(f"M316 {144 + k} L74 {y}", .6) for k, y in ((-3, 62), (2, 116))), c["soft"], 1.4, 'stroke-dasharray="5 6"'))
    return "".join(out + [text("a", 94, 192, 22, c["red"]), text("b", 366, 164, 22, c["red"])])


def day_2026_12_30(c):
    """Blows along the time: even ones, and frightened ones."""
    h, ink = Hand(30), c["ink"]
    out = []
    for y, beats in ((104, [(74 + 44 * k, 44) for k in range(7)]), (204, [(74, 44), (126, 38), (164, 66), (244, 30), (276, 40), (350, 24)])):
        out.append(stroke(h.line(f"M52 {y} L384 {y}", .6) + h.line(f"M374 {y - 7} L386 {y} L374 {y + 7}", .4), ink, 1.8))
        out += [stroke(h.line(f"M{x} {y - 2} L{x + (0 if y < 150 else (k % 3 - 1) * 5)} {y - tall}", .5), c["red"] if y > 150 else ink, 5) for k, (x, tall) in enumerate(beats)]
    return "".join(out + [text("a", 32, 92, 22, c["red"]), text("b", 32, 192, 22, c["red"])])


def day_2026_12_31(c):
    """The same circle in short steps and in long ones."""
    h, ink = Hand(31), c["ink"]
    ring = lambda x: f"M{x - 62} 122 C{x - 62} 86 {x - 34} 60 {x} 60 C{x + 34} 60 {x + 62} 86 {x + 62} 122 C{x + 62} 158 {x + 34} 184 {x} 184 C{x - 26} 184 {x - 48} 170 {x - 57} 148"
    out = [footprints(h, ring(122), c["soft"], .8, 10), footprints(h, ring(308), c["red"], 1.15, 25), girl_above(h, 122, 122, 0, c), girl_above(h, 308, 122, 0, c)]
    return "".join(out + [text("a", 48, 60, 22, ink), text("b", 234, 60, 22, ink)])


def figure(day: str):
    """The drawer of a day's figure, or None."""
    drawer = globals().get("day_" + day.replace("-", "_"))
    return (lambda c, alt: picture(WIDE, HIGH, sheet(c, WIDE, HIGH, False) + drawer(c), alt, defs(c))) if drawer else None


def remark(c, words: str) -> str:
    """What the teacher wrote below it, in red crayon."""
    h = Hand(len(words))
    room = 350
    while room > 60 and len(FONT.wrap(words, 27, room - 6)) == len(FONT.wrap(words, 27, 350)):    # lines of about the same length
        room -= 6
    lines_ = FONT.wrap(words, 27, room)
    high = 30 + 32 * len(lines_)
    red = "#c0392f" if not c["dark"] else "#e8776c"
    body = "".join(text(line, 195, 36 + 32 * i, 27, red, middle=True) for i, line in enumerate(lines_))
    long = max(FONT.length(line, 27) for line in lines_)
    under = stroke(h.line(f"M{195 - long * .46} {high - 13} C{195 - long * .1} {high - 19} {195 + long * .2} {high - 8} {195 + long * .47} {high - 16}", .9), red, 2.6)
    return picture(390, high + 8, f'<g transform="rotate(-2 195 {high / 2})" filter="url(#wax)">{body}{under}</g>', "", grain("wax", .42, .24, .46, 1.8, 7))
