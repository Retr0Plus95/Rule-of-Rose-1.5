#!/usr/bin/python3
"""Many pictures on one sheet, each with its name: one look instead of twenty.

    /usr/bin/python3 tools/sheet.py OUT.png PICTURE... [--across 4] [--wide 480] [--light 1.0]

tools/game.py makes one by itself for every test that takes more than one picture. --light 2 makes dark rooms readable. It needs PIL,
which the system's own python has.
"""
from __future__ import annotations

import argparse
import sys
from pathlib import Path

from PIL import Image, ImageDraw, ImageEnhance


def sheet(out: Path, pictures: list[Path], across: int = 4, wide: int = 480, light: float = 1.0) -> Path:
    across = min(across, len(pictures))
    images = []
    for path in pictures:
        image = Image.open(path).convert("RGB")
        box = image.getbbox()                                       # the black bars above and below say nothing
        image = image.crop(box) if box else image
        image = image.resize((wide, max(1, round(image.height * wide / image.width))))
        images.append(ImageEnhance.Brightness(image).enhance(light) if light != 1.0 else image)
    high = max(image.height for image in images) + 18
    whole = Image.new("RGB", (across * wide, (len(images) + across - 1) // across * high), (24, 20, 20))
    draw = ImageDraw.Draw(whole)
    for n, (path, image) in enumerate(zip(pictures, images)):
        x, y = n % across * wide, n // across * high
        whole.paste(image, (x, y + 18))
        draw.text((x + 6, y + 3), path.stem, fill=(214, 204, 182))
    whole.save(out)
    return out


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("out", type=Path)
    parser.add_argument("pictures", type=Path, nargs="+")
    parser.add_argument("--across", type=int, default=4)
    parser.add_argument("--wide", type=int, default=480)
    parser.add_argument("--light", type=float, default=1.0)
    args = parser.parse_args()
    if missing := [str(path) for path in args.pictures if not path.is_file()]:
        sys.exit(f"Not there: {', '.join(missing)}")
    print(sheet(args.out, args.pictures, args.across, args.wide, args.light))
    return 0


if __name__ == "__main__":
    sys.exit(main())
