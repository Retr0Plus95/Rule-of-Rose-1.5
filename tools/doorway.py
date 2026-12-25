#!/usr/bin/env python3
"""How whole a way through a door is, in numbers: does she or the camera jump, does a picture stand still, is one faded into another?

  python3 tools/doorway.py                                       the door 1:173 to 1:171 in all views and paces, the old way and the new one
  python3 tools/doorway.py --views eyes --paces run --steps      every picture of it
  python3 tools/doorway.py --set "door_one = 0"                  only with this setting
  python3 tools/doorway.py --views eyes --paces run --film 2     and a sheet with a picture of every second step, one sheet for each way through

body: cm she goes between two pictures at most (both rooms counted as one); eye: the same for the camera; off: how far the camera was from her;
melts: pictures with another one in them; steps: from the button until she can be moved again; stood: ms the longest picture stood
(only with --slow it is the time of play). in, part: cm that her body is in the leaf, and what of her; dark: with --film,
single pictures in which something is missing. beside, slant: how far from its middle she crosses the doorstep, and how many degrees from straight;
stops: steps on the way in which she hardly moves.
  python3 tools/doorway.py --doors pull --paces run --side left right      she comes on a slant from that side
"""
import argparse
import re
from pathlib import Path

import game
import joints
from PIL import Image, ImageStat

# name: room, where she starts, the door, how near she goes before the button, the room behind it
DOORS = {"push": ("1 173", (40, 0), (250, 0), 172, 171), "pull": ("1 171", (-120, 300), (-300, 300), -222, 173),
         "back": ("1 181", (200, -90), (200, 0), 200, 182)}       # the script stands her on the other side of it
FACTS = ("body", "eye", "off", "in", "part", "dark", "melts", "steps", "stood", "beside", "slant", "stops")


def dark(pictures: list[Path]) -> int:
    """Single pictures whose upper middle goes dark or bright and is back in the next one: something is missing in them."""
    seen = [ImageStat.Stat(Image.open(p).convert("L").resize((64, 36)).crop((16, 0, 48, 18))).mean[0] for p in pictures]
    odd = [i for i in range(1, len(seen) - 1) if min(abs(seen[i] - seen[i - 1]), abs(seen[i] - seen[i + 1])) > 3 and (seen[i] > seen[i - 1]) == (seen[i] > seen[i + 1])]
    for i in odd:
        print("  dark or bright:", pictures[i])
    return len(odd)


def play(door: str, view: str, pace: str, settings: list[str], slow: bool, film: int = 0, side: str = "", more: list[str] = (), then: list[str] = ()) -> tuple[dict[str, str], list[str]]:
    room, (x, z), (dx, dz), near, behind = DOORS[door]
    one = game.Game("a")
    log = game.log_of(one.open())
    size = log.stat().st_size
    orders = ["let go", "forget", f"room {room}", "set stealth = 0", "set hints = 0", f"set view = {view}", "set door_known = 0", *(f"set {s}" for s in settings), "her unhurt on", *more]
    if side:
        orders += [f"door to {behind} {pace} {side}"]
    elif pace == "stand":
        orders += [f"her at {near if dx == x else dx - (50 if dx > x else -50)} {z} facing {dx} {dz}", "wait 0.6", "press CROSS 1"]
    else:
        z0 = z - 26 if view == "original" else z                    # under the fixed camera "toward" drifts aside: so she still arrives at its middle
        orders += [f"her at {x} {z0} facing {dx} {dz}", "wait 0.5", f"hold toward {dx} {dz} {pace}", f"until her.x {'>' if dx > x else '<'} {near} within 5", "press CROSS 1"]
    shots = Path(one.known()["folder"]) / "shots"
    name = f"way-{door}-{view}-{pace}{side and '-'}{side}" + "".join("-" + re.sub(r"[^a-z0-9.]+", "", s) for s in settings)
    if film:
        for old in shots.glob(f"{name}-*.png"):
            old.unlink()
        orders.insert(-1, f"film {name} {film}")
    orders += [f"until room is {behind} within 8", *(then or ["wait 1.2"]), *(["film off", "wait 0.2"] if film else []), "let go"]
    good = game.play(one, f"{door} {view} {pace} {side}".strip(), orders, not slow, False)
    if film:
        pictures = sorted(shots.glob(f"{name}-[0-9]*.png"))
        odd = dark(pictures)
        game.on_one_sheet(name, pictures, 1.6)
    said = joints.said_since(one, log, size)
    steps = [line for line in said if line.startswith(("ror15pass", "ror15in", "ror15way", "ror15next", "ror15leafs", "ror15doorrun", "ror15line", "ror15leaf ", "ror15door ", "ror15beyond"))]
    found = {}
    for line in said:
        if match := re.match(r"ror15shown (.*)", line):
            found = dict(word.split("=") for word in match[1].split())
    if film:
        found["dark"] = str(odd)
    if not good:
        found["wrong"] = "yes"
    return found, steps


def main() -> None:
    ask = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ask.add_argument("--doors", nargs="*", default=["push"])
    ask.add_argument("--views", nargs="*", default=["original", "behind", "eyes"])
    ask.add_argument("--paces", nargs="*", default=["stand", "walk", "run", "sprint"])
    ask.add_argument("--side", nargs="*", default=[""], help="left, right: on a slant from there")
    ask.add_argument("--order", action="append", default=[], help="one more order before she goes, such as \"her breath 0\"")
    ask.add_argument("--then", action="append", default=[], help="an order after she is through, instead of a wait: \"let go\", \"wait 3\"")
    ask.add_argument("--set", action="append", default=[])
    ask.add_argument("--steps", action="store_true")
    ask.add_argument("--slow", action="store_true")
    ask.add_argument("--film", type=int, default=0, metavar="EVERY")
    words = ask.parse_args()
    tries = [words.set] if words.set else [["door_one = 0"], ["door_one = 1"]]
    print(f"{'door':6s}{'view':10s}{'pace':12s}{'with':16s}" + "".join(f"{f:>8s}" for f in FACTS))
    for door in words.doors:
        for view in words.views:
            for pace in words.paces:
                for settings, side in ((s, x) for s in tries for x in words.side):
                    facts, steps = play(door, view, pace, settings, words.slow, words.film, side, words.order, words.then)
                    if words.steps:
                        print("\n".join(steps))
                    print(f"{door:6s}{view:10s}{(pace + ' ' + side)[:11]:12s}{settings[0] if settings else '':16s}" + "".join(f"{facts.get(f, '-'):>8s}" for f in FACTS) + ("  an order went wrong" if "wrong" in facts else ""), flush=True)


if __name__ == "__main__":
    main()
