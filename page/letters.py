"""Turns words into SVG paths, so a picture needs no font on the reader's side. Standard library only.

    letters.Font("fonts/PatrickHand-Regular.ttf").words("Hello", x, y, size)  ->  path data
"""

from __future__ import annotations

import re
import struct
from functools import cache, cached_property
from pathlib import Path


class Font:
    """A TrueType font: its outlines (glyf), widths (hmtx) and pairs that stand closer (kern)."""

    def __init__(self, path: str | Path):
        self.data = Path(path).read_bytes()
        count = self._u16(4)
        self.tables = {self.data[12 + 16 * i:16 + 16 * i].decode(): self._u32(12 + 16 * i + 8) for i in range(count)}
        head = self.tables["head"]
        self.unit = self._u16(head + 18)
        self.long = self._i16(head + 50)
        self.wide = self._u16(self.tables["hhea"] + 34)

    def _u16(self, at): return struct.unpack_from(">H", self.data, at)[0]
    def _i16(self, at): return struct.unpack_from(">h", self.data, at)[0]
    def _u32(self, at): return struct.unpack_from(">I", self.data, at)[0]

    @cached_property
    def signs(self) -> dict[int, int]:
        """Character to glyph number, from the cmap's format 4 table."""
        at = self.tables["cmap"]
        for i in range(self._u16(at + 2)):
            sub = at + self._u32(at + 4 + 8 * i + 4)
            if self._u16(sub) == 4:
                break
        else:
            raise ValueError("This font has no simple table of characters.")
        n, found = self._u16(sub + 6) // 2, {}
        ends, starts = sub + 14, sub + 16 + 2 * n
        deltas, offsets = starts + 2 * n, starts + 4 * n
        for i in range(n):
            first, last = self._u16(starts + 2 * i), self._u16(ends + 2 * i)
            delta, offset = self._u16(deltas + 2 * i), self._u16(offsets + 2 * i)
            for sign in range(first, min(last, 0xFFFE) + 1):
                glyph = self._u16(offsets + 2 * i + offset + 2 * (sign - first)) if offset else sign
                if glyph or not offset:
                    found[sign] = (glyph + delta) & 0xFFFF
        return found

    def width(self, glyph: int) -> int:
        return self._u16(self.tables["hmtx"] + 4 * min(glyph, self.wide - 1))

    @cache
    def outline(self, glyph: int) -> tuple:
        """The glyph's closed lines, each a tuple of (x, y, on the line?)."""
        loca = self.tables["loca"]
        a, b = ((self._u32(loca + 4 * glyph), self._u32(loca + 4 * glyph + 4)) if self.long
                else (2 * self._u16(loca + 2 * glyph), 2 * self._u16(loca + 2 * glyph + 2)))
        if a == b:
            return ()
        at = self.tables["glyf"] + a
        lines = self._i16(at)
        return self._made_of(at + 10) if lines < 0 else self._simple(at + 10, lines)

    def _simple(self, at: int, lines: int) -> tuple:
        ends = [self._u16(at + 2 * i) for i in range(lines)]
        at += 2 * lines
        at += 2 + self._u16(at)
        flags, total = [], ends[-1] + 1
        while len(flags) < total:
            flag = self.data[at]
            at += 1
            again = 1
            if flag & 8:
                again += self.data[at]
                at += 1
            flags += [flag] * again
        axes = []
        for short, same in ((2, 16), (4, 32)):
            value, axis = 0, []
            for flag in flags:
                if flag & short:
                    value += self.data[at] if flag & same else -self.data[at]
                    at += 1
                elif not flag & same:
                    value += self._i16(at)
                    at += 2
                axis.append(value)
            axes.append(axis)
        points = [(x, y, bool(f & 1)) for x, y, f in zip(*axes, flags)]
        return tuple(tuple(points[a:b + 1]) for a, b in zip([0, *(e + 1 for e in ends)], ends))

    def _made_of(self, at: int) -> tuple:
        parts, more = [], True
        while more:
            flag, glyph = self._u16(at), self._u16(at + 2)
            at += 4
            dx, dy = (self._i16(at), self._i16(at + 2)) if flag & 1 else struct.unpack_from(">bb", self.data, at)
            at += 4 if flag & 1 else 2
            a, b, c, d = 1.0, 0.0, 0.0, 1.0
            f2 = lambda where: self._i16(where) / 16384
            if flag & 8:
                a = d = f2(at)
                at += 2
            elif flag & 0x40:
                a, d = f2(at), f2(at + 2)
                at += 4
            elif flag & 0x80:
                a, b, c, d = (f2(at + 2 * i) for i in range(4))
                at += 8
            parts += [tuple((a * x + c * y + dx, b * x + d * y + dy, on) for x, y, on in line) for line in self.outline(glyph)]
            more = bool(flag & 0x20)
        return tuple(parts)

    def _glyphs(self, text: str) -> list[int]:
        missing = {c for c in text if ord(c) not in self.signs}
        if missing:
            raise ValueError(f"The font has no {' '.join(sorted(missing))}")
        return [self.signs[ord(c)] for c in text]

    def length(self, text: str, size: float, gap: float = 0) -> float:
        """How wide the words get. gap: extra room between letters, in parts of the size."""
        return sum(self.width(g) * size / self.unit + gap * size for g in self._glyphs(text)) - (gap * size if text else 0)

    def words(self, text: str, x: float, y: float, size: float, middle: bool = False, right: bool = False,
              gap: float = 0, sway=None) -> str:
        """Path data of one line, its foot at y. sway(i) gives a small (dx, dy) for the i-th letter, as a hand would."""
        x -= self.length(text, size, gap) * (0.5 if middle else 1 if right else 0)
        k, out = size / self.unit, []
        for i, glyph in enumerate(self._glyphs(text)):
            dx, dy = sway(i) if sway else (0, 0)
            for line in self.outline(glyph):
                out.append(_path([(x + dx + px * k, y + dy - py * k, on) for px, py, on in line]))
            x += self.width(glyph) * k + gap * size
        return "".join(out)

    def shape(self, glyph: int) -> str:
        """One letter at the font's own size, upside down as fonts are (scale y by -1)."""
        return "".join(_path(list(line)) for line in self.outline(glyph))

    def set(self, text: str, x: float, y: float, size: float, middle: bool = False, right: bool = False, sway=None) -> str:
        """One line made of <use>, each pointing to a letter's shape. shapes() gives those: small files for long texts."""
        x -= self.length(text, size) * (0.5 if middle else 1 if right else 0)
        k, at, out = size / self.unit, 0, []
        for i, glyph in enumerate(self._glyphs(text)):
            dy = round(sway(i) / k) if sway else 0
            if self.outline(glyph):
                out.append(f'<use href="#L{glyph}" x="{at}"' + (f' y="{dy}"' if dy else "") + "/>")
            at += self.width(glyph)
        return f'<g transform="translate({_n(x)} {_n(y)}) scale({k:.4f} {-k:.4f})">{"".join(out)}</g>'

    def shapes(self, svg: str) -> str:
        """What set() pointed to, for the picture's <defs>."""
        used = sorted({int(g) for g in re.findall(r'href="#L(\d+)"', svg)})
        return "".join(f'<path id="L{g}" d="{self.shape(g)}"/>' for g in used)

    def wrap(self, text: str, size: float, room: float) -> list[str]:
        """The words in lines no longer than room."""
        lines = [""]
        for word in text.split():
            longer = f"{lines[-1]} {word}".strip()
            if lines[-1] and self.length(longer, size) > room:
                lines.append(word)
            else:
                lines[-1] = longer
        return lines


def _n(value: float) -> str:
    return f"{value:.1f}".removesuffix(".0")


def _path(points: list) -> str:
    """A closed TrueType line as SVG: between two points off the line there is one on it, half way."""
    full = []
    for i, (x, y, on) in enumerate(points):
        px, py, was = points[i - 1]
        if not on and not was:
            full.append(((x + px) / 2, (y + py) / 2, True))
        full.append((x, y, on))
    first = next(i for i, p in enumerate(full) if p[2])
    full = full[first:] + full[:first + 1]
    out, i = [f"M{_n(full[0][0])} {_n(full[0][1])}"], 1
    while i < len(full):
        x, y, on = full[i]
        if on:
            out.append(f"L{_n(x)} {_n(y)}")
            i += 1
        else:
            out.append(f"Q{_n(x)} {_n(y)} {_n(full[i + 1][0])} {_n(full[i + 1][1])}")
            i += 2
    return "".join(out) + "Z"
