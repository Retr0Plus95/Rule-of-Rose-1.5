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
    "ajar": ("drawer-wood", (128, 64), lambda: pulled({(1, 2): 3.4})),
    # all but one: the lavatory's stays shut. Before that place lies something of the room itself, and nothing that stands out of it there is drawn
    "drawers": ("drawer-wood", (128, 64), lambda: pulled({(1, 1): 9, (2, 1): 12.5, (3, 1): 7, (1, 2): 13, (2, 2): 8.5, (3, 2): 11, (1, 3): 6.5, (2, 3): 13.5, (1, 4): 12, (2, 4): 7.5, (3, 4): 14})),
    "supper": ("crayon-supper", (256, 256), lambda: hangs(31, 38)),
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
    print(", ".join(fresh("--all" in sys.argv[1:])) or "All of it is there.")
