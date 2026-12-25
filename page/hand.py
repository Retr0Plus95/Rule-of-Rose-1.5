"""A hand that draws: wobbly lines, ink, chalk, crayon, roses and letters of our own, as SVG. Standard library only.

Everything is drawn from numbers in this file. Nothing is traced, nothing comes from the game.
"""

from __future__ import annotations

import math
import random
import re

P = tuple[float, float]


def n(value: float) -> str:
    text = f"{value:.1f}".removesuffix(".0")
    return "0" if text == "-0" else text


# ---- lines ----

def flat(d: str, step: float = 4) -> list[list[P]]:
    """The points along a path written with absolute M, L, C, Q and Z, every few pixels."""
    out: list[list[P]] = []
    for letter, body in re.findall(r"([MLCQZ])([^MLCQZ]*)", d):
        v = [float(x) for x in re.findall(r"-?\d*\.?\d+", body)]
        pts = list(zip(v[::2], v[1::2]))
        if letter == "M":
            out.append([pts[0]])
            pts, letter = pts[1:], "L"
        line = out[-1]
        if letter == "Z":
            pts, letter = [line[0]], "L"
        size = {"L": 1, "Q": 2, "C": 3}[letter]
        for i in range(0, len(pts), size):
            a, part = line[-1], pts[i:i + size]
            long = sum(math.dist(p, q) for p, q in zip([a, *part], part))
            for k in range(1, (m := max(1, round(long / step))) + 1):
                t, ctrl = k / m, [a, *part]
                while len(ctrl) > 1:
                    ctrl = [(p[0] + (q[0] - p[0]) * t, p[1] + (q[1] - p[1]) * t) for p, q in zip(ctrl, ctrl[1:])]
                line.append(ctrl[0])
    return out


def move(line: list[P], x: float = 0, y: float = 0, size: float = 1, turn: float = 0, flip: bool = False) -> list[P]:
    c, s, f = math.cos(turn), math.sin(turn), -1 if flip else 1
    return [(x + size * (f * px * c - py * s), y + size * (f * px * s + py * c)) for px, py in line]


def smooth(line: list[P], closed: bool = False) -> str:
    """A soft line through (nearly) all points, short to write."""
    if len(line) < 3:
        return "M" + "L".join(f"{n(x)} {n(y)}" for x, y in line)
    if closed:
        if math.dist(line[0], line[-1]) < 0.5:
            line = line[:-1]
        mids = [((a[0] + b[0]) / 2, (a[1] + b[1]) / 2) for a, b in zip(line, line[1:] + line[:1])]
        out = [f"M{n(mids[-1][0])} {n(mids[-1][1])}"]
        out += [f"Q{n(p[0])} {n(p[1])} {n(m[0])} {n(m[1])}" for p, m in zip(line, mids)]
        return "".join(out) + "Z"
    out = [f"M{n(line[0][0])} {n(line[0][1])}"]
    for a, b in zip(line[1:-1], line[2:]):
        m = ((a[0] + b[0]) / 2, (a[1] + b[1]) / 2) if b != line[-1] else b
        out.append(f"Q{n(a[0])} {n(a[1])} {n(m[0])} {n(m[1])}")
    return "".join(out)


class Hand:
    """One drawer with its own unsteadiness. The same seed draws the same picture."""

    def __init__(self, seed: int = 1):
        self.r = random.Random(seed)

    def noise(self, count: int, every: float) -> list[float]:
        knots = [self.r.uniform(-1, 1) for _ in range(int(count / every) + 3)]
        out = []
        for i in range(count):
            k, t = divmod(i / every, 1)
            t = t * t * (3 - 2 * t)
            out.append(knots[int(k)] * (1 - t) + knots[int(k) + 1] * t)
        return out

    def shake(self, line: list[P], by: float = 1, wave: float = 7) -> list[P]:
        xs, ys = self.noise(len(line), wave), self.noise(len(line), wave)
        out = [(x + by * a, y + by * b) for (x, y), a, b in zip(line, xs, ys)]
        if len(line) > 2 and line[0] == line[-1]:
            out[-1] = out[0]
        return out

    def line(self, d: str, by: float = 1, step: float = 7, wave: float = 5, **at) -> str:
        """Path data of a shaky line along d."""
        return "".join(smooth(self.shake(move(p, **at), by, wave)) for p in flat(d, step))

    def shape(self, d: str, by: float = 1, step: float = 6, wave: float = 5, **at) -> str:
        return "".join(smooth(self.shake(move(p, **at), by, wave), closed=True) for p in flat(d, step))

    def brush(self, line: list[P], wide: float, thin: float = 0.25, both: bool = True) -> str:
        """An ink stroke, thick in the middle and thin at its ends, as a filled shape."""
        left, right, rough = [], [], self.noise(len(line), 4)
        for i, (x, y) in enumerate(line):
            a, b = line[max(0, i - 1)], line[min(len(line) - 1, i + 1)]
            long = math.dist(a, b) or 1
            t = i / max(1, len(line) - 1)
            fat = math.sin(math.pi * t) if both else 1 - t
            w = wide / 2 * (thin + (1 - thin) * fat ** 0.7) * (1 + 0.15 * rough[i])
            dx, dy = -(b[1] - a[1]) / long * w, (b[0] - a[0]) / long * w
            left.append((x + dx, y + dy))
            right.append((x - dx, y - dy))
        return smooth(left + right[::-1], closed=True)

    def scribble(self, d: str, gap: float = 5, slant: float = -0.9, over: float = 1.5, **at) -> str:
        """Colouring in: one long zigzag inside the shape d, as a child does it."""
        lines = [move(p, **at) for p in flat(d, 3)]
        turned = [move(p, turn=-slant) for p in lines]
        ys = [y for p in turned for _, y in p]
        y, rows = min(ys) + gap * 0.4, []
        while y < max(ys):
            hits = sorted(a[0] + (y - a[1]) * (b[0] - a[0]) / (b[1] - a[1])
                          for p in turned for a, b in zip(p, p[1:] + p[:1]) if (a[1] <= y) != (b[1] <= y))
            rows.append([(hits[i], hits[i + 1], y) for i in range(0, len(hits) - 1, 2)])
            y += gap * self.r.uniform(0.8, 1.2)
        runs, open_ = [], []
        for row in rows:
            fresh = []
            for a, b, y in row:
                run = next((r for r in open_ if r[-1][2] < y and r[-1][0] < b and r[-1][1] > a and r not in fresh), None)
                if run is None:
                    run = []
                    runs.append(run)
                run.append((a, b, y))
                fresh.append(run)
            open_ = fresh
        out = []
        for run in runs:
            pts = []
            for i, (a, b, y) in enumerate(run):
                a, b = a - self.r.uniform(-1, over), b + self.r.uniform(-1, over)
                pts += [(a, y), (b, y + gap * 0.4)] if i % 2 == 0 else [(b, y), (a, y + gap * 0.4)]
            out.append("M" + "L".join(f"{n(x)} {n(y)}" for x, y in move(pts, turn=slant)))
        return "".join(out)

    # ---- roses ----

    def petals(self, x: float, y: float, size: float, bud: float = 1) -> list[tuple[str, int]]:
        """A rose from the front, from the outside in: (path, ring). bud below 1 is a rose that has not opened."""
        out, start = [], self.r.uniform(0, 6)
        rings = [(1.0, 5, 0.92), (0.8, 5, 0.95), (0.6, 4, 1.1), (0.42, 3, 1.35)]
        for ring, (far, many, wide) in enumerate(rings):
            if far > bud + 0.05:
                continue
            for i in range(many):
                a = start + ring * 0.7 + i * math.tau / many + self.r.uniform(-0.1, 0.1)
                w, r = wide * math.pi / many * 1.35, size * far * self.r.uniform(0.94, 1.04)
                edge = []
                for k in range(-6, 7):
                    t = k / 6
                    bulge = (1 - 0.42 * abs(t) ** 2.6) * (1 + 0.05 * math.cos(3 * math.pi * t))
                    edge.append((x + r * bulge * math.cos(a + w * t), y + r * bulge * math.sin(a + w * t) * 0.96))
                inner = 0.25 * r
                edge += [(x + inner * math.cos(a + w * 0.6), y + inner * math.sin(a + w * 0.6)),
                         (x + inner * math.cos(a - w * 0.6), y + inner * math.sin(a - w * 0.6))]
                out.append((smooth(self.shake(edge, size * 0.015, 3), closed=True), ring))
        return out

    def heart(self, x: float, y: float, size: float) -> str:
        """The rolled up middle of a rose."""
        a0, pts = self.r.uniform(0, 6), []
        for i in range(34):
            t = i / 33
            r = size * 0.27 * (1 - t) ** 0.8 + 0.5
            pts.append((x + r * math.cos(a0 + t * 13), y + r * math.sin(a0 + t * 13) * 0.94))
        return smooth(pts)

    def leaf(self, x: float, y: float, size: float, turn: float, teeth: int = 6) -> tuple[str, str]:
        """(outline, veins) of a rose leaf; its foot is at x, y."""
        up, down = [], []
        for i in range(teeth * 2 + 1):
            t = i / (teeth * 2)
            w = 0.36 * math.sin(math.pi * t ** 0.8) * (1.0 if i % 2 else 0.86)
            up.append((t, -w))
            down.append((t, w))
        edge = move(up + down[::-1], x, y, size, turn)
        veins = [move([(0, 0), (0.95, 0)], x, y, size, turn)]
        veins += [move([(t, 0), (t + 0.16, s * 0.24)], x, y, size, turn) for t in (0.22, 0.42, 0.62) for s in (-1, 1)]
        return "M" + "L".join(f"{n(a)} {n(b)}" for a, b in edge) + "Z", "".join(
            "M" + "L".join(f"{n(a)} {n(b)}" for a, b in v) for v in veins)

    def thorns(self, line: list[P], size: float, every: int = 6) -> str:
        out = []
        for i in range(every, len(line) - 2, every):
            (ax, ay), (bx, by) = line[i], line[i + 1]
            long = math.dist((ax, ay), (bx, by)) or 1
            ux, uy, side = (bx - ax) / long, (by - ay) / long, 1 if (i // every) % 2 else -1
            nx, ny = -uy * side, ux * side
            tip = (ax + nx * size - ux * size * 0.5, ay + ny * size - uy * size * 0.5)
            out.append(f"M{n(ax - ux * size * .5)} {n(ay - uy * size * .5)}L{n(tip[0])} {n(tip[1])}L{n(ax + ux * size * .5)} {n(ay + uy * size * .5)}Z")
        return "".join(out)

    # ---- a bare tree, for silhouettes ----

    def tree(self, x: float, y: float, tall: float, lean: float = 0, depth: int = 7) -> str:
        out: list[str] = []

        def grow(px, py, angle, long, wide, left):
            bend = self.r.uniform(-0.25, 0.25)
            mx, my = px + math.cos(angle + bend) * long / 2, py + math.sin(angle + bend) * long / 2
            qx, qy = px + math.cos(angle) * long, py + math.sin(angle) * long
            dx, dy = -math.sin(angle), math.cos(angle)
            w2 = wide * 0.66
            out.append(f"M{n(px + dx * wide)} {n(py + dy * wide)}Q{n(mx + dx * wide * .8)} {n(my + dy * wide * .8)} {n(qx + dx * w2)} {n(qy + dy * w2)}"
                       f"L{n(qx - dx * w2)} {n(qy - dy * w2)}Q{n(mx - dx * wide * .8)} {n(my - dy * wide * .8)} {n(px - dx * wide)} {n(py - dy * wide)}Z")
            if left:
                for turn in ([-0.45, 0.4] if self.r.random() < 0.75 else [-0.55, 0.05, 0.5]):
                    grow(qx, qy, angle + turn + self.r.uniform(-0.2, 0.2), long * self.r.uniform(0.66, 0.84), w2, left - 1)

        grow(x, y, -math.pi / 2 + lean, tall * 0.28, tall * 0.028, depth)
        return "".join(out)


# ---- letters of our own ----
# Each is the way of the pen, on a foot line at 0. Round hand: small letters 100 high. Capitals: 100 high.

ROUND = {
    "R": ("M-16 -152 Q-4 -160 6 -158 L6 -6 M-18 2 L30 -2 M-14 -146 C24 -172 92 -166 90 -120 C88 -86 48 -76 10 -76 M44 -78 C62 -44 84 -8 122 0", 120),
    "u": ("M-14 -88 L6 -100 L6 -34 C6 -6 22 0 38 0 C54 0 68 -10 76 -24 M76 -100 L76 -16 C76 -4 86 2 98 -8", 98),
    "l": ("M-14 -154 L6 -166 L6 -22 C6 -2 18 2 32 -8", 34),
    "e": ("M4 -50 C30 -48 74 -58 72 -80 C70 -96 56 -100 44 -100 C14 -100 0 -74 0 -46 C0 -16 20 0 46 0 C62 0 74 -8 82 -20", 82),
    "o": ("M42 -100 C12 -100 0 -74 0 -48 C0 -18 16 0 42 0 C70 0 86 -24 86 -50 C86 -80 70 -100 42 -100", 88),
    "f": ("M76 -150 C66 -168 30 -174 26 -128 L26 0 M-4 -94 L60 -98", 62),
    "s": ("M66 -86 C56 -104 10 -108 10 -76 C10 -46 68 -56 68 -26 C68 4 14 4 0 -16", 70),
    "1": ("M8 -128 L42 -158 L42 -4 M18 0 L64 -2", 62),
    ".": ("M12 -9 L15 -6", 26),
    "5": ("M84 -156 L26 -156 L18 -94 C42 -108 88 -104 88 -56 C88 -8 38 6 4 -14", 90),
    " ": ("", 34),
}
BLOCK = {
    "R": ("M0 -100 L0 0 M0 -100 C40 -108 62 -92 60 -74 C58 -54 30 -50 0 -50 M24 -50 L62 0", 62),
    "U": ("M0 -100 L0 -34 C0 -8 14 0 32 0 C50 0 64 -8 64 -34 L64 -100", 64),
    "L": ("M0 -100 L0 0 L54 0", 52),
    "E": ("M56 -100 L0 -100 L0 0 L58 0 M0 -52 L46 -52", 58),
    "O": ("M36 -100 C10 -100 0 -76 0 -50 C0 -22 12 0 38 0 C64 0 76 -24 76 -50 C76 -78 62 -100 36 -100", 76),
    "F": ("M54 -100 L0 -100 L0 0 M0 -52 L44 -52", 50),
    "S": ("M58 -84 C50 -106 4 -106 4 -76 C4 -48 62 -56 62 -26 C62 6 8 6 0 -20", 62),
    "o": ("M26 -58 C6 -58 0 -44 0 -30 C0 -12 10 0 28 0 C46 0 54 -14 54 -30 C54 -46 44 -58 26 -58", 54),
    "f": ("M44 -92 C36 -104 16 -106 16 -78 L16 0 M-4 -56 L38 -58", 40),
    "1": ("M0 -78 L24 -100 L24 0", 26),
    ".": ("M0 -5 L4 -1", 8),
    "5": ("M56 -100 L8 -100 L4 -58 C20 -68 60 -66 60 -32 C60 4 14 6 0 -14", 60),
    " ": ("", 34),
}


def own_words(text: str, x: float, y: float, size: float, letters: dict, gap: float = 26, middle: bool = False,
              hand: Hand | None = None, jump: float = 0, tilt: float = 0) -> list[list[P]]:
    """The pen's ways of our own letters. size 1 is 100 high."""
    if middle:
        x -= (sum(letters[c][1] + gap for c in text) - gap) * size / 2
    out = []
    for c in text:
        d, wide = letters[c]
        dy = hand.r.uniform(-jump, jump) if hand and jump else 0
        turn = hand.r.uniform(-tilt, tilt) if hand and tilt else 0
        out += [move(p, x, y + dy, size, turn) for p in flat(d, 4 / size)] if d else []
        x += (wide + gap) * size
    return out


def nib(lines: list[list[P]], wide: float, angle: float = 0.62) -> str:
    """The lines written with a broad pen: thick where it goes down, thin where it goes up."""
    dx, dy, out = wide / 2 * math.cos(angle), -wide / 2 * math.sin(angle), []
    for line in lines:
        for (ax, ay), (bx, by) in zip(line, line[1:]):
            quad = [(ax + dx, ay + dy), (bx + dx, by + dy), (bx - dx, by - dy), (ax - dx, ay - dy)]
            area = sum(p[0] * q[1] - q[0] * p[1] for p, q in zip(quad, quad[1:] + quad[:1]))
            quad = quad if area > 0 else quad[::-1]
            out.append("M" + "L".join(f"{n(px)} {n(py)}" for px, py in quad) + "Z")
    return "".join(out)


# ---- what things are drawn with ----

def grain(name: str, size: float, low: float, high: float, rough: float = 1.5, seed: int = 3) -> str:
    """A filter that leaves a dry stroke: the ground shows through where the paper or the slate is deep. low..high: how dry."""
    k = 1 / (high - low)
    return (f'<filter id="{name}" x="-5%" y="-5%" width="110%" height="110%" color-interpolation-filters="sRGB">'
            f'<feTurbulence type="fractalNoise" baseFrequency="{size}" numOctaves="2" seed="{seed}" result="g"/>'
            f'<feColorMatrix in="g" type="matrix" values="0 0 0 0 0  0 0 0 0 0  0 0 0 0 0  0 {k:.2f} 0 0 {-low * k:.2f}" result="m"/>'
            f'<feDisplacementMap in="SourceGraphic" in2="g" scale="{rough}" xChannelSelector="R" yChannelSelector="B" result="d"/>'
            f'<feComposite in="d" in2="m" operator="in"/></filter>')


def paper(name: str, seed: int = 5, fibre: float = 0.05, stain: float = 0.10, dark: bool = False) -> str:
    """A filter for a filled shape: old paper with fibres and stains, in the shape's own colour."""
    tone = "0.62 0.52 0.38" if dark else "0.45 0.30 0.12"
    r, g, b = (float(v) for v in tone.split())
    return (f'<filter id="{name}" x="0" y="0" width="100%" height="100%" color-interpolation-filters="sRGB">'
            f'<feTurbulence type="fractalNoise" baseFrequency="0.012 0.018" numOctaves="3" seed="{seed}" result="s"/>'
            f'<feColorMatrix in="s" type="matrix" values="0 0 0 0 {r}  0 0 0 0 {g}  0 0 0 0 {b}  {stain * 6:.2f} 0 0 0 {-stain * 2.4:.2f}" result="s1"/>'
            f'<feTurbulence type="fractalNoise" baseFrequency="0.7 0.35" numOctaves="2" seed="{seed + 1}" result="f"/>'
            f'<feColorMatrix in="f" type="matrix" values="0 0 0 0 {r}  0 0 0 0 {g}  0 0 0 0 {b}  0 {fibre * 8:.2f} 0 0 {-fibre * 3.6:.2f}" result="f1"/>'
            f'<feMerge result="all"><feMergeNode in="SourceGraphic"/><feMergeNode in="s1"/><feMergeNode in="f1"/></feMerge>'
            f'<feComposite in="all" in2="SourceAlpha" operator="in"/></filter>')


def slate(name: str, seed: int = 8, dust: float = 0.10) -> str:
    """A filter for a filled shape: a school slate that was wiped many times."""
    return (f'<filter id="{name}" x="0" y="0" width="100%" height="100%" color-interpolation-filters="sRGB">'
            f'<feTurbulence type="fractalNoise" baseFrequency="0.004 0.016" numOctaves="4" seed="{seed}" result="s"/>'
            f'<feColorMatrix in="s" type="matrix" values="0 0 0 0 .86  0 0 0 0 .88  0 0 0 0 .86  {dust * 5:.2f} 0 0 0 {-dust * 1.9:.2f}" result="s1"/>'
            f'<feTurbulence type="fractalNoise" baseFrequency="0.9" numOctaves="1" seed="{seed + 1}" result="f"/>'
            f'<feColorMatrix in="f" type="matrix" values="0 0 0 0 1  0 0 0 0 1  0 0 0 0 1  0 .35 0 0 -.15" result="f1"/>'
            f'<feMerge result="all"><feMergeNode in="SourceGraphic"/><feMergeNode in="s1"/><feMergeNode in="f1"/></feMerge>'
            f'<feComposite in="all" in2="SourceAlpha" operator="in"/></filter>')


def picture(wide: float, high: float, body: str, title: str, defs: str = "") -> str:
    clean = title.replace("&", "&amp;").replace("<", "&lt;")
    return (f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {n(wide)} {n(high)}" width="{n(wide)}" height="{n(high)}" role="img">'
            f"<title>{clean}</title><defs>{defs}</defs>{body}</svg>\n")
