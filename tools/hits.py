#!/usr/bin/env python3
"""Does a blow count when it is seen to touch? Every weapon and every small enemy, measured on the models themselves.

The game plays short fights, hidden and silent. At each step of a blow it says how far the blow is from the body by its own rule
(src/ror15/hits.cpp), and how far the two models are from each other, point by point: what a player sees. This compares the two.

Usage:
    python3 tools/hits.py                       # everything, half a minute
    python3 tools/hits.py pipe imp              # only these
    python3 tools/hits.py --old pipe            # with the rules of 2006, to compare how often she hits and is hit

A blow may count a few centimetres early (feel.txt, enemy_edge), and a fast one between two steps: that is why a hit is called
wrong only when the models stay more than 25 cm apart.
"""

from __future__ import annotations

import argparse
import os
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import game

GAME = Path(__file__).resolve().parent / "game.py"
WEAPONS = {"pipe": "iron pipe", "knife": "knife", "ice-pick": "ice pick", "hands": "a00"}
ENEMIES = ("imp", "pig", "goat")
APART = 25.0


def orders(what: str, old: bool) -> list[str]:
    rules = ["room 1 168", f"set true_hits = {0 if old else 1}", "set stealth = 0"]
    if what in WEAPONS:
        return [*rules, f"her holds {WEAPONS[what]}", "her unhurt on", "enemy 3 imp at 900 1900", "enemy 2 pig at 900 1900",
                f"note begin {what}", "lead fight", "wait 45", "lead off", f"note end {what}"]
    return [*rules, "her at 900 1700 facing 900 1900", "her unhurt on", f"enemy 2 {what} at 900 1900", f"note begin {what}", "wait 60", f"note end {what}"]


def blows(lines: list[str]) -> list[tuple[float, float, bool]]:
    """Each blow at its nearest: counted, seen, and whether it was hers."""
    last: dict[str, tuple[int, int]] = {}
    found: list[tuple[float, float, bool]] = []
    for line in lines:
        words = line.split()
        if len(words) < 7 or words[0] != "ror15truth":
            continue
        step, who, counts, seen = int(words[1]), words[2], float(words[4]), float(words[6])
        if who in last and step - last[who][0] <= 2:
            number = last[who][1]
            if counts < found[number][0]:
                found[number] = (counts, seen, who.startswith("her"))
        else:
            number = len(found)
            found.append((counts, seen, who.startswith("her")))
        last[who] = (step, number)
    return found


def play(what: str, name: str, old: bool) -> list[str]:
    env = {**os.environ, "ROR15_TRUTH": "1"}
    done = subprocess.run([sys.executable, str(GAME), "--game", name, "ask", *orders(what, old)], capture_output=True, text=True, env=env)
    if done.returncode != 0:
        raise SystemExit(done.stdout + done.stderr)
    lines = game.log_of(game.Game(name).known()).read_text(encoding="utf-8", errors="replace").splitlines()
    begin = max((i for i, line in enumerate(lines) if f"note begin {what}" in line), default=0)
    return lines[begin:]


def tell(what: str, lines: list[str], old: bool) -> bool:
    all_blows = blows(lines)
    hits = [(c, s) for c, s, hers in all_blows if c < 0 and hers == (what in WEAPONS)]
    wrong = [s for _, s in hits if s > APART]
    landed = sum(line.startswith("ror15strike") for line in lines)
    hurt = sum(line.startswith("ror15hurt") for line in lines)
    if old:
        print(f"{what:9} as in 2006: she landed {landed}, she was hit {hurt} times")
        return True
    middle = sorted(s for _, s in hits)[len(hits) // 2] if hits else 0.0
    print(f"{what:9} {len(hits):3} touched, models {middle:.0f} cm apart in the middle case, {len(wrong)} wrong; she landed {landed}, she was hit {hurt} times")
    return bool(hits) and len(wrong) * 10 <= len(hits)


def main(words: list[str]) -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("what", nargs="*", help="pipe, knife, ice-pick, hands, imp, pig, goat")
    parser.add_argument("--old", action="store_true", help="with the rules of 2006")
    args = parser.parse_args(words)
    known = (*WEAPONS, *ENEMIES)
    for word in args.what:
        if word not in known:
            parser.error(f"{word}: one of {', '.join(known)}")
    wanted = args.what or list(known)
    halves = [wanted[::2], wanted[1::2]]                        # two games at a time, each stays open for its half

    def half(number: int) -> list[tuple[str, list[str]]]:
        return [(what, play(what, f"hits{number}", args.old)) for what in halves[number]]

    with ThreadPoolExecutor(2) as pool:
        results = dict(pair for part in pool.map(half, range(2)) for pair in part)
    for number in range(2):
        subprocess.run([sys.executable, str(GAME), "--game", f"hits{number}", "stop"], capture_output=True)
    good = [tell(what, results[what], args.old) for what in wanted]
    return 0 if all(good) else 1


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
