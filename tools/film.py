#!/usr/bin/python3
"""A film of a test, and a sheet of its moments, from the pictures the game kept (tools/game.py run --film, or tools/shift.py).

    /usr/bin/python3 tools/film.py FOLDER NAME OUT [--every 6]
    /usr/bin/python3 tools/film.py FOLDER NAME OUT --mark ID --log GAME.LOG [--since BYTES] [--words "Wrong: door"] [--reads 712] [--speeds 1 2 4]
    /usr/bin/python3 tools/film.py - - OUT --sheet 72 [--words "Wrong: door"]       # OUT.jpg anew from OUT.mp4: the fault was 72 steps before the press

FOLDER has NAME-000006.png and so on, and NAME.txt: a line "STEP<tab>ORDER<tab>WRONG" for each picture. OUT.mp4 is the film at the pace of
play, with the order under each picture, red from the one that went wrong; OUT.jpg shows the last picture of each order. It needs PIL and
ffmpeg, which the system has.

With --mark it runs beside the game that plays a mark again (tools/wrong.py): every step becomes a picture, goes into three films at once, at full, half
and quarter speed, and is deleted. No picture is invented: a slower film shows each step longer. The game's log says where the mark begins and ends, and
from which step on she went another way than then; the film says it from there on.
"""
from __future__ import annotations

import argparse
import re
import subprocess
import sys
import time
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


# ---- a mark, every step of it ----

LARGE, FOOT = 960, 30
SPEEDS = {1: ("", "full speed"), 2: ("-half", "half speed"), 4: ("-quarter", "quarter speed")}
LAST = 2 * STEPS                # these are all on the sheet
ACROSS, SMALL = 8, 320
PATIENCE = 90.0                 # seconds without a word from the game


class Films:
    """The same pictures into one film for each speed."""

    def __init__(self, out: Path, speeds: list[int]) -> None:
        self.out, self.speeds, self.makers, self.size = out, speeds, {}, (0, 0)
        self.small = font(15)

    def path(self, speed: int, new: bool = False) -> Path:
        return self.out.with_name(self.out.name + SPEEDS[speed][0] + (".new.mp4" if new else ".mp4"))

    def add(self, image: Image.Image) -> None:
        if not self.makers:
            self.size = image.size
            for speed in self.speeds:
                self.makers[speed] = subprocess.Popen(
                    ["nice", "ffmpeg", "-y", "-loglevel", "error", "-f", "rawvideo", "-pix_fmt", "rgb24", "-s", f"{image.width}x{image.height}", "-r", f"{STEPS}/{speed}", "-i", "-",
                     "-c:v", "libx264", "-threads", "2", "-preset", "veryfast", "-crf", "23", "-pix_fmt", "yuv420p", "-movflags", "+faststart", str(self.path(speed, True))],
                    stdin=subprocess.PIPE)
        for speed, maker in self.makers.items():
            own = image.copy()
            draw = ImageDraw.Draw(own, "RGBA")
            wide = draw.textlength(SPEEDS[speed][1], font=self.small)
            draw.rectangle((own.width - wide - 20, 6, own.width - 6, 30), fill=(*DARK, 190))
            draw.text((own.width - wide - 13, 8), SPEEDS[speed][1], font=self.small, fill=CHALK)
            maker.stdin.write(own.tobytes())

    def done(self, good: bool) -> None:
        for speed, maker in self.makers.items():
            maker.stdin.close()
            if maker.wait() == 0 and good:                      # it is there only when it is whole
                self.path(speed, True).replace(self.path(speed))
            self.path(speed, True).unlink(missing_ok=True)


def lines_as_they_come(log: Path, since: int):
    """What the game writes from there on; None when it hasn't said anything for a long time."""
    quiet, rest = time.monotonic(), b""
    with log.open("rb") as file:
        file.seek(since)
        while True:
            if new := file.read():
                quiet = time.monotonic()
                *whole, rest = (rest + new).split(b"\n")
                yield from (line.decode("utf-8", "replace") for line in whole)
            elif time.monotonic() - quiet > PATIENCE:
                yield None
                return
            else:
                time.sleep(0.03)


def picture_of(path: Path) -> Image.Image | None:
    for _ in range(300):                                        # the game writes it beside, and names it when it is whole
        if path.is_file():
            with Image.open(path) as image:
                whole = image.convert("RGB")
            path.unlink()
            return whole
        time.sleep(0.02)
    return None


def on_sheet(at: int, count: int, here: int) -> bool:
    """Every tenth step, and all of the two seconds before the moment that counts."""
    return at % 10 == 0 or count - here - LAST <= at < count - here


def sheet_of(over: list[tuple[int, Image.Image]], count: int, title: str, near: str, bad: bool, out: Path, here: int = 0) -> None:
    """Above: the whole mark in sixteen pictures. Below: every step of the last two seconds before the press, or before the moment somebody named (here: so many
    steps earlier). Under each one how long before it was."""
    count -= here
    over = [one for one in over if one[0] < count]
    early = [one for one in over if one[0] < count - LAST]
    early = [early[i * (len(early) - 1) // 15] for i in range(16)] if len(early) > 16 else early
    last = [one for one in over if one[0] >= count - LAST]
    high, words, large = round(last[0][1].height * SMALL / last[0][1].width), font(14), font(20)
    row, head = high + 20, 40
    rows = lambda many: (many + ACROSS - 1) // ACROSS            # noqa: E731
    sheet = Image.new("RGB", (ACROSS * SMALL, 2 * head + (rows(len(early)) + rows(len(last))) * row + (head if early else 0)), DARK)
    draw = ImageDraw.Draw(sheet)
    draw.text((10, 8), title, font=large, fill=CHALK)
    draw.text((10, 8 + head), near, font=large, fill=RED if bad else SOFT)
    y = 2 * head
    for pictures, under in ((early, "Every step of the last two seconds"), (last, "")):
        for n, (at, image) in enumerate(pictures):
            x, top = n % ACROSS * SMALL, y + n // ACROSS * row
            sheet.paste(image.resize((SMALL, high)), (x, top))
            draw.text((x + 6, top + high + 1), ("the moment" if here else "the press") if at == count - 1 else f"{(count - 1 - at) / STEPS:.2f} s before", font=words, fill=CHALK if at == count - 1 else SOFT)
        y += rows(len(pictures)) * row
        if under and pictures:
            draw.text((10, y + 8), under, font=large, fill=CHALK)
            y += head
    sheet.save(out.with_suffix(".jpg"), quality=85)


def mark(folder: Path, name: str, out: Path, its: str, log: Path, since: int, title: str, reads: int, speeds: list[int], here: int = 0) -> int:
    films, words = Films(out, speeds), font(16)
    kept: list[tuple[int, Image.Image]] = []                    # for the sheet: every tenth step, and all of the newest ones
    begun = ended = False
    parted, near, count = "", "", 0
    held: list[int] = []                                        # the newest step waits: when the mark is over, it is one too many

    def take(step: int) -> None:
        nonlocal count
        image = picture_of(folder / f"{name}-{step:06d}.png")
        if image is None:
            return
        size = (LARGE, round(image.height * LARGE / image.width) // 2 * 2)
        if films.makers:
            size = (films.size[0], films.size[1] - FOOT)
        image = ImageEnhance.Brightness(image.resize(size, Image.Resampling.LANCZOS)).enhance(1.5)      # most rooms are dark
        whole = Image.new("RGB", (size[0], size[1] + FOOT), DARK)
        whole.paste(image, (0, 0))
        draw = ImageDraw.Draw(whole)
        left = max(0, reads - 1 - count) / STEPS
        clock = "the press" if left == 0 else f"{left:.1f} s before the press"
        draw.text((10, size[1] + 5), parted or title, font=words, fill=RED if parted else CHALK)
        draw.text((size[0] - 10 - draw.textlength(clock, font=words), size[1] + 5), clock, font=words, fill=SOFT)
        films.add(whole)
        kept.append((count, image.resize((SMALL * 2, round(image.height * SMALL * 2 / image.width)))))
        if len(kept) > LAST and not on_sheet(kept[-LAST - 1][0], reads or count + 1, here):
            kept.pop(-LAST - 1)
        count += 1

    for line in lines_as_they_come(log, since):
        if line is None:
            break
        if line.startswith("ror15film "):
            step = int(line.split()[1])
            if begun and not ended:
                held.append(step)
                if len(held) > 1:
                    take(held.pop(0))
            else:
                picture_of(folder / f"{name}-{step:06d}.png")   # before it begins, and after the press
        elif line == f"ror15play start {its}":
            begun = True
        elif begun and line.startswith("ror15parts "):
            at, off = line.split()[1:3]
            parted = f"From here on she went another way than then ({'another room' if int(off) >= 9999 else off + ' cm beside it'})"
            near = f"From {at} s on she went another way than then: what comes after that isn't what was seen."
        elif begun and line == f"ror15play over {its}":
            ended = True
            for step in held:                                   # the step that has just begun is after the press
                picture_of(folder / f"{name}-{step:06d}.png")
            held = []
        elif begun and line.startswith(f"ror15again {its} "):
            near = near or "She went the same way as then."
        elif begun and line == f"ror15play end {its}":
            break
    films.done(ended and count > 0)
    if count and ended:
        sheet_of(kept, count, f"{title}, {count / STEPS:.1f} s", near or "Nobody can say whether she went the same way.", bool(parted), out, here)
    return count if ended else 0


def sheet_again(out: Path, here: int, title: str) -> int:
    """The sheet of a film that is there already, around another moment. The strip under the pictures isn't taken along."""
    says = subprocess.run(["ffprobe", "-v", "error", "-select_streams", "v", "-show_entries", "stream=width,height,nb_frames", "-of", "csv=p=0", str(out.with_suffix(".mp4"))], capture_output=True, text=True, check=True).stdout
    wide, high, count = (int(v) for v in says.strip().split(","))
    kept = []
    with subprocess.Popen(["nice", "ffmpeg", "-v", "error", "-i", str(out.with_suffix(".mp4")), "-f", "rawvideo", "-pix_fmt", "rgb24", "-"], stdout=subprocess.PIPE) as maker:
        assert maker.stdout is not None
        for at in range(count):
            if len(raw := maker.stdout.read(wide * high * 3)) < wide * high * 3:
                break
            if on_sheet(at, count, here):
                image = Image.frombytes("RGB", (wide, high), raw).crop((0, 0, wide, high - FOOT))
                kept.append((at, image.resize((SMALL * 2, round(image.height * SMALL * 2 / image.width)))))
    told = out.with_suffix(".txt")
    near = next((line.split("\t", 1)[1] for line in told.read_text(encoding="utf-8").splitlines() if line.startswith("near\t")), "") if told.is_file() else ""
    sheet_of(kept, count, f"{title}, the moment {here / STEPS:.1f} s before the press", near, "another way" in near, out, here)
    return len(kept)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("folder", type=Path)
    parser.add_argument("name")
    parser.add_argument("out", type=Path)
    parser.add_argument("--every", type=int, default=6)
    parser.add_argument("--mark", metavar="ID")
    parser.add_argument("--log", type=Path)
    parser.add_argument("--since", type=int, default=0)
    parser.add_argument("--words", default="")
    parser.add_argument("--reads", type=int, default=0)
    parser.add_argument("--speeds", type=int, nargs="+", default=[1, 2, 4], choices=SPEEDS)
    parser.add_argument("--here", type=int, default=0, help="steps before the press: the moment that counts")
    parser.add_argument("--sheet", type=int, metavar="STEPS")
    args = parser.parse_args()
    if args.sheet is not None:
        return 0 if sheet_again(args.out, args.sheet, args.words) else 1
    count = mark(args.folder, args.name, args.out, args.mark, args.log, args.since, args.words, args.reads, args.speeds, args.here) if args.mark else film(args.folder, args.name, args.out, args.every)
    print(count)
    return 0 if count else 1


if __name__ == "__main__":
    sys.exit(main())
