#!/usr/bin/env python3
"""Clean saves of the chapters and bosses, for the drawer in ROR ("Chapters and bosses, ready to play").

    python3 tools/starts.py             # plays way-1, way-2 and way-3 as one game, without a break, and keeps what they keep
    python3 tools/starts.py check       # goes to each of them and walks: the place, the step and her life have to be right

The tests say where: "moment keep NAME". So a save holds what she really has at that point. Nothing is replaced unless the whole way was
good. The saves lie in ~/.local/share/rule-of-rose-1.5/playtest/starts, beside your own ones and never among them, and never in the
project: they hold a picture and a line of the game.
"""
from __future__ import annotations

import os
import re
import shutil
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import game
import playtest

STARTS = playtest.HOME / "starts"
WAYS = ["way-1", "way-2", "way-3"]


def one_way() -> list[str]:
    """The ways behind each other: only the first one jumps to its chapter, the others go on where the one before has ended."""
    lines: list[str] = []
    for way in WAYS:
        its = game.lines_of(game.TESTS / f"{way}.txt")
        if lines:
            its = [line for line in its if not re.fullmatch(r"chapter \d+", line)]
        for line in its:
            # a photo wants a picture at the pace of play
            lines += ["fast off", "wait 1", line, "wait 0.5", "fast on"] if line.startswith("moment keep ") else [line]
    return lines


def words_of(save: Path) -> dict[str, str]:
    return dict(line.split("\t", 1) for line in save.with_suffix(".txt").read_text(encoding="utf-8").splitlines() if "\t" in line)


def alone(words: Path) -> None:
    """Without those who had followed her in: one stood beside her before Hoffman and struck at once. The room brings its own by itself."""
    lines = [line for line in words.read_text(encoding="utf-8").splitlines() if not line.startswith("foe\t")]
    words.write_text("\n".join(lines) + "\n", encoding="utf-8")


def own_flags(save: Path) -> int:
    """How many flags of the chapter itself are set in it. Saves from before 27 December 2026 have none at all: nothing chose their place (dead-with-the-blow.md)."""
    at = 8 + 0x40 + 0x544 + 0x360               # ROR15MO1, the head, the numbers of the story, its flags; then these
    return sum(byte.bit_count() for byte in save.read_bytes()[at:at + 0x40])


def check() -> int:
    lines = []
    for save in sorted(STARTS.glob("start-*.sav")):
        said = words_of(save)
        print(f"  {said['name']}: {own_flags(save)} flags of the chapter itself")
        lines += [f"moment go {save.stem}", f"expect chapter is {said['chapter']}", f"expect room is {said['room']}", f"expect step is {said['step']}",
                  f"expect her.life is {said['life']}", "press LSUP 25", "wait 0.5", "expect moves is 1", "where"]
    if not lines:
        sys.exit("There are none yet: python3 tools/starts.py")
    return 0 if game.play(game.Game("starts"), "clean saves", lines, True, "all" in sys.argv) else 1


def main() -> int:
    if sys.argv[1:2] == ["check"]:
        return check()
    if len(sys.argv) > 1:
        print(__doc__)
        return 0
    os.environ["ROR15_PHOTOS"] = "1"
    this = game.Game("starts")
    this.stop()
    lines = one_way()
    good = game.play(this, "starts", lines, True, False)
    folder = Path(this.known().get("folder", "/nowhere"))
    kept = sorted(folder.glob("**/autosave/album/2*.sav"))
    wanted = [line.removeprefix("moment keep ") for line in lines if line.startswith("moment keep ")]
    print(f"{len(kept)} of {len(wanted)} saves were made: {', '.join(wanted)}")
    if not good or len(kept) != len(wanted):
        print(f"The old ones stay. The game stays open for a look: python3 tools/game.py --game starts log")
        return 1
    fresh = STARTS.with_name("starts.new")
    shutil.rmtree(fresh, ignore_errors=True)
    fresh.mkdir(parents=True)
    for number, save in enumerate(kept, 1):
        said = words_of(save)
        print(f"  {said['name']}: {said['chapter']}:{said['room']} step {said['step']}, life {said['life']} of {said['full']}")
        for end in (".sav", ".txt", ".png"):
            if (part := save.with_suffix(end)).exists():
                shutil.copy2(part, fresh / f"start-{number:02}{end}")
        alone(fresh / f"start-{number:02}.txt")
    shutil.rmtree(STARTS, ignore_errors=True)
    fresh.rename(STARTS)
    this.stop()
    return 0


if __name__ == "__main__":
    sys.exit(main())
