#!/usr/bin/env python3
"""The art of her bag, looked at and measured: the slate, the chalk lines, the handwriting (design/art-style.md).

    python3 tools/bagart.py sheets                  # every picture of the menus from your own disc, as .png
    python3 tools/bagart.py letters                 # the letters our drawing kit cuts out of them, large, on one page
    python3 tools/bagart.py lines                   # how a chalk line of 2006 runs: waves, thickness, grey

It all goes to ~/.local/share/rule-of-rose-1.5/bag-art, never into the project (LEGAL.md). The places of the letters stand in
src/ror15/ui/slate_letters.def of the game; whoever changes one looks at "letters" afterwards.
"""
from __future__ import annotations

import re
import statistics
import sys
from functools import cache
from pathlib import Path

from PIL import Image, ImageDraw

sys.path.insert(0, str(Path(__file__).resolve().parent))
import models
import playtest
import things

OUT = playtest.HOME.parent / "bag-art"
SHEETS = {"BAG": ("MNUITEM", "tex01.tm2"), "MONTHS": ("MNUITEM", "tex03.tm2"), "CHEST": ("MNUSTOCK", "texstock.tm2"), "OPTIONS": ("MNUOPT", "option.tm2"),
          "ALBUM": ("MNUPBOOK", "ehontex01.tm2"), "TITLE": ("MNUTITLE", "ti_05.tm2")}
LINES = ((0, 420, 190, 17), (40, 275, 165, 10), (240, 65, 231, 25), (0, 437, 190, 17), (0, 495, 512, 15), (0, 231, 190, 8))     # in tex01


@cache
def pack(name: str) -> dict[str, bytes]:
    return dict(models.read_pack((things.disc() / f"DATA/MNURPK/{name}.RPK").read_bytes()))


@cache
def sheet(name: str, file: str) -> Image.Image:
    width, height, rgba = models.read_tim2(pack(name)[file])
    return Image.frombytes("RGBA", (width, height), rgba)


def sheets() -> None:
    for name in ("MNUITEM", "MNUSTOCK", "MNUOPT", "MNUPBOOK", "MNUTITLE", "MNUSVLD", "MNUMAP", "FINDPT"):
        for file in pack(name):
            if file.endswith(".tm2"):
                try:
                    sheet(name, file).save(OUT / f"{name}-{file[:-4]}.png")
                except models.Wrong as wrong:
                    print(name, file, wrong)
    print(OUT)


def letters() -> None:
    source = playtest.game_folder() / "src/ror15/ui/slate_letters.def"
    page, x, y, last = Image.new("RGB", (1500, 1500), (18, 18, 18)), 6, 6, ""
    draw = ImageDraw.Draw(page)
    for sign, name, *box in re.findall(r"LETTER\('\\?(.)', (\w+), (\d+), (\d+), (\d+), (\d+)\)", source.read_text(encoding="utf-8")):
        left, top, width, height = map(int, box)
        if sign != last:
            x, last = x + 22, sign
            if x > 1300:
                x, y = 28, y + 122
            draw.text((x - 14, y + 20), sign, fill=(220, 180, 80))
        by = min(6.0, 110 / height)
        cut = sheet(*SHEETS[name]).crop((left, top, left + width, top + height)).resize((round(width * by), round(height * by)), Image.BILINEAR)
        page.paste(cut, (x, y), cut)
        x += cut.width + 5
    page.crop((0, 0, 1500, y + 126)).save(OUT / "letters.png")
    print(OUT / "letters.png")


def lines() -> None:
    ink = sheet(*SHEETS["BAG"]).load()
    for left, top, width, height in LINES:
        middle, thick = [], []
        for x in range(left, min(512, left + width)):
            column = [max(0, ink[x, y][3] - 10) for y in range(top, min(512, top + height))]
            if sum(column) >= 60:
                middle.append(sum(v * y for y, v in enumerate(column)) / sum(column))
                thick.append(sum(column) / 255)
        n = len(middle)
        slope = sum((i - n / 2) * v for i, v in enumerate(middle)) / sum((i - n / 2) ** 2 for i in range(n))
        off = [v - statistics.mean(middle) - slope * (i - n / 2) for i, v in enumerate(middle)]
        waves = sum(a * b < 0 for a, b in zip(off, off[1:]))
        thick.sort()
        print(f"{left:4} {top:4}  {n:3} long  off the straight way {statistics.pstdev(off):.1f}, at most {max(map(abs, off)):.1f}  a wave every {2 * n / max(1, waves):.0f}  "
              f"thick {statistics.mean(thick):.1f} ({thick[n // 10]:.1f} to {thick[n * 9 // 10]:.1f})")


if __name__ == "__main__":
    OUT.mkdir(parents=True, exist_ok=True)
    work = {"sheets": sheets, "letters": letters, "lines": lines}.get(sys.argv[1] if len(sys.argv) > 1 else "")
    work() if work else print(__doc__)
