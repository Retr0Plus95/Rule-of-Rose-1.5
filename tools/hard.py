#!/usr/bin/env python3
"""How hard is a boss? He is fought by somebody who makes mistakes: a table of who wins, and with how much life left.

The test player sees only what a player sees and answers no sooner than somebody can. "errs 20" answers a fifth of the blows wrongly: too late,
too early, or by striking back. "blocks 25" holds a quarter of them off with the weapon instead of stepping away.

Usage:
    python3 tools/hard.py                               # Hoffman: 0 to 40 % mistakes, three fights each, two minutes
    python3 tools/hard.py --errs 10 25 --fights 5       # only these
    python3 tools/hard.py --weapon knife --blocks 0 --set "balance = 0"
    python3 tools/hard.py --cost --errs 20 35 --fights 12       # what the whole fight costs her: the best measure for a change of numbers
    python3 tools/hard.py --life 2200 --food 33 10      # as somebody comes to him who has played up to there
    While it runs, nothing else may ask the hidden game "a" (tools/enemy.py uses it too): it would take the room away under the fight.
    python3 tools/hard.py statue | hall | three | nine  # the crowds of chapters 2 and 3: the five at the statue, the eight in the hall ...

What to look for: without mistakes she always wins, around 20 it is close, from 40 on she loses. A change that moves that curve is one the player feels.
"""

from __future__ import annotations

import argparse
import re
import subprocess
import sys
import time
from pathlib import Path

HERE = Path(__file__).resolve().parent
TO_HIM = {      # the orders that bring her to him, up to his first step
    "hoffman": ["room 3 36 step 3022", "wait 1", "her at -208 109", "wait 0.3", "hold toward -283 -120 run", "until scene is 1 within 6", "let go", "wait 3", "hold START", "wait 5",
                "let go", "wait 1", "press CROSS", "until enemies is 1 within 20", "free", "wait 0.3"],
}

SECOND = [False]
PARTS: dict[int, int] = {}                 # what each part of a boss has cost her in all
HITS: dict[str, tuple[int, int]] = {}      # which of his blows: how often, and life in all
CROWDS = {      # the orders up to the moment they are there, and what she has in her hand by then if she only takes what lies openly on the way (a41: the fork)
    "statue": (["moment go start-03", "wait 1", "door to 64", "on skip", "touch a210", "on skip"], "a41"),
    "hall": (["room 3 3 step 3016", "wait 0.3", "her at 700 -560"], "a41"),
    "three": (["room 3 35 step 3018", "wait 0.5"], "a41"),
    "nine": (["room 3 16 step 3018", "wait 0.5"], "a41"),
}


def game(*orders: str) -> str:
    done = subprocess.run([sys.executable, HERE / "game.py", "--game", "a", *orders], capture_output=True, text=True, timeout=600)
    return done.stdout


def fight(boss: str, weapon: str, life: int, errs: int, blocks: int, seed: int, rules: list[str], food: list[int]) -> tuple[bool, int, int, float, int]:
    """Won, her life at the end, the part he got to, seconds, how often she was hit."""
    fresh()
    parts = [order for part in (2, 3, 4) for order in (f"until boss.part is {part} within 120", "facts her.life")]
    told = game("ask", *(again(boss, weapon, life, rules) if SECOND[0] else TO_HIM[boss]), *[f"set {rule}" for rule in rules], *([] if SECOND[0] else [f"her holds {weapon}"]), f"her life {life}", "enemy part 1", f"lead boss errs {errs} blocks {blocks} seed {seed} " + " ".join(f"food {f}" for f in food),
                *parts, "until enemies is 0 within 120", "facts her.life", "lead off", "let go")
    lines = Path(game("log").strip()).read_text(errors="replace").splitlines()
    began = max(i for i, line in enumerate(lines) if "ror15ask" in line and "lead boss" in line)
    part, first, last, hurt, won, died, move, blocked = 1, 0, 0, 0, False, False, "?", False
    for line in lines[began:]:
        if m := re.match(r"ror15boss (\d+)(?: part (\d))?", line):
            last = int(m[1])
            first = first or last
            part = max(part, int(m[2] or 0))
        hurt += line.startswith("ror15hurt")
        if m := re.search(r"part \d \S+ > (?:strikes|grabs) (.+?) from her", line):
            move = m[1]
        blocked = "get through" in line if "ror15debug" in line and "She loses" not in line else blocked
        if move != "?" and (m := re.search(r"She loses (\d+)", line)):
            what = move + (", blocked" if blocked else "")
            times, cost = HITS.get(what, (0, 0))
            HITS[what] = times + 1, cost + int(m[1])
            PARTS[part] = PARTS.get(part, 0) + int(m[1])
        won = won or line.startswith("ror15boss") and line.endswith("the last blow")
        if "after dying" in line and not won:
            died = True
            break
    left = int(re.findall(r"her\.life is (-?\d+)", told)[-1]) if won and not died else 0
    return won and not died, left, part, (last - first) / 30, hurt


def one(place: str, *how) -> tuple[bool, int, int, float, int]:
    """One fight. The game may be closed in between, when somebody plays and something is built: then once more."""
    for again in range(4):
        try:
            return (crowd if place in CROWDS else fight)(place, *how)
        except (IsADirectoryError, FileNotFoundError, ValueError, IndexError):
            if again == 3:
                raise
            time.sleep(20)
    raise AssertionError


def again(boss: str, weapon: str, life: int, rules: list[str]) -> list[str]:
    """She has died to him once already, and comes with what that left her."""
    return [TO_HIM[boss][0], f"her holds {weapon}", f"her life {life}", "wait 0.5", "reload", "wait 1", *[f"set {rule}" for rule in rules], *TO_HIM[boss][1:], "die", "wait 3", "free", "wait 0.5",
            "facts her.holds", *TO_HIM[boss][2:]]


def fresh() -> None:
    """The game ends when its log has 256 MB: a new one before that, between two fights."""
    log = Path(game("log").strip() or "nothing")
    if log.is_file() and log.stat().st_size > 150e6:
        game("stop")


def crowd(place: str, weapon: str, life: int, errs: int, blocks: int, seed: int, rules: list[str], food: list[int]) -> tuple[bool, int, int, float, int]:
    """Won, her life at the end, how many of them were left, seconds, how often she was hit."""
    fresh()
    told = game("ask", *CROWDS[place][0], *[f"set {rule}" for rule in rules], f"her holds {weapon}", f"her life {life}", "wait 0.2", "facts enemies",
                f"lead people errs {errs} blocks {blocks} seed {seed} " + " ".join(f"food {f}" for f in food), "until enemies is 0 within 400", "facts enemies", "facts her.life", "facts loads",
                "lead off", "let go")
    lines = Path(game("log").strip()).read_text(errors="replace").splitlines()
    began = max(i for i, line in enumerate(lines) if "ror15ask" in line and "lead people" in line)
    hurt = sum(line.startswith("ror15hurt") for line in lines[began:])
    died = any("after dying" in line for line in lines[began:])
    left = [int(n) for n in re.findall(r"enemies is (\d+)", told)]
    took = re.search(r"enemies is 0 within 400  -> after ([\d.]+)", told)
    life_ = re.findall(r"her\.life is (-?\d+)", told)
    return took is not None and not died, int(life_[-1]) if life_ and not died else 0, left[-1] if left else -1, float(took[1]) if took else 400.0, hurt


def main() -> None:
    sys.stdout.reconfigure(line_buffering=True)
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("boss", nargs="?", choices=[*sorted(TO_HIM), *CROWDS], default="hoffman")
    parser.add_argument("--errs", type=int, nargs="+", default=[0, 10, 20, 30, 40])
    parser.add_argument("--blocks", type=int, default=25)
    parser.add_argument("--fights", type=int, default=3)
    parser.add_argument("--weapon")
    parser.add_argument("--food", type=int, nargs="*", default=[], help="what she has to eat, in percent of a whole life")
    parser.add_argument("--life", type=int, default=3000)
    parser.add_argument("--set", action="append", default=[], metavar="RULE", help='a switch or number of the Feel page, as "balance = 0"')
    parser.add_argument("--cost", action="store_true", help="she can't die: what a whole fight costs her, and how often she would win with so much life. Far fewer fights tell more")
    parser.add_argument("--second", action="store_true", help="the second try: she has died to him once and comes with what that left her")
    args = parser.parse_args()
    SECOND[0] = args.second
    args.weapon = args.weapon or (CROWDS[args.boss][1] if args.boss in CROWDS else "iron pipe")
    print(f"{args.boss}, {args.weapon}, {args.life} life, {args.blocks} % blocked")
    if args.cost:
        for errs in args.errs:
            all_ = [one(args.boss, args.weapon, 20000, errs, args.blocks, seed, args.set, []) for seed in range(errs + 1, errs + 1 + args.fights)]
            costs = sorted(20000 - f[1] for f in all_ if f[0])
            middle = sum(costs) / max(len(costs), 1)
            print(f"{errs:>5} %   {len(costs)} of {len(all_)} to the end   costs {', '.join(map(str, costs))}   mean {middle:.0f}   {sum(f[3] for f in all_) / len(all_):.0f} s   would be won with "
                  + ", ".join(f"{pool} life: {sum(c < pool for c in costs)}" for pool in (1800, 2400, 3000, 4000, 5000)))
        print("by part: " + ", ".join(f"part {k} {v / max(len(args.errs) * args.fights, 1):.0f}" for k, v in sorted(PARTS.items())))
        told()
        return
    print("mistakes   won   life left                 seconds         hit    when she lost, " + ("so many of them stood" if args.boss in CROWDS else "it was in part"))
    for errs in args.errs:
        all_ = [one(args.boss, args.weapon, args.life, errs, args.blocks, seed, args.set, args.food) for seed in range(errs + 1, errs + 1 + args.fights)]
        won = [f for f in all_ if f[0]]
        print(f"{errs:>5} %   {len(won)} of {len(all_)}   {', '.join(str(f[1]) for f in won) or '-':<24}  {', '.join(f'{f[3]:.0f}' for f in all_):<14}  "
              f"{sum(f[4] for f in all_) / len(all_):>3.1f}    {', '.join(str(f[2]) for f in all_ if not f[0]) or '-'}", flush=True)
    told()


def told() -> None:
    if HITS:
        print("what hit her: " + "; ".join(f"{what} {times} times, {cost // times} each" for what, (times, cost) in sorted(HITS.items(), key=lambda h: -h[1][1])))


if __name__ == "__main__":
    main()
