#!/usr/bin/env python3
"""One move of hers in numbers, joint by joint: how soon she answers, how smooth it is, whether her feet slide, how far and how high.
In a hidden game, about two seconds for each move.

  python3 tools/joints.py                                 all moves as they are now
  python3 tools/joints.py step leap                       only these (names: python3 tools/joints.py list)
  python3 tools/joints.py step --beside "own_moves = 0"   the same with another setting under each line
  python3 tools/joints.py step --view shoulder            in another view (behind, shoulder, eyes, original)
  python3 tools/joints.py leap --steps                    every step of it: hips, feet, what stands

  answer   steps from the button to the first thing one can see (1 cm or 2 degrees)
  jump     the greatest jerk of a joint between two pictures, cm: how much more it moves than in the steps before and after
  slide    how far the toes of a standing foot slide while it stands, cm
  wide     the furthest her two ankles get from each other, cm, seen from above. Standing with the weapon up: about 30
  still    the most steps in a row in which she goes less than 0.6 cm, after she has begun to go
  far      how far she gets, cm.  high: the lower foot over the floor.  low: how far her hips go down.  air: steps without a foot on the floor
"""
from __future__ import annotations

import argparse
import math
import re
from pathlib import Path
import sys

import game

UP, RUN = ["hold R1", "wait 0.8"], ["hold LSUP", "wait 1"]
FISTS = ["her holds bare hands", *UP]
MOVES = {           # what comes before, the button, how long to look at it
    "walk": ([], "hold toward 1600 1500 walk", 0.6), "run": ([], "hold LSUP", 0.6), "stop": (RUN, "let go", 0.6), "turn": (RUN, "hold LSDOWN", 0.7), "sprint": (RUN, "hold L3+LSUP", 0.6),
    "walk-run": (["hold LSUP*0.6", "wait 1"], "hold LSUP", 0.8), "run-sprint": (RUN, "hold L3+LSUP", 0.8), "sprint-run": (["hold L3+LSUP", "wait 1"], "hold LSUP", 0.8), "run-walk": (RUN, "hold LSUP*0.6", 0.8),
    "walk-stop": (["hold LSUP*0.6", "wait 1"], "let go", 0.7), "sprint-stop": (["hold L3+LSUP", "wait 1"], "let go", 0.8), "walk-on": (["hold LSUP*0.6", "wait 1"], "hold LSUP*0.6", 1.2), "run-on": (RUN, "hold LSUP", 1.2),
    "sprint-on": (["hold L3+LSUP", "wait 1"], "hold L3+LSUP", 1.0), "corner": (RUN, "hold LSRIGHT", 0.9), "walk-corner": (["hold LSUP*0.6", "wait 1"], "hold LSRIGHT*0.6", 1.0), "walk-turn": (["hold LSUP*0.6", "wait 1"], "hold LSDOWN*0.6", 1.2),
    "run-tap": (RUN, "press R2+LSUP 2;hold LSUP", 0.9), "stand-tap": ([], "press L3 2", 0.9),
    "stand-turn": ([], "hold LSDOWN*0.6", 1.2), "stand-side": ([], "hold LSRIGHT", 0.9),
    "weapon-up": ([], "hold R1", 0.6), "weapon-down": (UP, "let go", 0.6), "blow": (UP, "press R1+CROSS 2", 1.0), "blow-run": (RUN, "hold R1+CROSS", 1.0),
    "blow-2": ([*UP, "press R1+CROSS 2", "wait 0.35"], "press R1+CROSS 2", 0.9), "block": (UP, "hold R1+CIRCLE", 0.6), "push": ([*UP, "hold R1+CIRCLE", "wait 0.6"], "press R1+CIRCLE+CROSS 2", 0.8),
    "step": ([], "press L1+LSLEFT 1", 0.8), "step-right": ([], "press L1+LSRIGHT 1", 0.8), "step-back": ([], "press L1+LSDOWN 1", 0.8), "step-on": ([], "press L1+LSLEFT 1;hold LSLEFT", 0.8),
    "step-run": (RUN, "press L1+LSLEFT 1;hold LSLEFT", 0.8), "step-up": (UP, "press R1+L1+LSLEFT 1;hold R1", 0.8), "step-up-right": (UP, "press R1+L1+LSRIGHT 1;hold R1", 0.8),
    "step-up-back": (UP, "press R1+L1+LSDOWN 1;hold R1", 0.8), "step-blow": ([*UP, "press R1+CROSS 2", "wait 0.5"], "press R1+L1+LSLEFT 1;hold R1", 0.8),
    "back": (UP, "press R1+L1 1;hold R1", 0.8), "back-fists": (FISTS, "press R1+L1 1;hold R1", 0.8), "back-cut": ([*UP, "hold R1+CROSS", "wait 0.5"], "press R1+L1 1;hold R1", 1.0),
    "back-walk": (UP, "press R1+L1+LSDOWN 1;hold R1+LSDOWN", 0.9), "back-blow": (UP, "press R1+L1 1;hold R1;wait 0.27;press R1+CROSS 2;hold R1", 1.1), "step-back-on": ([], "press L1+LSDOWN 1;hold LSDOWN", 1.0),
    "guard-on": (UP, "hold R1+LSUP", 1.4), "guard-back": (UP, "hold R1+LSDOWN", 1.4), "guard-left": (UP, "hold R1+LSLEFT", 1.4), "guard-right": (UP, "hold R1+LSRIGHT", 1.4),
    "guard-stop": ([*UP, "hold R1+LSLEFT", "wait 0.8"], "let go;hold R1", 0.8),
    "guard-swap": ([*UP, "hold R1+LSLEFT", "wait 0.8"], "hold R1+LSRIGHT", 1.0), "guard-corner": ([*UP, "hold R1+LSLEFT", "wait 0.8"], "hold R1+LSUP", 1.0), "guard-pull": ([*UP, "hold R1+LSUP", "wait 0.8"], "hold R1+LSDOWN", 1.0),
    "step-up-on": (UP, "press R1+L1+LSLEFT 1;hold R1+LSLEFT", 1.0), "step-up-other": (UP, "press R1+L1+LSLEFT 1;hold R1+LSRIGHT", 1.0), "step-up-up": (UP, "press R1+L1+LSLEFT 1;hold R1+LSUP", 1.0),
    "jump": (RUN, "press L1+LSUP 1;hold LSUP", 0.9), "jump-stop": (RUN, "press L1+LSUP 1;let go", 1.2), "hop": ([], "press L1 1", 1.2), "leap": (["hold L3+LSUP", "wait 1"], "press L1+L3+LSUP 1;hold LSUP", 1.5),
    "leap-stand": ([], "press L1+L3+LSUP 1;hold LSUP", 1.5), "leap-stop": ([], "press L1+L3+LSUP 1;let go", 1.6), "leap-up": (UP, "press R1+L1+L3+LSLEFT 1;hold R1", 1.6), "dive": (["hold L3+LSUP", "wait 1"], "press L3+LSUP+TRIANGLE 2", 1.5),
}
CROSS, SQUARE = "press R1+CROSS 2;hold R1", "press R1+SQUARE 2;hold R1"
for look, place in {"JAB": 0, "SLAP": 0, "POKE": 0, "OTHER": 1, "BACKHAND": 1, "ELBOWS": 1, "BOTH": 1, "SWING": 2, "HAMMER": 2, "KNEES": 2}.items():      # src/ror15/brawl.def
    MOVES["fist-" + look.lower()] = ([*FISTS, "her strikes " + look, *[CROSS.split(";")[0], "hold R1", "wait 0.5"] * place], CROSS, 1.1)
MOVES["fist-row"] = (FISTS, f"her strikes anything;{CROSS};wait 0.5;{CROSS};wait 0.5;{CROSS}", 1.1)               # three as quickly as somebody presses
MOVES["fist-kick"] = (FISTS, f"her strikes BELLY;{SQUARE}", 1.0)
MOVES["fist-shin"] = (FISTS, f"her strikes SHIN;{SQUARE}", 1.0)
MOVES["fist-row-kick"] = (FISTS, f"her strikes anything;{CROSS};wait 0.5;{CROSS};wait 0.5;{SQUARE}", 1.1)
MOVES["fist-on"] = (FISTS, "her strikes SWING;press R1+CROSS 2;hold R1+LSUP", 1.4)                                      # she walks on after it
MOVES["fist-push"] = ([*FISTS, "enemy 1 goat at 375 1500", "enemy life 60000"], "press R1+CROSS 2;hold R1;wait 0.1;press R1+TRIANGLE 2;hold R1", 1.3)
MOVES["fist-aside"] = (FISTS, "press R1+L1+LSLEFT 1;hold R1;wait 0.3;press R1+CROSS 2;hold R1", 1.3)
MOVES["fist-run"] = (["her holds bare hands", "hold L3+LSUP", "wait 1"], "press R1+L3+LSUP+SQUARE 2;hold R1", 1.2)
NAMES = "right shoulder,right elbow,right hand,left shoulder,left elbow,left hand,right hip,right knee,right foot,left hip,left knee,left foot,neck,head".split(",")


class Step:
    def __init__(self, line: str) -> None:
        v = [float(f) for f in line.split()[1:]]
        self.number, self.state, self.x, self.z, self.way = int(v[0]), int(v[1]), v[2], v[3], v[4]
        s, c = math.sin(self.way), math.cos(self.way)
        spots = [v[5 + 3 * k:8 + 3 * k] for k in range(14)] + [v[48 + 4 * k:51 + 4 * k] for k in range(2)]
        up = v[47]
        self.at = [(p[0] * c + p[2] * s + self.x, up - p[1], -p[0] * s + p[2] * c + self.z) for p in spots]         # in the room, height over the floor
        self.lower = (v[51], v[55])             # the ground under each foot, against the ground under her
        self.hips = tuple((a + b) / 2 for a, b in zip(self.at[6], self.at[9]))
        self.pose = [(p[0] - self.hips[0], p[1], p[2] - self.hips[2]) for p in self.at[:14]]


def said_since(one: "game.Game", log: Path, size: int) -> list[str]:
    """What the game wrote since then. While somebody plays, a test waits for its turn, and the game that was open may be another one by then."""
    now = game.log_of(one.known() or {"folder": str(log.parent)})
    with now.open("rb") as f:
        f.seek(size if now == log else 0)
        return f.read().decode("utf-8", "replace").splitlines()


def play(names: list[str], view: str, settings: list[str], name: str) -> dict[str, tuple[list[Step], list[Step], list[Step]]]:
    """Every move twice: with the button and without it, to see what she would have done anyway."""
    one = game.Game(name)
    found = {}
    for kind in names:
        before, button, seconds = MOVES[kind]
        log = game.log_of(one.open())
        size = log.stat().st_size
        lines = []
        for without in (False, True):
            lines += ["let go", "room 1 168", "set stealth = 0", f"set view = {view}", *(f"set {s}" for s in settings), "her unhurt on", "her at 300 1500 facing 1600 1500", "her holds iron pipe", "wait 1",
                      "note BEFORE", *before, "note NOW", *([] if without else button.split(";")), f"wait {seconds if not without else 0.4}", "note END"]
        if not game.play(one, kind, lines, True, False):
            raise SystemExit(f"{kind}: an order didn't work")
        parts: list[list[Step]] = []
        for line in said_since(one, log, size):
            if re.match(r"ror15ask \d+ note (BEFORE|NOW)", line):
                parts.append([])
            elif re.match(r"ror15ask \d+ note END", line):
                parts.append([])
            elif parts and line.startswith("ror15limbs ") and len(line.split()) == 57:
                parts[-1].append(Step(line))
        found[kind] = (parts[0][-6:], parts[1], parts[4])
    return found


def differs(a: Step, b: Step) -> bool:
    turn = abs(math.degrees(math.remainder(a.way - b.way, 2 * math.pi)))
    return max(math.dist(p, q) for p, q in zip(a.pose, b.pose)) > 1.0 or math.hypot(a.x - b.x, a.z - b.z) > 1.0 or turn > 2


def stands(one: Step, side: int) -> bool:
    return one.at[14 + side][1] + one.lower[side] < 4.0 and one.at[8 if side == 0 else 11][1] + one.lower[side] < 24.0


def measure(before: list[Step], now: list[Step], else_: list[Step]) -> dict[str, str]:
    answer = next((i + 1 for i, (a, b) in enumerate(zip(now, else_)) if differs(a, b)), None)
    every = before + now
    moved = [[math.dist(p, q) for p, q in zip(a.pose, b.pose)] for a, b in zip(every, every[1:])]
    jerk = max(((moved[k][j] - max(moved[k - 1][j], moved[k + 1][j])) / 2, NAMES[j], k + 2 - len(before)) for k in range(1, len(moved) - 1) for j in range(14))
    slide = (0.0, "-", 0)
    for side in (0, 1):
        path = 0.0
        for i, (a, b) in enumerate(zip(every, every[1:])):
            path = path + math.hypot(a.at[14 + side][0] - b.at[14 + side][0], a.at[14 + side][2] - b.at[14 + side][2]) if stands(a, side) and stands(b, side) else 0.0
            if path > slide[0]:
                slide = (path, "right" if side == 0 else "left", i + 2 - len(before))
    lower = [min(min(s.at[14 + k][1], s.at[8 + 3 * k][1] - 5) + s.lower[k] for k in (0, 1)) for s in now]
    rest = lower[-1] if lower else 0.0
    wide = max(math.hypot(s.at[8][0] - s.at[11][0], s.at[8][2] - s.at[11][2]) for s in now)
    gone = [math.hypot(b.x - a.x, b.z - a.z) for a, b in zip([*(before[-1:] or now[:1]), *now], now)]
    began, still, longest = next((i for i, d in enumerate(gone) if d > 0.6), len(gone)), 0, 0
    for d in gone[began:]:
        still = still + 1 if d < 0.6 else 0
        longest = max(longest, still)
    return {"wide": f"{wide:.0f}", "still": str(longest), "answer": str(answer or "-"), "jump": f"{jerk[0]:.1f} {jerk[1]} @{jerk[2]}", "slide": f"{slide[0]:.1f} {slide[1]} @{slide[2]}", "far": f"{math.dist((now[0].x, now[0].z), (now[-1].x, now[-1].z)):.0f}",
            "high": f"{max(lower) - min(rest, 2.0):.0f}", "low": f"{every[0].hips[1] - min(s.hips[1] for s in now):.0f}", "air": str(sum(not stands(s, 0) and not stands(s, 1) for s in now))}


def main() -> int:
    ask = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ask.add_argument("moves", nargs="*", help="none: all")
    ask.add_argument("--view", default="behind")
    ask.add_argument("--set", action="append", default=[], help='"own_moves = 0"')
    ask.add_argument("--beside", action="append", default=[], help="the same again with this setting")
    ask.add_argument("--steps", action="store_true", help="every step")
    ask.add_argument("--game", default="a")
    args = ask.parse_args()
    if args.moves == ["list"]:
        print("\n".join(f"  {n:14} {'; '.join([*b, '-> ' + p])}" for n, (b, p, _) in MOVES.items()))
        return 0
    names = args.moves or list(MOVES)
    if wrong := [n for n in names if n not in MOVES]:
        ask.error(f"{', '.join(wrong)}: not one of " + ", ".join(MOVES))
    ways = [("", args.set)] + ([(" beside", args.set + args.beside)] if args.beside else [])
    print(f"{'(' + args.view + ')':22}{'answer':>7}  {'jump, cm a picture':28}{'slide, cm':20}{'wide':>6}{'still':>6}{'far':>5}{'high':>6}{'low':>5}{'air':>5}")
    for name in names:
        for word, settings in ways:
            before, now, else_ = play([name], args.view, settings, args.game)[name]
            m = measure(before, now, else_)
            print(f"{name + word:22}{m['answer']:>7}  {m['jump']:28}{m['slide']:20}{m['wide']:>6}{m['still']:>6}{m['far']:>5}{m['high']:>6}{m['low']:>5}{m['air']:>5}")
            if args.steps:
                for i, s in enumerate(now):
                    feet = "   ".join(f"{w} {'stands' if stands(s, k) else 'air   '} toes {s.at[14 + k][1] + s.lower[k]:5.1f} ankle {s.at[8 + 3 * k][1] + s.lower[k]:5.1f}, ahead {(s.at[8 + 3 * k][0] - s.hips[0]) * math.sin(s.way) + (s.at[8 + 3 * k][2] - s.hips[2]) * math.cos(s.way):6.1f}" for k, w in enumerate(("right", "left")))
                    print(f"    {i + 1:3} state {s.state:2}  hips {s.hips[1]:5.1f} high, {math.hypot(s.x - now[0].x, s.z - now[0].z):5.0f} on, looks {math.degrees(s.way):4.0f}   {feet}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
