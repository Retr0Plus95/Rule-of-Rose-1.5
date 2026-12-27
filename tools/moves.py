#!/usr/bin/env python3
"""How she moves, in numbers: starting, stopping, turning, dodging, leaping, breath. In the running game, a few seconds.

  python3 tools/moves.py                          as 1.5 is now
  python3 tools/moves.py "turn_speed = 1" ...      the same with other settings, side by side with now
  python3 tools/moves.py --2006                   as in 2006, side by side with now
  python3 tools/moves.py --steps "ORDER" "ORDER"  these orders of a test, and then every step of it in a line: what she does, how fast she goes,
                                                  and how far she faces beside her way (180: she goes backwards)
"""
import math
import sys

import game

ROOM = "1 168"
AT, AHEAD, BACK, SIDE = "-400 1400", "1600 1400", "-2000 1400", "-100 3000"        # the longest way in the open


def play(name: str, lines: list[str], settings: list[str]) -> list[dict[str, str]]:
    """Every step of it, with all facts as they were then."""
    one = game.Game("a")
    log = game.log_of(one.open())
    before = log.stat().st_size
    start = [f"room {ROOM}", "set view = original", *(f"set {s}" for s in settings), f"her at {AT} facing {AHEAD}", "wait 0.3", "trace on"]
    if not game.play(one, name, [*start, *lines, "trace off"], True, False):
        raise SystemExit(f"{name}: an order didn't work")
    with log.open("rb") as f:
        f.seek(before)
        steps = game.steps_of(f.read().decode("utf-8", "replace"))
    now: dict[str, str] = {}
    out = []
    for step in range(min(steps), max(steps) + 1):
        now.update(steps.get(step, {}))
        out.append(dict(now))
    return out


def paces(steps: list[dict[str, str]]) -> list[float]:
    """Centimetres in each step."""
    return [float(s.get("her.pace", 0)) for s in steps]


def even(pace: list[float]) -> list[float]:
    """Without the ups and downs within one stride, about ten steps."""
    return [sum(pace[max(n - 5, 0):n + 5]) / len(pace[max(n - 5, 0):n + 5]) for n in range(len(pace))]


def seconds(steps: int | None) -> str:
    return "never" if steps is None else f"{steps / 30:.2f} s"


def first(values: list, is_it) -> int | None:
    return next((n for n, v in enumerate(values) if is_it(v)), None)


def measure(settings: list[str]) -> dict[str, str]:
    out = {}
    run = play("start and stop", [f"hold toward {AHEAD} run", "wait 1.5", "mark", "let go", "wait 1"], settings)
    pace = paces(run)
    full = sum(pace[24:44]) / 20
    out["run"] = f"{full * 30:.0f} cm/s"
    out["start: first step after"] = seconds(first(pace, lambda p: p > 1))
    out["start: nine tenths of her pace after"] = seconds(first(pace, lambda p: p > full * 0.9))
    out["start: largest jump in pace"] = f"{max(b - a for a, b in zip(pace, pace[1:])) * 30:.0f} cm/s in one step"
    out["stop: still moves for"] = seconds(first(pace[45:], lambda p: p < 0.5))
    out["stop: way"] = f"{sum(pace[45:]):.0f} cm"
    for name, to in (("turn right around, running", BACK), ("quarter turn, running", SIDE)):
        steps = play(name, [f"hold toward {AHEAD} run", "wait 1", f"hold toward {to} run", "wait 1.6"], settings)
        pace = even(paces(steps))
        out[f"{name}: slowest"] = f"{min(pace[30:60]) * 30:.0f} cm/s"
        slow = [n for n, p in enumerate(pace[30:]) if p < full * 0.9]
        out[f"{name}: full pace again after"] = seconds(slow[-1] + 1 if slow and slow[-1] < 46 else 0 if not slow else None)
    steps = play("sprint", [f"hold toward {AHEAD} sprint", "wait 0.8"], settings)
    out["sprint"] = f"{max(even(paces(steps))) * 30:.0f} cm/s"
    return out


def each(orders: list[str]) -> int:
    """These orders, step by step."""
    one = game.Game("a")
    log = game.log_of(one.open())
    before = log.stat().st_size
    good = game.play(one, "these orders", [*orders, "trace off"], True, False)
    with log.open("rb") as f:
        f.seek(before)
        steps = game.steps_of(f.read().decode("utf-8", "replace"))
    now: dict[str, str] = {}
    last = None
    print("step state act   cm/s  faces  beside her way")
    for step in range(min(steps, default=0), max(steps, default=-1) + 1):
        now.update(steps.get(step, {}))
        at = tuple(float(now.get(name, 0)) for name in ("her.x", "her.z"))
        gone = (at[0] - last[0], at[1] - last[1]) if last else (0.0, 0.0)
        pace, faces, last = float(now.get("her.pace", 0)) * 30, float(now.get("her.faces", 0)), at
        way = f"{abs(math.remainder(math.degrees(math.atan2(*gone)) - faces, 360)):4.0f}" if pace > 15 else "   -"
        print(f"{step:4d} {now.get('her.state', '?'):>5s} {now.get('her.act', ''):5s} {pace:4.0f}  {faces:5.0f}  {way}")
    return 0 if good else 1


def main() -> int:
    if sys.argv[1:2] == ["--steps"]:
        return each(sys.argv[2:])
    old = ["run_speed = 1", "run_from = 0.97", "turn_speed = 1", "turn_lean = 0", "turn_animation = 1", "pace_eases = 0", "effort_only = 0"]
    tries = [[]] + ([old if "--2006" in sys.argv else sys.argv[1:]] if len(sys.argv) > 1 else [])
    found = [measure(t) for t in tries]
    print()
    for name in found[0]:
        print(f"{name:45}" + "".join(f"{one.get(name, ''):>28}" for one in found))
    return 0


if __name__ == "__main__":
    sys.exit(main())
