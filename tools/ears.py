#!/usr/bin/env python3
"""Can one hear where a sound comes from? Measured in the finished sound of a silent hidden game, in all three views, not heard by anybody.

    python3 tools/ears.py                      # the giggle, from eight sides and three metres away: both ears in dB, 0 is the loudest there is
    python3 tools/ears.py --far 100 600 1200   # from nearer and further away
    python3 tools/ears.py --2006               # the same as the game of 2006 reckons a sound with a place

A difference of 1 dB between the ears is what a person can just notice with headphones; 3 dB is plain, 10 dB is "over there". Behind her both ears hear less.
"""
from __future__ import annotations

import argparse
import math
import array
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import game

RATE = 48000


def ears(file: Path, begin: int, end: int) -> tuple[float, float]:
    sound = array.array("h")
    with file.open("rb") as f:
        f.seek(begin * 4)
        sound.frombytes(f.read((end - begin) * 4))
    return tuple(20 * math.log10(max(math.sqrt(sum(v * v for v in sound[side::2]) / max(len(sound) // 2, 1)) / 32768, 1e-6)) for side in (0, 1))      # type: ignore[return-value]


def main() -> int:
    ask = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ask.add_argument("--far", type=int, nargs="*", default=[300])
    ask.add_argument("--2006", dest="old", action="store_true")
    ask.add_argument("--name", default="ev1_meg_laught")
    ask.add_argument("--room", default="1 172 step 1014")
    ask.add_argument("--at", default="-400 -200 facing -900 -200")
    words = ask.parse_args()
    one = game.Game("ears")
    try:
        folder = Path(one.open()["folder"]) / "shots"
        for view in ("behind", "eyes", "original"):
            for far in words.far:
                print(f"{view}, {far} cm away" + (", as 2006 reckons it" if words.old else ""))
                orders = ["fast on", f"room {words.room}", "set hunt_tries = 1", "set hints = 0", f"set view = {view}", f"her at {words.at}", "wait 1"]
                sides = list(range(0, 360, 45))
                for side in sides:                      # a film's sound has 1600 for every step; every fourth step a picture is enough
                    orders += [f"film ears-{side} 1000 sound", f"yard hunt sound {words.name} {side} {far}{' 2006' if words.old else ''}", "wait 2", "film off", "wait 2"]
                for order, good, said, _ in one.ask(orders):
                    if not good:
                        print("  went wrong:", order, said)
                for side in sides:
                    file = folder / f"ears-{side}.raw"
                    left, right = ears(file, 0, 2 * RATE)
                    print(f"  {side:3d} degrees to the right: left {left:6.1f}  right {right:6.1f}   {'left' if left > right + 1 else 'right' if right > left + 1 else 'middle'} by {abs(left - right):.1f}")
                    file.unlink(missing_ok=True)
    finally:
        one.stop()
    return 0


if __name__ == "__main__":
    sys.exit(main())
