#!/usr/bin/env python3
"""Draws the roadmap as a slate that folds open like a book. ROADMAP.md is its only source.

    python3 page/board.py            draw it anew
    python3 page/board.py say        what the board says, in words

A part is a heading "## 1. Words" (at most nine of them; the number is only for links and stays off the board), a detail a line "- [ ] words" or "- [x] words"; the one being worked on begins with "**Now:**".
Nothing here ever ticks anything: that is done in ROADMAP.md, by whoever finished it.
"""

from __future__ import annotations

import re
import sys
from dataclasses import dataclass, field

from ink import *

SOURCE = ROOT / "ROADMAP.md"
SLATE = dict(chalk="#e6e4da", dim="#9da19b", hot="#f0b9a0")


@dataclass
class Item:
    done: bool
    now: bool
    words: str
    day: str = ""                       # the diary page that tells of it


@dataclass
class Step:
    number: int
    head: str
    items: list[Item] = field(default_factory=list)

    @property
    def done(self) -> int:
        return sum(i.done for i in self.items)


def plain(text: str) -> str:
    return re.sub(r"\[([^\]]*)\]\([^)]*\)", r"\1", text).replace("**", "").replace("`", "").strip()


def read(text: str) -> list[Step]:
    steps: list[Step] = []
    for line in text.splitlines():
        if m := re.match(r"## (\d+)\. (.+)", line):
            steps.append(Step(int(m[1]), m[2].strip()))
        elif line.startswith("## "):
            steps.append(Step(0, ""))                              # a part that is no step
        elif steps and (m := re.match(r"- \[([ xX])\] (\*\*Now:\*\* )?(.+)", line)):
            day = re.search(r"\]\(docs/diary/(\d{4}-\d\d-\d\d)\.md\)", m[3])
            words = re.sub(r" · \[[^\]]*\]\(docs/diary/[^)]*\)", "", m[3])
            steps[-1].items.append(Item(m[1] != " ", bool(m[2]) and m[1] == " ", plain(words), day[1] if day else ""))
    return [s for s in steps if s.number and s.items]


def in_words(steps: list[Step]) -> str:
    """The whole board for those who can't see it."""
    lower = lambda w: w[0].lower() + w[1:]
    return "The roadmap on a school slate, sorted by what it is about. " + " ".join(
        f"{s.head}, {s.done} of {len(s.items)} done: " + "; ".join(("done, " if i.done else "now, " if i.now else "") + lower(i.words) for i in s.items) + "." for s in steps)


def draw_step(h, c, step, x, y, room, size=17, big=25, details=True):
    """One part of the roadmap: heading, a line that fills up, its details. Returns (chalk, clean lines, y below it).
    c: chalk, dim, now (colour), hot (colour of what is being worked on)."""
    head, items = step.head, [(i.done, i.now, i.words) for i in step.items]
    done, out = step.done, []
    busy = any(w for _, w, _ in items)
    for k, line in enumerate(FONT.wrap(head, big, room - (62 if busy else 0))):
        out.append(text(line, x, y, big, c["chalk"]))
        if k == 0 and busy:                                          # "now" in a ring, beside the heading
            nx = x + FONT.length(line, big) + 34
            out.append(text("now", nx, y - 2, size + 2, c["hot"], middle=True))
            out.append(stroke(h.line(f"M{nx - 24} {y - 8} C{nx - 24} {y - 26} {nx + 26} {y - 26} {nx + 25} {y - 7} C{nx + 24} {y + 9} {nx - 26} {y + 9} {nx - 22} {y - 13}", .8, 5), c["hot"], 1.8))
        y += big * 1.12
    y -= big * .42
    count = f"{done} of {len(items)}"
    bar = room - FONT.length(count, size - 1) - 12
    out.append(stroke(h.line(f"M{x} {y} L{x + bar} {y}", .7), c["dim"], 1.4))
    if done:
        a = bar * done / len(items)
        zig = "M" + "L".join(f"{n(x + t * 5)} {n(y + (4 if t % 2 else -4) + h.r.uniform(-1, 1))}" for t in range(int(a / 5) + 1))
        out.append(stroke(zig, c["hot"], 2.6))
    out.append(stroke("".join(h.line(f"M{x + bar * k / len(items)} {y - 5} L{x + bar * k / len(items)} {y + 5}", .5) for k in range(len(items) + 1)), c["dim"], 1.4))
    out.append(text(count, x + room, y + 5, size - 1, c["dim"], right=True))
    y += size * 1.55
    for d, w, words in items if details else ():
        box = size * .62
        by = y - box * 1.02
        out.append(stroke(h.line(f"M{x + 1} {by} L{x + 1 + box} {by} L{x + 1 + box} {by + box} L{x + 1} {by + box} L{x + 1} {by - 1}", .5, 4), c["hot"] if w else c["dim"] if not d else c["chalk"], 1.5))
        if d:
            out.append(stroke(h.line(f"M{x + 2} {by + box * .4} L{x + 1 + box * .45} {by + box} L{x + box * 1.45} {by - box * .55}", .5, 4), c["hot"], 2.6))
        for line in FONT.wrap(words, size, room - size * 1.45):
            tx = x + size * 1.45
            out.append(text(line, tx, y, size, c["hot"] if w else c["chalk"], more='opacity=".8"' if d else ""))
            if d:
                long = FONT.length(line, size)
                out.append(stroke(h.line(f"M{tx - 3} {y - size * .27} L{tx + long * .5} {y - size * .36} L{tx + long + 4} {y - size * .25}", .8), c["chalk"], 1.5))
            y += size * 1.24
        y += size * .16
    return "".join(out), y


def folding(c, wide, high, halves=2):
    """Slates in wooden frames, joined by hinges."""
    wood, wood2 = ("#6b4a2e", "#3c2817") if c["dark"] else ("#a97b4d", "#6e4a2a")
    out, w = [], wide / halves
    for i in range(halves):
        x = i * w + 3
        out.append(f'<rect x="{n(x)}" y="3" width="{n(w - 6)}" height="{high - 6}" rx="9" fill="{wood}" stroke="{wood2}" stroke-width="2" filter="url(#wood)"/>'
                   f'<path d="M{n(x + 3)} 6L{n(x + 17)} 20M{n(x + w - 9)} 6L{n(x + w - 23)} 20M{n(x + 3)} {high - 6}L{n(x + 17)} {high - 20}M{n(x + w - 9)} {high - 6}L{n(x + w - 23)} {high - 20}" stroke="{wood2}" stroke-width="1.6"/>'
                   f'<rect x="{n(x + 15)}" y="18" width="{n(w - 36)}" height="{high - 36}" rx="3" fill="{"#1d2120" if c["dark"] else "#262a29"}" stroke="{wood2}" stroke-width="2.5" filter="url(#slate)"/>')
    for i in range(1, halves):
        for y in (70, high - 100):
            out.append(f'<rect x="{n(i * w - 15)}" y="{y}" width="30" height="30" rx="4" fill="#8f7a4c" stroke="#3a2c16" stroke-width="1.6"/><path d="M{n(i * w)} {y}L{n(i * w)} {y + 30}" stroke="#3a2c16" stroke-width="3"/>'
                       + "".join(f'<circle cx="{n(i * w + a)}" cy="{y + b}" r="1.9" fill="#3a2c16"/>' for a in (-9, 9) for b in (8, 22)))
    return "".join(out)


def board_defs(c):
    wood = ('<filter id="wood" x="0" y="0" width="100%" height="100%" color-interpolation-filters="sRGB"><feTurbulence type="fractalNoise" baseFrequency="0.012 0.24" numOctaves="3" seed="4"/>'
            '<feColorMatrix type="matrix" values="0 0 0 0 .16  0 0 0 0 .09  0 0 0 0 .03  .9 0 0 0 -.33"/><feComposite in2="SourceAlpha" operator="in" result="g"/><feMerge><feMergeNode in="SourceGraphic"/><feMergeNode in="g"/></feMerge></filter>')
    return wood + slate("slate", 8, .09) + grain("chalk", .85, .16, .36, 1.2)


def board(c, steps, phone=False):
    s, wide, h, out = SLATE, 390 if phone else 830, Hand(31), []
    if phone:
        out.append(text("The roadmap", 195, 62, 36, s["chalk"], middle=True))
        y = 108
        for step in steps:
            part, y = draw_step(h, s, step, 38, y, 314, 17.5, 21.5)
            out.append(part)
            y += 28
        ends = [y]
    else:
        # which steps stand on the left: so that both halves are about as long
        tall = [draw_step(Hand(1), s, step, 0, 0, 334, 17.5, 24)[1] + 26 for step in steps]
        left = min(range(1, len(steps) + 1), key=lambda k: abs(54 + sum(tall[:k]) - sum(tall[k:])))
        out.append(text("The roadmap", 212, 66, 38, s["chalk"], middle=True) + stroke(h.line("M112 80 C160 74 260 84 312 77", .8), s["dim"], 2))
        ends = []
        for side, some in ((0, steps[:left]), (415, steps[left:])):
            y = 120 if side == 0 else 66
            for step in some:
                part, y = draw_step(h, s, step, side + 40, y, 334, 17.5, 24)
                out.append(part)
                y += 26
            ends.append(y)
        side, room = (415, ends[0] - ends[1]) if ends[0] > ends[1] else (0, ends[1] - ends[0])
        if room > 90:                                                # a chalk rose where one half has room
            r, x, y = Hand(6), side + 285, max(min(ends) + 60, max(ends) - 110)
            out.append("".join(fill(d, "#262a29", f'stroke="{s["dim"]}" stroke-width="1.6"') for d, _ in r.petals(x, y, 44)) + stroke(r.heart(x, y, 44), s["dim"], 1.6))
            out.append(stroke(h.line(f"M{x - 36} {y + 26} C{x - 100} {y + 60} {x - 160} {y + 20} {x - 234} {y + 52}", 1), s["dim"], 2)
                       + "".join(stroke(a + b, s["dim"], 1.3) for a, b in (r.leaf(x - 90, y + 40, 40, -2.3), r.leaf(x - 160, y + 36, 36, .7))))
    high = int(max(ends) + 14)
    return picture(wide, high, folding(c, wide, high, 1 if phone else 2) + f'<g filter="url(#chalk)">{"".join(out)}</g>', in_words(steps), board_defs(c))


def busiest(steps):
    """The three parts for the small slate: the one being worked on, and those with the most behind them. In the order of the roadmap."""
    first = sorted(steps, key=lambda s: (not any(i.now for i in s.items), -s.done))[:3]
    return [s for s in steps if s in first]


def small_words(steps):
    return "The roadmap on a small slate. " + " ".join(f"{s.head}: {s.done} of {len(s.items)} done." for s in busiest(steps))


def small(c, steps):
    """For the front page: three parts, without their details."""
    s, wide, high, h, out = SLATE, 390, 300, Hand(42), []
    out.append(text("The roadmap", wide / 2, 66, 34, s["chalk"], middle=True))
    for k, step in enumerate(busiest(steps)):
        out.append(draw_step(h, s, step, 40, 112 + k * 56, 310, 16, 23, False)[0])
    return picture(wide, high, folding(c, wide, high, 1) + f'<g filter="url(#chalk)">{"".join(out)}</g>', small_words(steps), board_defs(c))


def main() -> None:
    steps = read(SOURCE.read_text(encoding="utf-8"))
    if not steps:
        sys.exit("ROADMAP.md has no steps: nothing drawn.")
    if sys.argv[1:] == ["say"]:
        print(in_words(steps))
        return
    save("board", board(LIGHT, steps), board(DARK, steps))
    save("board-phone", board(LIGHT, steps, True), board(DARK, steps, True))
    save("board-small", small(LIGHT, steps), small(DARK, steps))


if __name__ == "__main__":
    main()
