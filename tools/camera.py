#!/usr/bin/env python3
"""How calm the camera is while she watches one enemy in a small room, in numbers. In a hidden game, a few seconds a room.

  python3 tools/camera.py                            every room below, as 1.5 is now
  python3 tools/camera.py 2/33 --set "calm_rooms = 0"      one room with another setting
  python3 tools/camera.py 2/33 --view original --steps     every step of it

turns:   degrees the view turns in one step at most (30 steps a second); a cut to another camera doesn't count
jerks:   the greatest change of that from one step to the next, degrees
sways:   how often the view turns one way and within half a second the other way, more than 3 degrees each time: that makes one seasick
way:     all the degrees it turns together, and what it would have to turn if it never went back
goes:    cm the camera moves in one step at most
pumps:   how often it comes nearer and within half a second goes away again, more than 15 cm each time
cuts:    how often the picture jumps to another camera (the classic view)
near:    steps in which it stands less than 60 cm from her (behind)
no her, no him: steps in which one of the two is not in the picture (the classic view), or he is hidden or out of it (behind)
"""
import argparse
import math
import re

import game
import joints

# chapter/room: where she stands and where he is
ROOMS = {"1/168": (600, 1700, 600, 1900), "1/173": (0, 0, 0, 0), "2/33": (0, 0, 0, 0), "2/95": (0, 0, 0, 0), "3/35": (0, 0, 0, 0)}
WAYS = ("LSLEFT 1.6", "LSRIGHT 1.6", "LSDOWN 0.8", "LSUP 0.6", "LSLEFT+LSDOWN 1", "LSRIGHT 0.3", "LSLEFT 0.3", "LSRIGHT 0.3", "LSLEFT 1")
PICTURE = re.compile(r"ror15pic (\d+) (-?\d+/-?\d+) (\S+) (\S+) (\S+) (\S+) (\S+) (\S+) her (\S+) (\S+) (in|OUT)( he-in| he-OUT)?( cut| leans)?$")
LINE = re.compile(r"ror15cam (\d+) (-?\d+) of (\d+) at (\S+) (\S+) (\S+) her (\S+) (\S+?)(?: still)? looks (\S+) (\S+)( locked)?$")


def wrap(a: float) -> float:
    return (a + math.pi) % (2 * math.pi) - math.pi


def play(room: str, view: str, settings: list[str], name: str) -> list[dict]:
    one = game.Game(name)
    log = game.log_of(one.open())
    size = log.stat().st_size
    chapter, number = room.split("/")
    x, z, ex, ez = ROOMS.get(room, (0, 0, 0, 0))
    lines = ["let go", f"room {chapter} {number}", "set stealth = 0", "set hints = 0", f"set view = {view}", *(f"set {s}" for s in settings), "her unhurt on", "her holds iron pipe"]
    if x or z:
        lines.append(f"her at {x} {z} facing {ex} {ez}")
    lines += [f"enemy 1 imp at {ex} {ez}" if x or z else "enemy 1 imp", "hold R1", "wait 1", "note NOW"]
    for way in WAYS:
        keys, seconds = way.split()
        lines += [f"hold R1+{keys}", f"wait {seconds}"]
    lines += ["note END", "let go"]
    if not game.play(one, "camera " + room, lines, True, False):
        raise SystemExit(f"{room}: an order didn't work")
    found: list[dict] = []
    kept: list[str] = []
    on = False
    for line in joints.said_since(one, log, size):
        if " note NOW" in line:
            on = True
        elif " note END" in line:
            on = False
        elif not on:
            continue
        kept.append(line)
        if view != "original" and (m := LINE.match(line)):
            found.append({"step": int(m[1]), "reach": float(m[2]), "at": (float(m[4]), float(m[5]), float(m[6])), "her": (float(m[7]), float(m[8])), "yaw": float(m[9]), "pitch": float(m[10]),
                          "locked": bool(m[11]), "cut": False, "her_in": True, "he_in": True})
        elif view == "original" and (m := PICTURE.match(line)):
            found.append({"step": int(m[1]), "at": (float(m[3]), float(m[4]), float(m[5])), "her": (float(m[9]), float(m[10])), "yaw": float(m[7]), "pitch": float(m[6]), "locked": bool(m[12]),
                          "cut": m[13] == " cut", "her_in": m[11] == "in", "he_in": m[12] != " he-OUT", "camera": m[2]})
    if len(found) < 100:
        log_words = [line for line in kept if "ror15pic" in line or "ror15cam" in line or "ror15cut" in line]
        print(f"{room}: only {len(found)} steps could be read; {len(kept)} lines, of the camera: {log_words[:2]}")
    for one_ in found:
        one_.setdefault("reach", math.hypot(one_["at"][0] - one_["her"][0], one_["at"][2] - one_["her"][1]))
    return found


def swaps(values: list[float], least: float) -> int:
    """How often it goes one way by so much and then the other way by so much, within half a second."""
    count = way = since = 0
    total = low = high = 0.0
    for v in values:
        total += v
        since += 1
        low, high = min(low, total), max(high, total)
        if way >= 0 and high - total > least:
            count += way > 0 and since < 15
            way, low, high, since = -1, total, total, 0
        elif way <= 0 and total - low > least:
            count += way < 0 and since < 15
            way, low, high, since = 1, total, total, 0
    return count


def measure(steps: list[dict]) -> dict[str, float]:
    turn = [0.0 if b["cut"] else math.degrees(wrap(b["yaw"] - a["yaw"])) for a, b in zip(steps, steps[1:])]
    near = [0.0 if b["cut"] else b["reach"] - a["reach"] for a, b in zip(steps, steps[1:])]
    goes = [0.0 if b["cut"] else math.dist(a["at"], b["at"]) for a, b in zip(steps, steps[1:])]
    return {"steps": len(steps), "locked": sum(s["locked"] for s in steps), "turns": max(map(abs, turn), default=0.0), "jerks": max((abs(b - a) for a, b in zip(turn, turn[1:])), default=0.0),
            "sways": swaps(turn, 3.0), "way": float(sum(map(abs, turn))), "goes": max(goes, default=0.0), "pumps": swaps(near, 15.0), "cuts": sum(s["cut"] for s in steps),
            "near": sum(s["reach"] < 60 for s in steps), "no her": sum(not s["her_in"] for s in steps), "no him": sum(not s["he_in"] for s in steps)}


def main() -> None:
    ask = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ask.add_argument("rooms", nargs="*")
    ask.add_argument("--set", action="append", default=[])
    ask.add_argument("--view", default="original")
    ask.add_argument("--steps", action="store_true")
    ask.add_argument("--game", default="a")
    words = ask.parse_args()
    head = False
    for room in words.rooms or ROOMS:
        steps = play(room, words.view, words.set, words.game)
        if words.steps:
            for a, b in zip(steps, steps[1:]):
                print(f"{b['step']:6d} {b.get('camera', ''):7s} away {b['reach']:4.0f} turned {math.degrees(wrap(b['yaw'] - a['yaw'])):6.2f} up {math.degrees(wrap(b['pitch'] - a['pitch'])):6.2f} moved {math.dist(a['at'], b['at']):5.1f}"
                      f" her {b['her'][0]:7.1f} {b['her'][1]:7.1f}{' CUT' if b['cut'] else ''}{'' if b['her_in'] else ' no her'}{'' if b['he_in'] else ' no him'}")
        numbers = measure(steps)
        if not head:
            print(f"{'room':8s}" + "".join(f"{k:>9s}" for k in numbers))
            head = True
        print(f"{room:8s}" + "".join(f"{v:9.1f}" if isinstance(v, float) else f"{v:9d}" for v in numbers.values()), flush=True)


if __name__ == "__main__":
    main()
