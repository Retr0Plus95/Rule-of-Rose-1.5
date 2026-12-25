#!/usr/bin/env python3
"""Who stands right behind a door? Every room of a chapter is loaded at the steps of the story you name, and each enemy's way to each door is measured.

Usage:
    python3 tools/behind.py 3 3016 3018 3023        # chapter, steps of the story
    python3 tools/behind.py 2 2025 --rooms 16 32    # only these rooms
    python3 tools/behind.py 3 3016 --within 300     # nearer than 300 cm counts (250 without it)

It uses the hidden game "a": nothing else may ask it meanwhile. About a second a room.
"""

from __future__ import annotations

import argparse
import csv
import math
import re
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent


def rooms_of(chapter: int) -> list[int]:
    with open(HERE.parent / "tests/rooms.tsv", encoding="utf-8") as f:
        return sorted({int(r["room"]) for r in csv.DictReader(f, delimiter="\t") if int(r["chapter"]) == chapter})


def log() -> str:
    path = Path(subprocess.run([sys.executable, HERE / "game.py", "--game", "a", "log"], capture_output=True, text=True).stdout.strip() or "nothing")
    return path.read_text(errors="replace") if path.is_file() else ""


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("chapter", type=int)
    parser.add_argument("steps", type=int, nargs="+")
    parser.add_argument("--rooms", type=int, nargs="+")
    parser.add_argument("--within", type=float, default=250.0)
    args = parser.parse_args()
    sys.stdout.reconfigure(line_buffering=True)
    seen = with_enemies = 0
    for step in args.steps:
        for room in args.rooms or rooms_of(args.chapter):
            was = len(log())
            told = subprocess.run([sys.executable, HERE / "game.py", "--game", "a", "ask", f"room {args.chapter} {room} step {step}", "her unhurt on", "who"],
                                  capture_output=True, text=True, timeout=120).stdout
            seen += 1
            born = log()[was:]                          # where each is put. Asked a moment later they have already walked
            here = re.findall(rf"ror15born \S+ {args.chapter}\.{room}\.(\d+)\.(-?\d+)\.(-?\d+)\.\d+\s*$", born, re.M)
            enemies = [(f"kind {kind}", 10.0 * float(x), 10.0 * float(z)) for kind, x, z in here]
            doors = [(int(n), float(x), float(z)) for n, x, z in re.findall(r"Door to room (\d+):.*?place (-?\d+), (-?\d+)", told)]
            if not enemies:
                continue
            with_enemies += 1
            for to, dx, dz in doors:
                near = sorted((math.hypot(x - dx, z - dz), kind) for kind, x, z in enemies)
                close = [f"{kind} {way:.0f} cm" for way, kind in near if way < args.within]
                if close:
                    print(f"{args.chapter}:{room} step {step}, door from room {to}: {', '.join(close)}  ({len(enemies)} in the room)")
    print(f"{seen} rooms loaded, {with_enemies} with somebody in them")


if __name__ == "__main__":
    main()
