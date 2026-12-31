#!/usr/bin/env python3
"""The things that stand in the backyard and lead to it (design/backyard.md), as models for the game: papers on a wall, mud, prints and thread on the
ground, the kennel, the loose earth, the bolt. Made from our own pictures in mods/ror15/yard/ (tools/yardart.py draws them); nothing comes from the disc.

    python3 tools/yard.py            makes what is older than its picture or this file. Every start of the game does this by itself
    python3 tools/yard.py --all      all anew

Where they stand is in mods/ror15/yard/places.txt. The game reads that again a second after it was changed.
"""
from __future__ import annotations

import math
import os
import random
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import models
import playtest

ROOT = Path(__file__).resolve().parent.parent
ART = ROOT / "mods/ror15/yard"
OUT = playtest.HOME.parent / "things/models"


def triangle(a, b, c, uv):
    n = models.straight(a, b, c)
    return tuple((tuple(map(float, p)), n, tuple(map(float, t))) for p, t in zip((a, b, c), uv))


def face(a, b, c, d, uv=((0, 0), (1, 0), (1, 1), (0, 1)), both: bool = False) -> list:
    """Four corners in the order of the picture's: left top, right top, right bottom, left bottom."""
    out = [triangle(a, b, c, (uv[0], uv[1], uv[2])), triangle(a, c, d, (uv[0], uv[2], uv[3]))]
    return out + ([triangle(c, b, a, (uv[2], uv[1], uv[0])), triangle(d, c, a, (uv[3], uv[2], uv[0]))] if both else [])


def hangs(wide: float, high: float) -> list:
    """Upright, seen from +z; its foot on the ground. y goes down in the game, so whoever looks along -z has +x on the left."""
    w = -wide / 2
    return face((-w, -high, 0), (w, -high, 0), (w, 0, 0), (-w, 0, 0), both=True)


def lies(wide: float, far: float) -> list:
    """On the ground, its top towards -z."""
    w, f = -wide / 2, far / 2
    return face((-w, 0, -f), (w, 0, -f), (w, 0, f), (-w, 0, f), both=True)


def box(low, high, uv=(0, 0, 1, 1), tall: bool = False) -> list:
    """A board or a bar. tall: the grain of the picture runs up and down."""
    (x0, y0, z0), (x1, y1, z1), (u0, v0, u1, v1) = low, high, uv
    st = ((u0, v0), (u1, v0), (u1, v1), (u0, v1)) if not tall else ((u0, v0), (u0, v1), (u1, v1), (u1, v0))
    return [t for f in (((x0, y0, z1), (x1, y0, z1), (x1, y1, z1), (x0, y1, z1)), ((x1, y0, z0), (x0, y0, z0), (x0, y1, z0), (x1, y1, z0)), ((x1, y0, z1), (x1, y0, z0), (x1, y1, z0), (x1, y1, z1)),
                        ((x0, y0, z0), (x0, y0, z1), (x0, y1, z1), (x0, y1, z0)), ((x0, y0, z0), (x1, y0, z0), (x1, y0, z1), (x0, y0, z1)), ((x0, y1, z1), (x1, y1, z1), (x1, y1, z0), (x0, y1, z0))) for t in face(*f, st)]


WOOD, DARK = (0.02, 0.02, 0.72, 0.98), (0.80, 0.1, 0.96, 0.9)          # where on the kennel's picture its boards are, and its inside


def kennel() -> list:
    """80 wide, 100 deep, 92 high; its door looks to +z."""
    w, d, wall, top = 36.0, 46.0, -52.0, -92.0
    u0, v0, u1, v1 = WOOD
    out = []
    side = ((u0, v0), (u1, v0), (u1, v1), (u0, v1))
    for x, a, b in ((w, d, -d), (-w, -d, d)):                           # the long sides, and the same from inside
        out += face((x, wall, a), (x, wall, b), (x, 0, b), (x, 0, a), side, both=True)
    for z in (d, -d):                                                   # front and back: a wall with a gable
        a, b = (-w, w) if z > 0 else (w, -w)
        if z < 0:
            out += face((a, wall, z), (b, wall, z), (b, 0, z), (a, 0, z), side, both=True)
        else:                                                           # the door is left open in the middle
            m = 0.5 * (u0 + u1)
            out += face((a, wall, z), (-17, wall, z), (-17, 0, z), (a, 0, z), ((u0, v0), (m - 0.17, v0), (m - 0.17, v1), (u0, v1)), both=True)
            out += face((17, wall, z), (b, wall, z), (b, 0, z), (17, 0, z), ((m + 0.17, v0), (u1, v0), (u1, v1), (m + 0.17, v1)), both=True)
            out += face((-17, wall, z), (17, wall, z), (17, -42, z), (-17, -42, z), ((m - 0.17, v0), (m + 0.17, v0), (m + 0.17, v0 + 0.2), (m - 0.17, v0 + 0.2)), both=True)
        out.append(triangle((a, wall, z), (0, top + 6, z), (b, wall, z), ((u0, v1), ((u0 + u1) / 2, v0), (u1, v1))))
        out.append(triangle((b, wall, z), (0, top + 6, z), (a, wall, z), ((u1, v1), ((u0 + u1) / 2, v0), (u0, v1))))
    u, v, s, t = DARK
    out += face((-w + 1, wall, d - 22), (w - 1, wall, d - 22), (w - 1, 0, d - 22), (-w + 1, 0, d - 22), ((u, v), (s, v), (s, t), (u, t)))        # no light gets further in
    for x in (-1, 1):                                                   # the roof: two slopes of boards, a hand's width over the walls
        a, b = (x * 47, wall + 9), (0, top)
        front, back = d + 9, -d - 7
        corners = ((b[0], b[1], back), (b[0], b[1], front), (a[0], a[1], front), (a[0], a[1], back))
        out += face(*(corners if x > 0 else (corners[1], corners[0], corners[3], corners[2])), side, both=True)
        lower = tuple((p[0], p[1] + 4, p[2]) for p in corners)
        out += face(corners[1], lower[1], lower[2], corners[2], side, both=True) + face(corners[2], lower[2], lower[3], corners[3], side, both=True)
    out += box((-6, top - 3, -d - 7), (6, top + 3, d + 9), (u0, v0, u1, v0 + 0.2))
    out += box((-16, -3, d), (16, 0, d + 5), (u0, v0, u1, v0 + 0.2))
    return out


def ceiling(wide: float, far: float) -> list:
    """Over a whole room, seen from below; in many pieces, because the lamps light it corner by corner."""
    n = 14
    x, z = [wide * (i / n - 0.5) for i in range(n + 1)], [far * (i / n - 0.5) for i in range(n + 1)]
    u, v = wide / 256, far / 256
    return [t for i in range(n) for k in range(n)
            for t in face((x[i], 0, z[k + 1]), (x[i + 1], 0, z[k + 1]), (x[i + 1], 0, z[k]), (x[i], 0, z[k]),
                          ((i / n * u, (k + 1) / n * v), ((i + 1) / n * u, (k + 1) / n * v), ((i + 1) / n * u, k / n * v), (i / n * u, k / n * v)))]


def heap(wide: float, far: float, high: float, hole: float = 0.0, seed: int = 3) -> list:
    """Loose earth: a low heap with lumps; with a hole in it when somebody has dug."""
    r, n = random.Random(seed), 9
    lumps = [[r.uniform(0.7, 1.25) for _ in range(n + 1)] for _ in range(n + 1)]

    def at(i, k):
        x, z = i / n * 2 - 1, k / n * 2 - 1
        away = math.hypot(x, z)
        up = max(math.cos(min(away, 1) * math.pi / 2), 0) * lumps[i][k]
        if hole:
            up = max(math.exp(-((away - 0.66) / 0.2) ** 2), 0) * 1.3 * lumps[i][k] if away > hole else -0.02
        return (x * wide / 2 * (0.94 + 0.06 * lumps[i][k]), -up * high, z * far / 2 * (0.94 + 0.06 * lumps[k][i]))
    out = []
    for i in range(n):
        for k in range(n):
            if math.hypot((i + 0.5) / n * 2 - 1, (k + 0.5) / n * 2 - 1) < 1.02:
                out += face(at(i, k), at(i + 1, k), at(i + 1, k + 1), at(i, k + 1), ((i / n, k / n), ((i + 1) / n, k / n), ((i + 1) / n, (k + 1) / n), (i / n, (k + 1) / n)), both=True)
    return out


def button(r: float = 2.6) -> list:
    """A round one, a little domed, towards +z: it catches the light from everywhere."""
    out = []
    for i in range(10):
        a, b = i / 10 * math.tau, (i + 1) / 10 * math.tau
        spot = lambda t: (math.cos(t) * r, math.sin(t) * r, 0.0)
        flat = lambda t: (0.5 + math.cos(t) * 0.45, 0.5 + math.sin(t) * 0.45)
        out += [triangle((0, 0, 1.4), spot(a), spot(b), ((0.5, 0.5), flat(a), flat(b))), triangle((0, 0, 1.4), spot(b), spot(a), ((0.5, 0.5), flat(b), flat(a)))]
    return out


def bolt(drawn: bool) -> list:
    """A bar in two staples on the door, its end in a third one on the frame. +x is where the frame is; it hangs on what is behind it (-z)."""
    by = -13.0 if drawn else 0.0
    out = box((-17, -10.5, 0), (9, -0.5, 1.0), (0, 0, 1, 1)) + box((13, -10, 0), (21, -1, 1.0), (0, 0, 0.5, 1))         # the plates
    for x in (-13, 3, 15):
        out += box((x, -9.5, 0.5), (x + 3.5, -1.5, 4.8), (0.2, 0.2, 0.6, 0.8))
    out += box((-18 + by, -7.2, 1.4), (19 + by, -3.8, 4.4), (0, 0.3, 1, 0.5))
    return out + box((-9 + by, -5, 4), (-6.6 + by, 1.5, 7.5), (0.3, 0.3, 0.6, 0.9))                                     # its handle


def pulled(which: dict) -> list:
    """Drawers of the small cabinet that stand out of it: (across, down) and how many cm. Its front is 50.8 wide and 33.5 high; the foot of the thing is the middle of its lower edge."""
    wide, high, out = 50.8 / 3, 33.5 / 4, []
    for (across, down), far in which.items():
        x0, y0 = -25.4 + (across - 1) * wide + 0.7, -33.5 + (down - 1) * high + 0.6
        x1, y1 = x0 + wide - 1.4, y0 + high - 1.2
        out += face((x0, y0, far), (x1, y0, far), (x1, y1, far), (x0, y1, far), ((0.01, 0.02), (0.49, 0.02), (0.49, 0.98), (0.01, 0.98)))          # its front
        side = ((0.52, 0.55), (0.98, 0.55), (0.98, 0.95), (0.52, 0.95))
        for x in (x0, x1):
            out += face((x, y0 + 1, 0), (x, y0 + 1, far), (x, y1, far), (x, y1, 0), side, both=True)
        out += face((x0, y1, 0), (x1, y1, 0), (x1, y1, far), (x0, y1, far), side, both=True)
        out += face((x0, y0 + 2.6, 0), (x1, y0 + 2.6, 0), (x1, y0 + 2.6, far - 0.8), (x0, y0 + 2.6, far - 0.8), ((0.55, 0.05), (0.95, 0.05), (0.95, 0.45), (0.55, 0.45)), both=True)       # the dark in it
        out += face((x0, y0, far - 0.8), (x1, y0, far - 0.8), (x1, y0, far), (x0, y0, far), side, both=True)
    return out


# The five bottles of the Sickroom: how thick each is at which height, cm, from below. Whoever sees only its outline knows which one it is; tools/yardart.py draws them after the same numbers.
BOTTLES = {
    "tall": ((0, 0), (0, 3.4), (0.6, 3.7), (12.5, 3.7), (14.6, 2.4), (15.6, 1.5), (21.6, 1.4), (21.6, 2.1), (23, 2.1), (23, 0)),
    "ball": ((0, 0), (0, 3.0), (1.2, 5.0), (4.6, 6.4), (8, 5.0), (9.8, 2.2), (10.6, 1.6), (13.2, 1.5), (13.2, 2.3), (14.8, 2.3), (14.8, 0)),
    "squat": ((0, 0), (0, 5.4), (0.6, 5.8), (6.4, 5.8), (7.6, 4.9), (7.6, 5.5), (9.6, 5.5), (9.6, 0)),
    "waist": ((0, 0), (0, 4.0), (1, 4.9), (4.6, 5.0), (7.6, 2.2), (9, 2.1), (12, 4.3), (14.4, 3.4), (15.8, 1.4), (17.6, 1.3), (17.6, 2.0), (19.2, 2.0), (19.2, 0)),
    "cone": ((0, 0), (0, 6.2), (0.8, 6.4), (11.6, 1.7), (15.4, 1.4), (15.4, 2.1), (17, 2.1), (17, 0)),
}


def turned(profile, sides: int = 12, high: float = 0.0, low: float = 0.0) -> list:
    """What a potter or a glassblower makes: the profile once round. The picture goes round it from its back, so the middle of the picture looks towards +z; its height is the picture's."""
    high, out = high or profile[-1][0], []                       # high, low: from where to where its picture goes, when it is a part of something
    slopes = [(a, b) for a, b in zip(profile, profile[1:])]

    def spot(h, r, i):
        way = i / sides * math.tau + math.pi
        return (math.sin(way) * r, -h, math.cos(way) * r)

    def corner(h, r, i, k):                                     # its normal is that of the piece it belongs to: edges stay edges, and round is round
        (h0, r0), (h1, r1) = slopes[k]
        way, dh, dr = i / sides * math.tau + math.pi, h1 - h0, r1 - r0
        far = math.hypot(dh, dr) or 1.0
        return (spot(h, r, i), (math.sin(way) * dh / far, dr / far, math.cos(way) * dh / far), (i / sides, 1 - (h - low) / (high - low)))
    for k, ((h0, r0), (h1, r1)) in enumerate(slopes):
        for i in range(sides):
            a, b, c, d = corner(h1, r1, i, k), corner(h1, r1, i + 1, k), corner(h0, r0, i + 1, k), corner(h0, r0, i, k)
            out += ([(a, b, c)] if r1 else []) + ([(a, c, d)] if r0 else [])
    return out


def drawer(wide: float, high: float, deep: float) -> list:
    """A drawer that stands out of a cabinet: its front at +z, open above; its foot is the middle of the lower edge of the cabinet's front."""
    w, wood, inside = wide / 2, ((0.02, 0.02), (0.98, 0.02), (0.98, 0.48), (0.02, 0.48)), ((0.02, 0.52), (0.98, 0.52), (0.98, 0.98), (0.02, 0.98))
    out = face((-w, -high, deep), (w, -high, deep), (w, 0, deep), (-w, 0, deep), wood)
    out += face((w, -high, deep - 1), (-w, -high, deep - 1), (-w, 0, deep - 1), (w, 0, deep - 1), inside)
    out += face((-w, -high, deep - 1), (w, -high, deep - 1), (w, -high, deep), (-w, -high, deep), inside, both=True)
    for x in (-w, w):
        out += face((x, -high + 1, -4), (x, -high + 1, deep), (x, 0, deep), (x, 0, -4), inside, both=True)
    out += face((-w, -1, -4), (w, -1, -4), (w, -1, deep), (-w, -1, deep), inside, both=True)
    return out


# The doll of the Sewing Room, as tall as Jennifer: how thick it is at which height, cm. From its waist down it stands on a turned leg.
TORSO = ((60, 0), (60, 13), (68, 16.5), (80, 17), (92, 14), (100, 12), (110, 14), (120, 15.5), (128, 15.5), (134, 13), (138, 8), (141, 5), (145, 4.6), (148, 7.4), (153, 10), (160, 10.6), (167, 8.8), (171, 5), (173, 0))
DEEP = 0.70                                                     # nobody is as deep as wide; only the head is


def flattened(shape: list, deep: float = DEEP, neck: float = 141.0) -> list:
    def one(p):
        t = min(max((-p[1] - neck) / 8.0, 0.0), 1.0)
        return (p[0], p[1], p[2] * (deep + (1 - deep) * t))
    return [tuple((one(p), n, uv) for p, n, uv in t) for t in shape]


def round_part(profile, sides: int = 16, waves: int = 0, wave: float = 0.0) -> list:
    """Like turned(), but its foot may be in the air, and its lower edge can lie in folds. The picture goes round it once and is as high as the part."""
    low, high, out = profile[0][0], profile[-1][0], []

    def spot(h, r, i):
        way = i / sides * math.tau + math.pi
        r += wave * (1 - (h - low) / (high - low)) * math.cos(way * waves) if waves else 0.0
        return (math.sin(way) * r, -h, math.cos(way) * r)

    for (h0, r0), (h1, r1) in zip(profile, profile[1:]):
        for i in range(sides):
            a, b, c, d = spot(h1, r1, i), spot(h1, r1, i + 1), spot(h0, r0, i + 1), spot(h0, r0, i)
            v1, v0 = 1 - (h1 - low) / (high - low), 1 - (h0 - low) / (high - low)
            out += face(a, b, c, d, ((i / sides, v1), ((i + 1) / sides, v1), ((i + 1) / sides, v0), (i / sides, v0)), both=True)
    return out


def tube(points, r0: float, r1: float, sides: int = 8) -> list:
    """Along these points, from thick to thin; the picture goes round it and along it."""
    rings, far = [], [0.0]
    for a, b in zip(points, points[1:]):
        far.append(far[-1] + math.dist(a, b))
    for k, p in enumerate(points):
        a, b = points[max(k - 1, 0)], points[min(k + 1, len(points) - 1)]
        d = [b[i] - a[i] for i in range(3)]; n = math.hypot(*d) or 1.0; d = [v / n for v in d]
        side = (0.0, 0.0, 1.0) if abs(d[2]) < 0.9 else (1.0, 0.0, 0.0)
        u = (d[1] * side[2] - d[2] * side[1], d[2] * side[0] - d[0] * side[2], d[0] * side[1] - d[1] * side[0]); n = math.hypot(*u); u = tuple(v / n for v in u)
        w = (d[1] * u[2] - d[2] * u[1], d[2] * u[0] - d[0] * u[2], d[0] * u[1] - d[1] * u[0])
        r = r0 + (r1 - r0) * far[k] / max(far[-1], 0.01)
        rings.append([tuple(p[i] + r * (math.cos(t) * u[i] + math.sin(t) * w[i]) for i in range(3)) for t in (math.tau * j / sides for j in range(sides + 1))])
    out = []
    for k in range(len(points) - 1):
        for j in range(sides):
            v0, v1 = far[k] / far[-1], far[k + 1] / far[-1]
            out += face(rings[k][j], rings[k][j + 1], rings[k + 1][j + 1], rings[k + 1][j], ((j / sides, v0), ((j + 1) / sides, v0), ((j + 1) / sides, v1), (j / sides, v1)), both=True)
    return out


def doll() -> list: return flattened(turned(TORSO, 16))


def doll_body() -> list: return flattened(turned((*(p for p in TORSO if p[0] <= 145), (146, 4.2), (146, 0)), 16, 173))


def doll_head() -> list:
    """It turns on its neck (src/ror15/sewing.cpp), so it is as deep there as wide."""
    return turned(((144, 0), (144, 4.8), *(p for p in TORSO if p[0] > 145)), 16, 173, 144)


def doll_leg() -> list: return turned(((0, 0), (0, 17), (2.4, 17), (4, 9), (6, 3), (30, 2.2), (34, 3.4), (38, 2.2), (60, 2.4), (60, 0)), 12)


def doll_skirt(raw: bool) -> list:
    """From the waist to below the knee, where Jennifer's ends."""
    return flattened(round_part(((44, 32 if raw else 30), (60, 27 if raw else 25), (80, 20.5), (92, 16.5 if raw else 15.2), (100, 14.5 if raw else 13)), 28, 7, 3.4 if raw else 2.0), 0.78, 500)


def doll_top(raw: bool) -> list:
    more = 2.2 if raw else 1.0
    return flattened(round_part(((99, 12.2 + more), (110, 14 + more), (120, 15.5 + more), (128, 15.5 + more), (134.5, 13 + more), (138.6, 8.4 + more), (140.5, 6 + more * 0.6)), 18), 0.72, 500)


def doll_collar() -> list: return flattened(round_part(((132.6, 11.8), (136, 10.6), (139.4, 8.2), (142, 5.6)), 20), 0.80, 500)


def doll_sleeves() -> list:
    out = []
    for side in (-1, 1):
        out += tube([(side * 8, -126.5, 0), (side * 14, -127, 0), (side * 18.5, -124.5, 0), (side * 21.5, -117, 0.5), (side * 23, -106, 1), (side * 24, -92, 3), (side * 24.5, -78, 6)], 6.6, 4.6, 10)
    return out


# The red thread of the Sewing Room, in the room's own centimetres (x, how high, z). Each piece ends where the next stop is. mods/ror15/yard/places.txt has the middle of each: python3 tools/yard.py --thread
THREAD_RUNS = {
    "red-1": ((914, 1, 104), (936, 1, 116), (962, 1, 140), (978, 1, 172), (966, 1, 206), (953, 3, 200), (950.5, 60, 199), (950, 97, 198.5), (946, 100.4, 198), (934, 100.4, 194)),
    "red-2": ((936, 100.4, 206), (948, 100.4, 210), (950.5, 96, 211), (953, 40, 212), (957, 1, 214), (990, 1, 236), (1030, 1, 220), (1046, 1, 176), (1040, 1, 132), (1066, 1, 92), (1096, 1, 58), (1111, 3, 46), (1114, 46, 45), (1117, 52.4, 44), (1130, 52.4, 42)),
    "red-3": ((1130, 52.4, 32), (1117, 52.4, 28), (1114, 46, 27), (1111, 2, 27), (1086, 1, 60), (1068, 1, 112), (1070, 1, 170), (1086, 1, 236), (1132, 1, 262), (1176, 1, 268), (1212, 1, 262), (1244, 4, 266), (1247, 60, 268), (1248, 83, 269), (1253, 85.6, 271), (1262, 85.6, 282)),
    "red-4": ((1262, 85.6, 330), (1253, 85.6, 338), (1248, 83, 340), (1246, 40, 341), (1236, 1, 342), (1196, 1, 336), (1160, 1, 346), (1142, 1, 362), (1138, 4, 372), (1138, 70, 374), (1138, 81, 375), (1140, 83.6, 380), (1152, 83.6, 398)),
    # when the dress is done: from the ironing board out under the door into the hallway 199, along the passage and round the corner, under the door to the next stairs (180)
    "red-5": ((1166, 83.6, 398), (1152, 83.6, 398), (1140, 83.6, 380), (1138, 81, 375), (1138, 70, 374), (1138, 4, 373), (1131, 1, 362), (1098, 1, 330), (1062, 1, 276), (1004, 1, 262), (962, 1, 214), (964, 1, 160), (938, 1, 112), (916, 1, 101), (894, 1, 100)),
    "red-6": ((904, 1, 100), (878, 1, 101), (838, 1, 92), (806, 1, 58), (812, 1, 6), (794, 1, -44), (770, 1, -70), (764, 1, -100), (784, 1, -116), (800, 1, -92), (792, 1, -70), (786, 1, -120), (800, 1, -190), (796, 1, -262), (810, 1, -330)),
    "red-7": ((810, 1, -330), (816, 1, -384), (790, 1, -436), (736, 1, -452), (684, 1, -440), (640, 1, -462), (590, 1, -446), (540, 1, -452), (512, 1, -450), (494, 1, -450)),
}


def softly(points, times: int = 2) -> list:
    """A thread has no corners."""
    points = list(points)
    for _ in range(times):
        points = [points[0], *[tuple(a[i] * f + b[i] * (1 - f) for i in range(3)) for a, b in zip(points, points[1:]) for f in (0.75, 0.25)], points[-1]]
    return points


def middle(run: str) -> tuple[float, float]:
    way = softly(THREAD_RUNS[run])
    return tuple(round((min(p[i] for p in way) + max(p[i] for p in way)) / 2, 1) for i in (0, 2))


def red_run(run: str) -> list:
    x, z = middle(run)
    thick = 0.5 if run in ("red-6", "red-7") else 0.34          # nobody stands near it there: it lies on dark boards, seen from the end of a passage
    return tube([(a - x, -h, b - z) for a, h, b in softly(THREAD_RUNS[run])], thick, thick, 5)


def wheel(r: float = 4.3) -> list:
    """The hand wheel of the machine, turning round its x axis: five spokes, so that one sees it turn."""
    out, n = [], 18
    for i in range(n):
        a, b = math.tau * i / n, math.tau * (i + 1) / n
        for s, t in ((r, r - 1.3),):
            p = [(x, math.cos(w) * q, math.sin(w) * q) for w in (a, b) for q in (s, t) for x in (-0.9, 0.9)]
            out += face(p[0], p[1], p[5], p[4], both=True) + face(p[2], p[3], p[7], p[6], both=True) + face(p[0], p[2], p[6], p[4], both=True) + face(p[1], p[3], p[7], p[5], both=True)
    for i in range(5):
        a = math.tau * i / 5
        c, s = math.cos(a), math.sin(a)
        p = [(x, c * q - s * w, s * q + c * w) for q in (0.0, r - 1) for w in (-0.7, 0.7) for x in (-0.5, 0.5)]
        out += face(p[0], p[2], p[6], p[4], both=True) + face(p[1], p[3], p[7], p[5], both=True)
    return out


def flatpiece(wide: float) -> list:
    """A piece of cloth on a table, a little arched, so that the light finds it."""
    out, n, w = [], 4, wide / 2
    for i in range(n):
        x0, x1 = -w + wide * i / n, -w + wide * (i + 1) / n
        y0, y1 = (-1.6 * math.cos((x / w) * math.pi / 2) - 0.2 for x in (x0, x1))
        out += face((x0, y0, -w), (x1, y1, -w), (x1, y1, w), (x0, y0, w), ((i / n, 0), ((i + 1) / n, 0), ((i + 1) / n, 1), (i / n, 1)), both=True)
    return out


def atlas():
    """The kennel's boards, and beside them the dark inside of it."""
    from PIL import Image
    whole = Image.new("RGBA", (256, 128))
    whole.paste(Image.open(ART / "wood.png").convert("RGBA").resize((192, 128)), (0, 0))
    whole.paste(Image.open(ART / "dark.png").convert("RGBA").resize((64, 128)), (192, 0))
    return whole


# name: its picture, how wide and high that is in the game, its shape
THINGS = {
    "poster": ("poster", (256, 256), lambda: hangs(48, 64)),
    "poster-whole": ("poster-whole", (256, 256), lambda: hangs(48, 64)),
    "mud": ("flat-mud", (256, 128), lambda: hangs(34, 17)),
    "crumbs": ("flat-crumbs", (128, 128), lambda: lies(62, 62)),
    "prints": ("flat-prints", (128, 256), lambda: lies(46, 92)),
    "thread": ("flat-thread", (64, 256), lambda: lies(23, 92)),
    "toy": ("flat-toy", (128, 128), lambda: lies(44, 44)),
    "mended": ("flat-mended", (128, 128), lambda: hangs(40, 46)),
    "eye": ("brass", (32, 32), button),
    # not called "earth": the game never draws a model of that name, why is not known
    "soil": ("earth", (128, 128), lambda: heap(96, 82, 19)),
    "dug": ("earth", (128, 128), lambda: heap(112, 98, 15, 0.42)),
    "kennel": (atlas, (256, 128), kennel),
    "bolt-shut": ("iron", (64, 64), lambda: bolt(False)),
    "bolt-drawn": ("iron", (64, 64), lambda: bolt(True)),
    "cloth": ("flat-cloth", (128, 128), lambda: hangs(26, 28)),
    "feet": ("flat-feet", (128, 256), lambda: lies(40, 80)),
    # the boy upstairs waters the pots on the balcony, and his shoes are wet afterwards (src/ror15/tricks.cpp); a print dries in two steps
    "shoe": ("flat-shoe", (64, 128), lambda: lies(14, 28)),
    "shoe-dries": ("flat-shoe-dries", (64, 128), lambda: lies(14, 28)),
    "shoe-dry": ("flat-shoe-dry", (64, 128), lambda: lies(14, 28)),
    "loose": ("flat-loose", (64, 256), lambda: lies(34, 136)),     # a board that creaks
    "puddle": ("flat-puddle", (256, 256), lambda: lies(150, 120)),
    "ceiling-194": ("plaster", (128, 128), lambda: ceiling(1290, 1502)),
    "ceiling-195": ("plaster", (128, 128), lambda: ceiling(704, 750)),
    "ceiling-196": ("plaster", (128, 128), lambda: ceiling(704, 936)),
    "face": ("flat-face", (128, 128), lambda: hangs(17, 17)),
    "face-low": ("flat-face", (128, 128), lambda: hangs(24, 24)),
    "glow": ("flat-glow", (128, 128), lambda: hangs(150, 130)),
    "note": ("flat-note", (64, 64), lambda: hangs(7, 7)),
    "button": ("flat-button", (64, 64), lambda: lies(9, 9)),
    "shell": ("flat-shell", (64, 64), lambda: lies(10, 10)),
    "tooth": ("flat-tooth", (64, 64), lambda: lies(8, 8)),
    "moth": ("flat-moth", (64, 64), lambda: lies(12, 12)),
    "ribbon": ("flat-ribbon", (64, 64), lambda: lies(17, 17)),
    "plank": ("flat-plank", (256, 128), lambda: lies(64, 22)),
    "sweet": ("flat-sweet", (64, 64), lambda: lies(17, 13)),
    "hanky": ("flat-hanky", (64, 64), lambda: lies(17, 17)),
    "ajar": ("drawer-wood", (128, 64), lambda: pulled({(1, 2): 3.4})),
    # all but one: the lavatory's stays shut. Before that place lies something of the room itself, and nothing that stands out of it there is drawn
    "drawers": ("drawer-wood", (128, 64), lambda: pulled({(1, 1): 9, (2, 1): 12.5, (3, 1): 7, (1, 2): 13, (2, 2): 8.5, (3, 2): 11, (1, 3): 6.5, (2, 3): 13.5, (1, 4): 12, (2, 4): 7.5, (3, 4): 14})),
    "supper": ("crayon-supper", (256, 256), lambda: hangs(31, 38)),
    # the Sickroom, when she is kept in there (src/ror15/sick.cpp)
    "bottles": ("crayon-bottles", (512, 512), lambda: hangs(33, 40)),
    **{f"bottle-{name}": (f"bottle-{name}", (128, 128), lambda p=profile: turned(p)) for name, profile in BOTTLES.items()},
    "sickdrawer": ("sickdrawer", (128, 64), lambda: drawer(34, 8.5, 26)),
    "sickkey": ("flat-key", (128, 64), lambda: lies(17, 8.5)),
    "sewkey": ("flat-key-sewing", (128, 128), lambda: lies(17, 13)),
    # the Sewing Room (src/ror15/sewing.cpp)
    "ceiling-200": ("plaster", (128, 128), lambda: ceiling(404, 504)),
    **{f"piece-{kind}-{i}": (f"piece-{kind}-{i}", (128, 128), lambda w=wide: flatpiece(w)) for kind, wide in (("collar", 21), ("sleeve", 30), ("front", 30), ("hem", 30)) for i in (1, 2, 3)},
    "doll": ("doll-linen", (128, 256), doll),
    "doll-body": ("doll-linen", (128, 256), doll_body),
    "doll-head": ("doll-face", (256, 128), doll_head),
    "doll-leg": ("wood", (128, 128), doll_leg),
    "doll-skirt-raw": ("doll-skirt-raw", (256, 128), lambda: doll_skirt(True)),
    "doll-skirt": ("doll-skirt", (256, 128), lambda: doll_skirt(False)),
    "doll-top-raw": ("doll-top-raw", (256, 128), lambda: doll_top(True)),
    "doll-top": ("doll-top", (256, 128), lambda: doll_top(False)),
    "doll-collar": ("doll-collar", (256, 64), doll_collar),
    "doll-sleeves": ("doll-sleeve", (64, 128), doll_sleeves),
    **{name: ("red-thread", (32, 32), lambda n=name: red_run(n)) for name in THREAD_RUNS},
    "wheel": ("iron", (64, 64), wheel),
    **{f"mother-{i}": (f"mother-{i}", (128, 128), lambda: hangs(27, 33)) for i in (1, 2, 3, 4)},
    **{f"stroke-{i}": (f"stroke-{i}", (32, 128), lambda: hangs(4.2, 15)) for i in (1, 2, 3)},          # on the Sickroom's door, one for each time she was caught
    "mother-back": ("mother-back", (128, 128), lambda: hangs(27, 33)),
    **{f"her-{part}": (f"her-{part}", (128, 128), lambda: hangs(22, 27)) for part in ("collar", "sleeve", "front", "hem")},          # upstairs, where the children draw the new girl
}


def fresh(everything: bool = False) -> list[str]:
    """Makes what is missing or older than what it is made of; their names."""
    from PIL import Image
    made = []
    for name, (art, size, shape) in THINGS.items():
        out = OUT / f"yard-{name}.mdl"
        sources = [Path(__file__), *([ART / f"{art}.png"] if isinstance(art, str) else [ART / "wood.png", ART / "dark.png"])]
        if not all(s.is_file() for s in sources) or (not everything and out.is_file() and out.stat().st_mtime >= max(s.stat().st_mtime for s in sources)):
            continue
        image = (Image.open(ART / f"{art}.png") if isinstance(art, str) else art()).convert("RGBA").resize(size, Image.LANCZOS)
        model = models.Model(name, [models.Node(f"yard_{name}")], 0, shape(), (*size, image.tobytes()), f"yard_{name}")
        OUT.mkdir(parents=True, exist_ok=True)
        new = out.with_suffix(f".{os.getpid()}")
        new.write_bytes(models.write_thing(model))
        new.replace(out)                                                # whole or not at all: a game may be reading
        made.append(name)
    return made


if __name__ == "__main__":
    if "--thread" in sys.argv[1:]:                                      # where each piece of the red thread stands in the room
        print("\n".join(f"{name}  {x} {z}" for name in THREAD_RUNS for x, z in [middle(name)]))
        sys.exit(0)
    print(", ".join(fresh("--all" in sys.argv[1:])) or "All of it is there.")
