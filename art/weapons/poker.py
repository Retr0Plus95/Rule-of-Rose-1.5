#!/usr/bin/env python3
"""Our own fire poker, drawn by us: an iron rod with a hook and a point, a twisted neck, a brass knob. Writes poker.glb beside this file.

Usage:
    python3 art/weapons/poker.py
"""

from __future__ import annotations

import math
import random
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent.parent / "tools"))
import models

WIDE, HIGH = 64, 256            # the picture: iron in the upper three quarters, brass and leather below
SIDES = 8


def picture() -> bytes:
    """Black iron with scale and rust, worn bright at the tip; a leather grip with a seam; dull brass."""
    dice = random.Random(15)
    grain = [[dice.random() for _ in range(17)] for _ in range(65)]

    def soft(x: float, y: float) -> float:
        a, b = int(x), int(y)
        u, v = x - a, y - b
        u, v = u * u * (3 - 2 * u), v * v * (3 - 2 * v)
        g = [grain[(b + j) % 64][(a + i) % 16] for j in (0, 1) for i in (0, 1)]
        return (g[0] * (1 - u) + g[1] * u) * (1 - v) + (g[2] * (1 - u) + g[3] * u) * v
    out = bytearray()
    for y in range(HIGH):
        for x in range(WIDE):
            n = soft(x / 4, y / 4) * 0.6 + soft(x / 1.5, y / 1.5) * 0.4
            if y < 192:                                     # iron: rust in the hollows, bright where it scraped the hearth
                rust, tip = max(0.0, n - 0.55) * 2.0, max(0.0, 1 - y / 40)
                base = 38 + 34 * n + 60 * tip * n
                colour = (base + 62 * rust, base + 20 * rust, base * 0.98 - 6 * rust)
            elif y < 224:                                   # leather, wound round
                turn = abs((y + x / 8) % 8 - 4) / 4
                base = 30 + 40 * n * (0.4 + 0.6 * turn)
                colour = (base * 1.45, base, base * 0.68)
            else:                                           # brass, brown where no hand comes
                base = 70 + 80 * n
                colour = (base * 1.25, base, base * 0.45)
            out += bytes(max(0, min(255, round(c))) for c in colour) + b"\xff"
    return bytes(out)


def tube(rings: list[tuple[tuple[float, float, float], float, float]], square: bool = False, twist: float = 0.0) -> list[tuple]:
    """A skin around a line of points: each ring is (place, half thickness, height in the picture)."""
    around = 4 if square else SIDES
    frames = []
    for i, (p, r, v) in enumerate(rings):
        a, b = rings[max(0, i - 1)][0], rings[min(len(rings) - 1, i + 1)][0]
        along = models.turned(tuple(b[k] - a[k] for k in range(3)), models.UNIT)
        side = models.turned((along[2], 0.0, -along[0]) if abs(along[1]) < 0.9 else (1.0, 0.0, 0.0), models.UNIT)
        up = (along[1] * side[2] - along[2] * side[1], along[2] * side[0] - along[0] * side[2], along[0] * side[1] - along[1] * side[0])
        ring = []
        for s in range(around + 1):
            t = 2 * math.pi * s / around + math.pi / 4 + twist * i
            n = tuple(side[k] * math.cos(t) + up[k] * math.sin(t) for k in range(3))
            ring.append((tuple(p[k] + n[k] * r for k in range(3)), n, (s / around, v / HIGH)))
        frames.append(ring)
    found = []
    for a, b in zip(frames, frames[1:]):
        for s in range(around):
            found += [(a[s], b[s], b[s + 1]), (a[s], b[s + 1], a[s + 1])]
    return found


def poker() -> models.Model:
    """77 cm long. In the game's centimetres: her right palm at 0, the left one 9 cm behind it, the tip along z, the hook up (-y)."""
    model = models.Model("poker")
    model.picture, model.texture = (WIDE, HIGH, picture()), "poker"
    iron = [((0, 0, 57), 0.15, 2), ((0, 0, 54), 0.7, 8), ((0, 0, 49), 0.85, 24)] + [((0, 0, z), 0.75, 24 + (49 - z) * 3.4) for z in (42, 34, 26, 19)]
    hook = [((0, 0, 48), 0.7, 30), ((0, -2.4, 49.5), 0.65, 24), ((0, -5.0, 52), 0.55, 16), ((0, -6.3, 55.2), 0.4, 8), ((0, -6.6, 57.2), 0.1, 2)]
    neck = [((0, 0, 19 - i), 0.95, 126 + i * 4) for i in range(14)]
    grip = [((0, 0, 5.4), 0.8, 193), ((0, 0, 5), 1.35, 194), ((0, 0, -1), 1.5, 204), ((0, 0, -9), 1.45, 214), ((0, 0, -14), 1.35, 220), ((0, 0, -14.4), 0.8, 222)]
    knob = [((0, 0, z), r, 228 + (-14 - z) * 5) for z, r in ((-14, 0.7), (-14.6, 1.2), (-15.8, 1.75), (-17.5, 1.7), (-19, 1.0), (-19.6, 0.1))]
    model.triangles = tube(iron) + tube(hook) + tube(neck, square=True, twist=0.42) + tube(grip) + tube(knob)
    model.nodes = [models.Node("ROOTNODE"), models.Node("poker", 0)] + [
        models.Node("p_hit" + (str(i) if i else ""), 1, (*models.UNIT[:12], 0.0, 0.0, z, 1.0)) for i, z in enumerate((55, 46, 36, 25, 14))]
    model.node = 1
    return model


if __name__ == "__main__":
    thing = poker()
    (HERE / "poker.glb").write_bytes(models.write_glb(thing))
    print(f"{HERE / 'poker.glb'}: {models.told(thing)}.")
