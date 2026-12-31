#!/usr/bin/env python3
"""The drawings of the backyard's key puzzle (design/backyard.md): the poster of the keys, the children's crayon pages, what lies in the drawers, and
the bark, earth and iron of the yard. All of it is made here by hand and by rule; nothing comes from the disc.

    python3 tools/yardart.py               every picture that isn't there yet, into mods/ror15/yard/
    python3 tools/yardart.py poster owl    these anew
    python3 tools/yardart.py --all         all anew

A picture may be replaced by a better one of the same name: this tool leaves it alone unless it is asked for by name. The game shows a changed
picture at once in the big view; for the things in the room run tools/yard.py afterwards.

Only drawing needs numpy, which the other tools don't: python3 -m venv FOLDER; FOLDER/bin/pip install numpy pillow; FOLDER/bin/python tools/yardart.py
"""
from __future__ import annotations

import copy
import functools
import math
import random
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageChops, ImageDraw, ImageFilter

sys.path.insert(0, str(Path(__file__).resolve().parent))
import yard

HERE = Path(__file__).resolve().parent.parent / "mods/ror15/yard"
INK, PENCIL, BLACK, RED, BLUE, GREEN, BROWN, GREY, STRAW = ((52, 38, 30), (92, 88, 84), (34, 32, 34), (138, 46, 42), (64, 84, 112), (74, 96, 70), (98, 66, 42), (112, 110, 108), (168, 138, 76))
PICTURES = {}


def picture(make):
    PICTURES[make.__name__.replace("_", "-")] = make
    return make


def noise(w: int, h: int, cell: float, seed: int) -> np.ndarray:
    """Soft clouds between 0 and 1, `cell` pixels wide."""
    r = np.random.default_rng(seed)
    small = r.random((max(int(h / cell), 2), max(int(w / cell), 2)))
    return np.asarray(Image.fromarray((small * 255).astype("uint8")).resize((w, h), Image.BICUBIC), float) / 255


class Sheet:
    """A ground one draws on, with one kind of line for each hand."""

    def __init__(self, w: int, h: int, color=(196, 182, 148), seed: int = 1, grain: float = 0.10):
        self.w, self.h, self.seed, self.random = w, h, seed, random.Random(seed)
        a = noise(w, h, 90, seed) * 0.5 + noise(w, h, 24, seed + 1) * 0.3 + noise(w, h, 2.2, seed + 2) * 0.2
        ground = np.array(color, float)[None, None] * (1 - grain + 2 * grain * a[..., None])
        self.image = Image.fromarray(np.clip(ground, 0, 255).astype("uint8"))
        self.tooth = noise(w, h, 1.7, seed + 3) * 0.7 + noise(w, h, 4, seed + 4) * 0.3        # where wax and ink catch on the paper
        self.alpha = Image.new("L", (w, h), 255)
        self.stitches = False                                   # what is drawn now is sewn

    def lay(self, mask: Image.Image, color, dense: float, bite: float) -> None:
        where = mask.getbbox()                                  # only where something is drawn: a poster has hundreds of strokes
        if where is None:
            return
        x0, y0, x1, y1 = where
        m = np.asarray(mask.crop(where), float) / 255
        if self.stitches:
            yy, xx = np.mgrid[y0:y1, x0:x1]
            m = m * (((xx + yy * 0.8) % 13 < 9.5) & ((xx - yy * 0.7) % 17 < 14))
        m = np.clip(m * dense - np.clip(self.tooth[y0:y1, x0:x1] - 0.5, 0, 1) * bite * 2, 0, 1)
        self.image.paste(Image.new("RGB", (x1 - x0, y1 - y0), color), (x0, y0), Image.fromarray((m * 255).astype("uint8")))

    def way(self, points, wobble: float) -> list[tuple[float, float]]:
        """Through these points as a hand goes: never quite straight."""
        out, r = [], self.random
        for (x0, y0), (x1, y1) in zip(points, points[1:]):
            far = max(math.hypot(x1 - x0, y1 - y0), 1)
            n, side = max(int(far / 14), 1), r.uniform(-1, 1) * wobble * min(far / 90, 1.6)
            for i in range(n):
                t = i / n
                bow = math.sin(t * math.pi) * side
                out.append((x0 + (x1 - x0) * t - (y1 - y0) / far * bow + r.gauss(0, wobble * 0.22), y0 + (y1 - y0) * t + (x1 - x0) / far * bow + r.gauss(0, wobble * 0.22)))
        return [*out, points[-1]]

    def line(self, points, color, thick: float, wobble: float = 3.0, dense: float = 1.0, bite: float = 0.5, times: int = 1) -> None:
        mask = Image.new("L", (self.w, self.h), 0)
        draw = ImageDraw.Draw(mask)
        for _ in range(times):
            way = self.way(points, wobble)
            for i, (a, b) in enumerate(zip(way, way[1:])):
                t = thick * (0.75 + 0.35 * math.sin(i * 0.7 + self.seed))
                draw.line([a, b], fill=230, width=max(int(t), 1))
                draw.ellipse([b[0] - t / 2, b[1] - t / 2, b[0] + t / 2, b[1] + t / 2], fill=230)
        self.lay(mask.filter(ImageFilter.GaussianBlur(0.7)), color, dense, bite)

    def ring(self, x, y, rx, ry, color, thick, turns=1.05, start=-1.2, **more) -> None:
        n = int(22 * turns) + 4
        self.line([(x + rx * math.cos(start + 6.283 * turns * i / n) * (1 + 0.02 * i / n), y + ry * math.sin(start + 6.283 * turns * i / n)) for i in range(n + 1)], color, thick, **more)

    def scribble(self, shape, color, thick, gap, lean: float = 0.5, **more) -> None:
        """To and fro inside an outline, as a child fills a shape."""
        area = Image.new("L", (self.w, self.h), 0)
        ImageDraw.Draw(area).polygon([tuple(p) for p in shape], fill=255)
        area = area.filter(ImageFilter.GaussianBlur(thick * 0.6)).point(lambda v: 255 if v > 90 else 0)
        xs, ys = [p[0] for p in shape], [p[1] for p in shape]
        x0, x1, y0, y1 = min(xs), max(xs), min(ys), max(ys)
        points, side = [], 0
        y = y0 - (x1 - x0) * lean
        while y < y1 + gap:
            a, b = (x0 - 8, y + (x1 - x0) * lean), (x1 + 8, y)
            points += [a, b] if side == 0 else [b, a]
            side, y = 1 - side, y + gap * self.random.uniform(0.7, 1.35)
        mask = Image.new("L", (self.w, self.h), 0)
        way = self.way(points, 4)
        ImageDraw.Draw(mask).line(way, fill=220, width=max(int(thick), 1), joint="curve")
        self.lay(ImageChops.multiply(mask, area), color, more.get("dense", 0.95), more.get("bite", 0.8))

    def stain(self, x, y, r, color, dense: float, seed: int, edge: bool = True) -> None:
        yy, xx = np.mgrid[0:self.h, 0:self.w]
        d = np.hypot(xx - x, yy - y) / r + (noise(self.w, self.h, max(r / 3, 3), seed) - 0.5) * 0.9
        m = np.clip((1 - d) * 4, 0, 1) * (0.55 + 0.45 * noise(self.w, self.h, 6, seed + 1))
        if edge:
            m = m * 0.6 + np.exp(-((d - 0.93) * 14) ** 2) * 0.7
        self.image.paste(Image.new("RGB", self.image.size, color), mask=Image.fromarray((np.clip(m * dense, 0, 1) * 255).astype("uint8")))

    def folds(self, *lines) -> None:
        for (a, b) in lines:
            for off, color, dense in ((-1.5, (238, 228, 200), 0.35), (1.5, (96, 82, 60), 0.4)):
                mask = Image.new("L", (self.w, self.h), 0)
                ImageDraw.Draw(mask).line([(a[0] + off, a[1] + off), (b[0] + off, b[1] + off)], fill=255, width=2)
                self.lay(mask.filter(ImageFilter.GaussianBlur(1.2)), color, dense, 0.5)

    def edges(self, rough: float = 5, worn: float = 26) -> None:
        """Worn darker towards the edge, and cut by no machine."""
        yy, xx = np.mgrid[0:self.h, 0:self.w]
        d = np.minimum(np.minimum(xx, self.w - 1 - xx), np.minimum(yy, self.h - 1 - yy)) + (noise(self.w, self.h, 30, self.seed + 7) - 0.5) * rough * 2 + (noise(self.w, self.h, 5, self.seed + 8) - 0.5) * rough
        self.alpha = ImageChops.multiply(self.alpha, Image.fromarray((np.clip(d - rough * 0.6, 0, 1) * 255).astype("uint8")))
        dark = np.clip(1 - d / worn, 0, 1) ** 1.5 * 0.55
        self.image.paste(Image.new("RGB", self.image.size, (74, 58, 38)), mask=Image.fromarray((dark * 255).astype("uint8")))

    def tears(self, keep) -> None:
        """Only this shape stays; along the tear the paper shows its white inside."""
        shape = Image.new("L", (self.w, self.h), 0)
        ImageDraw.Draw(shape).polygon(self.way([*keep, keep[0]], 9), fill=255)
        inner = np.asarray(shape.filter(ImageFilter.GaussianBlur(6)), float) / 255
        rim = np.clip(1 - np.abs(inner - 0.62) * 6, 0, 1) * (np.asarray(shape) > 0)
        border = np.zeros((self.h, self.w)); border[8:-8, 8:-8] = 1
        self.image.paste(Image.new("RGB", self.image.size, (222, 214, 190)), mask=Image.fromarray((rim * border * 200).astype("uint8")))
        self.alpha = ImageChops.multiply(self.alpha, shape)

    def done(self, wide: int = 0) -> Image.Image:
        out = self.image.convert("RGBA")
        out.putalpha(self.alpha)
        return out if not wide else out.resize((wide, round(wide * self.h / self.w)), Image.LANCZOS)


# ---------------------------------------------------------------- the poster: the key cabinet, drawn by a child. First the things as outlines

def at(x, y, s, *points):
    return [(x + px * s, y + py * s) for px, py in points]


def clock(p, x, y, s, c=INK, t=3, **m):
    p.line(at(x, y, s, (-22, 92), (-22, -30), (-30, -34), (-30, -80), (0, -100), (30, -80), (30, -34), (22, -30), (22, 92), (-22, 92)), c, t, **m)
    p.line(at(x, y, s, (-30, 92), (30, 92)), c, t, **m)
    p.ring(x, y - 58 * s, 20 * s, 20 * s, c, t, **m)
    p.line(at(x, y, s, (0, -70), (0, -58), (9, -52)), c, t, wobble=1)
    p.line(at(x, y, s, (0, -18), (0, 38)), c, t * 0.7, **m)
    p.ring(x, y + 48 * s, 9 * s, 9 * s, c, t, **m)


def bunk(p, x, y, s, c=INK, t=3, **m):
    for px in (-72, 72):
        p.line(at(x, y, s, (px, -78), (px, 84)), c, t * 1.3, **m)
    for py in (-32, 42):
        p.line(at(x, y, s, (-72, py), (72, py)), c, t, **m)
        p.line(at(x, y, s, (-72, py + 13), (72, py + 13)), c, t, **m)
        p.line(at(x, y, s, (-66, py - 3), (-60, py - 18), (-30, py - 18), (-26, py - 3)), c, t * 0.8, **m)
    for px in (34, 56):
        p.line(at(x, y, s, (px, -50), (px, 84)), c, t * 0.8, **m)
    for py in range(-10, 80, 20):
        p.line(at(x, y, s, (34, py), (56, py)), c, t * 0.8, wobble=1)


def pot(p, x, y, s, c=INK, t=3, **m):
    p.line(at(x, y, s, (-52, -14), (-46, 52), (-34, 62), (34, 62), (46, 52), (52, -14)), c, t, **m)
    p.ring(x, y - 14 * s, 52 * s, 11 * s, c, t, **m)
    p.line(at(x, y, s, (-40, -24), (-20, -42), (20, -42), (40, -24)), c, t, **m)
    p.ring(x, y - 49 * s, 7 * s, 6 * s, c, t, **m)
    for side in (-1, 1):
        p.line(at(x, y, s, (side * 51, 2), (side * 70, 4), (side * 68, 22), (side * 49, 22)), c, t, **m)
    for px in (-24, 0, 24):
        p.line(at(x, y, s, (px, -60), (px + 7, -72), (px - 5, -84), (px + 4, -98)), c, t * 0.6, **m)


def desk(p, x, y, s, c=INK, t=3, **m):
    p.line(at(x, y, s, (-62, -10), (44, -10), (60, 8), (-50, 8), (-62, -10)), c, t, **m)
    p.line(at(x, y, s, (-46, 8), (-46, 76)), c, t, **m)
    p.line(at(x, y, s, (54, 8), (54, 76)), c, t, **m)
    p.line(at(x, y, s, (-46, 48), (54, 48)), c, t * 0.8, **m)
    p.line(at(x, y, s, (-46, 26), (54, 26)), c, t * 0.8, **m)
    p.line(at(x, y, s, (-56, -88), (56, -88), (56, -30), (-56, -30), (-56, -88)), c, t, **m)
    for i, (py, far) in enumerate(((-74, 34), (-60, 12), (-46, 26))):
        p.line(at(x, y, s, (-44, py), (far, py)), c, t * 0.6, wobble=5)


def mirror(p, x, y, s, c=INK, t=3, **m):
    p.ring(x, y - 34 * s, 30 * s, 46 * s, c, t * 1.2, **m)
    p.ring(x, y - 34 * s, 24 * s, 40 * s, c, t * 0.6, **m)
    p.line(at(x, y, s, (-12, -22), (8, -52)), c, t * 0.6, **m)
    p.line(at(x, y, s, (-2, -14), (14, -38)), c, t * 0.6, **m)
    p.line(at(x, y, s, (-70, 22), (70, 22), (70, 40), (-70, 40), (-70, 22)), c, t, **m)
    for px in (-60, 60):
        p.line(at(x, y, s, (px, 40), (px, 88)), c, t, **m)
    p.line(at(x, y, s, (-34, 31), (-24, 31)), c, t, wobble=1)
    p.line(at(x, y, s, (24, 31), (34, 31)), c, t, wobble=1)
    p.line(at(x, y, s, (44, 22), (44, 6), (54, 6), (54, 22)), c, t * 0.8, **m)


def books(p, x, y, s, c=INK, t=3, **m):
    for py in (-84, -28, 28, 84):
        p.line(at(x, y, s, (-62, py), (62, py)), c, t, **m)
    for px in (-62, 62):
        p.line(at(x, y, s, (px, -88), (px, 88)), c, t * 1.2, **m)
    r = random.Random(5)
    for py in (-28, 28, 84):
        px = -56
        while px < 44:
            wide, high = r.uniform(9, 16), r.uniform(34, 48)
            if r.random() < 0.85:
                p.line(at(x, y, s, (px, py - 2), (px, py - high), (px + wide, py - high), (px + wide, py - 2)), c, t * 0.7, wobble=1.2)
            px += wide + 1


def sewing(p, x, y, s, c=INK, t=3, **m):
    p.line(at(x, y, s, (-66, 34), (66, 34), (66, 50), (-66, 50), (-66, 34)), c, t, **m)
    p.line(at(x, y, s, (50, 34), (46, -44), (-40, -46), (-50, -34), (-50, 6)), c, t * 1.2, **m)
    p.line(at(x, y, s, (26, 34), (24, -20), (-34, -22), (-36, 6), (-50, 6)), c, t * 1.2, **m)
    p.line(at(x, y, s, (-43, 6), (-43, 32)), c, t, wobble=1)
    p.ring(x + 62 * s, y - 14 * s, 19 * s, 24 * s, c, t, **m)
    p.ring(x + 62 * s, y - 14 * s, 5 * s, 6 * s, c, t, **m)
    p.line(at(x, y, s, (0, -46), (0, -64)), c, t * 0.8, wobble=1)
    p.line(at(x, y, s, (-9, -64), (9, -64), (9, -84), (-9, -84), (-9, -64)), c, t * 0.8, wobble=1)
    p.line(at(x, y, s, (9, -76), (-38, -56), (-43, 6)), c, t * 0.5, **m)


def tub(p, x, y, s, c=INK, t=3, **m):
    p.line(at(x, y, s, (-58, 6), (-46, 74), (46, 74), (58, 6)), c, t, **m)
    p.ring(x, y + 6 * s, 58 * s, 13 * s, c, t, **m)
    for px in (-30, -8, 14, 34):
        p.line(at(x, y, s, (px, 20), (px * 0.86, 74)), c, t * 0.6, **m)
    p.line(at(x, y, s, (-80, -66), (80, -58)), c, t * 0.8, **m)
    p.line(at(x, y, s, (-40, -64), (-46, -18), (-12, -16), (-14, -62)), c, t * 0.9, **m)
    p.line(at(x, y, s, (18, -61), (18, -30), (30, -22), (44, -30), (42, -60)), c, t * 0.9, **m)


def cistern(p, x, y, s, c=INK, t=3, **m):
    p.line(at(x, y, s, (-34, -92), (34, -92), (30, -58), (-30, -58), (-34, -92)), c, t, **m)
    p.line(at(x, y, s, (0, -58), (0, 26)), c, t * 1.6, **m)
    p.line(at(x, y, s, (26, -58), (28, -8)), c, t * 0.6, **m)
    p.ring(x + 28 * s, y - 1 * s, 4 * s, 7 * s, c, t * 0.8, wobble=1)
    p.ring(x, y + 30 * s, 40 * s, 11 * s, c, t, **m)
    p.line(at(x, y, s, (-40, 30), (-26, 62), (-22, 88), (22, 88), (26, 62), (40, 30)), c, t, **m)


def sickbed(p, x, y, s, c=INK, t=3, **m):
    p.line(at(x, y, s, (-74, -30), (-74, 66)), c, t * 1.3, **m)
    p.line(at(x, y, s, (74, 0), (74, 66)), c, t * 1.3, **m)
    p.line(at(x, y, s, (-74, 30), (74, 30)), c, t, **m)
    p.line(at(x, y, s, (-74, 12), (-40, 4), (-34, 14), (74, 16)), c, t, **m)
    p.line(at(x, y, s, (-74, -30), (-60, -40), (-60, 8)), c, t, **m)
    p.line(at(x, y, s, (22, -86), (22, -46)), RED, t * 2, wobble=1)
    p.line(at(x, y, s, (2, -66), (42, -66)), RED, t * 2, wobble=1)


def stairs(p, x, y, s, c=INK, t=3, **m):
    way = []
    for i in range(7):
        way += [(-70 + i * 20, 80 - i * 22), (-70 + i * 20, 58 - i * 22)]
    p.line(at(x, y, s, *way, (72, -74)), c, t, wobble=1.2)
    p.line(at(x, y, s, (-70, 80), (72, 80), (72, -74)), c, t, **m)
    p.line(at(x, y, s, (-70, 6), (58, -128 + 20)), c, t * 1.2, **m)
    for i in range(7):
        p.line(at(x, y, s, (-66 + i * 20, 58 - i * 22), (-66 + i * 20, 2 - i * 19)), c, t * 0.6, wobble=1)


def kennel(p, x, y, s, c=INK, t=3, **m):
    p.line(at(x, y, s, (-56, 70), (-56, -8), (0, -64), (56, -8), (56, 70), (-56, 70)), c, t, **m)
    p.line(at(x, y, s, (-74, 8), (0, -68), (74, 8)), c, t * 1.5, **m)
    p.line(at(x, y, s, (-24, 70), (-24, 22), (-12, 4), (12, 4), (24, 22), (24, 70)), c, t, **m)
    p.scribble(at(x, y, s, (-22, 68), (-22, 24), (-10, 7), (10, 7), (22, 24), (22, 68)), c, t, 6, dense=0.8)
    p.line(at(x, y, s, (56, 60), (78, 66), (84, 78), (96, 74)), c, t * 0.8, **m)


# The poster is one child's work: thick wax, everything as big as its field, the colour never quite inside. The outlines above are the same ones the red additions on
# the pages have, so that a thing is known again.
WAX = dict(wobble=4, bite=0.8, dense=1.1)


def box_(x, y, s, x0, y0, x1, y1):
    return at(x, y, s, (x0, y0), (x1, y0), (x1, y1), (x0, y1))


def closed(p, shape, c, t) -> None:
    p.line([*shape, shape[0]], c, t, **WAX)


def head(p, x, y, r, c=BLACK, eyes: str = "open") -> None:
    p.ring(x, y, r, r * 1.05, c, 6, 1.1, wobble=2, bite=0.6)
    for e in (-0.36, 0.36):
        if eyes == "crossed":
            for lean in (-1, 1):
                p.line([(x + (e - 0.24) * r, y - 0.24 * r * lean), (x + (e + 0.24) * r, y + 0.24 * r * lean)], c, 5, 0.6, bite=0.2)
        elif eyes == "shut":
            p.line([(x + (e - 0.26) * r, y), (x + (e + 0.26) * r, y + 1)], c, 5, 0.6, bite=0.2)
        else:
            p.ring(x + e * r, y, 2, 3, c, 5, 1.2, wobble=0.6, bite=0.2)


def child_clock(p, x, y, s):
    p.scribble(box_(x, y, s, -24, -28, 24, 92), BROWN, 9, 12)
    p.scribble(round_(x, y - 58 * s, 21 * s, 21 * s, 20), (206, 196, 168), 9, 6)
    clock(p, x, y, s, BLACK, 6, **WAX)
    p.scribble(round_(x, y + 48 * s, 11 * s, 11 * s, 14), STRAW, 8, 6)


def child_bunk(p, x, y, s):
    for py in (-30, 46):
        p.scribble(box_(x, y, s, -70, py - 4, 70, py + 18), BLUE, 9, 10)
        head(p, x - 44 * s, y + (py - 22) * s, 18 * s, eyes="shut")
        p.line(at(x, y, s, (-26, py - 6), (10, py - 18), (66, py - 6)), GREY, 9, **WAX)
        closed(p, box_(x, y, s, -72, py - 4, 72, py + 18), BLACK, 6)
    for px in (-76, 76):
        p.line(at(x, y, s, (px, -84), (px, 88)), BROWN, 12, **WAX)


def child_pot(p, x, y, s):
    p.scribble(at(x, y, s, (-52, -14), (-44, 58), (44, 58), (52, -14)), GREY, 10, 11)
    pot(p, x, y, s, BLACK, 7, **WAX)
    for px in (-22, 6, 32):
        p.line(at(x, y, s, (px, -60), (px + 9, -72), (px - 6, -84), (px + 6, -98)), BLUE, 7, **WAX)


def child_desk(p, x, y, s):
    p.scribble(box_(x, y, s, -64, -92, 64, -26), BLACK, 11, 10)
    closed(p, box_(x, y, s, -66, -94, 66, -24), BROWN, 9)
    for i, far in enumerate((40, 18)):
        p.line(at(x, y, s, (-46, -72 + i * 22), (-30, -80 + i * 22), (-10, -66 + i * 22), (far, -74 + i * 22)), (206, 196, 168), 6, 2, bite=0.5)
    p.scribble(box_(x, y, s, -58, 6, 58, 34), BROWN, 9, 10)
    closed(p, box_(x, y, s, -60, 4, 60, 34), BLACK, 7)
    for px in (-52, 52):
        p.line(at(x, y, s, (px, 34), (px, 90)), BLACK, 8, **WAX)


def child_mirror(p, x, y, s):
    """In the glass is the face that the dress in the Closet Room hasn't got: the one thing that both papers show."""
    p.scribble(round_(x, y - 38 * s, 32 * s, 48 * s, 24), (206, 196, 168), 9, 8)
    p.ring(x, y - 38 * s, 34 * s, 50 * s, BROWN, 10, 1.1, **WAX)
    head(p, x, y - 38 * s, 24 * s, RED, "crossed")
    p.scribble(box_(x, y, s, -72, 22, 72, 44), BROWN, 9, 10)
    closed(p, box_(x, y, s, -74, 20, 74, 44), BLACK, 7)
    for px in (-62, 62):
        p.line(at(x, y, s, (px, 44), (px, 92)), BLACK, 8, **WAX)


def child_books(p, x, y, s):
    r = random.Random(8)
    for row, py in enumerate((-30, 28, 86)):
        px = -62
        for i in range(6):
            wide, high = r.uniform(15, 21), r.uniform(32, 46)
            if (row, i) not in ((1, 4), (2, 2)):                # somebody has taken two away
                p.scribble(box_(x, y, s, px, py - high, px + wide - 3, py), (RED, BLUE, GREEN, BROWN, GREY)[r.randrange(5)], 8, 7, 0.3)
            px += wide + 1.5
        p.line(at(x, y, s, (-68, py + 2), (68, py + 2)), BLACK, 7, **WAX)
    p.line(at(x, y, s, (-68, 92), (-68, -86), (68, -86), (68, 92)), BLACK, 9, **WAX)


def child_sewing(p, x, y, s):
    p.scribble(at(x, y, s, (50, 34), (46, -46), (-46, -46), (-50, 4), (-34, 4), (-32, -20), (22, -20), (26, 34)), BLACK, 9, 9)
    p.scribble(box_(x, y, s, -72, 34, 72, 52), BROWN, 9, 9)
    closed(p, box_(x, y, s, -74, 34, 74, 54), BLACK, 7)
    p.ring(x + 66 * s, y - 14 * s, 18 * s, 25 * s, BLACK, 8, 1.1, **WAX)
    p.line(at(x, y, s, (-42, 4), (-42, 34)), BLACK, 6, 1)
    p.scribble(box_(x, y, s, -10, -84, 12, -60), RED, 8, 6)
    p.line(at(x, y, s, (10, -74), (-36, -62), (-42, 6), (-44, 40), (-70, 70), (-30, 84), (6, 70), (40, 88)), RED, 5, **WAX)


def child_tub(p, x, y, s):
    p.line(at(x, y, s, (-84, -78), (84, -70)), BLACK, 6, **WAX)
    shirt, sock = at(x, y, s, (-56, -76), (-60, -20), (-14, -18), (-16, -74)), at(x, y, s, (18, -73), (16, -34), (30, -22), (48, -28), (44, -72))
    p.scribble(shirt, (206, 196, 168), 9, 9); closed(p, shirt, BLACK, 6)
    p.scribble(sock, RED, 9, 11); closed(p, sock, BLACK, 6)
    p.scribble(at(x, y, s, (-60, 14), (-48, 80), (48, 80), (60, 14)), BROWN, 10, 12)
    p.scribble(round_(x, y + 12 * s, 58 * s, 12 * s, 20), BLUE, 8, 8)
    p.ring(x, y + 12 * s, 60 * s, 14 * s, BLACK, 7, 1.1, **WAX)
    p.line(at(x, y, s, (-60, 14), (-48, 82), (48, 82), (60, 14)), BLACK, 8, **WAX)


def child_cistern(p, x, y, s):
    p.scribble(at(x, y, s, (-34, -92), (34, -92), (30, -58), (-30, -58)), GREY, 9, 10)
    p.scribble(at(x, y, s, (-40, 32), (-24, 84), (24, 84), (40, 32)), GREY, 9, 12)
    p.scribble(round_(x, y + 30 * s, 38 * s, 10 * s, 20), BLUE, 8, 7)
    cistern(p, x, y, s, BLACK, 7, **WAX)


def child_sickbed(p, x, y, s):
    p.scribble(box_(x, y, s, -74, 12, 74, 36), (206, 196, 168), 10, 9)
    head(p, x - 48 * s, y - 8 * s, 20 * s, eyes="shut")
    p.line(at(x, y, s, (-28, 10), (0, -12), (40, -8), (72, 10)), GREY, 10, **WAX)
    closed(p, box_(x, y, s, -76, 12, 76, 38), BLACK, 7)
    p.line(at(x, y, s, (-78, -40), (-78, 78)), BLACK, 10, **WAX); p.line(at(x, y, s, (78, -8), (78, 78)), BLACK, 10, **WAX)
    p.line(at(x, y, s, (26, -92), (26, -40)), RED, 13, 2, bite=0.6); p.line(at(x, y, s, (0, -66), (52, -66)), RED, 13, 2, bite=0.6)


def child_stairs(p, x, y, s):
    way = [q for i in range(5) for q in ((-74 + i * 30, 86 - i * 30), (-74 + i * 30, 56 - i * 30))]
    p.scribble(at(x, y, s, *way, (76, -64), (76, 86)), BROWN, 10, 14)
    p.line(at(x, y, s, *way, (76, -64), (76, 86), (-74, 86)), BLACK, 8, 2, bite=0.8)
    head(p, x + 60 * s, y - 100 * s + 8, 10 * s)                # somebody stands at the top
    p.line(at(x, y, s, (60, -82), (60, -66)), BLACK, 7, 1)


def child_kennel(p, x, y, s):
    p.scribble(at(x, y, s, (-56, 72), (-56, -8), (0, -62), (56, -8), (56, 72)), BROWN, 10, 13)
    p.scribble(at(x, y, s, (-28, 72), (-28, 18), (-12, 0), (12, 0), (28, 18), (28, 72)), BLACK, 11, 8)
    closed(p, at(x, y, s, (-56, 72), (-56, -8), (0, -64), (56, -8), (56, 72)), BLACK, 7)
    p.line(at(x, y, s, (-78, 12), (0, -70), (78, 12)), RED, 12, **WAX)
    for e in (-10, 10):                                         # and somebody is at home
        p.ring(x + e * s, y + 30 * s, 3, 4, (214, 188, 112), 7, 1.2, wobble=0.6, bite=0.1)


FIELDS = [child_clock, child_bunk, child_pot, child_desk, child_mirror, child_books, child_sewing, child_tub, child_cistern, child_sickbed, child_stairs, child_kennel]     # row by row, as the drawers lie
W, H, LEFT, TOP, CW, CH = 780, 1040, 66, 118, 216, 214


@functools.cache
def drawn_poster() -> Sheet:
    p = Sheet(W, H, (190, 172, 132), 11, 0.13)
    p.stain(180, 860, 120, (120, 88, 48), 0.35, 31)
    p.stain(640, 250, 70, (120, 88, 48), 0.25, 32)
    right, low = LEFT + 3 * CW, TOP + 4 * CH
    for i, (a, b) in enumerate(((-4, 5), (6, -5), (-6, 4), (4, -4))):                                 # drawn without a ruler
        p.line([(LEFT + i * CW + a, TOP - 8), (LEFT + i * CW + (a + b) / 2, (TOP + low) / 2), (LEFT + i * CW + b, low + 6)], BROWN, 10 if i in (0, 3) else 7, **WAX)
    for i, (a, b) in enumerate(((5, -5), (-5, 5), (5, -3), (-4, 5), (-4, 6))):
        p.line([(LEFT - 8, TOP + i * CH + a), (LEFT + 1.5 * CW, TOP + i * CH + (a + b) / 2), (right + 8, TOP + i * CH + b)], BROWN, 10 if i in (0, 4) else 7, **WAX)
    p.scribble(round_(322, 58, 32, 28, 20), STRAW, 9, 9)                                             # the key that says what the plan is for
    p.ring(322, 58, 34, 29, BLACK, 9, 1.1, **WAX)
    p.ring(322, 58, 11, 9, BLACK, 7, 1.1, wobble=2)
    p.line([(356, 58), (486, 62)], BLACK, 11, **WAX)
    for x, far in ((446, 32), (466, 24), (484, 34)):
        p.line([(x, 62), (x + 1, 62 + far)], BLACK, 10, 1, bite=0.6)
    for i, draw in enumerate(FIELDS):
        draw(p, LEFT + (i % 3 + 0.5) * CW + p.random.uniform(-5, 5), TOP + (i // 3 + 0.5) * CH + 2, 0.93)
        p.ring(LEFT + (i % 3 + 0.5) * CW, TOP + (i // 3 + 1) * CH - 9, 6, 5, STRAW, 9, 1.3, wobble=0.6, bite=0.2)      # the knob of its drawer
    p.folds(((0, 520), (W, 516)), ((392, 0), (388, H)))
    p.edges(6, 40)
    for x, y in ((24, 26), (W - 26, 24), (26, H - 26), (W - 24, H - 28)):
        p.stain(x, y, 11, (84, 48, 30), 0.9, x + y)
    return p


def whole_poster() -> Sheet:
    return copy.deepcopy(drawn_poster())                        # one is torn, the other is the corner


TEAR = [(W, TOP + 3 * CH - 30), (LEFT + 2.62 * CW, TOP + 3 * CH + 10), (LEFT + 2.30 * CW, TOP + 3 * CH - 4), (LEFT + 2.06 * CW, TOP + 3 * CH + 46), (LEFT + 1.95 * CW, TOP + 3.6 * CH), (LEFT + 2.04 * CW, H)]


@picture
def poster():
    p = whole_poster()
    p.tears([(0, 0), (W, 0), *TEAR, (0, H)])
    return p.done()


@picture
def poster_whole():
    """The corner held to it: it lies a little askew."""
    under, piece = poster(), corner_piece()
    turned = piece.rotate(-2.2, Image.BICUBIC, center=(W * 0.8, H * 0.86), translate=(5, 4))
    dark = Image.new("RGBA", under.size, (20, 12, 6, 0))
    dark.putalpha(turned.getchannel("A").filter(ImageFilter.GaussianBlur(7)).point(lambda v: int(v * 0.5)))
    under.alpha_composite(dark, (0, 0))
    under.alpha_composite(turned)
    return under


# ---------------------------------------------------------------- the back of the poster: the treasure map (design/treasure-hunt.md). The rooms are the real ones, up is towards the front door

HOUSE = (-1120, 1560, 1180, -2330)                              # what the sheet shows, cm: left, right, the front door's side, the yard's side
PLAN = (70, W - 70, 128, H - 62)                                # and where on the sheet; mods/ror15/yard/places.txt has the same as parts of it (line "map")
KENNEL, TREASURE = (-430, -2085), (680, -1885)                  # the X is where she digs


def on_plan(x: float, z: float) -> tuple[float, float]:
    return PLAN[0] + (x - HOUSE[0]) / (HOUSE[1] - HOUSE[0]) * (PLAN[1] - PLAN[0]), PLAN[2] + (z - HOUSE[2]) / (HOUSE[3] - HOUSE[2]) * (PLAN[3] - PLAN[2])


def child_room(p: Sheet, x0, z0, x1, z1, c, fill=None, lean=0.5) -> None:
    a, b, r = on_plan(x0, z0), on_plan(x1, z1), lambda: p.random.uniform(-5, 5)
    shape = [(a[0] + r(), a[1] + r()), (b[0] + r(), a[1] + r()), (b[0] + r(), b[1] + r()), (a[0] + r(), b[1] + r())]
    if fill:
        p.scribble(shape, fill, 8, 17, lean, dense=0.75)
    closed(p, shape, c, 9)


def child_way(p: Sheet, points, c=RED) -> None:
    """A dotted line, stroke by stroke."""
    way, left = [on_plan(*q) for q in points], 0.0
    for (x0, y0), (x1, y1) in zip(way, way[1:]):
        far = math.hypot(x1 - x0, y1 - y0)
        t = left
        while t < far:
            u, v = t / far, min((t + 11) / far, 1)
            p.line([(x0 + (x1 - x0) * u, y0 + (y1 - y0) * u), (x0 + (x1 - x0) * v, y0 + (y1 - y0) * v)], c, 7, 0.6, bite=0.4)
            t += 24
        left = t - far


@functools.cache
def drawn_map() -> Sheet:
    p = Sheet(W, H, (190, 172, 132), 19, 0.13)
    p.stain(600, 300, 110, (120, 88, 48), 0.3, 61)
    p.stain(170, 600, 80, (120, 88, 48), 0.22, 62)
    lid, box = [(322, 74), (322, 48), (344, 34), (436, 34), (458, 48), (458, 74)], [(318, 76), (462, 76), (456, 112), (324, 112)]      # what it is about: a chest, and it shines
    for shape in (lid, box):
        p.scribble(shape, BROWN, 9, 10)
        closed(p, shape, BLACK, 8)
    p.ring(390, 82, 8, 9, STRAW, 9, 1.4, wobble=1, bite=0.2)
    for a, b in (((300, 40), (276, 24)), ((294, 66), (262, 62)), ((480, 40), (504, 24)), ((486, 66), (518, 62))):
        p.line([a, b], STRAW, 8, 2, bite=0.4)
    child_room(p, -300, 1100, 200, -600, BLACK, GREY)           # the front hall
    child_room(p, -1020, 850, -330, 400, BLACK, BLUE)           # the lavatory
    child_room(p, -800, 370, -330, 190, BLACK)                  # the room before it
    child_room(p, -950, 130, -330, -560, BLACK, (150, 96, 70), -0.4)       # the drawing room
    child_room(p, -860, -610, -330, -1130, BLACK, GREEN)        # the headmaster's
    child_room(p, -860, -1160, -400, -1390, BLACK, BROWN)       # his closet
    child_room(p, -1060, -1420, -330, -1770, BLACK, (120, 90, 120))        # the closet room
    child_room(p, -290, -630, -80, -1790, BLACK)                # the hallway
    child_room(p, 260, 640, 1480, -1120, BLACK)                 # the wing nobody may enter
    for k in range(7):
        p.line([on_plan(330 + k * 165, 560), on_plan(300 + k * 165, -1040)], BLACK, 10, 14, bite=0.9)
    child_room(p, -1080, -1830, 1500, -2290, GREEN)             # the yard, and its fence
    for x in range(-1000, 1480, 140):
        a = on_plan(x, -2250)
        p.line([(a[0] - 7, a[1]), (a[0] - 3, a[1] - 17), (a[0] + 2, a[1]), (a[0] + 7, a[1] - 13)], GREEN, 5, 1)
    for x, z, wide in ((-50, 1100, True), (-315, 290, False), (-560, 385, True), (-315, -150, False), (-600, -585, True), (-310, -720, False), (-640, -1145, True), (-190, -615, True), (-310, -1560, False), (-190, -1810, True)):
        a, d = on_plan(x, z), (17, 0) if wide else (0, 15)      # a door: a gap in the wall
        p.line([(a[0] - d[0], a[1] - d[1]), (a[0] + d[0], a[1] + d[1])], (196, 178, 138), 15, 1, bite=0.1)
    child_way(p, [(-620, -1280), (-600, -900), (-240, -900), (-240, -1580), (-480, -1590)])
    child_way(p, [(-190, -1500), (-140, -700), (-140, -150), (-480, -190)])
    child_way(p, [(-380, 60), (-140, 120), (-140, 290), (-540, 290), (-560, 560)])
    for x, z in ((-640, -1600), (-640, -210), (-700, 625)):     # look here
        head(p, *on_plan(x, z), 21, RED, "crossed")
    head(p, *on_plan(-720, -930), 13, BLACK, "shut")            # the headmaster sleeps: go quietly
    for i in range(3):
        x, y = on_plan(-690 + i * 60, -800 + i * 45)
        p.line([(x, y), (x + 9, y - 1), (x, y + 10), (x + 10, y + 9)], BLACK, 4, 0.6, bite=0.3)
    x, y = on_plan(*KENNEL)
    child_kennel(p, x, y - 4, 0.62)
    child_way(p, [(KENNEL[0] + 170, -2120), (-60, -2160), (220, -2060), (TREASURE[0] - 90, TREASURE[1] - 40)])
    x, y = on_plan(*TREASURE)
    for side in (-1, 1):
        p.line([(x - 20, y - 20 * side), (x + 20, y + 20 * side)], RED, 14, 2, bite=0.5)
    p.folds(((0, 516), (W, 520)), ((392, 0), (388, H)))
    p.edges(6, 40)
    for cx, cy in ((24, 26), (W - 26, 24), (26, H - 26), (W - 24, H - 28)):
        p.stain(cx, cy, 11, (84, 48, 30), 0.9, cx + cy)
    return p


BEHIND = [(W - x, y) for x, y in TEAR]                          # the same tear from the other side: the corner has the kennel and the first stop


@picture
def map_torn():
    p = copy.deepcopy(drawn_map())
    p.tears([(W, 0), (0, 0), *BEHIND, (W, H)])
    return p.done()


def corner_back_piece() -> Image.Image:
    p = copy.deepcopy(drawn_map())
    p.stain(W - 700, 960, 46, (86, 62, 36), 0.6, 41)
    p.tears([*BEHIND, (0, H)])
    return p.done()


@picture
def map_whole():
    """The corner held to it, as on the other side."""
    under, piece = map_torn(), corner_back_piece()
    turned = piece.rotate(2.2, Image.BICUBIC, center=(W * 0.2, H * 0.86), translate=(-5, 4))
    dark = Image.new("RGBA", under.size, (20, 12, 6, 0))
    dark.putalpha(turned.getchannel("A").filter(ImageFilter.GaussianBlur(7)).point(lambda v: int(v * 0.5)))
    under.alpha_composite(dark, (0, 0))
    under.alpha_composite(turned)
    return under


FROCK = (150, 62, 48)                                          # not what she wears: what a child has in its box for a girl


@picture
def figure_she():
    """She, as the child that drew the map draws a girl."""
    def draw(p):
        p.scribble([(256, 300), (120, 620), (392, 620)], FROCK, 34, 26)
        p.line([(256, 290), (112, 626), (400, 626), (256, 290)], BLACK, 34, 5, bite=0.3)
        for x in (200, 312):
            p.line([(x, 630), (x - 4, 742), (x + 26, 750)], BLACK, 34, 4, bite=0.3)
        for side in (-1, 1):
            p.line([(256 + side * 34, 380), (256 + side * 150, 470)], BLACK, 32, 5, bite=0.3)
        p.scribble(round_(256, 176, 92, 96, 24), (232, 218, 184), 26, 18, bite=0.2)
        p.ring(256, 176, 100, 104, BLACK, 34, 1.1, wobble=4, bite=0.3)
        for x0, x1 in ((150, 118), (172, 150), (340, 362), (362, 396)):         # her hair
            p.line([(256, 78), (x0, 130), (x1, 286)], (120, 78, 40), 34, 7, bite=0.3)
        for x in (222, 292):
            p.ring(x, 178, 8, 10, BLACK, 16, 1.2, wobble=1, bite=0.1)
    return cut_out(draw, 512, 768, 301, 128)


@picture
def figure_other():
    """And somebody the child drew quickly, all black, with one arm that is much too long."""
    def draw(p):
        for lean, gap in ((0.9, 24), (-0.7, 30)):
            p.scribble([(250, 210), (176, 330), (170, 640), (330, 640), (320, 330)], BLACK, 30, gap, lean, bite=0.3)
        for lean in (0.6, -0.5):
            p.scribble(round_(248, 150, 82, 92, 22), BLACK, 26, 20, lean, bite=0.3)
        p.ring(248, 150, 88, 98, BLACK, 24, 1.3, wobble=9, bite=0.3)
        for x in (214, 280):                                    # it has eyes, and they are left empty
            p.scribble(round_(x, 140, 17, 20, 14), (222, 210, 176), 18, 8, bite=0.1)
        for x, y in ((206, 752), (300, 756)):
            p.line([(x + 6, 630), (x, y)], BLACK, 26, 7, bite=0.3)
        p.line([(196, 300), (120, 420), (150, 520)], BLACK, 26, 7, bite=0.3)
        p.line([(312, 300), (404, 420), (430, 610)], BLACK, 28, 8, bite=0.3)
        for x, y in ((372, 716), (404, 738), (438, 742), (474, 728), (490, 690)):
            p.line([(430, 610), (x, y)], BLACK, 16, 5, bite=0.2)
    return cut_out(draw, 512, 768, 302, 128)


@picture
def figure_kids():
    """Three of them behind the wall of the yard, and they laugh."""
    def draw(p):
        for i, (x, tall, frock) in enumerate(((190, 250, BLUE), (430, 210, FROCK), (650, 270, GREEN))):
            top = 560 - tall
            p.scribble([(x, top + 70), (x - 74, 560), (x + 74, 560)], frock, 30, 24)
            p.line([(x, top + 60), (x - 80, 566), (x + 80, 566), (x, top + 60)], BLACK, 28, 5, bite=0.3)
            p.scribble(round_(x, top, 62, 64, 22), (232, 218, 184), 22, 16, bite=0.2)
            p.ring(x, top, 66, 68, BLACK, 28, 1.1, wobble=4, bite=0.3)
            for px in (x - 24, x + 24):
                p.line([(px - 12, top - 8), (px, top - 20), (px + 12, top - 8)], BLACK, 13, 2, bite=0.1)
            p.line([(x - 30, top + 22), (x, top + 42), (x + 30, top + 22)], RED, 15, 3, bite=0.2)
        for a, b in ((270, 350), (510, 570)):                   # hand in hand
            p.line([(a, 470), ((a + b) / 2, 496), (b, 470)], BLACK, 24, 5, bite=0.3)
    return cut_out(draw, 840, 620, 303, 256)


def corner_piece() -> Image.Image:
    p = whole_poster()
    p.stain(700, 960, 46, (86, 62, 36), 0.8, 41)
    p.stain(560, 1000, 30, (86, 62, 36), 0.7, 42)
    p.stain(690, 800, 18, (86, 62, 36), 0.7, 43)
    p.tears([*TEAR, (W, H)])
    return p.done()


@picture
def corner():
    return alone(corner_piece(), 5)


@picture
def corner_back():
    return alone(corner_back_piece(), -5)


def alone(piece: Image.Image, turn: float) -> Image.Image:
    piece = piece.crop(piece.getchannel("A").getbbox())
    out = Image.new("RGBA", (640, 640), (0, 0, 0, 0))
    big = piece.resize((round(piece.width * 1.75), round(piece.height * 1.75)), Image.LANCZOS).rotate(turn, Image.BICUBIC, expand=True)
    out.alpha_composite(big, ((640 - big.width) // 2, (640 - big.height) // 2))
    return out


# ---------------------------------------------------------------- the children's pages: wax crayon on a leaf out of an exercise book

def leaf(seed: int) -> Sheet:
    p = Sheet(700, 860, (178, 162, 124), seed, 0.14)            # as old as the poster: white paper looked pasted on in that dark cabinet
    p.stain(120 + seed * 7 % 400, 760, 130, (112, 84, 48), 0.34, seed)
    p.stain(600, 120 + seed * 11 % 300, 80, (112, 84, 48), 0.26, seed + 5)
    for y in range(90, 840, 44):
        p.line([(0, y), (700, y + 2)], (128, 138, 150), 1.6, 0.8, 0.35)
    p.line([(82, 0), (84, 860)], (160, 92, 84), 1.6, 0.8, 0.4)
    return p


CRAYON = dict(wobble=7, bite=0.95, dense=1.05)


def dress(p: Sheet) -> None:
    """The evening dress in the Closet Room, as somebody drew it who thinks a lady is still in it."""
    body = [(268, 268), (232, 240), (238, 214), (300, 236), (352, 262), (404, 236), (464, 212), (472, 240), (436, 270), (424, 372), (470, 470), (520, 620), (560, 700), (470, 722), (380, 706), (280, 728), (176, 706), (214, 600), (262, 460), (288, 372)]
    p.scribble(body, BLACK, 12, 15, 0.45)
    p.scribble(body, GREY, 9, 30, -0.5)
    p.line([*body, body[0]], BLACK, 11, **CRAYON)
    p.line([(352, 176), (352, 150), (372, 134), (356, 116), (338, 128)], BLACK, 8, **CRAYON)            # the hanger, where a head should be
    p.line([(236, 214), (352, 170), (470, 212)], BLACK, 8, **CRAYON)
    p.line([(110, 96), (612, 88)], BROWN, 12, **CRAYON)
    for x in (150, 560):
        p.line([(x, 96), (x + 4, 796)], BROWN, 9, **CRAYON)
    p.ring(352, 60, 40, 34, RED, 7, 1.1, wobble=5, bite=0.9)                                             # and the face it hasn't got, in the air above it
    for x in (338, 366):
        p.line([(x - 6, 50), (x + 6, 62)], RED, 5, 1); p.line([(x + 6, 50), (x - 6, 62)], RED, 5, 1)


def owl(p: Sheet) -> None:
    """The picture that hangs in the drawing room: an owl that sees everything."""
    frame = [(150, 110), (566, 98), (574, 706), (140, 716)]
    p.line([*frame, frame[0]], BROWN, 17, times=2, **CRAYON)
    p.scribble([(262, 300), (440, 296), (478, 440), (452, 640), (250, 648), (218, 440)], GREY, 11, 17, 0.5)
    p.scribble([(230, 420), (290, 470), (286, 640), (214, 610)], BLACK, 11, 16, 0.7)
    p.scribble([(476, 420), (414, 470), (420, 640), (492, 606)], BLACK, 11, 16, -0.7)
    p.line([(238, 300), (206, 176), (296, 226), (352, 216), (408, 224), (500, 172), (464, 300)], BLACK, 13, **CRAYON)
    p.line([(238, 300), (212, 440), (246, 646), (456, 640), (490, 440), (464, 300)], BLACK, 11, **CRAYON)
    for x in (290, 414):
        p.ring(x, 312, 54, 54, BLACK, 12, 2.1, wobble=5, bite=0.8)
        p.ring(x, 312, 20, 20, BLACK, 20, 1.6, wobble=3, bite=0.4)
    p.line([(352, 330), (338, 366), (352, 392), (368, 364), (352, 330)], RED, 11, 4, bite=0.8)
    for y in (470, 520, 570):
        for x in (300, 346, 392):
            p.line([(x - 16, y), (x, y + 18), (x + 16, y)], BLUE, 7, 3, bite=0.9)
    p.line([(180, 664), (540, 656)], BROWN, 14, **CRAYON)


def stall(p: Sheet) -> None:
    """The door in the lavatory that somebody has nailed shut. Something is behind it."""
    p.line([(176, 760), (170, 100), (536, 92), (546, 756)], BLACK, 13, **CRAYON)
    p.scribble([(190, 118), (520, 110), (528, 746), (194, 748)], BLUE, 11, 26, 0.5, dense=0.8)
    for x in (318, 404):
        p.ring(x, 330, 25, 17, BLACK, 7, 1.2, wobble=3, bite=0.6)
        p.ring(x, 332, 7, 8, BLACK, 10, 1.5, wobble=1, bite=0.3)
    for (x0, y0), (x1, y1) in (((116, 206), (600, 262)), ((128, 450), (588, 398)), ((112, 540), (604, 604)), ((124, 716), (596, 668))):
        ways = [(x0, y0 - 26), (x1, y1 - 26), (x1, y1 + 26), (x0, y0 + 26)]
        p.scribble(ways, BROWN, 13, 11, 0.12, dense=1.1, bite=0.5)
        p.line([*ways, ways[0]], BLACK, 8, 4, bite=0.8)
        for x, y in ((x0 + 34, y0 + 4), (x1 - 34, y1 - 2)):
            p.ring(x, y, 5, 5, BLACK, 7, 1.2, wobble=1, bite=0.2)


def small(p: Sheet, what, x, y) -> None:
    """Added later, by a hand that lost its patience: what else stands in that room."""
    what(p, x, y, 1.0, RED, 8, wobble=5, bite=0.9)


def crayon(what, seed: int, more=None, *where) -> Image.Image:
    p = leaf(seed)
    what(p)
    if more is not None:
        small(p, more, *where)
    p.folds(((0, 430), (700, 424)))
    p.edges(5, 30)
    return p.done()


@picture
def crayon_dress(): return crayon(dress, 51)
@picture
def crayon_owl(): return crayon(owl, 52)
@picture
def crayon_stall(): return crayon(stall, 53)
@picture
def crayon_dress_more(): return crayon(dress, 51, mirror, 604, 640)
@picture
def crayon_owl_more(): return crayon(owl, 52, clock, 636, 640)
@picture
def crayon_stall_more(): return crayon(stall, 53, cistern, 628, 430)


# ---------------------------------------------------------------- what lies in a drawer, seen from above

def tray(seed: int) -> Sheet:
    p = Sheet(760, 560, (84, 56, 36), seed, 0.22)
    for i in range(46):
        y = p.random.uniform(0, 560)
        p.line([(0, y), (380, y + p.random.uniform(-7, 7)), (760, y + p.random.uniform(-10, 10))], (52, 32, 20), p.random.uniform(1, 3.4), 3, p.random.uniform(0.2, 0.55))
    shade = Image.new("L", (760, 560), 0)
    ImageDraw.Draw(shade).rectangle([0, 0, 760, 560], outline=255, width=58)
    p.image.paste((14, 8, 5), mask=shade.filter(ImageFilter.GaussianBlur(26)).point(lambda v: int(v * 0.9)))
    for a, b in (((26, 26), (734, 26)), ((734, 26), (734, 534)), ((734, 534), (26, 534)), ((26, 534), (26, 26))):
        p.line([a, b], (22, 13, 8), 9, 1.5, bite=0.2)
    for _ in range(90):
        x, y = p.random.uniform(40, 720), p.random.uniform(40, 520)
        p.line([(x, y), (x + p.random.uniform(-12, 12), y + p.random.uniform(-6, 6))], (128, 108, 86), 1.4, 3, 0.35)
    return p


def lies_in(what, seed: int) -> Image.Image:
    p = tray(seed)
    what(p)
    return p.done()


def rounded(shape):
    """Its corners cut off twice: nothing that was knitted or grown is pointed. What has four corners was made by a joiner."""
    for _ in range(2 if 4 < len(shape) < 22 else 0):
        shape = [q for a, b in zip(shape, [*shape[1:], shape[0]]) for q in ((a[0] * 0.75 + b[0] * 0.25, a[1] * 0.75 + b[1] * 0.25), (a[0] * 0.25 + b[0] * 0.75, a[1] * 0.25 + b[1] * 0.75))]
    return shape


def shadow(p: Sheet, shape, soft: float = 14, by=(10, 12)) -> None:
    shape = rounded(shape)
    mask = Image.new("L", (p.w, p.h), 0)
    ImageDraw.Draw(mask).polygon([(x + by[0], y + by[1]) for x, y in shape], fill=190)
    p.image.paste((10, 6, 4), mask=mask.filter(ImageFilter.GaussianBlur(soft)))


def body(p: Sheet, shape, color, seed: int, light=(-0.6, -0.8), rough: float = 0.25) -> None:
    """A solid thing: its shape, lit from the upper left."""
    shape = rounded(shape)
    mask = Image.new("L", (p.w, p.h), 0)
    ImageDraw.Draw(mask).polygon([tuple(q) for q in shape], fill=255)
    m = np.asarray(mask.filter(ImageFilter.GaussianBlur(9)), float) / 255
    gy, gx = np.gradient(m)
    lit = np.clip(0.80 - (gx * -light[0] + gy * -light[1]) * -13, 0.25, 1.75)
    a = 1 - rough / 2 + rough * noise(p.w, p.h, 5, seed) * noise(p.w, p.h, 40, seed + 1) * 2
    img = np.clip(np.array(color, float)[None, None] * (lit * a)[..., None], 0, 255).astype("uint8")
    p.image.paste(Image.fromarray(img), mask=mask.filter(ImageFilter.GaussianBlur(0.8)))


def round_(x, y, rx, ry, n=40, turn=0.0):
    return [(x + rx * math.cos(6.283 * i / n + turn), y + ry * math.sin(6.283 * i / n + turn)) for i in range(n)]


@picture
def drawer_empty(): return tray(71).done()


def lost_button(p: Sheet) -> None:
    disc = round_(394, 292, 74, 70)
    shadow(p, disc); body(p, disc, (150, 138, 116), 81)
    p.ring(394, 292, 56, 53, (92, 82, 66), 4, 1.02, wobble=1.5)
    for x, y in ((376, 274), (412, 276), (378, 310), (414, 308)):
        body(p, round_(x, y, 8, 8, 14), (24, 16, 12), 82)
    p.line([(376, 274), (414, 308), (460, 340), (520, 336), (560, 372)], (120, 36, 34), 4, 9, bite=0.2)


@picture
def drawer_button(): return lies_in(lost_button, 72)


def lost_tooth(p: Sheet) -> None:
    tooth = [(362, 250), (376, 226), (404, 232), (430, 222), (450, 244), (448, 290), (438, 324), (430, 372), (416, 376), (408, 332), (396, 330), (384, 374), (370, 368), (366, 318)]
    shadow(p, tooth, 10); body(p, tooth, (206, 196, 164), 83, rough=0.15)
    p.stain(402, 236, 20, (88, 40, 28), 0.7, 84)


@picture
def drawer_tooth(): return lies_in(lost_tooth, 73)


def lost_moth(p: Sheet) -> None:
    for side in (-1, 1):
        for shape, color in (([(0, -34), (44, -92), (118, -110), (142, -74), (98, -10), (10, 6)], (136, 122, 100)), ([(6, 0), (84, 4), (104, 44), (64, 84), (16, 52)], (116, 102, 84))):
            wing = [(390 + side * x * (1 if side > 0 else 0.94), 290 + y + (6 if side < 0 else 0)) for x, y in shape]
            shadow(p, wing, 8, (6, 8)); body(p, wing, color, 85 + side)
        p.ring(390 + side * 92, 222, 14, 12, (58, 44, 34), 6, 1.2, wobble=1.5)
        p.line([(390 + side * 6, 236), (390 + side * 30, 196), (390 + side * 54, 184)], (54, 42, 32), 3, 3)
    insect = round_(390, 288, 14, 56); shadow(p, insect, 6); body(p, insect, (92, 76, 58), 87)
    p.line([(320, 372), (352, 380), (470, 378)], (150, 136, 112), 2, 6, 0.5)


@picture
def drawer_moth(): return lies_in(lost_moth, 74)


def lost_ribbon(p: Sheet) -> None:
    way = [(240, 330), (300, 268), (356, 300), (330, 352), (286, 330), (360, 250), (450, 236), (520, 284), (494, 340), (560, 372)]
    way = [way[0], *rounded(way)[3:-6], way[-1]]
    for thick, color in ((34, (22, 12, 8)), (26, (112, 40, 42)), (10, (146, 66, 64))):
        p.line([(x + (6 if thick == 34 else 0), y + (9 if thick == 34 else 0)) for x, y in way], color, thick, 5, bite=0.35)
    for i in range(9):
        p.line([(386 + i * 3, 236), (420 + i * 4, 300), (408 + i * 6, 380)], (170, 140, 88), 2.4, 7, 0.8, 0.3)          # the hair it was in


@picture
def drawer_ribbon(): return lies_in(lost_ribbon, 75)


def lost_shell(p: Sheet) -> None:
    shape = [(300, 340), (306, 268), (352, 222), (414, 220), (452, 258), (456, 312), (500, 344), (470, 360), (330, 362)]
    shadow(p, shape); body(p, shape, (150, 118, 82), 88)
    p.line([(382 + r * math.cos(a), 292 + r * 0.92 * math.sin(a)) for i in range(40) for a, r in [(i * 0.42, 60 - i * 1.45)]], (82, 58, 38), 6, 1.5, bite=0.3)
    p.line([(338, 236), (356, 262), (346, 290)], (40, 26, 18), 3, 4)


@picture
def drawer_shell(): return lies_in(lost_shell, 76)


def key(p: Sheet, x, y, s, color=(118, 104, 84), turn: float = 0.0) -> None:
    def spot(points): return [(x + (a * math.cos(turn) - b * math.sin(turn)) * s, y + (a * math.sin(turn) + b * math.cos(turn)) * s) for a, b in points]
    bow, hole = round_(0, 0, 44, 36), round_(0, 0, 25, 18)
    shank = [(40, -7), (212, -7), (212, 7), (40, 7)]
    bits = [[(158, 5), (158, 42), (172, 42), (172, 22), (182, 22), (182, 5)], [(192, 5), (192, 44), (208, 44), (208, 5)]]
    for part in (bow, shank, *bits):
        shadow(p, spot(part), 7, (8, 10))
    for i, part in enumerate((bow, shank, *bits)):
        body(p, spot(part), color, 90 + i, rough=0.5)
    body(p, spot([(38, -12), (52, -12), (52, 12), (38, 12)]), color, 95)
    keep = Image.new("L", (p.w, p.h), 0)
    ImageDraw.Draw(keep).polygon(spot(hole), fill=255)
    dark = Image.new("RGB", (p.w, p.h), (40, 26, 17))
    p.image.paste(dark, mask=keep.filter(ImageFilter.GaussianBlur(1.2)))


def tag(p: Sheet, x, y, what, s: float = 0.62, to=None) -> None:
    shape = [(x - 62, y - 48), (x + 56, y - 56), (x + 64, y + 58), (x - 56, y + 64)]
    shadow(p, shape, 8, (7, 9)); body(p, shape, (190, 172, 132), 97, rough=0.2)
    if to is not None:
        p.line([(x - 40, y - 40), ((x + to[0]) / 2, (y + to[1]) / 2 - 26), to], (150, 134, 100), 4, 7, bite=0.2)
    p.ring(x - 42, y - 38, 6, 6, INK, 3, wobble=0.6)
    what(p, x + 2, y + 10, s, INK, 3, wobble=1.6, bite=0.3)


@picture
def drawer_key():
    p = tray(77)
    key(p, 300, 218, 1.35, turn=0.22)
    tag(p, 250, 402, kennel, 0.60, (276, 250))
    return p.done()


@picture
def tin_key():
    """The box out of the earth, open: a key that somebody buried so that no child gets it."""
    p = Sheet(760, 560, (58, 44, 32), 78, 0.4)
    for _ in range(420):
        x, y, r = p.random.uniform(0, 760), p.random.uniform(0, 560), p.random.uniform(3, 15)
        body(p, round_(x, y, r, r * 0.8, 9, p.random.random()), p.random.choice([(70, 54, 38), (48, 36, 26), (84, 66, 46)]), int(x)) if r > 9 else p.stain(x, y, r, (40, 30, 22), 0.6, int(y), False)
    box = [(150, 128), (612, 118), (624, 446), (142, 456)]
    shadow(p, box, 20, (6, 14)); body(p, box, (96, 92, 82), 98, rough=0.5)
    inner = [(176, 152), (588, 143), (598, 422), (168, 430)]
    body(p, inner, (52, 44, 36), 99, rough=0.3)
    p.line([*inner, inner[0]], (20, 15, 11), 7, 2, bite=0.2)
    for x, y, r in ((170, 300, 30), (610, 170, 24), (560, 440, 36), (240, 130, 20)):
        p.stain(x, y, r, (110, 62, 34), 0.7, int(x), False)
    for i, (x, y, turn, color) in enumerate(((440, 376, 0.5, (150, 52, 46)), (520, 338, -0.4, (176, 146, 84)))):
        sweet(p, x, y, turn, color, i)
    key(p, 250, 212, 1.2, (126, 110, 84), 0.16)
    tag(p, 236, 350, tub, 0.52, (236, 236))
    return p.done()


def sweet(p: Sheet, x, y, turn: float, color, seed: int) -> None:
    """A boiled sweet in a twist of waxed paper."""
    def spot(points): return [(x + a * math.cos(turn) - b * math.sin(turn), y + a * math.sin(turn) + b * math.cos(turn)) for a, b in points]
    for side in (-1, 1):
        ear = spot([(side * 20, -5), (side * 46, -20), (side * 41, -2), (side * 48, 17), (side * 20, 6)])
        shadow(p, ear, 5, (4, 7)); body(p, ear, tuple(int(v * 0.86) for v in color), 330 + seed, rough=0.3)
    middle = spot(round_(0, 0, 27, 18, 20))
    shadow(p, middle, 6, (5, 8)); body(p, middle, color, 340 + seed, rough=0.15)
    p.line(spot([(-15, -8), (-2, -11), (10, -8)]), (226, 212, 184), 4, 1, 0.8, 0.2)


@picture
def pocket_empty():
    """A pocket turned inside out, and nothing in it."""
    return pocket(None)


@picture
def pocket_corner():
    return pocket(corner_piece())


def pocket(piece) -> Image.Image:
    p = Sheet(760, 560, (62, 50, 42) if piece else (52, 54, 60), 61 if piece else 62, 0.25)
    weave = noise(760, 560, 1.4, 63) * 60 - 30
    p.image = Image.fromarray(np.clip(np.asarray(p.image, float) + weave[..., None], 0, 255).astype("uint8"))
    for x, seed in ((90, 1), (650, 2)):
        p.line([(x, 0), (x + 30, 270), (x - 10, 560)], (26, 20, 18), 16, 18, 0.7, 0.3)
    if piece:
        cut = piece.crop(piece.getchannel("A").getbbox())
        cut = cut.resize((round(cut.width * 0.98), round(cut.height * 0.98)), Image.LANCZOS).rotate(-11, Image.BICUBIC, expand=True)
        dark = Image.new("RGBA", p.image.size, (8, 5, 3, 0))
        spot = Image.new("L", p.image.size, 0); spot.paste(cut.getchannel("A"), (252, 44)); dark.putalpha(spot.filter(ImageFilter.GaussianBlur(10)))
        img = p.image.convert("RGBA"); img.alpha_composite(dark, (0, 0)); img.alpha_composite(cut, (242, 32)); p.image = img.convert("RGB")
    lip = [(196, 236), (566, 226), (582, 520), (186, 530)]
    shadow(p, lip, 18, (0, -10)); body(p, lip, (74, 60, 50) if piece else (62, 64, 72), 64, rough=0.45)
    p.line([(210, 252), (556, 242)], (30, 24, 20), 5, 2)
    for i in range(24):
        for (a, b) in (((198 + i * 0.0, 250 + i * 11.6), (206, 256 + i * 11.6)), ((572, 240 + i * 11.6), (564, 246 + i * 11.6))):
            p.line([a, b], (150, 134, 104), 2.4, 0.5)
    if piece:
        for i in range(16):
            x, y = p.random.uniform(180, 590), p.random.uniform(400, 545)
            p.line([(x, y), (x + p.random.uniform(-52, 52), y + p.random.uniform(-26, 26))], STRAW, 3.4, 5, bite=0.2)
        for x, y, r in ((250, 500, 40), (470, 520, 54), (560, 440, 26), (360, 540, 34)):
            p.stain(x, y, r, (96, 72, 44), 0.85, int(x), False)
    else:
        p.line([(250, 440), (300, 460), (340, 440)], (120, 118, 116), 2.4, 6, 0.6)
    p.edges(4, 60)
    return p.done()


# ---------------------------------------------------------------- the yard

def on_face(look: tuple):
    """A place on the rabbit's face, when its head is turned: what is on the side it turns to moves together. more: that much further, as the holes in an eye."""
    if look == (0, 0):
        return lambda x, y, more=0: (x, y)
    return lambda x, y, more=0: (364 + (x - 364) * (1 - 0.18 * abs(look[0])) + look[0] * (32 + more), y + look[1] * (24 + more))


def rabbit(p: Sheet, flat: bool, look: tuple = (0, 0)) -> None:
    """A knitted rabbit that somebody has chewed for a long time. It has one eye, a brass button, and its foot has come undone. look: where its face points, -1 to 1 to the right and down."""
    wool, dark = (124, 104, 86), (78, 62, 50)
    parts = [[(300, 250), (262, 160), (268, 70), (306, 58), (328, 130), (346, 236)], [(384, 238), (414, 140), (470, 84), (500, 104), (474, 184), (428, 256)], round_(364, 304, 92, 80),
             [(296, 368), (440, 366), (470, 470), (454, 580), (372, 604), (280, 578), (270, 470)], [(292, 400), (214, 440), (168, 508), (196, 532), (262, 492), (306, 470)], [(446, 398), (520, 452), (556, 520), (528, 538), (470, 496), (432, 470)],
             [(300, 560), (270, 650), (248, 724), (296, 736), (336, 660), (356, 590)], [(388, 590), (420, 660), (430, 700), (466, 690), (464, 640), (444, 560)]]
    if look != (0, 0):                                          # its ears go the other way than its face
        for ear in (0, 1):
            parts[ear] = [(x - look[0] * 34 * max(0, 250 - y) / 180, y + look[1] * 26 * max(0, 250 - y) / 180) for x, y in parts[ear]]
        parts[2] = [(x + look[0] * 10, y + look[1] * 6) for x, y in parts[2]]
    face = on_face(look)
    for part in parts:
        if not flat:
            shadow(p, part, 14, (10, 14))
    for i, part in enumerate(parts):
        body(p, part, wool, 100 + i, rough=0.6)
        xs, ys = [q[0] for q in part], [q[1] for q in part]
        area = Image.new("L", (p.w, p.h), 0); ImageDraw.Draw(area).polygon([tuple(q) for q in part], fill=255)
        mask = Image.new("L", (p.w, p.h), 0); draw = ImageDraw.Draw(mask)
        for y in range(int(min(ys)), int(max(ys)), 13):
            for x in range(int(min(xs)), int(max(xs)), 14):
                draw.line([(x, y), (x + 6, y + 8), (x + 12, y)], fill=150, width=3)
        p.lay(ImageChops.multiply(mask, area), dark, 0.9, 0.4)
    p.line([face(322, 300), face(342, 318)], (30, 22, 18), 5, 1); p.line([face(342, 300), face(322, 318)], (30, 22, 18), 5, 1)            # the eye that is lost
    body(p, round_(*face(400, 306), 19, 18), (206, 164, 82), 109, rough=0.1)
    for x in (394, 406):
        body(p, round_(*face(x, 306, 7), 3, 3, 8), (40, 26, 14), 110)
    p.line([face(356, 344, 6), face(364, 352, 6), face(374, 344, 6)], (120, 40, 38), 5, 1)
    for x, y, r in ((308, 562, 26), (452, 128, 24), (190, 512, 20)):
        p.stain(x, y, r, (52, 40, 32), 0.8, int(x), False)
    p.line([(440, 694), (500, 716), (520, 760), (470, 800), (540, 850), (640, 836), (690, 880)], (146, 44, 42), 8, 14, bite=0.25)


@picture
def toy():
    p = Sheet(760, 900, (56, 54, 44), 79, 0.45)
    for _ in range(300):
        x, y = p.random.uniform(0, 760), p.random.uniform(0, 900)
        p.line([(x, y), (x + p.random.uniform(-34, 34), y - p.random.uniform(8, 48))], p.random.choice([(72, 74, 54), (40, 42, 32), STRAW, (88, 84, 60)]), 3, 5, 0.6, 0.4)
    rabbit(p, False)
    p.edges(4, 60)
    return p.done()


def cut_out(draw, w: int, h: int, seed: int, wide: int) -> Image.Image:
    """The same drawing on nothing: drawn on two grounds, and what differs is not there."""
    black, white = Sheet(w, h, (0, 0, 0), seed, 0), Sheet(w, h, (255, 255, 255), seed, 0)
    draw(black); draw(white)
    a, b = np.asarray(black.image, float), np.asarray(white.image, float)
    alpha = np.clip(1 - (b - a).mean(axis=2) / 255, 0, 1)
    color = np.where(alpha[..., None] > 0.02, a / np.maximum(alpha[..., None], 0.02), 0)
    return Image.fromarray(np.dstack([np.clip(color, 0, 255), alpha * 255]).astype("uint8"), "RGBA").resize((wide, round(wide * h / w)), Image.LANCZOS)


@picture
def flat_toy(): return cut_out(lambda p: rabbit(p, True), 768, 896, 79, 128).resize((128, 128))


def mended(p: Sheet, look: tuple = (0, 0)) -> None:
    """The rabbit again, sitting up: it has both eyes, its foot is sewn on, and the ribbon is round its neck."""
    rabbit(p, True, look)
    face = on_face(look)
    body(p, round_(*face(332, 308), 21, 20), (150, 138, 116), 350, rough=0.1)
    for dx, dy in ((-6, -6), (6, -5), (-5, 6), (6, 6)):
        body(p, round_(*face(332 + dx, 308 + dy, 6), 2.6, 2.6, 8), (24, 16, 12), 351)
    p.line([(286, 388), (330, 402), (400, 402), (446, 386)], (112, 40, 42), 24, 3, bite=0.2)
    p.line([(292, 383), (332, 396), (400, 396), (440, 381)], (150, 68, 66), 7, 2, bite=0.3)
    for way in ([(372, 402), (330, 440), (318, 410), (372, 402)], [(372, 402), (416, 442), (430, 408), (372, 402)], [(368, 408), (350, 476)], [(378, 408), (400, 470)]):
        p.line(way, (112, 40, 42), 17, 3, bite=0.2)


@picture
def flat_mended(): return cut_out(mended, 768, 896, 79, 128).resize((128, 128))


@picture
def rabbit_mended():
    p = Sheet(760, 900, (56, 54, 44), 80, 0.45)
    for _ in range(300):
        x, y = p.random.uniform(0, 760), p.random.uniform(0, 900)
        p.line([(x, y), (x + p.random.uniform(-34, 34), y - p.random.uniform(8, 48))], p.random.choice([(72, 74, 54), (40, 42, 32), STRAW, (88, 84, 60)]), 3, 5, 0.6, 0.4)
    mended(p)
    sweet(p, 560, 770, 0.3, (150, 52, 46), 5)
    p.edges(4, 60)
    return p.done()


def lost(what, seed: int, at) -> Image.Image:
    """The same thing by itself, for the floor and for the page on which she looks at it. at: its middle in the drawer, and how much of it."""
    x, y, half = at
    whole = cut_out(what, 760, 560, seed, 760)
    return whole.crop((x - half, y - half, x + half, y + half)).resize((256, 256), Image.LANCZOS)


@picture
def flat_button(): return lost(lost_button, 172, (440, 300, 140))


@picture
def flat_tooth(): return lost(lost_tooth, 173, (407, 298, 110))


@picture
def flat_moth(): return lost(lost_moth, 174, (390, 286, 170))


@picture
def flat_ribbon(): return lost(lost_ribbon, 175, (400, 306, 190))


@picture
def flat_shell(): return lost(lost_shell, 176, (400, 290, 130))


@picture
def flat_rabbit(): return cut_out(lambda p: rabbit(p, True), 768, 896, 79, 768).resize((440, 513), Image.LANCZOS)


@picture
def flat_rabbit_mended(): return cut_out(mended, 768, 896, 79, 768).resize((440, 513), Image.LANCZOS)


# In her bag it looks to whoever is near (src/ror15/watches.cpp): to the picture's left and right, up when they are before her, down when they are behind her
for _way, _look in (("left", (-1, 0.1)), ("right", (1, 0.1)), ("up", (0.12, -1)), ("down", (-0.1, 1))):
    PICTURES[f"flat-rabbit-mended-{_way}"] = functools.partial(lambda look: cut_out(lambda p: mended(p, look), 768, 896, 79, 768).resize((440, 513), Image.LANCZOS), _look)


# ---------------------------------------------------------------- where three of the lost things lie upstairs, each seen from above, and the plank before the kennel

@picture
def under_pillow():
    """Lifted: the dark below it, somebody's handkerchief, and in that a tooth."""
    p = Sheet(760, 560, (120, 126, 122), 501, 0.3)
    draped(p, [(-30, -30), (790, -30), (790, 590), (-30, 590)], (150, 156, 150), 502, 30, 1.2)
    hanky = [(250, 300), (330, 214), (420, 226), (520, 262), (560, 350), (500, 440), (400, 424), (300, 452)]
    shadow(p, hanky, 10); draped(p, hanky, (196, 190, 172), 503, 16, 0.6)
    p.line([(272, 306), (338, 236), (420, 246), (506, 280), (540, 352)], (142, 48, 44), 4, 5, 0.8, 0.3)      # its hem, in red thread
    shade = Image.new("L", (760, 560), 0)
    ImageDraw.Draw(shade).rectangle([0, 0, 760, 238], fill=235)
    p.image.paste((12, 13, 15), mask=shade.filter(ImageFilter.GaussianBlur(44)))
    lost_tooth(p)
    pillow = [(-40, -40), (800, -40), (800, 118), (640, 158), (430, 140), (210, 166), (-40, 126)]
    shadow(p, pillow, 22, (0, 26)); draped(p, pillow, (186, 192, 186), 504, 26, 1.3)
    p.edges(3, 90)
    return p.done()


@picture
def by_the_lamp(burns: bool = True):
    """The desk in the light of the lamp, and what flew round it for too long."""
    p = Sheet(760, 560, (112, 80, 48), 511, 0.22)
    for i in range(40):
        y = p.random.uniform(0, 560)
        p.line([(0, y), (380, y + p.random.uniform(-7, 7)), (760, y + p.random.uniform(-10, 10))], (70, 46, 26), p.random.uniform(1, 3.4), 3, p.random.uniform(0.2, 0.55))
    sheet = [(-40, 10), (232, -40), (296, 140), (-40, 252)]
    shadow(p, sheet, 7); body(p, sheet, (190, 172, 130), 512, rough=0.15)
    for i in range(5):
        p.line([(20 + i * 6, 60 + i * 30), (210 + i * 8, 14 + i * 28)], (92, 76, 54), 3, 5, 0.6, 0.6)
    p.ring(622, 440, 62, 58, (74, 48, 28), 8, 1.1, wobble=2, dense=0.6)                                    # where a cup stood
    lost_moth(p)
    for x, y in ((520, 330), (548, 352), (500, 372), (470, 398), (250, 330)):
        p.stain(x, y, 7, (150, 138, 112), 0.6, x, False)                                                   # the dust of its wings
    yy, xx = np.mgrid[0:560, 0:760]
    if burns:
        light = np.clip(1.25 - np.hypot((xx - 330) / 470, (yy - 230) / 380) ** 1.6, 0.10, 1.2)[..., None] * np.array([1.12, 1.0, 0.80])       # the lamp's circle
    else:                                                       # she has put it out: the little that comes from the windows, from the left
        light = np.clip(0.98 - xx / 1500 - yy / 2600, 0.30, 1.0)[..., None] * np.array([0.60, 0.82, 1.22])
    p.image = Image.fromarray(np.clip(np.asarray(p.image, float) * light, 0, 255).astype("uint8"))
    p.edges(3, 70)
    return p.done()


@picture
def lamp_is_out(): return by_the_lamp(False)


@picture
def on_the_ledge():
    """The stone rail of the balcony at night."""
    p = Sheet(760, 560, (112, 112, 100), 521, 0.35)
    for x, y, r in ((130, 420, 90), (610, 130, 120), (300, 90, 60), (560, 470, 70)):
        p.stain(x, y, r, (70, 76, 58), 0.55, x)
    for way in ([(-10, 130), (120, 170), (210, 120), (330, 160), (470, 96), (770, 140)], [(330, 160), (300, 60), (340, -10)], [(120, 170), (150, 320), (80, 420), (110, 570)], [(560, 118), (640, 300), (600, 420), (690, 570)]):
        p.line(way, (52, 50, 42), 4, 9, bite=0.4)
    for x, r in ((190, 60), (520, 46)):
        p.stain(x, 40, r, (190, 186, 160), 0.35, x)
    lost_shell(p)
    shade = Image.new("L", (760, 560), 0)
    ImageDraw.Draw(shade).rectangle([0, 0, 760, 560], outline=255, width=50)
    p.image.paste((12, 16, 24), mask=shade.filter(ImageFilter.GaussianBlur(40)).point(lambda v: int(v * 0.9)))
    p.edges(3, 80)
    return p.done()


CHALK = (214, 208, 190)


def plank(p: Sheet) -> None:
    """Somebody has laid it before the kennel and drawn on it what belongs there."""
    wide = [(16, 40), (742, 26), (736, 118), (748, 214), (24, 226), (30, 132)]
    p.image.paste(Image.fromarray(np.clip(np.array(tray(531).image.resize((1020, 740)).crop((130, 200, 890, 460)), float) * np.array([1.25, 1.3, 1.3]), 0, 255).astype("uint8")), mask=filled(p, wide))
    for x, y in ((52, 66), (704, 58), (58, 200), (708, 188)):
        body(p, round_(x, y, 7, 7, 12), (60, 58, 56), 532)
    chalk = dict(wobble=3, dense=1.0, bite=0.75)
    def moved(points, dx, dy, s): return [((x - 400) * s + dx, (y - 296) * s + dy) for x, y in points]
    tooth = [(362, 250), (376, 226), (404, 232), (430, 222), (450, 244), (448, 290), (438, 324), (430, 372), (416, 376), (408, 332), (396, 330), (384, 374), (370, 368), (366, 318), (362, 250)]
    p.line(moved(tooth, 152, 130, 0.92), CHALK, 7, **chalk)
    for side in (-1, 1):
        p.line([(380 + side * x * 0.72, 126 + y * 0.72) for x, y in ((0, -30), (44, -92), (118, -110), (142, -74), (98, -10), (12, 6), (84, 6), (104, 44), (64, 84), (12, 50))], CHALK, 7, **chalk)
    p.line([(380, 86), (380, 172)], CHALK, 9, **chalk)
    p.line([(546, 176), (540, 120), (572, 78), (622, 74), (654, 108), (660, 150), (690, 176), (546, 178)], CHALK, 7, **chalk)
    p.ring(604, 126, 34, 32, CHALK, 6, 1.0, **chalk); p.ring(604, 128, 14, 13, CHALK, 5, 1.0, **chalk)


def filled(p: Sheet, shape) -> Image.Image:
    mask = Image.new("L", (p.w, p.h), 0)
    ImageDraw.Draw(mask).polygon([tuple(q) for q in p.way([*shape, shape[0]], 3)], fill=255)
    return mask.filter(ImageFilter.GaussianBlur(0.8))


@picture
def flat_plank(): return cut_out(plank, 760, 260, 530, 512).resize((512, 256), Image.LANCZOS)


def stroke(seed: int, lean: float):
    """One stroke of chalk on the inside of the Sickroom's door, for one time she was caught."""
    def draw(p: Sheet) -> None:
        way = [(30 + lean * t * 60 + 5 * np.sin(t * 5 + seed), 20 + t * 212) for t in np.linspace(0, 1, 9)]
        p.line(way, CHALK, 13, wobble=4, dense=1.0, bite=0.8)
        p.line([(x + 2, y + 3) for x, y in way[1:-2]], CHALK, 7, wobble=5, dense=0.8, bite=0.9)
    return cut_out(draw, 72, 256, seed, 72).resize((32, 128), Image.LANCZOS)


@picture
def stroke_1(): return stroke(611, 0.10)
@picture
def stroke_2(): return stroke(622, -0.06)
@picture
def stroke_3(): return stroke(633, 0.22)


@picture
def flat_sweet(): return cut_out(lambda p: sweet(p, 64, 64, 0.25, (150, 52, 46), 5), 128, 128, 541, 128)


@picture
def flat_hanky():
    """The corner of a handkerchief that looks out from under a pillow."""
    def corner_of(p: Sheet) -> None:
        shape = [(20, 20), (236, 26), (150, 226)]
        draped(p, shape, (206, 200, 182), 551, 9, 0.6)
        p.line([(30, 36), (146, 206), (226, 40)], (142, 48, 44), 7, 5, 0.9, 0.3)
    return cut_out(corner_of, 256, 256, 550, 256).resize((128, 128), Image.LANCZOS)


@picture
def flat_face():
    """Look here: a red face, its eyes crossed out. Drawn on walls and frames, always by the same hand."""
    def draw(p):
        p.ring(256, 262, 176, 186, RED, 24, 1.12, wobble=9, bite=0.75)
        p.ring(250, 256, 170, 178, RED, 15, 0.7, 2.2, wobble=12, bite=0.95)
        for x in (184, 330):
            for side in (-1, 1):
                p.line([(x - 40, 206 - 40 * side), (x + 42, 206 + 38 * side)], RED, 22, 6, bite=0.7)
        p.line([(150, 334), (186, 372), (252, 386), (326, 370), (366, 326)], RED, 21, 7, bite=0.75)
        for x in (196, 230, 268, 304):
            p.line([(x, 356), (x + 3, 400)], RED, 13, 4, bite=0.8)
    return cut_out(draw, 512, 512, 303, 256)


@picture
def drawer_wood():
    """For drawers that stand out of the cabinet: left the front with its brass plate, right above the dark inside, right below its side."""
    p = Sheet(1024, 512, (92, 58, 36), 321, 0.25)
    for i in range(60):
        y = p.random.uniform(0, 512)
        p.line([(0, y), (300, y + p.random.uniform(-6, 6)), (512, y)], (58, 34, 20), p.random.uniform(1, 4), 3, p.random.uniform(0.2, 0.5))
        p.line([(520, 256 + y / 2), (1024, 258 + y / 2)], (62, 38, 24), p.random.uniform(1, 4), 3, p.random.uniform(0.2, 0.5))
    ImageDraw.Draw(p.image).rectangle([512, 0, 1024, 256], fill=(22, 14, 9))
    for a, b in (((8, 8), (504, 8)), ((504, 8), (504, 504)), ((504, 504), (8, 504)), ((8, 504), (8, 8))):
        p.line([a, b], (36, 22, 13), 12, 2, bite=0.2)
    plate = [(176, 150), (336, 146), (340, 330), (172, 334)]
    shadow(p, plate, 8, (6, 8)); body(p, plate, (104, 88, 62), 322, rough=0.5)
    body(p, [(192, 172), (320, 168), (322, 240), (190, 244)], (52, 40, 30), 323)
    grip = [(196, 268), (316, 264), (300, 312), (212, 314)]
    shadow(p, grip, 6, (4, 10)); body(p, grip, (126, 106, 74), 324, rough=0.5)
    return p.done(256)


def on_wall(ground, stripes, what, seed: int) -> Image.Image:
    """The red face from near by, and under it what else the hand with the crayon wanted to say: this is where you go next."""
    p = Sheet(700, 700, ground, seed, 0.3)
    stripes(p)
    for _ in range(5):
        p.stain(p.random.uniform(0, 700), p.random.uniform(0, 700), p.random.uniform(30, 120), tuple(int(v * 0.7) for v in ground), 0.35, int(p.random.uniform(0, 99)))
    x, y = 350, 236
    p.ring(x, y, 146, 152, RED, 17, 1.14, wobble=8, bite=0.75)
    p.ring(x - 4, y - 5, 141, 146, RED, 10, 0.7, 2.2, wobble=10, bite=0.95)
    for px in (x - 58, x + 62):
        for side in (-1, 1):
            p.line([(px - 33, y - 44 - 33 * side), (px + 34, y - 44 + 32 * side)], RED, 15, 5, bite=0.7)
    p.line([(x - 86, y + 58), (x - 56, y + 90), (x, y + 102), (x + 60, y + 88), (x + 92, y + 52)], RED, 15, 6, bite=0.75)
    for px in (-46, -18, 14, 42):
        p.line([(x + px, y + 78), (x + px + 3, y + 114)], RED, 10, 4, bite=0.8)
    p.line([(x + 2, y + 180), (x - 3, y + 236)], RED, 11, 4, bite=0.7)
    p.line([(x - 26, y + 214), (x - 2, y + 240), (x + 24, y + 212)], RED, 11, 4, bite=0.7)
    what(p, x, y + 338, 0.92, RED, 9, wobble=4, bite=0.8)
    shade = Image.new("L", (700, 700), 0)
    ImageDraw.Draw(shade).rectangle([0, 0, 700, 700], outline=255, width=70)
    p.image.paste((10, 9, 8), mask=shade.filter(ImageFilter.GaussianBlur(44)).point(lambda v: int(v * 0.8)))
    return p.done()


@picture
def seen_face1():
    """Behind the dress in the Closet Room, on the striped paper: then the drawer of the mirror table."""
    def stripes(p):
        for i, x in enumerate(range(-20, 720, 46)):
            p.line([(x, 0), (x + 3, 700)], (92, 84, 74) if i % 2 else (112, 120, 116), 20, 2, 0.6, 0.35)
            p.line([(x + 23, 0), (x + 25, 700)], (70, 66, 60), 2, 2, 0.6, 0.3)
    return on_wall((100, 100, 94), stripes, mirror, 311)


@picture
def seen_face2():
    """In the corner of the drawing room, on the green panel: then the clock's."""
    def stripes(p):
        for at_, color in ((0, (52, 66, 58)), (8, (108, 124, 112))):
            p.line([(0, 636 + at_), (700, 640 + at_)], color, 9, 2, 0.8, 0.3)
            p.line([(664 + at_, 0), (660 + at_, 700)], color, 9, 2, 0.8, 0.3)
    return on_wall((64, 80, 70), stripes, clock, 312)


@picture
def flat_glow():
    """Light that falls on boards: nothing but light, strongest a little above its middle, with the unevenness of an old lamp."""
    y, x = np.mgrid[0:128, 0:128].astype(float)
    far = np.hypot((x - 64) / 62, (y - 58) / 62) + (noise(128, 128, 26, 305) - 0.5) * 0.35
    a = np.clip(1 - far, 0, 1) ** 1.2 * 46
    out = np.dstack([np.full_like(a, v) for v in (214, 190, 142)] + [a])
    return Image.fromarray(np.clip(out, 0, 255).astype("uint8"), "RGBA")


@picture
def flat_note():
    """A bit of the torn corner that looks out of the pocket."""
    def draw(p):
        body(p, [(120, 60), (300, 24), (420, 90), (404, 300), (250, 420), (96, 380)], (206, 190, 150), 304, rough=0.2)
        p.line([(210, 60), (222, 230), (204, 400)], BROWN, 26, 5, bite=0.6)
        p.line([(110, 250), (400, 226)], BROWN, 24, 5, bite=0.6)
    return cut_out(draw, 512, 512, 304, 64)


@picture
def flat_mud():
    """At the hem of the coat, and under it: dried mud with straw in it."""
    def draw(p):
        for i in range(26):
            p.stain(p.random.uniform(40, 470), 200 - p.random.expovariate(1 / 60), p.random.uniform(8, 34), p.random.choice([(98, 76, 48), (82, 62, 40), (112, 88, 58)]), 0.95, i, False)
        for i in range(22):
            x, y = p.random.uniform(40, 470), 220 - p.random.expovariate(1 / 70)
            p.line([(x, y), (x + p.random.uniform(-44, 44), y + p.random.uniform(-34, 34))], STRAW, 4, 4, bite=0.1)
    return cut_out(draw, 512, 256, 65, 256)


@picture
def flat_crumbs():
    def draw(p):
        for i in range(34):
            a, r = p.random.uniform(0, 6.28), abs(p.random.gauss(0, 92))
            p.stain(256 + r * math.cos(a), 256 + r * math.sin(a), p.random.uniform(5, 24), p.random.choice([(98, 76, 48), (82, 62, 40), (112, 88, 58)]), 0.9, i, False)
        for i in range(20):
            x, y = p.random.gauss(256, 90), p.random.gauss(256, 90)
            p.line([(x, y), (x + p.random.uniform(-52, 52), y + p.random.uniform(-52, 52))], STRAW, 4, 4, bite=0.1)
    return cut_out(draw, 512, 512, 66, 128)


@picture
def flat_prints():
    """A dog went here, more than once: four prints on the way up."""
    def draw(p):
        for i, (x, y) in enumerate(((180, 880), (330, 660), (190, 420), (340, 190))):
            body(p, round_(x, y, 34, 28, 20), (30, 25, 20), i)
            for dx, dy in ((-42, -40), (-15, -62), (17, -62), (44, -38)):
                body(p, round_(x + dx, y + dy, 13, 17, 14), (30, 25, 20), i)
    return cut_out(draw, 512, 1024, 67, 128)


@picture
def flat_thread():
    def draw(p):
        p.line([(60, 1010), (130, 900), (210, 860), (140, 740), (60, 640), (120, 520), (200, 470), (170, 340), (70, 260), (110, 130), (90, 12)], (150, 40, 38), 13, 16, bite=0.1, times=1)
        p.line([(140, 740), (176, 716), (190, 752)], (150, 40, 38), 9, 6, bite=0.1)
    return cut_out(draw, 256, 1024, 68, 64)


@picture
def earth():
    p = Sheet(512, 512, (74, 58, 42), 91, 0.45)
    for i in range(240):
        x, y, r = p.random.uniform(0, 512), p.random.uniform(0, 512), p.random.uniform(5, 22)
        body(p, round_(x, y, r, r * 0.8, 9, p.random.random()), p.random.choice([(92, 72, 50), (60, 46, 34), (78, 60, 44)]), i)
    return p.done(128)


@picture
def wood():
    """Boards of the kennel: grey from many winters, split, rotten at the lower edge, one rusty nail in each end."""
    p = Sheet(512, 512, (70, 68, 62), 92, 0.42)
    for i in range(210):                                        # the soft part of the wood is gone, the hard part stands
        y = p.random.uniform(0, 512)
        p.line([(0, y), (256, y + p.random.uniform(-4, 4)), (512, y + p.random.uniform(-6, 6))], p.random.choice([(34, 32, 29), (44, 41, 36), (92, 91, 85)]), p.random.uniform(1, 3), 2, p.random.uniform(0.25, 0.7))
    for board in range(4):
        y = board * 128
        shade = 0.72 + 0.4 * p.random.random()                  # no two are the same
        strip = np.asarray(p.image.crop((0, y, 512, y + 128)), float) * shade
        p.image.paste(Image.fromarray(np.clip(strip, 0, 255).astype("uint8")), (0, y))
        for _ in range(2):
            x, long = p.random.uniform(0, 380), p.random.uniform(60, 190)
            p.line([(x, y + p.random.uniform(24, 104)), (x + long, y + p.random.uniform(24, 104))], (14, 12, 11), 4, 5, 0.9, 0.2)          # split
        p.stain(p.random.uniform(40, 470), y + 118, p.random.uniform(40, 90), (30, 34, 24), 0.7, board, False)                              # wet, and moss
        p.stain(p.random.uniform(40, 470), y + 40, p.random.uniform(26, 60), (54, 62, 42), 0.45, board + 9, False)
    for y in range(0, 513, 128):
        p.line([(0, y), (512, y)], (9, 8, 7), 13, 3, bite=0.1)
        for x in (26, 486):
            p.ring(x, y + 64, 4, 4, (20, 14, 12), 7, wobble=0.5)
            p.line([(x, y + 68), (x + 2, y + 110)], (78, 46, 30), 5, 2, 0.6, 0.4)
    return p.done(128)


@picture
def dark():
    return Sheet(64, 64, (10, 8, 7), 93, 0.4).done(16)


@picture
def plaster():
    """Of a ceiling nobody has painted for years: grey, with a few brown edges of damp. It goes on at every edge."""
    p = Sheet(256, 256, (112, 106, 94), 97, 0.3)
    for i in range(7):
        p.stain(p.random.uniform(60, 196), p.random.uniform(60, 196), p.random.uniform(14, 40), (96, 82, 62), 0.35, i, False)
    return p.done(128)


@picture
def iron():
    p = Sheet(256, 256, (84, 78, 74), 94, 0.4)
    for i in range(16):
        p.stain(p.random.uniform(0, 256), p.random.uniform(0, 256), p.random.uniform(10, 44), (118, 66, 38), 0.6, i, False)
    return p.done(64)


@picture
def brass():
    p = Sheet(64, 64, (232, 190, 104), 95, 0.2)
    return p.done(16)


# ---------------------------------------------------------------- the washhouse and the shut hallway behind it

CLOTH, THREAD = (74, 78, 72), (158, 46, 42)                     # the grey of her own dress; the red that leads through all of it


def woven(p: Sheet, shape, color, seed: int) -> None:
    """Cloth: a thing with threads both ways."""
    body(p, shape, color, seed, rough=0.35)
    area = Image.new("L", (p.w, p.h), 0); ImageDraw.Draw(area).polygon([tuple(q) for q in rounded(shape)], fill=255)
    mask = Image.new("L", (p.w, p.h), 0); draw = ImageDraw.Draw(mask)
    for i in range(-p.h, p.w + p.h, 6):
        draw.line([(i, 0), (i + p.h * 0.12, p.h)], fill=90, width=1); draw.line([(0, i), (p.w, i - p.w * 0.08)], fill=90, width=1)
    p.lay(ImageChops.multiply(mask, area), tuple(int(v * 0.55) for v in color), 0.9, 0.5)


def draped(p: Sheet, shape, color, seed: int, folds: int = 26, soft: float = 1.0) -> None:
    """Cloth that lies as it was dropped: folds of many widths, lit from the upper left."""
    r = random.Random(seed)
    mask = Image.new("L", (p.w, p.h), 0); ImageDraw.Draw(mask).polygon([tuple(q) for q in p.way([*shape, shape[0]], 10)], fill=255)
    high = np.asarray(mask.filter(ImageFilter.GaussianBlur(7)), float) / 255 * 9
    xs, ys = [q[0] for q in shape], [q[1] for q in shape]
    for i in range(folds):
        wide = r.choice((5, 7, 10, 15, 22)) * soft
        x, y, a = r.uniform(min(xs), max(xs)), r.uniform(min(ys), max(ys)), r.gauss(0.6, 0.75)
        way = [(x, y)]
        for _ in range(r.randrange(5, 11)):
            a += r.gauss(0, 0.28); x += math.cos(a) * 34; y += math.sin(a) * 34; way.append((x, y))
        one = Image.new("L", (p.w, p.h), 0); ImageDraw.Draw(one).line(way, fill=255, width=max(int(wide), 2), joint="curve")
        high += np.asarray(one.filter(ImageFilter.GaussianBlur(wide * 0.62)), float) / 255 * wide * r.choice((0.9, 0.9, -0.7))
    gy, gx = np.gradient(high)
    lit = np.clip(0.80 + (gx * 0.62 + gy * 0.80) * 0.62, 0.22, 1.55) * (0.9 + 0.2 * noise(p.w, p.h, 2.0, seed)) * (0.86 + 0.28 * noise(p.w, p.h, 60, seed + 1))
    p.image.paste(Image.fromarray(np.clip(np.array(color, float)[None, None] * lit[..., None], 0, 255).astype("uint8")), mask=mask.filter(ImageFilter.GaussianBlur(0.9)))


def trough(hidden: bool) -> Image.Image:
    """The basin from above: grey water, linen, and what somebody has pushed under it."""
    p = Sheet(760, 560, (40, 47, 50), 201, 0.35)
    for i in range(30):                                         # the water: dull lights
        x, y = p.random.uniform(60, 420), p.random.uniform(70, 490)
        p.line([(x, y), (x + p.random.uniform(30, 90), y + p.random.uniform(-8, 8))], (96, 108, 112), 2.2, 6, 0.5, 0.4)
    if hidden:
        cloth = [(96, 344), (128, 262), (206, 214), (330, 200), (420, 300), (380, 420), (250, 452), (150, 430)]
        shadow(p, cloth, 12); draped(p, cloth, tuple(int(v * 1.2) for v in CLOTH), 209, 22, 0.55)
        p.line([(150, 420), (112, 440), (128, 470), (84, 492)], THREAD, 5, 12, bite=0.2)
    sheet = [(286, 120), (372, 40), (780, 20), (780, 560), (430, 540), (352, 452), (300, 410), (338, 330), (270, 236)]
    shadow(p, sheet, 18, (-8, 14)); draped(p, sheet, (178, 184, 178), 205, 46)
    rim = Image.new("L", (760, 560), 0); draw = ImageDraw.Draw(rim)
    draw.rectangle([0, 0, 760, 560], fill=255); draw.rounded_rectangle([54, 48, 706, 512], 22, fill=0)
    wood_ = np.array(tray(206).image); plank = Image.fromarray(np.clip(wood_ * np.array([1.35, 1.45, 1.55]), 0, 255).astype("uint8"))
    shade = Image.new("L", (760, 560), 0); ImageDraw.Draw(shade).rounded_rectangle([54, 48, 706, 512], 22, outline=255, width=26)
    p.image.paste((12, 14, 14), mask=shade.filter(ImageFilter.GaussianBlur(14)).point(lambda v: int(v * 0.85)))
    p.image.paste(plank, mask=rim.filter(ImageFilter.GaussianBlur(1)))
    p.edges(3, 70)
    return p.done()


@picture
def trough_cloth(): return trough(True)


@picture
def trough_empty(): return trough(False)


@picture
def cloth():
    """The same cloth as her dress, folded, not cut yet. A sewing machine is stitched into its corner: where it belongs."""
    p = tray(211)
    back = [(196, 116), (560, 98), (600, 420), (212, 452)]
    shadow(p, back, 20, (10, 16))
    for i, (dx, dy) in enumerate(((10, 14), (5, 7), (0, 0))):
        woven(p, [(x + dx, y + dy) for x, y in back], tuple(int(v * (0.72 + 0.14 * i)) for v in CLOTH), 212 + i)
        p.line([(212 + dx, 452 + dy), (600 + dx, 420 + dy), (560 + dx, 98 + dy)], (26, 28, 26), 4, 3, 0.8, 0.2)
    for way in (((232, 150), (300, 280), (288, 420)), ((420, 116), (452, 220), (560, 330)), ((300, 130), (356, 190))):
        p.line(way, (44, 47, 43), 8, 12, 0.5, 0.4); p.line([(x + 6, y - 5) for x, y in way], (112, 116, 106), 4, 12, 0.4, 0.5)
    p.stitches = True                                           # not drawn: short threads, one after the other
    sewing(p, 430, 318, 1.12, (34, 16, 15), 9, wobble=1.0, bite=0.2)
    sewing(p, 429, 316, 1.12, THREAD, 7, wobble=1.0, bite=0.2)
    p.stitches = False
    p.line([(504, 372), (560, 396), (590, 452), (560, 500), (640, 528)], THREAD, 4, 12, bite=0.2)
    p.line([(560, 500), (548, 462), (572, 444)], THREAD, 4, 6, bite=0.2)
    return p.done()


@picture
def flat_cloth():
    """A corner of it that hangs over the edge of the trough, dripping."""
    def draw(p):
        shape = [(18, -20), (238, -20), (226, 120), (208, 200), (150, 238), (112, 186), (60, 208), (30, 120)]
        draped(p, shape, tuple(int(v * 1.25) for v in CLOTH), 224, 0)
        for x, wide in ((58, 9), (96, 14), (142, 10), (190, 16)):         # it hangs: its folds go down
            for off, color in ((0, (30, 34, 32)), (wide, (126, 132, 122))):
                p.line([(x + off, 0), (x + off + 5, 90), (x + off - 3, 176)], color, wide, 4, 0.55, 0.1)
        p.line([(150, 226), (142, 240), (150, 254)], THREAD, 6, 3, bite=0.1)
    return cut_out(draw, 256, 256, 222, 128)


@picture
def flat_feet():
    """Somebody small went here with bare wet feet: left, right, on the way up."""
    def draw(p):
        for i, (x, y, side) in enumerate(((180, 790, -1), (332, 300, 1))):
            ball = [(x - 46, y - 66), (x + 40, y - 74), (x + 46, y - 20), (x + side * -8 + 26, y + 40), (x + 28, y + 116), (x, y + 140), (x - 32, y + 118), (x + side * -8 - 24, y + 40), (x - 52, y - 16)]
            body(p, ball, (34, 38, 40), 231 + i, rough=0.5)
            for k in range(5):
                r = (20, 14, 13, 12, 10)[k]
                body(p, round_(x + side * (-40 + k * 20), y - (106, 114, 112, 104, 92)[k], r, r * 1.15, 14), (34, 38, 40), 240 + i * 5 + k)
        for _ in range(16):
            x, y = p.random.uniform(90, 420), p.random.uniform(60, 960)
            body(p, round_(x, y, *(p.random.uniform(3, 11),) * 2, 10), (34, 38, 40), 250)
    return cut_out(draw, 512, 1024, 232, 128)


def shoe(left: float, seed: int) -> Image.Image:
    """A boy's wet shoe, its tip up: sole and heel. left: so much of the water is still there; it dries from its middle and in spots."""
    def draw(p):
        sole = [(128 + x, 180 + y) for x, y in ((-20, -132), (18, -136), (52, -104), (62, -54), (54, 6), (38, 60), (30, 96), (-30, 96), (-44, 52), (-58, 2), (-60, -56), (-46, -108))]
        body(p, sole, (30, 36, 40), seed, rough=0.4)
        body(p, round_(127, 368, 36, 50, 22), (30, 36, 40), seed + 1, rough=0.4)
        for k in range(5):
            x, y = p.random.uniform(40, 216), p.random.uniform(30, 480)
            body(p, round_(x, y, *(p.random.uniform(3, 9),) * 2, 10), (30, 36, 40), seed + 2)
    made = cut_out(draw, 256, 512, seed, 64)
    alpha = np.asarray(made.getchannel("A"), float) / 255
    holes = np.clip((noise(*made.size, 11, seed) - (0.86 - 0.62 * (1 - left))) * 5, 0, 1)
    made.putalpha(Image.fromarray((alpha * (0.42 + 0.50 * left) * (1 - holes * (1 - left * 0.7)) * 255).astype("uint8")))
    return made


@picture
def flat_shoe(): return shoe(1.0, 451)


@picture
def flat_shoe_dries(): return shoe(0.55, 451)


@picture
def flat_shoe_dry(): return shoe(0.15, 451)


@picture
def flat_puddle():
    """Somebody has watered the pots on the balcony, and far too much."""
    def draw(p):
        edge = [(256 + math.cos(a) * r, 256 + math.sin(a) * r * 0.82) for a, r in ((i * 0.0698, 182 + 20 * math.sin(2 * i * 0.0698 + 1) + 14 * math.sin(3 * i * 0.0698) + 11 * math.sin(5 * i * 0.0698 + 2)) for i in range(90))]
        body(p, edge, (30, 36, 40), 461, rough=0.25)
        for i in range(14):
            a, r = p.random.uniform(0, 6.28), p.random.uniform(212, 246)
            body(p, round_(256 + math.cos(a) * r, 256 + math.sin(a) * r * 0.9, *(p.random.uniform(4, 13),) * 2, 12), (30, 36, 40), 462 + i)
    made = cut_out(draw, 512, 512, 460, 256)
    made.putalpha(made.getchannel("A").point(lambda v: int(v * 0.72)))
    return made


@picture
def flat_loose():
    """A loose board in a floor of any colour: only its dark gaps, wider at one end, the holes where its nails were, and that it lies a little deeper."""
    w, h, left, right, top, end = 256, 1024, 72, 184, 26, 996
    rows, columns = np.mgrid[0:h, 0:w].astype(float)
    wild = noise(w, h, 9, 470) * 0.6 + noise(w, h, 60, 471) * 0.4
    def gap(away, wide): return np.clip((wide * (0.55 + 0.9 * wild) - np.abs(away)) / 2.2 + 0.5, 0, 1)
    inside = (rows > top) & (rows < end)
    dark = np.maximum(gap(columns - left, 3.2 + 3.4 * rows / h) * inside, gap(columns - right, 2.6 + 4.6 * rows / h) * inside)
    across = (columns > left) & (columns < right)
    dark = np.maximum(dark, np.maximum(gap(rows - top - (columns - left) * 0.03, 3.5), gap(rows - end + (columns - left) * 0.05, 8.5)) * across)
    for x, y in ((92, 56), (164, 60), (94, 960), (160, 956)):
        dark = np.maximum(dark, np.clip((7.5 - np.hypot(columns - x, rows - y)) / 2 + 0.5, 0, 1))
    deeper = (inside & across) * (0.10 + 0.22 * np.clip(1 - np.abs(columns - right) / 46, 0, 1) + 0.10 * wild)
    alpha = np.maximum(dark * 0.88, deeper)
    return Image.fromarray(np.dstack([np.full((h, w), v) for v in (20, 18, 15)] + [alpha * 255]).astype("uint8"), "RGBA").resize((64, 256), Image.LANCZOS)


def supper(p: Sheet) -> None:
    """Who gets something to eat: a long table, a plate for each, and one that stays empty."""
    p.line([(96, 300), (604, 292), (640, 560), (62, 566), (96, 300)], BROWN, 13, times=2, **CRAYON)
    for x0, x1 in ((110, 104), (588, 598)):
        p.line([(x0, 566), (x1, 742)], BROWN, 14, **CRAYON)
    for i in range(10):
        x, y = 150 + (i % 5) * 100, 356 if i < 5 else 486
        p.ring(x, y, 38, 26, BLACK, 7, 1.1, wobble=4, bite=0.8)
        if i != 7:                                              # a potato each
            p.scribble(round_(x, y, 19, 13, 14), BROWN, 8, 7, 0.4)
    for i, x in enumerate((146, 250, 352, 456, 556)):           # they sit behind it and all look the same way
        p.ring(x, 214, 30, 32, BLACK, 8, 1.1, wobble=4, bite=0.8)
        p.line([(x - 22, 288), (x - 16, 250), (x + 16, 250), (x + 22, 288)], (BLUE, GREY, BLUE, GREY, BLUE)[i], 13, **CRAYON)
        for e in (-4, 14):
            p.ring(x + e, 212, 3, 4, BLACK, 5, 1.2, wobble=1, bite=0.2)
    p.line([(314, 452), (390, 524)], RED, 12, **CRAYON); p.line([(392, 450), (312, 526)], RED, 12, **CRAYON)
    p.ring(352, 690, 26, 28, BLACK, 8, 1.1, wobble=4, bite=0.8)         # and one stands before it
    p.line([(330, 790), (338, 722), (366, 722), (374, 790)], GREY, 13, **CRAYON)


@picture
def crayon_supper():
    p = leaf(54)
    supper(p)
    for x, y in ((60, 50), (640, 46)):
        p.ring(x, y, 6, 6, (70, 60, 54), 9, 1.3, wobble=1, bite=0.2)
    p.folds(((0, 430), (700, 424)), ((350, 0), (346, 860)))
    p.edges(5, 30)
    return p.done()


# ---------------------------------------------------------------- the Sickroom: five bottles, and how they belong (design/chapter-one.md)

GLASS = {"tall": (118, 128, 126), "ball": (52, 74, 112), "squat": (112, 70, 34), "waist": (54, 92, 58), "cone": (126, 40, 36)}
BOTTLE_WAX = {"tall": GREY, "ball": BLUE, "squat": BROWN, "waist": GREEN, "cone": RED}
RIGHT = ("cone", "squat", "waist", "ball", "tall")              # mods/ror15/hide.txt has the same: "bottles_right"


def drawn_bottle(p: Sheet, name: str, x: float, foot: float, s: float) -> None:
    """As a child draws it: the outline, wildly filled, and it has a face."""
    profile = [q for q in yard.BOTTLES[name] if q[1] > 0]
    shape = [(x - r * s, foot - h * s) for h, r in profile] + [(x + r * s, foot - h * s) for h, r in reversed(profile)]
    neck = max(h for h, r in profile) - 1.8
    p.scribble([q for q in shape if foot - q[1] < neck * s], BOTTLE_WAX[name], 9, 13, p.random.choice((0.5, -0.5, 0.8)), dense=0.95)
    p.line([*shape, shape[0]], BLACK, 7, wobble=3, bite=0.8)
    high = {"tall": 8, "ball": 5.4, "squat": 4.4, "waist": 4.0, "cone": 4.2}[name]
    for side in (-1, 1):
        p.ring(x + side * 1.5 * s, foot - (high + 0.6) * s, 0.55 * s, 0.6 * s, BLACK, 6, 1.4, wobble=1, bite=0.2)
    p.line([(x - 1.5 * s, foot - (high - 1.6) * s), (x, foot - (high - 1.1) * s), (x + 1.6 * s, foot - (high - 1.7) * s)], BLACK, 5, 2, bite=0.4)            # not one of them smiles


@picture
def crayon_bottles():
    """On the wall by the bed, by somebody who lay there for a long time: the bottles in their row, and below them what one does when the door opens."""
    p = leaf(57)
    p.line([(48, 372), (664, 362)], BROWN, 13, times=2, **CRAYON)
    for i, name in enumerate(RIGHT):
        drawn_bottle(p, name, (112, 236, 356, 482, 596)[i], 360 - i, 10.6)
    p.line([(92, 640), (92, 806)], BLACK, 10, **CRAYON); p.line([(430, 690), (432, 806)], BLACK, 10, **CRAYON)                       # the bed
    p.scribble([(100, 716), (428, 708), (430, 776), (98, 780)], GREY, 9, 15, 0.5, dense=0.8)
    p.line([(94, 712), (180, 704), (300, 690), (430, 704), (430, 780), (94, 782)], BLACK, 9, **CRAYON)
    p.ring(150, 668, 38, 34, BLACK, 8, 1.1, wobble=4, bite=0.8)
    for x in (136, 164):                                        # eyes shut
        p.line([(x - 9, 664), (x, 670), (x + 9, 663)], BLACK, 6, 1, bite=0.3)
    p.line([(140, 686), (160, 686)], BLACK, 5, 1.5, bite=0.4)
    p.line([(520, 820), (516, 486), (636, 480), (642, 818)], BLACK, 12, **CRAYON)                                                    # the door, a little open
    p.scribble([(582, 494), (632, 490), (636, 812), (584, 812)], BLUE, 10, 17, 0.4, dense=0.8)
    p.scribble([(526, 496), (576, 494), (578, 812), (524, 812)], BLACK, 13, 10, 0.3, dense=1.1, bite=0.4)
    p.scribble(round_(560, 596, 30, 33, 16), (214, 198, 158), 13, 8, 0.4, dense=1.1, bite=0.2)
    p.ring(560, 596, 30, 33, BLACK, 7, 1.1, wobble=3, bite=0.5)
    p.ring(549, 592, 8, 9, BLACK, 10, 1.6, wobble=1, bite=0.1)                                                                        # one eye is enough
    for a in range(3):                                          # and where it looks
        p.line([(536, 598 + a * 9), (450 - a * 16, 616 + a * 18)], RED, 4, 5, bite=0.8)
    p.folds(((0, 430), (700, 424)))
    p.edges(5, 30)
    for x, y in ((56, 44), (644, 40)):
        p.ring(x, y, 6, 6, (70, 60, 54), 9, 1.3, wobble=1, bite=0.2)
    return p.done()


def glass(name: str) -> Image.Image:
    """What goes round a bottle: its colour, darker at the edges and below, the light of the window on it twice, dust on its shoulders, a cork, and a paper label with a face in crayon."""
    size, high = 256, yard.BOTTLES[name][-1][0]
    y, x = np.mgrid[0:size, 0:size].astype(float) / size
    level = 0.45 + 0.35 * np.clip(y * 1.4, 0, 1)                                                                                     # so full it still is
    a = np.array(GLASS[name], float)[None, None] * (0.62 + 0.3 * np.cos((x - 0.5) * 9.4) ** 2 + 0.25 * noise(size, size, 30, 401)[..., :])[..., None]
    a = np.where((y > 0.42)[..., None], a * (level * 1.15)[..., None], a * 1.12)
    for middle, wide, strong in ((0.41, 0.012, 150), (0.60, 0.007, 90), (0.09, 0.012, 80)):
        a += (np.exp(-((x - middle - 0.01 * np.sin(y * 11)) / wide) ** 2) * strong * (0.35 + 0.65 * noise(size, size, 40, 402)))[..., None]
    a += (np.clip(noise(size, size, 3, 403) - 0.55, 0, 1) * 90)[..., None] * np.array([1, 0.96, 0.86])[None, None]
    p = Sheet(size, size, (0, 0, 0), 404)
    p.image = Image.fromarray(np.clip(a, 0, 255).astype("uint8"))
    cork = int(size * 1.6 / high)
    p.image.paste(Sheet(size, size, (124, 92, 58), 405, 0.4).image.crop((0, 0, size, cork)), (0, 0))
    ImageDraw.Draw(p.image).line([(0, cork), (size, cork)], fill=(18, 14, 10), width=3)
    face = {"tall": 8, "ball": 5.0, "squat": 4.0, "waist": 3.6, "cone": 3.8}[name]
    middle, tall, wide = size * (1 - face / high), size * min(4.6 / high, 0.36), 62
    label = [(128 - wide / 2, middle - tall / 2), (128 + wide / 2, middle - tall / 2 + 3), (128 + wide / 2 - 2, middle + tall / 2), (128 - wide / 2 + 3, middle + tall / 2 - 2)]
    body(p, label, (188, 176, 140), 406, rough=0.3)
    for side in (-1, 1):
        p.ring(128 + side * 13, middle - tall * 0.12, 4, 5, BLACK, 5, 1.4, wobble=0.6, bite=0.1)
    p.line([(115, middle + tall * 0.24), (128, middle + tall * 0.17), (142, middle + tall * 0.25)], BLACK, 4, 1, bite=0.2)
    return p.done(128)


for _name in GLASS:
    PICTURES[f"bottle-{_name}"] = functools.partial(glass, _name)


@picture
def sickdrawer():
    """Above its painted front with a dark handle, below the bare wood inside."""
    p = Sheet(512, 256, (92, 106, 122), 411, 0.3)
    p.line([(8, 8), (504, 8), (504, 120), (8, 120), (8, 8)], (56, 66, 78), 5, 1.5, bite=0.3)
    for i in range(26):
        x = p.random.uniform(0, 512)
        p.line([(x, 0), (x + p.random.uniform(-8, 8), 128)], (70, 82, 96), 1.4, 2, 0.35)
    body(p, round_(256, 62, 42, 13), (34, 30, 28), 412)
    p.image.paste(tray(413).image.resize((512, 128)), (0, 128))
    return p.done(128)


@picture
def flat_key():
    return cut_out(lambda p: key(p, 118, 120, 1.25, (150, 132, 100), 0.05), 512, 256, 414, 128)


# ---------------------------------------------------------------- the Sewing Room (design/sewing-room.md): her own dress, piece by piece. The first of three is always what Jennifer wears
WOOL, LINEN, WHITE, STONE = tuple(int(v * 1.55) for v in CLOTH), (170, 156, 128), (206, 206, 198), (150, 30, 32)


def piece(draw, seed: int) -> Image.Image: return cut_out(draw, 512, 512, seed, 256)


def buttons(p: Sheet, spots, r: float = 9) -> None:
    for i, (x, y) in enumerate(spots):
        shadow(p, round_(x, y, r, r, 14), 3, (2, 3)); body(p, round_(x, y, r, r, 14), (188, 180, 160), 440 + i, rough=0.1)


def seam(p: Sheet, way) -> None: p.line(way, (40, 42, 40), 5, 2, 0.8, 0.2)


def collar_points(p: Sheet) -> None:
    """White, turned down, with two long points."""
    for side in (-1, 1):
        wing = [(256 + side * 10, 176), (256 + side * 96, 128), (256 + side * 176, 170), (256 + side * 168, 250), (256 + side * 74, 372), (256 + side * 20, 262)]
        shadow(p, wing, 10, (6, 10)); body(p, wing, WHITE, 450 + side, rough=0.12)
        p.line([(256 + side * 30, 262), (256 + side * 76, 346), (256 + side * 154, 244)], (150, 150, 142), 3, 2, 0.7, 0.2)
    body(p, [(166, 150), (212, 112), (300, 112), (346, 150), (300, 178), (212, 178)], (150, 150, 144), 452, rough=0.1)


def collar_lace(p: Sheet) -> None:
    """Round and wide, with a border of lace, as little girls wear it."""
    for i in range(22):
        a = math.tau * i / 22
        shape = round_(256 + 176 * math.cos(a), 262 + 140 * math.sin(a), 34, 32, 14)
        shadow(p, shape, 5, (4, 6)); body(p, shape, WHITE, 460 + i, rough=0.1)
        body(p, round_(256 + 180 * math.cos(a), 262 + 144 * math.sin(a), 8, 8, 10), (74, 72, 68), 461, rough=0.1)
    disc = round_(256, 262, 164, 128); body(p, disc, WHITE, 462, rough=0.12)
    body(p, round_(256, 232, 74, 50), (60, 58, 56), 463, rough=0.2)


def collar_bow(p: Sheet) -> None:
    """High and dark, closed up to the chin, with a big bow."""
    band = [(146, 130), (366, 130), (356, 256), (156, 256)]
    shadow(p, band, 10, (6, 10)); woven(p, band, (62, 58, 66), 464)
    for side in (-1, 1):
        wing = [(256, 268), (256 + side * 60, 216), (256 + side * 164, 208), (256 + side * 172, 330), (256 + side * 66, 322)]
        shadow(p, wing, 8, (5, 9)); body(p, wing, (128, 44, 48), 465 + side, rough=0.2)
        tail = [(256 + side * 8, 286), (256 + side * 60, 420), (256 + side * 104, 402), (256 + side * 40, 280)]
        shadow(p, tail, 6, (4, 7)); body(p, tail, (112, 38, 42), 467 + side, rough=0.2)
    body(p, round_(256, 272, 30, 28, 14), (140, 52, 54), 469, rough=0.15)


ARM = [(150, 60), (236, 36), (300, 66), (312, 160), (330, 300), (352, 402), (258, 420), (216, 300), (170, 180)]


def sleeve_cuff(p: Sheet) -> None:
    """Long and plain, a white cuff at its end and small buttons up the arm."""
    shadow(p, ARM, 12, (8, 12)); woven(p, ARM, WOOL, 470)
    cuff = [(252, 408), (358, 388), (374, 452), (266, 474)]
    shadow(p, cuff, 6, (4, 7)); body(p, cuff, WHITE, 471, rough=0.12)
    buttons(p, [(322, 366), (315, 336), (308, 306), (301, 276)], 10)
    seam(p, [(160, 92), (236, 112), (304, 96)])


def sleeve_puff(p: Sheet) -> None:
    """Short, blown up like a balloon, and a band."""
    puff = [(110, 210), (150, 110), (256, 72), (364, 108), (406, 210), (366, 300), (256, 322), (146, 302)]
    shadow(p, puff, 12, (8, 12)); woven(p, puff, WOOL, 472)
    for x in (170, 214, 256, 300, 344):
        p.line([(256 + (x - 256) * 0.7, 92), (x + (x - 256) * 0.25, 200), (256 + (x - 256) * 0.75, 306)], (52, 55, 51), 6, 5, 0.6, 0.3)
    band = [(158, 300), (354, 298), (348, 344), (164, 346)]
    shadow(p, band, 6, (4, 7)); body(p, band, (62, 60, 58), 473, rough=0.2)


def sleeve_frill(p: Sheet) -> None:
    """Long, and at the hand it opens into a wide frill."""
    arm = [*ARM[:4], (322, 270), (246, 292), *ARM[-1:]]
    shadow(p, arm, 12, (8, 12)); woven(p, arm, WOOL, 474)
    for k, (wide, y) in enumerate(((100, 292), (124, 372))):
        shape = [(286 - wide * 0.55, y - 20), (286 + wide * 0.45, y - 34)]
        shape += [(286 + wide * (1.0 - i / 4.5) - 8, y + 84 + (18 if i % 2 else -6) - i * 2) for i in range(10)]
        shadow(p, shape, 7, (5, 8)); body(p, shape, WHITE if k else (176, 176, 168), 475 + k, rough=0.12)
        for i in range(6):
            p.line([(286 - wide * 0.4 + i * wide * 0.16, y - 16), (286 - wide * 0.75 + i * wide * 0.32, y + 72)], (134, 134, 128), 3, 3, 0.7, 0.2)


WAIST = [(140, 96), (206, 70), (256, 110), (306, 70), (372, 96), (394, 210), (356, 330), (352, 432), (160, 432), (156, 330), (118, 210)]


def front(p: Sheet, seed: int) -> None:
    shadow(p, WAIST, 14, (8, 13)); woven(p, WAIST, WOOL, seed)
    seam(p, [(150, 246), (200, 262), (256, 252), (312, 262), (362, 246)])
    seam(p, [(198, 266), (190, 350), (196, 430)]); seam(p, [(314, 266), (322, 350), (316, 430)])


def front_stone(p: Sheet) -> None:
    """Smooth, not a single button; only a red stone at the throat."""
    front(p, 480)
    shadow(p, round_(256, 146, 34, 42), 6, (4, 7)); body(p, round_(256, 146, 34, 42), (176, 168, 150), 481, rough=0.15)
    body(p, round_(256, 146, 25, 32), STONE, 482, rough=0.1)
    p.line([(246, 128), (242, 140)], (226, 150, 144), 6, 1, 0.9, 0.1)


def front_buttons(p: Sheet) -> None:
    """A row of buttons from top to bottom."""
    front(p, 483); seam(p, [(256, 112), (258, 270), (256, 430)])
    buttons(p, [(256, 140 + 48 * i) for i in range(6)], 13)


def front_laces(p: Sheet) -> None:
    """Open in the middle and laced across, like a boot."""
    front(p, 484)
    gap = [(238, 108), (274, 108), (282, 260), (276, 428), (236, 428), (230, 260)]
    body(p, gap, (150, 148, 140), 485, rough=0.15)
    for i in range(7):
        y = 130 + i * 42
        p.line([(228, y), (284, y + 40)], (52, 40, 36), 7, 2, bite=0.2); p.line([(284, y), (228, y + 40)], (52, 40, 36), 7, 2, bite=0.2)
    p.line([(250, 420), (214, 470), (190, 440), (244, 424)], (52, 40, 36), 6, 4, bite=0.2); p.line([(262, 420), (300, 472), (322, 440), (268, 424)], (52, 40, 36), 6, 4, bite=0.2)


SKIRT = [(168, 60), (344, 60), (400, 220), (452, 400), (60, 400), (112, 220)]


def skirt(p: Sheet, seed: int) -> None:
    shadow(p, SKIRT, 14, (8, 13)); woven(p, SKIRT, WOOL, seed)
    for a, b in ((214, 158), (256, 256), (298, 354)):
        p.line([(a, 66), ((a + b) / 2, 220), (b, 396)], (46, 49, 46), 7, 4, 0.7, 0.3); p.line([(a + 7, 66), ((a + b) / 2 + 8, 220), (b + 9, 396)], (128, 132, 124), 4, 4, 0.5, 0.4)


def hem_plain(p: Sheet) -> None:
    """Straight round, with nothing on it."""
    skirt(p, 490); p.line([(70, 384), (256, 390), (444, 384)], (52, 55, 51), 4, 1.5, 0.8, 0.2)


def hem_frills(p: Sheet) -> None:
    """Two rows of white frills."""
    skirt(p, 491)
    for k, (y, x0, x1) in enumerate(((336, 80, 434), (400, 56, 458))):
        for i in range(12):
            x = x0 + (x1 - x0) * (i + 0.5) / 12
            shape = [(x - 14, y - 26), (x + 14, y - 26), (x + 23, y + 30), (x, y + 42), (x - 23, y + 30)]
            shadow(p, shape, 4, (3, 5)); body(p, shape, WHITE, 492 + k, rough=0.12)


def hem_points(p: Sheet) -> None:
    """Cut into points, and a dark ribbon above them."""
    skirt(p, 494)
    for i in range(8):
        x = 60 + 49 * (i + 0.5)
        shape = [(x - 25, 392), (x + 25, 392), (x + 2, 470)]
        shadow(p, shape, 5, (3, 6)); woven(p, shape, WOOL, 495)
    p.line([(84, 330), (256, 338), (430, 330)], (128, 44, 48), 22, 2, bite=0.3); p.line([(76, 362), (256, 370), (438, 362)], (128, 44, 48), 9, 2, bite=0.3)


for _kind, _all in (("collar", (collar_points, collar_lace, collar_bow)), ("sleeve", (sleeve_cuff, sleeve_puff, sleeve_frill)), ("front", (front_stone, front_buttons, front_laces)), ("hem", (hem_plain, hem_frills, hem_points))):
    for _i, _draw in enumerate(_all):
        PICTURES[f"piece-{_kind}-{_i + 1}"] = functools.partial(piece, _draw, 500 + _i)


# The doll it is made on: what lies round it, from its back to its back, so its front is in the middle (yard.turned)
@picture
def doll_linen():
    p = Sheet(256, 512, LINEN, 601, 0.24)
    for i in range(0, 520, 5):
        p.line([(0, i), (256, i + 3)], (128, 114, 90), 1, 0.4, 0.5); p.line([(i, 0), (i + 4, 512)], (136, 122, 98), 1, 0.4, 0.4)
    for x in (2, 64, 128, 192, 254):
        p.line([(x, 120), (x + 3, 300), (x, 512)], (92, 78, 58), 3, 3, 0.9, 0.2)
        for y in range(130, 510, 16):
            p.line([(x - 6, y), (x + 6, y + 4)], (92, 78, 58), 2, 0.5, 0.8, 0.2)
    p.line([(0, 330), (128, 334), (256, 330)], (150, 46, 42), 2.4, 2, bite=0.2)
    p.stain(60, 420, 60, (112, 84, 48), 0.5, 602); p.stain(206, 200, 34, (104, 62, 44), 0.45, 603)
    red = dict(wobble=1.6, bite=0.4)                            # the one sign of all of it: look here
    for x in (118, 138):
        for lean in (-1, 1):
            p.line([(x - 5, 60 - 5 * lean), (x + 5, 60 + 5 * lean)], (150, 40, 38), 3, 0.8, bite=0.2)
    p.line([(116, 82), (128, 78), (141, 83)], (150, 40, 38), 3, **red)
    return p.done()


@picture
def doll_face():
    """What lies round its head, the face in the middle: big enough that one sees across the room where it looks (610). Eight points are a centimetre."""
    p = Sheet(512, 256, LINEN, 601, 0.24)
    for i in range(0, 520, 5):
        p.line([(0, i), (512, i + 3)], (128, 114, 90), 1, 0.4, 0.5); p.line([(i, 0), (i + 4, 256)], (136, 122, 98), 1, 0.4, 0.4)
    for x in (4, 128, 384, 508):
        p.line([(x, 0), (x + 3, 130), (x, 256)], (92, 78, 58), 3, 3, 0.9, 0.2)
        for y in range(10, 250, 16):
            p.line([(x - 7, y), (x + 7, y + 4)], (92, 78, 58), 2, 0.5, 0.8, 0.2)
    p.stain(256, 150, 74, (112, 84, 48), 0.32, 602); p.stain(420, 90, 30, (104, 62, 44), 0.4, 603)
    red, dark = (138, 30, 28), (74, 16, 16)
    for x in (222, 290):
        for color, wide in ((dark, 9), (red, 5)):
            for lean in (-1, 1):
                p.line([(x - 15, 118 - 15 * lean), (x + 14, 118 + 15 * lean)], color, wide, 1.6, bite=0.15)
    for color, wide in ((dark, 7), (red, 4)):                   # its mouth is sewn shut
        p.line([(216, 178), (240, 187), (272, 187), (298, 176)], color, wide, 2, bite=0.15)
        for x, y in ((226, 181), (242, 186), (258, 187), (274, 185), (288, 180)):
            p.line([(x - 2, y - 9), (x + 2, y + 9)], color, wide - 2, 1, bite=0.15)
    return p.done()


def wool(seed: int, folds: int, raw: bool) -> Sheet:
    p = Sheet(512, 256, WOOL, seed, 0.20)
    for i in range(-256, 520, 4):
        p.line([(i, 0), (i + 20, 256)], (74, 78, 72), 1, 0.3, 0.6)
    for y in range(0, 256, 4):
        p.line([(0, y), (512, y + 2)], (78, 82, 76), 1, 0.3, 0.5)
    for i in range(folds):
        x = (i + 0.5) * 512 / folds + p.random.uniform(-6, 6)
        for off, color, dense in ((0, (44, 47, 44), 0.75), (14, (142, 146, 136), 0.4)):
            p.line([(x + off, 0), (x + off + 3, 120), (x + off, 256)], color, 11 if off == 0 else 8, 4, dense, 0.3)
    if raw:                                                     # nobody has sewn it yet: chalk, pins and threads that hang out
        for y in (60, 196):
            p.line([(0, y), (170, y + 6), (512, y - 4)], (214, 210, 196), 3, 3, 0.8, 0.8)
        for i in range(9):
            x, y = p.random.uniform(20, 490), p.random.uniform(30, 220)
            p.line([(x, y), (x + 12, y + 5)], (206, 206, 200), 2.4, 0.4, bite=0.1); p.line([(x, y), (x + 2, y + 1)], RED, 5, 0.2, bite=0.1)
    return p


def frayed(p: Sheet, teeth: int, deep: int) -> Image.Image:
    """Its lower edge isn't hemmed."""
    out = p.done()
    cut = Image.new("L", out.size, 255); draw = ImageDraw.Draw(cut)
    for i in range(teeth):
        x, wide = out.width * i / teeth, out.width / teeth
        draw.polygon([(x, out.height + 1), (x + wide * 0.5, out.height - deep * p.random.uniform(0.3, 1)), (x + wide, out.height + 1)], fill=0)
    out.putalpha(ImageChops.multiply(out.getchannel("A"), cut))
    return out


@picture
def doll_skirt_raw(): return frayed(wool(610, 13, True), 34, 34)


@picture
def doll_skirt(): return wool(611, 10, False).done()


@picture
def doll_top_raw(): return wool(612, 5, True).done()


@picture
def doll_top():
    """The front lies in the middle: the seam below the yoke, and the red stone."""
    p = wool(613, 0, False)
    p.line([(0, 104), (128, 112), (256, 104), (384, 112), (512, 104)], (40, 42, 40), 4, 2, 0.9, 0.2)
    for x in (190, 322):
        p.line([(x, 110), (x - 4, 180), (x, 256)], (46, 48, 46), 4, 2, 0.8, 0.2)
    body(p, round_(256, 34, 11, 24), (176, 168, 150), 614, rough=0.15); body(p, round_(256, 34, 8, 18), STONE, 615, rough=0.1)
    return p.done()


@picture
def doll_collar():
    """White, and open at the throat: the two points come from its lower edge."""
    p = Sheet(512, 128, WHITE, 616, 0.10)
    p.line([(0, 112), (180, 112), (232, 120)], (150, 150, 142), 4, 1.5, 0.7, 0.2); p.line([(512, 112), (332, 112), (280, 120)], (150, 150, 142), 4, 1.5, 0.7, 0.2)
    out = p.done()
    cut = Image.new("L", out.size, 255)
    ImageDraw.Draw(cut).polygon([(246, 20), (266, 20), (292, 129), (220, 129)], fill=0)
    for a, b in ((-1, 206), (306, 513)):
        ImageDraw.Draw(cut).polygon([(a, 129), (a, 92), (b, 92 if a < 0 else 92), (b, 129)], fill=0)
    out.putalpha(cut.filter(ImageFilter.GaussianBlur(1)))
    return out


@picture
def doll_sleeve():
    p = Sheet(256, 512, WOOL, 617, 0.20)
    for i in range(-512, 260, 4):
        p.line([(i, 0), (i + 40, 512)], (74, 78, 72), 1, 0.3, 0.6)
    p.line([(20, 0), (28, 200), (20, 430)], (46, 49, 46), 8, 6, 0.7, 0.3); p.line([(180, 40), (170, 230), (188, 420)], (46, 49, 46), 8, 6, 0.7, 0.3)
    p.image.paste(Sheet(256, 72, WHITE, 618, 0.10).image, (0, 440))
    p.line([(0, 440), (256, 440)], (60, 60, 58), 4, 1, bite=0.2)
    buttons(p, [(128, 408 - 26 * i) for i in range(4)], 8)
    return p.done()


@picture
def red_thread():
    p = Sheet(32, 32, (176, 40, 38), 620, 0.3)
    for i in range(-32, 40, 6):
        p.line([(i, 0), (i + 14, 32)], (112, 24, 24), 2, 0.4, bite=0.1)
    return p.done()


# What children think their mother looked like. Nobody of them is right: there is always something that Jennifer doesn't wear.
def mother(p: Sheet, x, y, hair: str, collar: str, sleeve: str, front_: str, hem: str, c=BLUE) -> None:
    dress_ = [(x - 40, y), (x + 40, y), (x + 34, y + 120), (x + 128, y + 380), (x - 128, y + 380), (x - 34, y + 120)]
    p.scribble(dress_, c, 11, 17, 0.45); p.line([*dress_, dress_[0]], BLACK, 9, **CRAYON)
    head(p, x, y - 74, 52)
    p.line([(x - 18, y - 52), (x, y - 44), (x + 18, y - 54)], RED, 6, 2, bite=0.6)
    if hair == "long":
        for side in (-1, 1):
            p.line([(x + side * 20, y - 126), (x + side * 60, y - 100), (x + side * 66, y - 10)], STRAW, 13, **CRAYON)
    elif hair == "curls":
        for i in range(9):
            p.ring(x + 62 * math.cos(math.pi * (1 + i / 8)), y - 82 + 58 * math.sin(math.pi * (1 + i / 8)), 14, 14, BROWN, 7, 1.2, wobble=3, bite=0.9)
    else:
        p.ring(x, y - 142, 26, 22, BROWN, 10, 1.6, wobble=4, bite=0.9)
    for side in (-1, 1):                                        # arms
        end = (x + side * (74 if sleeve == "short" else 112), y + (62 if sleeve == "short" else 150))
        p.line([(x + side * 40, y + 8), end], BLACK, 9, **CRAYON)
        if sleeve == "short":
            p.ring(x + side * 58, y + 34, 30, 28, c, 9, 1.4, wobble=4, bite=0.8); p.line([end, (x + side * 112, y + 150)], BLACK, 5, 5, bite=0.8)
        elif sleeve == "frill":
            p.scribble([(end[0] - 26, end[1] - 14), (end[0] + 26, end[1] - 14), (end[0] + 40, end[1] + 30), (end[0] - 40, end[1] + 30)], RED, 7, 9)
        else:
            p.ring(end[0], end[1], 15, 12, GREY, 8, 1.3, wobble=3, bite=0.8)
    if collar == "lace":
        p.line([(x - 52 + i * 13, y + (4 if i % 2 else 26)) for i in range(9)], RED, 8, 2, bite=0.8)
    elif collar == "bow":
        for side in (-1, 1):
            p.line([(x, y + 14), (x + side * 40, y - 8), (x + side * 40, y + 36), (x, y + 14)], RED, 9, 4, bite=0.8)
    elif collar == "points":
        for side in (-1, 1):
            p.line([(x, y + 2), (x + side * 38, y + 2), (x + side * 22, y + 34), (x, y + 2)], GREY, 8, 3, bite=0.8)
    if front_ == "buttons":
        for i in range(5):
            p.ring(x, y + 52 + i * 36, 8, 8, BLACK, 7, 1.3, wobble=1.5, bite=0.6)
    elif front_ == "laces":
        for i in range(5):
            p.line([(x - 20, y + 46 + i * 32), (x + 20, y + 72 + i * 32)], RED, 6, 2, bite=0.7); p.line([(x + 20, y + 46 + i * 32), (x - 20, y + 72 + i * 32)], RED, 6, 2, bite=0.7)
    if hem == "frills":
        p.line([(x - 128 + i * 16, y + 372 + (26 if i % 2 else 0)) for i in range(17)], RED, 9, 3, bite=0.8)
    elif hem == "points":
        p.line([(x - 128 + i * 32, y + 380 + (44 if i % 2 else 0)) for i in range(9)], c, 9, 3, bite=0.8); p.line([(x - 112, y + 330), (x + 112, y + 330)], RED, 9, **CRAYON)
    for side in (-1, 1):
        p.line([(x + side * 34, y + 384), (x + side * 36, y + 452), (x + side * 62, y + 456)], BLACK, 9, **CRAYON)


def wall_paper(seed: int, *who) -> Image.Image:
    p = leaf(seed)
    mother(p, *who)
    p.stain(350, 36, 12, (52, 44, 34), 0.9, seed, False)
    p.edges(5, 30)
    return p.done(512)


for _name, _who in {"mother-1": (71, 350, 260, "long", "lace", "long", "", "frills", BLUE), "mother-2": (72, 350, 270, "curls", "points", "short", "buttons", "", GREEN),
                    "mother-3": (73, 340, 262, "bun", "bow", "frill", "", "points", BROWN), "mother-4": (74, 356, 266, "long", "", "long", "laces", "", GREY)}.items():
    PICTURES[_name] = functools.partial(wall_paper, *_who)


@picture
def mother_back():
    """Its other side: blank, and what is drawn comes through a little."""
    p = leaf(75)
    faint = np.asarray(wall_paper(71, 350, 260, "long", "lace", "long", "", "frills", BLUE).convert("L").resize((700, 860)).transpose(Image.FLIP_LEFT_RIGHT), float)
    p.image.paste((120, 104, 74), mask=Image.fromarray(np.clip((110 - faint) * 0.9, 0, 70).astype("uint8")))
    p.edges(5, 30)
    return p.done(512)


@picture
def rabbit_sewn():
    """On the table of the machine, the needle still in the thread: it has both its eyes."""
    p = Sheet(760, 900, (92, 66, 44), 621, 0.34)
    for i in range(46):
        y = p.random.uniform(0, 900); p.line([(0, y), (380, y + p.random.uniform(-10, 10)), (760, y + p.random.uniform(-14, 14))], (58, 38, 25), p.random.uniform(1.5, 5), 4, 0.5, 0.5)
    shadow(p, [(236, 300), (520, 300), (560, 520), (500, 790), (280, 790), (200, 540)], 26, (16, 24))
    mended(p)
    p.line([(332, 308), (300, 250), (180, 230), (110, 330), (140, 420)], THREAD, 5, 9, bite=0.15)
    p.line([(140, 420), (176, 520)], (196, 196, 190), 6, 0.5, bite=0.05); p.line([(140, 420), (146, 436)], (60, 58, 56), 3, 0.3, bite=0.05)
    for shape in ([(560, 706), (584, 698), (594, 806), (568, 812)], [(668, 694), (692, 688), (702, 794), (676, 800)]):
        shadow(p, shape, 8, (8, 12)); body(p, shape, (156, 122, 82), 622, rough=0.4)
    reel = [(584, 716), (670, 706), (678, 786), (590, 796)]
    body(p, reel, THREAD, 623, rough=0.25)
    p.edges(4, 70)
    return p.done()


@picture
def form_bare():
    """The doll without a dress, from near by. What she says to it stands below."""
    p = Sheet(700, 860, (44, 50, 56), 624, 0.4)
    torso = [(300, 250), (400, 250), (430, 300), (520, 336), (540, 430), (500, 560), (478, 640), (520, 760), (530, 880), (170, 880), (180, 760), (222, 640), (200, 560), (160, 430), (180, 336), (270, 300)]
    shadow(p, torso, 26, (18, 22)); woven(p, torso, LINEN, 625)
    ball = round_(350, 150, 92, 112); shadow(p, ball, 20, (12, 18)); woven(p, ball, LINEN, 626)
    for way in ([(350, 262), (356, 560), (350, 870)], [(236, 330), (250, 560), (226, 860)], [(464, 330), (452, 560), (476, 860)], [(350, 40), (352, 110)]):
        p.line(way, (96, 80, 58), 5, 4, 0.8, 0.2)
        for (x0, y0), (x1, y1) in zip(way, way[1:]):
            for i in range(0, 12):
                x, y = x0 + (x1 - x0) * i / 12, y0 + (y1 - y0) * i / 12
                p.line([(x - 9, y), (x + 9, y + 4)], (96, 80, 58), 3, 0.6, 0.8, 0.2)
    for x in (314, 388):
        for lean in (-1, 1):
            p.line([(x - 15, 142 - 15 * lean), (x + 15, 142 + 15 * lean)], (150, 40, 38), 8, 1.5, bite=0.3)
    p.line([(306, 206), (350, 194), (396, 208)], (150, 40, 38), 7, 3, bite=0.3)
    for i in range(14):
        x, y = p.random.uniform(200, 500), p.random.uniform(330, 840)
        p.line([(x, y), (x + 14, y + 7)], (204, 204, 198), 3, 0.4, bite=0.1); p.line([(x, y), (x + 2, y + 1)], RED, 7, 0.2, bite=0.1)
    p.edges(4, 90)
    return p.done()


def key_sewing(p: Sheet) -> None:
    """The key to the Sewing Room: red thread is wound round its shank, and it hangs together with the reel."""
    key(p, 190, 176, 1.5, (142, 126, 98), 0.12)
    red, dark = (138, 40, 38), (84, 22, 22)
    for i in range(13):                                         # wound round the shank, close and not very neat
        x, y = 272 + i * 7.4, 186 + i * 0.9
        p.line([(x + p.random.uniform(-3, 3), y - 15), (x + p.random.uniform(-2, 7), y + 16)], dark if i % 4 == 3 else red, 7, 1.2, bite=0.15)
    p.line([(366, 206), (432, 250), (428, 330), (356, 372), (300, 356), (262, 372)], red, 4.5, 9, bite=0.15)
    wood = (156, 122, 82)
    for shape in ([(128, 330), (152, 322), (160, 424), (136, 430)], [(250, 314), (274, 308), (284, 412), (258, 418)]):
        shadow(p, shape, 7, (8, 10)); body(p, shape, wood, 431, rough=0.4)
    middle = [(154, 342), (252, 332), (260, 398), (160, 408)]
    shadow(p, middle, 6, (6, 9)); body(p, middle, red, 432, rough=0.2)
    for i in range(11):
        x = 158 + i * 9
        p.line([(x, 343 - i * 0.9), (x + 5, 405 - i * 0.9)], dark if i % 3 == 0 else (160, 58, 52), 2.6, 1.5, 0.8, 0.2)


@picture
def flat_key_sewing(): return cut_out(key_sewing, 620, 480, 415, 440)


# ---------------------------------------------------------------- upstairs (design/chapter-one.md): the map's other floor, the boy on it, and what the children draw of the new girl

@picture
def map_upstairs():
    """The rooms behind the gallery, on the free corner of the treasure map: the hallway lies along the bottom, the balcony, the Sickroom and the Sick Bay stand on it. mods/ror15/yard/places.txt has the same places
    (lines "upstairs" and "attic"). Drawn later than the rest and in a hurry."""
    def draw(p):
        def room(x0, y0, x1, y1, c, fill, lean):
            shape = [(x0 + 3, y0 - 4), (x1 - 4, y0 + 4), (x1 + 4, y1 - 3), (x0 - 4, y1 + 4)]
            if fill:
                p.scribble(shape, fill, 14, 34, lean, dense=0.75, bite=0.8)
            p.line([*shape, shape[0]], c, 16, **WAX)
        room(150, 214, 846, 330, BLACK, GREY, 0.5)              # the hallway
        room(150, 24, 366, 204, GREEN, None, 0.5)               # the balcony, and its rail
        for i in range(6):
            p.line([(164 + i * 38, 30), (166 + i * 38, 66)], GREEN, 9, 2, bite=0.4)
        for x in (196, 322):                                    # pots
            p.scribble([(x - 20, 154), (x + 20, 154), (x + 14, 192), (x - 14, 192)], BROWN, 10, 10, bite=0.4)
            p.line([(x, 150), (x - 12, 118)], GREEN, 9, 3, bite=0.3); p.line([(x, 150), (x + 14, 112)], GREEN, 9, 3, bite=0.3)
        room(386, 24, 606, 204, BLACK, (150, 96, 70), -0.4)     # the Sickroom: a bed and a cross
        p.line([(410, 118), (410, 190)], BLACK, 12, 2, bite=0.4); p.line([(500, 150), (500, 190)], BLACK, 12, 2, bite=0.4); p.line([(410, 168), (500, 168)], BLACK, 12, 3, bite=0.4)
        p.line([(560, 48), (560, 92)], RED, 13, 1, bite=0.3); p.line([(538, 70), (582, 70)], RED, 13, 1, bite=0.3)
        room(626, 24, 846, 204, BLACK, BLUE, 0.5)               # the Sick Bay: its lamp
        p.scribble([(766, 60), (806, 60), (822, 96), (750, 96)], STRAW, 12, 10, bite=0.3)
        p.line([(766, 60), (806, 60), (822, 96), (750, 96), (766, 60)], BLACK, 10, 2, bite=0.4); p.line([(786, 98), (786, 130)], BLACK, 10, 1, bite=0.3)
        for x0, x1 in ((236, 286), (470, 520), (710, 760)):     # doors: a gap in the wall
            p.line([(x0, 209), (x1, 209)], (196, 178, 138), 24, 1, bite=0.1)
        p.line([(616, 92), (616, 140)], (196, 178, 138), 28, 1, bite=0.1)
        p.line([(150, 252), (150, 296)], (196, 178, 138), 22, 1, bite=0.1)
        for i in range(4):                                      # one goes up there
            p.line([(20 + i * 28, 324 - i * 40), (48 + i * 28, 324 - i * 40), (48 + i * 28, 284 - i * 40)], BROWN, 14, 2, bite=0.4)
        p.line([(28, 250), (74, 176), (62, 206)], RED, 9, 2, bite=0.3); p.line([(74, 176), (48, 188)], RED, 9, 2, bite=0.3)
    return cut_out(draw, 868, 350, 304, 868)


@picture
def figure_boy():
    """The boy upstairs, by the same hand as the girl on the map: a cap, trousers with braces, and he laughs."""
    def draw(p):
        p.scribble([(196, 400), (316, 400), (336, 640), (176, 640)], BLUE, 32, 24)
        p.line([(196, 396), (316, 396), (338, 646), (268, 646), (256, 520), (240, 646), (172, 646), (196, 396)], BLACK, 32, 5, bite=0.3)
        for side in (-1, 1):
            p.line([(256 + side * 40, 396), (256 + side * 34, 296)], BLACK, 24, 3, bite=0.3)
            p.line([(256 + side * 52, 320), (256 + side * 150, 440)], BLACK, 32, 5, bite=0.3)
            p.line([(256 + side * 48, 650), (256 + side * 50, 740), (256 + side * 84, 748)], BLACK, 32, 4, bite=0.3)
        p.scribble(round_(256, 190, 88, 90, 24), (232, 218, 184), 26, 18, bite=0.2)
        p.ring(256, 190, 96, 98, BLACK, 34, 1.1, wobble=4, bite=0.3)
        p.scribble([(156, 132), (190, 66), (300, 58), (350, 104), (420, 136)], BROWN, 26, 16, bite=0.2)
        p.line([(150, 140), (190, 62), (304, 54), (352, 104), (430, 140), (150, 140)], BLACK, 28, 5, bite=0.3)
        for x in (222, 292):
            p.ring(x, 190, 8, 10, BLACK, 16, 1.2, wobble=1, bite=0.1)
        p.line([(214, 226), (256, 250), (300, 224)], RED, 18, 3, bite=0.2)
    return cut_out(draw, 512, 768, 305, 128)


# ---------------------------------------------------------------- the poster remembers (613): what has happened to her upstairs, small, on the free corners of the map (places.txt, lines "drew")
SKIN, HAIR = (232, 218, 184), (120, 78, 40)


def small_girl(p: Sheet, x, y, s, frock=FROCK, hair=HAIR, arms=((-1, 90), (1, 90)), smile: bool = False, eyes: bool = True) -> None:
    """The girl of the map, smaller. y is where her feet are; arms: side, and how low the hand is."""
    def spot(*points): return [(x + a * s, y + b * s) for a, b in points]
    p.scribble(spot((0, -330), (-112, -90), (112, -90)), frock, 26, 22)
    p.line(spot((0, -334), (-118, -86), (118, -86), (0, -334)), BLACK, 25, 4, bite=0.3)
    for lx in (-44, 44):
        p.line(spot((lx, -84), (lx - 2, -8), (lx + 20, -4)), BLACK, 25, 3, bite=0.3)
    for side, low in arms:
        p.line(spot((side * 26, -262), (side * 122, -262 + low)), BLACK, 23, 4, bite=0.3)
    p.scribble(round_(x, y - 408 * s, 68 * s, 72 * s, 22), SKIN, 22, 15, bite=0.2)
    p.ring(x, y - 408 * s, 74 * s, 78 * s, BLACK, 25, 1.1, wobble=3, bite=0.3)
    for x0, x1 in ((-76, -98), (-60, -76), (62, 78), (78, 100)):
        p.line(spot((0, -482), (x0, -440), (x1, -330)), hair, 25, 5, bite=0.3)
    if eyes:
        for ex in (-25, 27):
            p.ring(x + ex * s, y - 408 * s, 6, 7, BLACK, 12, 1.2, wobble=1, bite=0.1)
    if smile:
        p.line(spot((-30, -376), (0, -358), (30, -378)), RED, 13, 2, bite=0.2)


def remembered(draw, seed: int) -> Image.Image: return cut_out(draw, 512, 640, seed, 256)


@picture
def drew_caught():
    """She sits behind bars, and the door has a big lock."""
    def draw(p):
        small_girl(p, 256, 566, 0.92)
        closed(p, [(66, 70), (446, 62), (452, 590), (60, 584)], BLACK, 26)
        for x in (126, 198, 316, 388):
            p.line([(x, 76), (x + p.random.uniform(-10, 10), 580)], BLACK, 25, 7, bite=0.5)
    return remembered(draw, 321)


def two_eyes(p, x, y) -> None:
    for ex in (-34, 34):
        p.scribble(round_(x + ex, y, 25, 29, 16), (236, 228, 204), 18, 8, bite=0.1); p.scribble(round_(x + ex, y, 25, 29, 16), (236, 228, 204), 18, 8, -0.5, bite=0.1)
        p.ring(x + ex, y, 27, 31, BLACK, 13, 1.1, wobble=2, bite=0.2)
        p.ring(x + ex, y + 4, 5, 6, BLACK, 13, 1.2, wobble=1, bite=0.1)


def her_top(p, x, y) -> None:
    """Hair and eyes, over the edge of something."""
    p.scribble(round_(x, y, 80, 84, 22), SKIN, 24, 15, bite=0.2)
    p.ring(x, y, 88, 90, BLACK, 24, 1.1, wobble=3, bite=0.3)
    two_eyes(p, x, y + 12)
    for x0, x1 in ((-84, -104), (-62, -78), (64, 80), (86, 106)):
        p.line([(x, y - 88), (x + x0, y - 42), (x + x1, y + 62)], HAIR, 26, 5, bite=0.3)


@picture
def drew_screen():
    """Two eyes over the screen in the Sick Bay, and two feet below it."""
    def draw(p):
        her_top(p, 262, 170)
        for x in (226, 300):
            p.line([(x, 540), (x, 588), (x + 26, 592)], BLACK, 25, 3, bite=0.3)
        for i, (x0, x1, a, b) in enumerate(((60, 188, 210, 236), (188, 326, 236, 208), (326, 454, 208, 238))):
            wing = [(x0, a), (x1, b), (x1, b + 318), (x0, a + 318)]
            p.scribble(wing, SKIN, 30, 14, bite=0.1); p.scribble(wing, GREEN, 22, 34, 0.5 if i % 2 else -0.5, bite=0.6)
            closed(p, wing, BLACK, 24)
    return remembered(draw, 322)


@picture
def drew_curtain():
    """Two eyes in the gap of a curtain, and two feet below it."""
    def draw(p):
        p.scribble([(176, 90), (340, 90), (350, 520), (170, 520)], BLACK, 30, 20)
        two_eyes(p, 258, 226)
        for x in (222, 296):
            p.line([(x, 520), (x, 582), (x + 26, 586)], BLACK, 25, 3, bite=0.3)
        for side in (-1, 1):
            hangs = [(256 + side * 206, 70), (256 + side * 40, 70), (256 + side * 84, 320), (256 + side * 60, 536), (256 + side * 200, 536)]
            p.scribble(hangs, FROCK, 26, 26, 0.5 * side, bite=0.5)
            closed(p, hangs, BLACK, 24)
            p.line([(256 + side * 150, 84), (256 + side * 160, 524)], BLACK, 17, 9, bite=0.6)
        p.line([(30, 62), (482, 56)], BROWN, 34, 4, bite=0.4)
    return remembered(draw, 323)


@picture
def drew_bed():
    """Two eyes under a bed: the cot, or the end of one."""
    def draw(p):
        p.scribble([(76, 360), (436, 360), (436, 540), (76, 540)], BLACK, 30, 20)
        two_eyes(p, 250, 452)
        p.scribble([(60, 252), (452, 252), (452, 344), (60, 344)], SKIN, 26, 13, bite=0.2)
        p.line([(70, 246), (150, 204), (220, 246)], BLACK, 24, 4, bite=0.4)
        p.scribble([(210, 252), (452, 252), (452, 344), (210, 344)], (150, 96, 70), 22, 24, bite=0.5)
        closed(p, [(56, 250), (456, 250), (456, 348), (56, 348)], BLACK, 25)
        for x, top in ((48, 120), (464, 190)):
            p.line([(x, top), (x, 570)], BLACK, 34, 4, bite=0.4)
    return remembered(draw, 324)


@picture
def drew_found():
    """He sits with his hands before his face, she stands there and points, and a red ring is round him: that one was right."""
    def draw(p):
        x, y = 356, 420
        p.scribble([(x - 66, y + 70), (x + 62, y + 70), (x + 82, y + 158), (x - 86, y + 158)], BLUE, 24, 20)
        p.line([(x - 60, y + 66), (x - 92, y + 164), (x + 88, y + 164), (x + 58, y + 66)], BLACK, 23, 4, bite=0.3)
        p.scribble(round_(x, y, 62, 66, 22), SKIN, 22, 15, bite=0.2)
        p.ring(x, y, 68, 72, BLACK, 23, 1.1, wobble=3, bite=0.3)
        p.scribble([(x - 76, y - 34), (x - 50, y - 84), (x + 40, y - 88), (x + 74, y - 36)], BROWN, 22, 14, bite=0.2)
        p.line([(x - 80, y - 32), (x - 50, y - 88), (x + 42, y - 92), (x + 80, y - 32), (x - 80, y - 32)], BLACK, 20, 3, bite=0.3)
        for side in (-1, 1):                                    # his hands
            p.line([(x + side * 74, y + 96), (x + side * 82, y + 40), (x + side * 26, y + 12)], BLACK, 26, 3, bite=0.3)
        p.ring(x, y + 26, 138, 172, RED, 25, 1.12, wobble=7, bite=0.4)
        small_girl(p, 128, 596, 0.84, arms=((-1, 96), (1, 6)))
    return remembered(draw, 325)


@picture
def drew_comforted():
    """Two girls hand in hand. The small one has cried, and doesn't any more."""
    def draw(p):
        small_girl(p, 154, 592, 0.98, arms=((-1, 96), (1, 80)), smile=True)
        small_girl(p, 376, 596, 0.74, GREY, STRAW, arms=((-1, 40), (1, 96)), smile=True)
        p.line([(270, 432), (290, 440)], BLACK, 26, 2, bite=0.3)
    return remembered(draw, 326)


def new_girl(seed: int, part: str) -> Image.Image:
    """The children have drawn her too, and her they have looked at: in pencil and quickly, and one thing with care. The four of them together are the answer in the Sewing Room."""
    p = leaf(seed)
    x, y, pencil = 350, 268, (92, 88, 82)
    dress_ = [(x - 58, y), (x + 58, y), (x + 50, y + 170), (x + 112, y + 390), (x - 112, y + 390), (x - 50, y + 170)]
    p.scribble(dress_, GREY, 8, 24, 0.45, dense=0.6); p.line([*dress_, dress_[0]], pencil, 7, 5, bite=0.8)
    head(p, x, y - 84, 60, pencil)
    p.line([(x - 16, y - 54), (x + 16, y - 55)], pencil, 5, 1.5, bite=0.6)                                 # she doesn't smile
    p.line([(x - 58, y - 96), (x - 40, y - 142), (x, y - 152), (x + 42, y - 142), (x + 60, y - 96)], BROWN, 13, **CRAYON)
    p.ring(x + 4, y - 166, 27, 21, BROWN, 10, 1.7, wobble=4, bite=0.9)                                    # her hair, up
    for side in (-1, 1):
        p.line([(x + side * 58, y + 10), (x + side * 128, y + 120), (x + side * 96, y + 214)], pencil, 8, 4, bite=0.8)
        p.line([(x + side * 34, y + 392), (x + side * 36, y + 470), (x + side * 66, y + 476)], pencil, 8, 3, bite=0.8)
    if part == "collar":
        for side in (-1, 1):
            wing = [(x + side * 4, y - 10), (x + side * 60, y - 20), (x + side * 66, y + 22), (x + side * 30, y + 62)]
            p.scribble(wing, (236, 234, 224), 12, 7, dense=1.2, bite=0.2); p.scribble(wing, (236, 234, 224), 12, 7, -0.5, dense=1.2, bite=0.2)
            p.line([*wing, wing[0]], BLACK, 11, 2, bite=0.4)
    elif part == "front":
        p.scribble(round_(x, y + 34, 19, 24), (156, 26, 28), 11, 6, dense=1.4, bite=0.1); p.scribble(round_(x, y + 34, 19, 24), (156, 26, 28), 11, 6, -0.6, dense=1.4, bite=0.1)
        p.ring(x, y + 34, 25, 31, BLACK, 9, 1.8, wobble=1.5, bite=0.3)
    elif part == "sleeve":
        for side in (-1, 1):
            a, b = (x + side * 128, y + 120), (x + side * 92, y + 226)
            p.line([(x + side * 58, y + 10), a, b], BLACK, 13, 3, bite=0.4)
            cuff = [(b[0] - 26, b[1] - 6), (b[0] + 24, b[1] + 2), (b[0] + 20, b[1] + 36), (b[0] - 28, b[1] + 28)]
            p.scribble(cuff, (236, 234, 224), 11, 6, dense=1.3, bite=0.2); p.line([*cuff, cuff[0]], BLACK, 10, 2, bite=0.4)
            for i in range(4):
                t = 0.18 + i * 0.2
                p.ring(a[0] + (b[0] - a[0]) * t + side * 18, a[1] + (b[1] - a[1]) * t, 6, 6, BLACK, 7, 1.4, wobble=1, bite=0.2)
    else:
        p.line([(x - 52, y + 170), (x - 114, y + 392), (x + 114, y + 390), (x + 52, y + 170)], BLACK, 12, 3, bite=0.4)
        p.line([(x - 118, y + 392), (x, y + 397), (x + 118, y + 391)], BLACK, 16, 1.5, bite=0.2)            # straight round, and nothing on it
        for side in (-1, 1):
            p.scribble([(x + side * 34 - 13, y + 430), (x + side * 34 + 13, y + 430), (x + side * 36 + 13, y + 470), (x + side * 36 - 13, y + 470)], BLACK, 9, 7, bite=0.3)
    for i in range(2):                                          # and two who look at her from the edge
        head(p, 60 + i * 74, 770 - i * 22, 34, BLACK)
    p.stain(350, 36, 12, (52, 44, 34), 0.9, seed, False)
    p.edges(5, 30)
    return p.done(512)


for _i, _part in enumerate(("collar", "sleeve", "front", "hem")):
    PICTURES[f"her-{_part}"] = functools.partial(new_girl, 81 + _i, _part)


def main(words: list[str]) -> int:
    HERE.mkdir(parents=True, exist_ok=True)
    unknown = [w for w in words if w != "--all" and w not in PICTURES]
    if unknown:
        print(f"No picture is called {', '.join(unknown)}. There are: {', '.join(PICTURES)}")
        return 1
    for name, make in PICTURES.items():
        if name in words or "--all" in words or (not words and not (HERE / f"{name}.png").is_file()):
            made = make()                                       # 256 colours are enough for paper and wood, and a third of the size
            made.thumbnail((1000, 1000), Image.LANCZOS)         # the game reads pictures up to 1024
            (made if max(made.size) < 300 else made.quantize(256, Image.Quantize.FASTOCTREE, dither=Image.Dither.FLOYDSTEINBERG)).save(HERE / f"{name}.png", optimize=True)
            print(name, flush=True)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
