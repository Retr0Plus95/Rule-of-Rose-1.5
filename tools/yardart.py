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

def rabbit(p: Sheet, flat: bool) -> None:
    """A knitted rabbit that somebody has chewed for a long time. It has one eye, a brass button, and its foot has come undone."""
    wool, dark = (124, 104, 86), (78, 62, 50)
    parts = [[(300, 250), (262, 160), (268, 70), (306, 58), (328, 130), (346, 236)], [(384, 238), (414, 140), (470, 84), (500, 104), (474, 184), (428, 256)], round_(364, 304, 92, 80),
             [(296, 368), (440, 366), (470, 470), (454, 580), (372, 604), (280, 578), (270, 470)], [(292, 400), (214, 440), (168, 508), (196, 532), (262, 492), (306, 470)], [(446, 398), (520, 452), (556, 520), (528, 538), (470, 496), (432, 470)],
             [(300, 560), (270, 650), (248, 724), (296, 736), (336, 660), (356, 590)], [(388, 590), (420, 660), (430, 700), (466, 690), (464, 640), (444, 560)]]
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
    p.line([(322, 300), (342, 318)], (30, 22, 18), 5, 1); p.line([(342, 300), (322, 318)], (30, 22, 18), 5, 1)            # the eye that is lost
    body(p, round_(400, 306, 19, 18), (206, 164, 82), 109, rough=0.1)
    for x in (394, 406):
        body(p, round_(x, 306, 3, 3, 8), (40, 26, 14), 110)
    p.line([(356, 344), (364, 352), (374, 344)], (120, 40, 38), 5, 1)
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


def mended(p: Sheet) -> None:
    """The rabbit again, sitting up: it has both eyes, its foot is sewn on, and the ribbon is round its neck."""
    rabbit(p, True)
    body(p, round_(332, 308, 21, 20), (150, 138, 116), 350, rough=0.1)
    for dx, dy in ((-6, -6), (6, -5), (-5, 6), (6, 6)):
        body(p, round_(332 + dx, 308 + dy, 2.6, 2.6, 8), (24, 16, 12), 351)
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
