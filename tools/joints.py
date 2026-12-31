#!/usr/bin/env python3
"""One move of hers in numbers, joint by joint: how soon she answers, how smooth it is, whether her feet slide, how far and how high.
In a hidden game, about two seconds for each move.

  python3 tools/joints.py                                 all moves as they are now
  python3 tools/joints.py step leap                       only these (names: python3 tools/joints.py list)
  python3 tools/joints.py step --beside "own_moves = 0"   the same with another setting under each line
  python3 tools/joints.py step --view shoulder            in another view (behind, shoulder, eyes, original)
  python3 tools/joints.py leap --steps                    every step of it: hips, feet, what stands
  python3 tools/joints.py turns --holds "bare hands"      all the ways she turns right round, with something else in her hands
  python3 tools/joints.py turns --moments 12              the button at so many moments of her step, 1/15 s apart: only the slip of each
  python3 tools/joints.py sprint-turn --later 2 --steps   the third of these moments, every step of it
  python3 tools/joints.py feet                            her feet everywhere she walks, sets off, turns and stops, with bare hands and with a weapon, in
                                                          three views, each at eight moments of her step: the worst slip and the worst jerk. Names after it: only these

  jerk   the greatest jerk of a knee or an ankle against her hips, cm, and in which step (only feet)

  answer   steps from the button to the first thing one can see (1 cm or 2 degrees)
  jump     the greatest jerk of a joint between two pictures, cm: how much more it moves than in the steps before and after
  slide    how far the toes of a standing foot slide while it stands, cm
  slip     the most of that in one single step, not counting the step in which it comes down and the one in which it goes
  wide     the furthest her two ankles get from each other, cm, seen from above. Standing with the weapon up: about 30
  still    the most steps in a row in which she goes less than 0.6 cm, after she has begun to go
  round    how far she turns, degrees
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
MOVES |= {          # right round: with the stick, with the turn button, with the weapon up
    "sprint-turn": (["hold L3+LSUP", "wait 1"], "hold L3+LSDOWN", 1.0), "walk-tap": (["hold LSUP*0.6", "wait 1"], "press R2+LSUP*0.6 2;hold LSUP*0.6", 1.2),
    "sprint-tap": (["hold L3+LSUP", "wait 1"], "press R2+L3+LSUP 2;hold L3+LSUP", 1.0), "run-tap-stop": (RUN, "press R2 2;let go", 1.0),
    "guard-tap": (UP, "press R1+R2 1;hold R1", 1.0), "guard-tap-on": ([*UP, "hold R1+LSUP", "wait 0.8"], "press R1+R2+LSUP 1;hold R1+LSUP", 1.0), "guard-tap-stop": ([*UP, "hold R1+LSUP", "wait 0.8"], "press R1+R2 1;hold R1", 1.0),
}
def curve(keys: str, degrees: float, seconds: float) -> str:
    """The stick ahead and the view turning all the time, as somebody goes round a corner with the mouse."""
    return ";".join([f"hold {keys}", *[f"look {degrees}", "wait 0.034"] * round(seconds * 30)])


for name, keys in {"walk": "LSUP*0.6", "run": "LSUP", "sprint": "L3+LSUP", "guard": "R1+LSUP", "guard-slow": "R1+LSUP*0.45", "guard-back": "R1+LSDOWN"}.items():
    armed = name.startswith("guard")
    MOVES[name + "-curve"] = ([*UP * armed, f"hold {keys}", "wait 0.6"], curve(keys, 5, 1.6), 0.1)
    MOVES[name + "-sharp"] = ([*UP * armed, f"hold {keys}", "wait 0.6"], curve(keys, 11, 0.8), 0.6)
for name, keys in {"guard-on": "R1+LSUP", "guard-slow": "R1+LSUP*0.45", "guard-back": "R1+LSDOWN", "guard-right": "R1+LSRIGHT", "guard-slant": "R1+LSUP+LSLEFT"}.items():
    MOVES[name + "-stop"] = ([*UP, f"hold {keys}", "wait 0.8"], "let go;hold R1", 0.8)
    MOVES.setdefault(name, (UP, f"hold {keys}", 1.4))
MOVES |= {          # the weapon raised and let go on the way; a few short steps
    "walk-side": (["hold LSRIGHT*0.6", "wait 0.8"], "hold LSRIGHT*0.6", 1.2), "run-side": (["hold LSRIGHT", "wait 0.8"], "hold LSRIGHT", 1.2), "side-stop": (["hold LSRIGHT", "wait 0.8"], "let go", 0.8),
    "raise-walk": (["hold LSUP*0.6", "wait 1"], "hold R1+LSUP*0.6", 1.2), "raise-run": (RUN, "hold R1+LSUP", 1.2), "raise-stop": (RUN, "hold R1", 0.9),
    "lower-walk": ([*UP, "hold R1+LSUP", "wait 0.8"], "hold LSUP", 1.2), "lower-stop": ([*UP, "hold R1+LSUP", "wait 0.8"], "let go", 0.9),
    "guard-short": (UP, "hold R1+LSUP;wait 0.2;hold R1", 0.8), "run-short": ([], "hold LSUP;wait 0.2;let go", 0.8), "guard-again": ([*UP, "hold R1+LSUP", "wait 0.8", "hold R1", "wait 0.13"], "hold R1+LSUP", 0.9),
}
TURNS = ["stand-turn", "stand-tap", "walk-turn", "walk-tap", "turn", "run-tap", "run-tap-stop", "sprint-turn", "sprint-tap", "guard-tap", "guard-tap-on", "guard-tap-stop", "guard-pull"]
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


def play(names: list[str], view: str, settings: list[str], name: str, holds: str = "iron pipe", later: float = 0.0) -> dict[str, tuple[list[Step], list[Step], list[Step]]]:
    """Every move twice: with the button and without it, to see what she would have done anyway."""
    one = game.Game(name)
    found = {}
    for kind in names:
        before, button, seconds = MOVES[kind]
        log = game.log_of(one.open())
        size = log.stat().st_size
        lines = []
        for without in (False, True):
            lines += ["let go", "room 1 168", "set stealth = 0", f"set view = {view}", *(f"set {s}" for s in settings), "her unhurt on", "her at 300 1500 facing 1600 1500", f"her holds {holds}", "wait 1",
                      "note BEFORE", *before, *([f"wait {later}"] if later else []), "note NOW", *([] if without else button.split(";")), f"wait {seconds if not without else 0.4}", "note END"]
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


def moments(name: str, count: int, view: str, settings: list[str], game_: str, holds: str) -> list[float]:
    """The slip of one move, begun at each of these moments of her step."""
    one = game.Game(game_)
    before, button, seconds = MOVES[name]
    lines = ["fast on"]
    for k in range(count):
        lines += ["let go", "room 1 168", "set stealth = 0", f"set view = {view}", *(f"set {s}" for s in settings), "her unhurt on", "her at 300 1500 facing 1600 1500", f"her holds {holds}", "wait 1",
                  *before, f"wait {k / 15:.3f}", "mark", *button.split(";"), f"wait {seconds + 0.3}", "expect her.slips >= 0"]
    with game.gently.alone(name):       # the place first, then the game: one that waits in the line with nobody asking it closes
        one.open()
        answers = list(one.ask(lines))
    if wrong := [line for line, good, _, _ in answers if not good]:
        raise SystemExit(f"{name}: {wrong[0]}: the order didn't work")
    return [float(words.rsplit(" ", 1)[1]) for line, _, words, _ in answers if line.startswith("expect her.slips")]


WALKS = ["walk", "run", "sprint", "walk-on", "run-on", "sprint-on", "walk-run", "run-sprint", "run-walk", "walk-stop", "stop", "sprint-stop", "run-short", "corner", "walk-corner", "walk-curve", "run-curve", "sprint-curve", "walk-sharp", "run-sharp"]
TURNS_BARE = ["stand-turn", "walk-turn", "walk-tap", "turn", "run-tap", "run-tap-stop", "sprint-turn", "sprint-tap"]
GUARDS = ["guard-on", "guard-back", "guard-left", "guard-right", "guard-slow", "guard-slant", "guard-on-stop", "guard-back-stop", "guard-stop", "guard-right-stop", "guard-slow-stop", "guard-slant-stop", "guard-short", "guard-again",
          "guard-swap", "guard-corner", "guard-pull", "guard-curve", "guard-sharp", "guard-slow-curve", "guard-back-curve", "guard-tap", "guard-tap-on", "guard-tap-stop", "raise-walk", "raise-run", "raise-stop", "lower-walk", "lower-stop", "weapon-up", "weapon-down"]
SIDES = ["walk-side", "run-side", "side-stop"]
KEEPS = ["guard-left", "guard-right", "guard-back", "guard-stop", "guard-right-stop", "guard-swap", "guard-corner", "guard-slant", "guard-slant-stop"]
# what she holds, the view, other settings, and the moves
SOME = ["walk-stop", "stop", "walk-on", "run-on"]
FEET = [("bare hands", "behind", [], WALKS + TURNS_BARE), ("iron pipe", "behind", [], SOME + GUARDS), ("iron pipe", "behind", ["armed_turns = 0"], KEEPS), ("bare hands", "behind", [], ["guard-on", "guard-stop", "guard-tap", "raise-run", "lower-stop"]),
        ("iron pipe", "original", [], SOME + GUARDS), ("iron pipe", "eyes", [], SOME + SIDES + GUARDS), ("bare hands", "eyes", [], ["stop", "run-on", *SIDES])]


def every_foot(only: list[str], count: int, settings: list[str], game_: str, over: float, part: str) -> None:
    """Every case at so many moments of her step: the worst slip and the worst jerk of each, and how far she got."""
    one = game.Game(game_)
    print(f"{'':32}{'slip, cm':>9}{'over 1':>8}   {'where':44}{'jerk':>7}  at{'far':>8}")
    which, of = (int(n) for n in part.split("/"))
    cases = [(*row[:3], name) for row in FEET for name in row[3] if not only or name in only]
    for holds, view, more, name in cases[which - 1::of]:
        if True:
            before, button, seconds = MOVES[name]
            lines = ["fast on"]
            for k in range(count):
                lines += ["let go", "room 1 168", "set stealth = 0", f"set view = {view}", *(f"set {s}" for s in [*more, *settings]), "her unhurt on", "her at 300 1500 facing 1600 1500", f"her holds {holds}", "wait 0.6",
                          *before, f"wait {k / 15:.3f}", "mark", *button.split(";"), f"wait {seconds + 0.2:.2f}", *[f"expect her.{fact} is x" for fact in ("slips", "slipped", "jerk", "jerked", "moved")]]
            with game.gently.alone(name):
                one.open()
                answers = list(one.ask(lines))
            if wrong := [line for line, good, _, _ in answers if not good and not line.startswith("expect her.")]:
                raise SystemExit(f"{name}: {wrong[0]}: the order didn't work")
            said = [words.split("is ", 1)[1] if "is " in words else words for line, _, words, _ in answers if line.startswith("expect her.")]
            tries = [(float(said[i]), said[i + 1], float(said[i + 2]), said[i + 3], float(said[i + 4])) for i in range(0, len(said), 5)]
            slip, jerk = max(tries), max(tries, key=lambda t: t[2])
            if slip[0] >= over or jerk[2] >= 9.0 or not over:
                print(f"{holds.split()[0] + ', ' + view + (', kept' if more else ''):21}{name:17}{slip[0]:5.1f}{sum(t[0] >= 1.0 for t in tries):4}/{count}   {f'{tries.index(slip)}: {slip[1]}':44}{jerk[2]:7.1f}  {jerk[3]:4}{sum(t[4] for t in tries) / count:6.0f}", flush=True)


def differs(a: Step, b: Step) -> bool:
    turn = abs(math.degrees(math.remainder(a.way - b.way, 2 * math.pi)))
    return max(math.dist(p, q) for p, q in zip(a.pose, b.pose)) > 1.0 or math.hypot(a.x - b.x, a.z - b.z) > 1.0 or turn > 2


def stands(one: Step, side: int) -> bool:
    return one.at[14 + side][1] + one.lower[side] < 4.0 and one.at[8 if side == 0 else 11][1] + one.lower[side] < 24.0


def went(a: Step, b: Step, side: int) -> float:
    """How far the toes of this foot went between two steps, over the floor."""
    return math.hypot(a.at[14 + side][0] - b.at[14 + side][0], a.at[14 + side][2] - b.at[14 + side][2])


def measure(before: list[Step], now: list[Step], else_: list[Step]) -> dict[str, str]:
    answer = next((i + 1 for i, (a, b) in enumerate(zip(now, else_)) if differs(a, b)), None)
    every = before + now
    moved = [[math.dist(p, q) for p, q in zip(a.pose, b.pose)] for a, b in zip(every, every[1:])]
    jerk = max(((moved[k][j] - max(moved[k - 1][j], moved[k + 1][j])) / 2, NAMES[j], k + 2 - len(before)) for k in range(1, len(moved) - 1) for j in range(14))
    slide = slip = (0.0, "-", 0)
    for side in (0, 1):
        path = 0.0
        for i, (a, b) in enumerate(zip(every, every[1:])):
            one = went(a, b, side) if stands(a, side) and stands(b, side) else 0.0
            path = path + one if one > 0.0 else 0.0
            if 0 < i < len(every) - 2 and all(stands(s, side) for s in every[i - 1:i + 3]):
                slip = max(slip, (one, "right" if side == 0 else "left", i + 2 - len(before)))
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
    return {"wide": f"{wide:.0f}", "still": str(longest), "answer": str(answer or "-"), "jump": f"{jerk[0]:.1f} {jerk[1]} @{jerk[2]}", "slide": f"{slide[0]:.1f} {slide[1]} @{slide[2]}", "slip": f"{slip[0]:.1f} {slip[1]} @{slip[2]}",
            "round": f"{math.degrees(sum(math.remainder(b.way - a.way, 2 * math.pi) for a, b in zip([*(before[-1:] or now[:1]), *now], now))):.0f}", "far": f"{math.dist((now[0].x, now[0].z), (now[-1].x, now[-1].z)):.0f}",
            "high": f"{max(lower) - min(rest, 2.0):.0f}", "low": f"{every[0].hips[1] - min(s.hips[1] for s in now):.0f}", "air": str(sum(not stands(s, 0) and not stands(s, 1) for s in now))}


def main() -> int:
    ask = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ask.add_argument("moves", nargs="*", help="none: all")
    ask.add_argument("--view", default="behind")
    ask.add_argument("--holds", default="iron pipe")
    ask.add_argument("--set", action="append", default=[], help='"own_moves = 0"')
    ask.add_argument("--beside", action="append", default=[], help="the same again with this setting")
    ask.add_argument("--steps", action="store_true", help="every step")
    ask.add_argument("--moments", type=int, default=0, help="the button at so many moments of her step")
    ask.add_argument("--later", type=int, default=0, help="the button that many moments later (as --moments counts them, the first is 0)")
    ask.add_argument("--over", type=float, default=0.0, help="with feet: only what slips more than this")
    ask.add_argument("--part", default="1/1", help="with feet: 1/2 is every second case, 2/2 the others, in a --game of its own beside it")
    ask.add_argument("--game", default="a")
    args = ask.parse_args()
    if args.moves == ["list"]:
        print("\n".join(f"  {n:14} {'; '.join([*b, '-> ' + p])}" for n, (b, p, _) in MOVES.items()))
        return 0
    if args.moves[:1] == ["feet"]:
        every_foot(args.moves[1:], args.moments or 8, args.set, args.game, args.over, args.part)
        return 0
    names = [n for m in args.moves for n in (TURNS if m == "turns" else [m])] or list(MOVES)
    if wrong := [n for n in names if n not in MOVES]:
        ask.error(f"{', '.join(wrong)}: not one of " + ", ".join(MOVES))
    if args.moments:
        for name in names:
            slips = moments(name, args.moments, args.view, args.set, args.game, args.holds)
            print(f"{name:16} worst {max(slips):4.1f}   " + " ".join(f"{s:4.1f}" for s in slips), flush=True)
        return 0
    ways = [("", args.set)] + ([(" beside", args.set + args.beside)] if args.beside else [])
    print(f"{'(' + args.view + ')':22}{'answer':>7}  {'jump, cm a picture':28}{'slide, cm':20}{'slip, cm':18}{'round':>6}{'wide':>6}{'still':>6}{'far':>5}{'high':>6}{'low':>5}{'air':>5}")
    for name in names:
        for word, settings in ways:
            before, now, else_ = play([name], args.view, settings, args.game, args.holds, args.later / 15)[name]
            m = measure(before, now, else_)
            print(f"{name + word:22}{m['answer']:>7}  {m['jump']:28}{m['slide']:20}{m['slip']:18}{m['round']:>6}{m['wide']:>6}{m['still']:>6}{m['far']:>5}{m['high']:>6}{m['low']:>5}{m['air']:>5}")
            if args.steps:
                for i, (was, s) in enumerate(zip([*(before[-1:] or now[:1]), *now], now)):
                    feet = "   ".join(f"{w} {'stands' if stands(s, k) else 'air   '} {went(was, s, k):4.1f} on, toes {s.at[14 + k][1] + s.lower[k]:5.1f} ankle {s.at[8 + 3 * k][1] + s.lower[k]:5.1f}, ahead {(s.at[8 + 3 * k][0] - s.hips[0]) * math.sin(s.way) + (s.at[8 + 3 * k][2] - s.hips[2]) * math.cos(s.way):6.1f}" for k, w in enumerate(("right", "left")))
                    print(f"    {i + 1:3} state {s.state:2}  hips {s.hips[1]:5.1f} high, {math.hypot(s.x - now[0].x, s.z - now[0].z):5.0f} on, looks {math.degrees(s.way):4.0f}   {feet}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
