#!/usr/bin/python3
"""A film of a test, and a sheet of its moments, from the pictures the game kept (tools/game.py run --film, or tools/shift.py).

    /usr/bin/python3 tools/film.py FOLDER NAME OUT [--every 6]

FOLDER has NAME-000006.png and so on, and NAME.txt: a line "STEP<tab>ORDER<tab>WRONG" for each picture. OUT.mp4 is the film at the pace of
play, with the order under each picture, red from the one that went wrong; OUT.jpg shows the last picture of each order. It needs PIL and
ffmpeg, which the system has.
"""
from __future__ import annotations

import argparse
import subprocess
import sys
from pathlib import Path

from PIL import Image, ImageDraw, ImageEnhance, ImageFont

STEPS = 30                      # of the game's steps a second
WIDE, BAR = 640, 26
CHALK, RED, DARK, SOFT = (233, 223, 203), (232, 110, 104), (30, 23, 20), (150, 138, 122)


def font(size: int) -> ImageFont.ImageFont:
    try:
        return ImageFont.truetype(str(Path(__file__).resolve().parent.parent / "ui/fonts/NotoSans-Regular.ttf"), size)
    except OSError:
        return ImageFont.load_default()


def frames(folder: Path, name: str) -> list[tuple[int, str, str, Path]]:
    found = []
    for line in (folder / f"{name}.txt").read_text(encoding="utf-8").splitlines():
        step, order, wrong = (line.split("\t") + ["", ""])[:3]
        if (path := folder / f"{name}-{int(step):06d}.png").is_file():
            found.append((int(step), order, wrong, path))
    return found


def drawn(step: int, order: str, wrong: str, path: Path, words: ImageFont.ImageFont) -> Image.Image:
    image = Image.open(path).convert("RGB")
    high = round(image.height * WIDE / image.width) // 2 * 2
    image = ImageEnhance.Brightness(image.resize((WIDE, high))).enhance(1.5)        # most rooms are dark
    whole = Image.new("RGB", (WIDE, high + BAR), DARK)
    whole.paste(image, (0, 0))
    draw = ImageDraw.Draw(whole)
    clock = f"{step / STEPS:.1f} s"
    draw.text((8, high + 4), (f"{order}  \u2192 {wrong}" if wrong else order)[:92], font=words, fill=RED if wrong else CHALK)
    draw.text((WIDE - 8 - draw.textlength(clock, font=words), high + 4), clock, font=words, fill=SOFT)
    return whole


def film(folder: Path, name: str, out: Path, every: int) -> int:
    parts = frames(folder, name)
    if not parts:
        return 0
    words = font(13)
    first = drawn(*parts[0], words)
    maker = subprocess.Popen(["nice", "ffmpeg", "-y", "-loglevel", "error", "-f", "rawvideo", "-pix_fmt", "rgb24", "-s", f"{first.width}x{first.height}",
                              "-r", str(STEPS / every), "-i", "-", "-c:v", "libx264", "-threads", "2", "-preset", "veryfast", "-crf", "27",
                              "-pix_fmt", "yuv420p", "-movflags", "+faststart", str(out.with_suffix(".mp4"))], stdin=subprocess.PIPE)
    moments: list[Image.Image] = []
    for n, part in enumerate(parts):
        image = drawn(*part, words)
        if image.size != first.size:
            image = image.resize(first.size)
        assert maker.stdin is not None
        maker.stdin.write(image.tobytes())
        if n + 1 == len(parts) or parts[n + 1][1] != part[1]:
            moments.append(image)
    maker.stdin.close()
    maker.wait()
    if len(moments) > 40:                                       # a long one: evenly over the whole, and always the end
        moments = [moments[i * (len(moments) - 1) // 39] for i in range(40)]
    across = min(5, len(moments))
    wide, high = 400, round(first.height * 400 / first.width)
    sheet = Image.new("RGB", (across * wide, (len(moments) + across - 1) // across * high), DARK)
    for n, image in enumerate(moments):
        sheet.paste(image.resize((wide, high)), (n % across * wide, n // across * high))
    sheet.save(out.with_suffix(".jpg"), quality=82)
    return len(parts)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("folder", type=Path)
    parser.add_argument("name")
    parser.add_argument("out", type=Path)
    parser.add_argument("--every", type=int, default=6)
    args = parser.parse_args()
    count = film(args.folder, args.name, args.out, args.every)
    print(count)
    return 0 if count else 1


if __name__ == "__main__":
    sys.exit(main())
