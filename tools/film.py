#!/usr/bin/python3
"""A film of a test, and a sheet of its moments, from the pictures the game kept (tools/game.py run --film, or tools/shift.py).

    /usr/bin/python3 tools/film.py FOLDER NAME OUT [--every 6]
    /usr/bin/python3 tools/film.py FOLDER NAME PART --view-of ID --log GAME.LOG --reads 712 [--since BYTES]         # one view of a mark
    /usr/bin/python3 tools/film.py - - OUT --join behind=PART original=PART eyes=PART [--words "Wrong: door"] [--near "..."] [--speeds 1 2 4]
    /usr/bin/python3 tools/film.py - - OUT --sheet 72 [--words "Wrong: door"]       # OUT.jpg anew from OUT.mp4: the fault was 72 steps before the press

FOLDER has NAME-000006.png and so on, and NAME.txt: a line "STEP<tab>ORDER<tab>WRONG" for each picture. OUT.mp4 is the film at the pace of
play, with the order under each picture, red from the one that went wrong; OUT.jpg shows the last picture of each order. It needs PIL and
ffmpeg, which the system has.

With --view-of it runs beside the game that makes the film of a mark (tools/wrong.py), once for each view: every step becomes a picture, and is deleted. The game's log says
which read of the pad each picture belongs to, so the three views never slip against each other, and whether it shows what was written down then or only the
buttons played again. --join puts them beside each other, the view it was played in first, into three films at once, at full, half and quarter speed. No picture is
invented: a slower film shows each step longer.
"""
from __future__ import annotations

import argparse
import os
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
SPEEDS = {1: "", 2: "-half", 4: "-quarter"}
LAST = 2 * STEPS                # these are all on the sheet
ACROSS, SMALL = 8, 320
PATIENCE = 90.0                 # seconds without a word from the game


class Films:
    """One film for each speed, all of the same pictures: a slower one shows each of them longer, so it is the same film with another clock."""

    def __init__(self, out: Path, speeds: list[int]) -> None:
        self.out, self.speeds = out, speeds
        self.maker: subprocess.Popen[bytes] | None = None

    def path(self, speed: int, new: bool = False) -> Path:
        return self.out.with_name(self.out.name + SPEEDS[speed] + (".new.mp4" if new else ".mp4"))

    def add(self, image: Image.Image) -> None:
        if self.maker is None:
            self.maker = subprocess.Popen(
                ["nice", "ffmpeg", "-y", "-loglevel", "error", "-f", "rawvideo", "-pix_fmt", "rgb24", "-s", f"{image.width}x{image.height}", "-r", str(STEPS), "-i", "-",
                 "-c:v", "libx264", "-threads", "4", "-preset", "veryfast", "-crf", "23", "-pix_fmt", "yuv420p", "-movflags", "+faststart", str(self.path(1, True))], stdin=subprocess.PIPE)
        assert self.maker.stdin is not None
        self.maker.stdin.write(image.tobytes())

    def done(self, good: bool) -> None:
        if self.maker is None:
            return
        self.maker.stdin.close()
        good = self.maker.wait() == 0 and good
        for speed in self.speeds:
            if good and speed != 1:
                good = subprocess.run(["nice", "ffmpeg", "-y", "-loglevel", "error", "-itsscale", str(speed), "-i", str(self.path(1, True)), "-c", "copy", "-movflags", "+faststart", str(self.path(speed, True))], check=False).returncode == 0
        for speed in self.speeds:                               # they are there only when they are whole
            if good:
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
                yield ""


def picture_of(path: Path) -> Image.Image | None:
    for _ in range(300):                                        # the game writes it beside, and names it when it is whole
        if path.is_file():
            with Image.open(path) as image:
                whole = image.convert("RGB")
            path.unlink()
            return whole
        if not path.parent.is_dir():                            # the game is gone, and its folder with it
            return None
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


# ---- one view: a picture for each read of the mark, in a film nobody sees ----

VIEWS = {"original": "the cameras of 2006", "behind": "from behind her", "eyes": "through her own eyes"}


def view_of(folder: Path, name: str, out: Path, its: str, log: Path, since: int, reads: int) -> int:
    """OUT.mp4 with one picture for each of the reads, and OUT.tsv: for each of them what it shows. "true": as it was written down then; "played": the buttons, played
    again; "menu": her bag was open then and isn't now, or the other way round; "elsewhere": another room is loaded; "held": there was no picture for it, it is the one before.
    A step the game drew no picture for, behind a door mostly, shows the one before."""
    maker: subprocess.Popen[bytes] | None = None
    size, last, at, over = (0, 0), b"", -1, False
    states: list[str] = []
    waiting = -1                                                # a picture is on its way, and nobody has said yet which read it belongs to

    def put(image: Image.Image | None, number: int, state: str) -> None:
        nonlocal maker, size, last
        if image is None or number < len(states) or number >= reads:
            return
        if maker is None:
            size = (LARGE, round(image.height * LARGE / image.width) // 2 * 2)
            maker = subprocess.Popen(["nice", "ffmpeg", "-y", "-loglevel", "error", "-f", "rawvideo", "-pix_fmt", "rgb24", "-s", f"{size[0]}x{size[1]}", "-r", str(STEPS), "-i", "-",
                                      "-c:v", "libx264", "-threads", "2", "-preset", "ultrafast", "-crf", "10", "-pix_fmt", "yuv444p", str(out.with_suffix(".mp4"))], stdin=subprocess.PIPE)
        raw = ImageEnhance.Brightness(image.resize(size, Image.Resampling.BICUBIC)).enhance(1.5).tobytes()           # most rooms are dark
        while len(states) < number:                             # what lies between: the picture stood, or there was none
            maker.stdin.write(last or raw)
            states.append("held")
        last = raw
        maker.stdin.write(raw)
        states.append(state)

    whose = os.getppid()
    for line in lines_as_they_come(log, since):
        if line is None or os.getppid() != whose or not folder.is_dir():            # nobody wants it any more
            break
        if re.match(r"ror15film \d", line):                      # and not "ror15film MV01_ANA.PSS": a film of the story begins
            if waiting >= 0:
                picture_of(folder / f"{name}-{waiting:06d}.png")
            waiting = int(line.split()[1])
        elif line.startswith("ror15true ") and waiting >= 0:
            _, number, state = line.split()
            put(picture_of(folder / f"{name}-{waiting:06d}.png"), int(number), state)
            waiting = -1
        elif line.startswith("ror15parts "):
            at = len(states) if at < 0 else at
        elif line == f"ror15play over {its}":
            over = True
        elif line == f"ror15play end {its}":
            break
    if maker is None:
        return 0
    while over and len(states) < reads:
        maker.stdin.write(last)
        states.append("held")
    maker.stdin.close()
    good = maker.wait() == 0 and over
    out.with_suffix(".tsv").write_text(f"size\t{size[0]} {size[1]}\nparts\t{at}\n" + "".join(f"{state}\n" for state in states), encoding="utf-8")
    for left in folder.glob(f"{name}-*.png"):                  # they are big, and nobody needs them any more
        left.unlink(missing_ok=True)
    return len(states) if good else 0


class Part:
    """What view_of() has made, read again one picture after the other."""

    def __init__(self, out: Path, view: str, own: bool) -> None:
        rows = out.with_suffix(".tsv").read_text(encoding="utf-8").splitlines()
        self.wide, self.high = (int(v) for v in rows[0].split("\t")[1].split())
        self.parts, self.states, self.view, self.own = int(rows[1].split("\t")[1]), rows[2:], view, own
        self.maker = subprocess.Popen(["nice", "ffmpeg", "-v", "error", "-i", str(out.with_suffix(".mp4")), "-f", "rawvideo", "-pix_fmt", "rgb24", "-"], stdout=subprocess.PIPE)

    def next(self) -> Image.Image | None:
        raw = self.maker.stdout.read(self.wide * self.high * 3)
        return Image.frombytes("RGB", (self.wide, self.high), raw) if len(raw) == self.wide * self.high * 3 else None

    def says(self, at: int) -> str:
        """What is wrong with this picture, in words; empty: nothing."""
        state = next((s for s in reversed(self.states[:at + 1]) if s != "held"), "")
        if state == "played" and 0 <= self.parts <= at:
            return "She goes another way here than then: this is not what was seen"
        return {"menu": "Her bag was open here, or not yet: the film doesn't know it", "elsewhere": "The room isn't there yet"}.get(state, "")


def in_cell(images: list[Image.Image]) -> Image.Image:
    """For the sheet: the view it was played in, and the others half as large under it."""
    high = round(images[0].height * SMALL * 2 / images[0].width)
    whole = Image.new("RGB", (SMALL * 2, high + (high // 2 if len(images) > 1 else 0)), DARK)
    whole.paste(images[0].resize((SMALL * 2, high)), (0, 0))
    for n, image in enumerate(images[1:]):
        whole.paste(image.resize((SMALL, high // 2)), (n * SMALL, high))
    return whole


def join(out: Path, parts: list[Part], title: str, near: str, speeds: list[int], here: int, own: str = "Your view, ") -> int:
    """All views beside each other in one film, the one it was played in first; own: what stands before its name."""
    films, words, said = Films(out, speeds), font(16), title if len(title) < 64 else title[:63] + "\u2026"
    kept: list[tuple[int, Image.Image]] = []
    reads, bad = len(parts[0].states), any(p.parts >= 0 for p in parts)
    for at in range(reads):
        images = [p.next() for p in parts]
        if any(image is None for image in images):
            break
        wide, high = images[0].size
        whole = Image.new("RGB", (wide * len(parts), high + FOOT), DARK)
        draw = ImageDraw.Draw(whole)
        left = max(0, reads - 1 - at) / STEPS
        clock = "the press" if left == 0 else f"{left:.1f} s before the press"
        for n, (part, image) in enumerate(zip(parts, images)):
            whole.paste(image if image.size == (wide, high) else image.resize((wide, high)), (n * wide, 0))
            wrong = part.says(at)
            if len(parts) > 1:
                draw.text((n * wide + 10, high + 5), wrong or (f"{own}{VIEWS[part.view]}: {said}" if part.own else VIEWS[part.view][0].upper() + VIEWS[part.view][1:]), font=words, fill=RED if wrong else CHALK if part.own else SOFT)
            else:
                draw.text((10, high + 5), wrong or title, font=words, fill=RED if wrong else CHALK)
            draw.text(((n + 1) * wide - 10 - draw.textlength(clock, font=words), high + 5), clock, font=words, fill=SOFT)
        if len(parts) > 1:
            draw.rectangle((0, 0, wide - 1, high - 1), outline=CHALK, width=2)
        films.add(whole)
        if on_sheet(at, reads, here):
            kept.append((at, in_cell(images)))
    films.done(len(kept) > 0 and at == reads - 1)
    if kept and at == reads - 1:
        sheet_of(kept, reads, f"{title}, {reads / STEPS:.1f} s", near, bad, out, here)
        return reads
    return 0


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
                image, many = Image.frombytes("RGB", (wide, high), raw), max(1, round(wide / LARGE))
                kept.append((at, in_cell([image.crop((n * wide // many, 0, (n + 1) * wide // many, high - FOOT)) for n in range(many)])))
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
    parser.add_argument("--view-of", metavar="ID")
    parser.add_argument("--join", nargs="+", metavar="VIEW=PART", help="the first one is the view it was played in")
    parser.add_argument("--near", default="")
    parser.add_argument("--own", default="Your view, ", help="what is said of the first view")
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
    if args.join:
        parts = [Part(Path(one.split("=", 1)[1]), one.split("=", 1)[0], n == 0) for n, one in enumerate(args.join)]
        count = join(args.out, parts, args.words, args.near, args.speeds, args.here, args.own)
    elif args.view_of:
        count = view_of(args.folder, args.name, args.out, args.view_of, args.log, args.since, args.reads)
    else:
        count = film(args.folder, args.name, args.out, args.every)
    print(count)
    return 0 if count else 1


if __name__ == "__main__":
    sys.exit(main())
