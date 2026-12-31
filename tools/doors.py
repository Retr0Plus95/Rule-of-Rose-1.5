#!/usr/bin/env python3
"""The doors of the game: do the rooms on both sides meet, and what shows behind a door that opens?

Usage:
    python3 tools/doors.py                how many doors lead straight into the next room
    python3 tools/doors.py fit            the table the game uses for the doors that don't (src/ror15/doors_fit.inc)
    python3 tools/doors.py fit --write ROSEPAN/src/ror15/doors_fit.inc
    python3 tools/doors.py test           hidden games open every door and take a picture of what is behind it (about 10 minutes)
    python3 tools/doors.py through        she goes through every door herself: how long each takes, until she can move again, in tests/doors.tsv
    python3 tools/doors.py joined         the same walk: are both rooms one place, how far do she and the camera jump between two pictures
    python3 tools/doors.py story 1 2      the doors behind which the story goes on by itself: does it do exactly the same as with the door of 2006?
                                          (story 1 204-206 walk: only this door, at this pace)
    python3 tools/doors.py leaves 1 2 3 4 5       a look into every room of these chapters: which door stands where, for the game (src/ror15/doors_leafs.inc)
    python3 tools/doors.py loud           how loud a door is at every pace, from both sides. Nothing is heard: a silent game writes its sound into a file
    python3 tools/doors.py loose 1 2 3 4 5        the same for what lies and stands about in every room (src/ror15/rooms_loose.inc)
    python3 tools/doors.py across 1 2 3 4 5       which open leaf stands across a way to another door or place of its room, how far it can be pushed on, and how long
                                          she hangs on it, walking and running: tests/leaves.tsv. --was: with doors that don't give way, for the columns of before
    python3 tools/doors.py test 3:3 1:168 only from these chapters and rooms on (through takes them too)
    ... --rosepan FOLDER                  with the game that is built there

The game has a table with the place of every room in one world (WRD.BIN). The testers wrote down where each door stands in both of
its rooms. A door that lies at the same place of that world from both sides needs nothing. One that is a little off is moved by the
difference. One that is far off is a lift, a ladder or a jump, and nothing can be shown behind it.
"""

from __future__ import annotations

import array
import json
import math
import os
import re
import struct
import subprocess
import sys
import tempfile
import time
from collections import Counter, defaultdict
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import game
import maps
import playtest

FAR = 120       # further apart than this: not the same door
HIGH = 120      # nor when one side is this much higher: a lift or a ladder. The first floor of the orphanage is 100 off in the table
CLOSE = 5       # nearer than this: nobody sees it
NEVER = 9999
START = {"1": 168, "3": 3, "5": 164, "7": 164, "8": 129, "10": 0}     # chapters that together have every map, and a room to begin in
ROOT = Path(__file__).resolve().parent.parent
FILE = ROOT / "tests/doors.tsv"
COLUMNS = ("chapter", "room", "x", "z", "to", "steps", "ms", "how")
SLOW = 60       # steps, 30 a second: a door that takes longer is worth a look
WALKED = re.compile(r"ror15doorwalk (\d+) (\d+) door \w+ at (-?\d+) (-?\d+): (?:through to (-?\d+) in (\d+) steps, (\d+) ms, (.+)|(.+))$")
SECONDS = {"1": 230, "3": 330, "5": 120, "7": 120, "8": 60, "10": 200}
HEAD = """/* Pairs of rooms whose two sides of a door do not meet in the world table: how far the second must move to meet the first, measured by
 * the tester while it walked through the doors. 9999: a lift, a ladder or a jump; they do not meet at all. (tools/doors.py fit) */
"""


def pack(data: bytes) -> dict[str, bytes]:
    """The named files in one of the disc's packs."""
    magic, _, _, flags, _, count = struct.unpack_from("<4sIhhhh", data, 0)
    if magic != b"RTPK" or not flags & 2 or not flags & 0x8000:
        raise ValueError("not a pack with names")
    at = 0x20
    sizes = struct.unpack_from(f"<{count}I", data, at) if flags & 1 else (0,) * count
    at += 4 * count if flags & 1 else 0
    offsets = struct.unpack_from(f"<{count}I", data, at)
    at += 4 * count + sum(2 * count for bit in (0x10, 0x20, 0x40, 0x80, 0x100, 0x200) if flags & bit)
    out = {}
    for size, offset in zip(sizes, offsets):
        end = data.index(b"\0", at)
        out[data[at:end].decode("latin1")] = data[offset:offset + size] if size else data[offset:]
        at = end + 1
    return out


def world(data: bytes) -> dict[int, dict[int, tuple[float, float, float]]]:
    """For each chapter: where its rooms stand."""
    out: dict[int, dict[int, tuple[float, float, float]]] = {}
    for name, chapter in pack(data).items():
        if not name.isdigit():
            continue
        index, count = struct.unpack_from("<ii", chapter, 8)
        first = 0x10 + (index + 3) // 4 * 0x10
        out[int(name)] = {struct.unpack_from("<i", chapter, first + i * 0x40)[0]: struct.unpack_from("<3f", chapter, first + i * 0x40 + 0x20)
                          for i in range(count)}
    return out


def gaps(chapter: int, places: dict[int, tuple[float, float, float]], folder: Path) -> list[tuple[int, int, int, tuple[int, int, int]]]:
    """Door, its two rooms, and how far the second room is off; only doors that were seen from both sides."""
    sides: dict[int, dict[int, tuple[int, int, int]]] = defaultdict(dict)
    joins: dict[int, tuple[int, int]] = {}
    for line in maps.lines(folder / f"doors-{chapter}.txt"):
        if len(line) < 7:
            continue
        room, door, a, b, x, z, y = map(int, line[:7])
        sides[door][room] = (x, y, z)
        joins[door] = (a, b)
    out = []
    for door, seen in sorted(sides.items()):
        a, b = sorted(joins[door])
        if a != b and a in seen and b in seen and a in places and b in places:
            out.append((door, a, b, tuple(round(seen[a][i] + places[a][i] - seen[b][i] - places[b][i]) for i in range(3))))
    return out


def fits(gap: tuple[int, int, int]) -> str:
    if math.hypot(gap[0], gap[2]) >= FAR or abs(gap[1]) >= HIGH:
        return "never"
    return "good" if max(map(abs, gap)) <= CLOSE else "moved"


def table(every: dict[int, list]) -> str:
    """The lines for the game. Two rooms can only stand one way beside each other, so of several doors the one that fits best is
    right; the others hang on another side of their frame."""
    best: dict[tuple[int, int], tuple[int, int, int]] = {}
    for doors in every.values():
        for _, a, b, gap in doors:
            if (a, b) not in best or sum(map(abs, gap)) < sum(map(abs, best[a, b])):
                best[a, b] = gap
    rows = []
    for (a, b), gap in sorted(best.items()):
        if fits(gap) != "good":
            shift = (NEVER,) * 3 if fits(gap) == "never" else gap
            rows.append(f"{{ {{ {a}, {b} }}, {{ {shift[0]}, {shift[1]}, {shift[2]} }} }},\n")
    return HEAD + "".join(rows)


def measured() -> dict[int, list]:
    disc = Path(json.loads(playtest.PATHS.read_text())["data"])
    found = next((p for p in (disc / "DATA/WRD/WRD.BIN", disc / "data/wrd/WRD.BIN") if p.exists()), None)
    if found is None:
        raise SystemExit(f"No WRD.BIN in {disc}.")
    places = world(found.read_bytes())
    return {chapter: gaps(chapter, places[chapter], maps.MAP) for chapter in maps.chapters() if chapter in places}


def walk(chapter: str, room: int, folder: Path, rosepan: str | None = None, through: bool = False) -> list[str]:
    """One hidden game goes from room to room and opens every door, or goes through it. What it says about each one."""
    env = {**os.environ, **({"ROR15_DOORWALK": "1"} if through else {}), "ROR15_TESTER": "1", "ROR15_WANDER": "1:600", "ROR15_DOORS": str(folder), "ROSEPAN_SHOT_EVERY": "100000"}
    done = subprocess.run([sys.executable, str(Path(playtest.__file__)), "--chapter", chapter, "--room", str(room), "--pad", "", "--hidden",
                           str(SECONDS.get(chapter, 120)), "--name", "Every door", *(["--rosepan", rosepan] if rosepan else [])], env=env, capture_output=True, text=True)
    home = re.search(r"\S*/ror15-playtest-\w+", done.stdout + done.stderr)
    log = Path(home.group()) / "game.log" if home else None
    if log is None or not log.exists():
        return []
    return [line for line in log.read_text(errors="replace").splitlines() if line.startswith(("ror15doortest", "ror15doorwalk")) and " door " in line or line.startswith("ror15doorone")]


def kind(line: str) -> str:
    """What the game said about one door, in a word or two."""
    for words in ("no memory", "no room behind it", "the rooms do not meet", "no model", "never asked", "this room is not in the table"):
        if words in line:
            return words
    return "shows the next room"


def test(starts: list[tuple[str, int]], rosepan: str | None = None) -> int:
    folder = playtest.HOME.parent / "doors"
    folder.mkdir(parents=True, exist_ok=True)
    print(f"The pictures go to {folder}: CHAPTER-ROOM-DOOR.png.")
    with ThreadPoolExecutor(2) as pool:
        said = [line for lines in pool.map(lambda s: walk(s[0], s[1], folder, rosepan), starts) for line in lines]
    doors = {tuple(line.split()[1:5]): line for line in said}
    if not doors:
        print("No door was opened. Does the game run?")
        return 1
    count = Counter(kind(line) for line in doors.values())
    print(f"{len(doors)} doors opened: " + ", ".join(f"{n} {words}" for words, n in count.most_common()) + ".")
    for line in doors.values():
        if kind(line) in ("no memory", "no model", "never asked"):
            print("  " + line)
    return 0


def passages(said: list[str]) -> list[dict[str, str]]:
    """The doors she tried, each side of a door once: the slowest first, then the ones that stayed shut."""
    found = {}
    for line in said:
        if m := WALKED.match(line):
            chapter, room, x, z, to, steps, ms, how, stays = m.groups()
            found[chapter, room, x, z] = {"chapter": chapter, "room": room, "x": x, "z": z, "to": to or "", "steps": steps or "", "ms": ms or "",
                                          "how": "the next room shows" if how == "followed" else how or stays}
    return sorted(found.values(), key=lambda d: (-int(d["steps"] or 0), int(d["chapter"]), int(d["room"])))


def keep(new: list[dict[str, str]]) -> None:
    """Into tests/doors.tsv, the slowest first. Doors that were walked through before stay."""
    old = [dict(zip(COLUMNS, line.split("\t"))) for line in FILE.read_text(encoding="utf-8").splitlines()[1:]] if FILE.exists() else []
    seen = {(d["chapter"], d["room"], d["x"], d["z"]) for d in new}
    every = new + [d for d in old if (d["chapter"], d["room"], d["x"], d["z"]) not in seen]
    every.sort(key=lambda d: (-int(d["steps"] or 0), int(d["chapter"]), int(d["room"])))
    FILE.write_text("\n".join("\t".join(row) for row in [COLUMNS, *([d[c] for c in COLUMNS] for d in every)]) + "\n", encoding="utf-8")


ONE = re.compile(r"ror15doorone (\d+) (\d+) (-?\d+) (-?\d+) to (\d+) body ([\d.]+) eye ([\d.]+) stood ([\d.]+) melts (\d+)(?: in ([\d.]+) ([\w ]+))?: (.*)")


def joined(starts: list[tuple[str, int]], rosepan: str | None = None) -> int:
    """She walks through every door; which of them are one place with the room behind, and why the others are not."""
    folder = playtest.HOME.parent / "doors"
    folder.mkdir(parents=True, exist_ok=True)
    said = [line for start in starts for line in walk(start[0], start[1], folder, rosepan, True)]
    doors = [m.groups() for line in said if (m := ONE.match(line))]
    shut = sorted({(int(m[1]), int(m[2]), int(m[3]), int(m[4])) for line in said if (m := WALKED.match(line)) and not m[5]})
    if not doors:
        print("She went through no door. Does the game run?")
        return 1
    good = [d for d in doors if d[11] == "one place"]
    worst = lambda i: max((float(d[i]) for d in good), default=0.0)
    print(f"{len(doors)} doors opened, {len(good)} of them one place: at most {worst(5):.0f} cm of her and {worst(6):.0f} cm of the camera between two pictures, "
          f"{worst(7):.0f} ms the longest picture, {sum(int(d[8]) for d in good)} pictures melted, "
          f"she is {max((float(d[9] or 0) for d in good), default=0.0):.0f} cm in a leaf at most.")
    for d in doors:
        if d[11] != "one place" or float(d[5]) > 14 or float(d[6]) > 20 or int(d[8]) or float(d[9] or 0) > 3 or float(d[7]) > 1000:
            print(f"  {d[0]}:{d[1]} at {d[2]} {d[3]} to {d[4]}: {d[11]}, body {d[5]}, eye {d[6]}, longest picture {float(d[7]):.0f} ms, melts {d[8]}, in the leaf {d[9]} {d[10]}")
    print(f"{len(shut)} stayed shut:", " ".join(f"{c}:{r}@{x},{z}" for c, r, x, z in shut))
    return 0


def begins(chapter: int) -> list[tuple[int, int, int, int]]:
    """Read from the scripts: (the step before, the room she comes from, the room she enters, the step it sets by itself)."""
    import story                                        # noqa: PLC0415
    read = story.Chapter(chapter, Path(json.loads(playtest.PATHS.read_text())["data"]))
    found, every = set(), set()
    for room, script in read.scripts.items():
        for start in script.functions:
            for step in {v[1] for _, kind, v in script.does(start) if kind == "global" and v[0] == story.STEP and v[1] > 999}:
                every.add(step)
                if room >= 0 and not any(start in read.under(script, p["entry"]) for r, p, _ in read.places if r == room):
                    found.add((step, room))
    beside = defaultdict(set)
    for door in read.doors.values():
        a, b = door["rooms"]
        beside[a].add(b), beside[b].add(a)
    return sorted((before, near, room, step) for step, room in found for near in beside[room] if near > 0
                  for before in [max((s for s in every if s < step), default=0)] if before)


def story_doors(chapters: list[int], paces: list[str], only: list[str] = ()) -> int:
    """She goes through each of these doors with the door of 2006 and with the connected one: the same step, room, place, things and scenes?"""
    import joints                                       # noqa: PLC0415
    one, bad = game.Game("a"), 0
    for chapter in chapters:
        for before, near, room, step in begins(chapter):
            if only and f"{near}-{room}" not in only:
                continue
            said = {}
            for way in ("2006", *paces):
                log = game.log_of(one.open())
                size = log.stat().st_size
                orders = ["fast on", "let go", f"room {chapter} {near} step {before}", "her unhurt on", "set stealth = 0", f"set door_one = {0 if way == '2006' else 1}",
                          f"door to {room}" + ("" if way in ("2006", "stand") else f" {way}"), "on skip", "wait 1", "where", "wait 5"]           # what still runs in that room would change the next try
                how, where = "", ""
                try:
                    for order, good, words, _ in one.ask(orders, 90.0):
                        if order.startswith("door"):
                            how = ("" if good else "NO ") + re.sub(r"[\d.]+ s$|, after [\d.]+ s", "", words).strip()
                        elif not good and not how:
                            how = f"NO {order}: {words}"
                        if order == "where":
                            where = words
                except (OSError, ConnectionError) as wrong:
                    how, where = f"NO {type(wrong).__name__}", ""
                    one.stop()
                scenes = [m[1] for line in joints.said_since(one, log, size) if (m := re.match(r"ror15scene plays (\S+)", line))] if where else []
                place = re.search(r"at (-?\d+) (-?\d+)", where)
                said[way] = (how, re.sub(r" at -?\d+ -?\d+( height -?\d+)?, \S+,?", "", where), scenes, tuple(map(int, place.groups())) if place else None)
            old = said["2006"]
            for way in paces:
                new = said[way]
                far = math.dist(old[3], new[3]) if old[3] and new[3] else 0.0
                same = old[1] == new[1] and old[2] == new[2] and (far < 170 or not old[2])
                bad += not same
                print(f"{'same ' if same else 'WRONG'} {chapter}: {near} -> {room} at step {before}, {way}: {new[1] or new[0]}, {far:.0f} cm from there, scenes {' '.join(new[2]) or 'none'}" +
                      ("" if same else f"\n      2006: {old[0]} | {old[1]} | {old[2]} | {old[3]}\n      now:  {new[0]} | {new[1]} | {new[2]} | {new[3]}"), flush=True)
    print(f"{bad} of them are not the same" if bad else "All the same.")
    return bad != 0


LEAF = re.compile(r"([0-9a-f]+) model ([0-9a-f]+) at (-?\d+) (-?\d+) (-?\d+) turned (-?[\d.]+) between (-?\d+) and (-?\d+), (\w+)")
LOOSE = re.compile(r"model (\w+) at (-?[\d.]+) (-?[\d.]+) (-?[\d.]+) turned (-?[\d.]+) (-?[\d.]+) (-?[\d.]+) pose (-?\d+) at (-?[\d.]+)")


def visits(chapters: list[int], order: str, found) -> list[str]:
    """A look into every room of these chapters, asked of the game itself: the lines `found` makes of the answers to this order."""
    import rooms                                        # noqa: PLC0415
    new, one = [], game.Game("a")
    for chapter in chapters:
        orders = ["fast on"]
        for room in sorted(r for c, r in rooms.load() if c == chapter):
            orders += [f"room {chapter} {room}", order]
        at = 0
        while at < len(orders):
            one.open()
            try:
                for asked, good, _, listed in one.ask(orders[at:], 40.0):
                    at += 1
                    if asked.startswith("room"):
                        room = int(asked.split()[2]) if good else 0
                    if asked == order and room:
                        new += [line for text in listed if (line := found(chapter, room, text))]
            except (OSError, ConnectionError):
                print(f"{orders[at]}: no answer", flush=True)
                one.stop()
                at += 2 - at % 2 if at % 2 == 0 else 2
    return new


def keeps(name: str, head: str, chapters: list[int], new: list[str], order) -> None:
    """Into the game's table; what it has of other chapters stays."""
    file = playtest.game_folder() / "src/ror15" / name
    old = [line for line in file.read_text().splitlines() if line.startswith("{") and int(line[1:].split(",")[0]) not in chapters] if file.is_file() else []
    file.write_text("\n".join([head, *sorted({*old, *new}, key=order)]) + "\n")
    print(f"{len(new)} in chapters {', '.join(map(str, chapters))}: {file}")


def leaves(chapters: list[int]) -> int:
    """Which door stands where in every room. The next room shows them before she is in it."""
    def line(chapter: int, room: int, text: str) -> str:
        m = LEAF.search(text)
        return f"{{ {chapter}, {room}, 0x{m[1]}, 0x{m[2]}, {{ {m[3]}, {m[4]}, {m[5]} }}, {m[6]}f }}," if m and m[9] == "seen" else ""
    keeps("doors_leafs.inc", "/* Which door stands where: chapter, room, its number, its figure, the place, its turn (tools/doors.py leaves). */", chapters, visits(chapters, "doors", line),
          lambda s: [int(x, 0) for x in s[1:].split(",")[:3]])
    return 0


ACROSS = Path(__file__).resolve().parent.parent / "tests/leaves.tsv"
OPENS = re.compile(r"(\w+) at (-?\d+) (-?\d+) opens (\w+), (\d+) degrees, room for (\d+)")
WAY = re.compile(r"across to (door \w+|place \d+) at (-?\d+) (-?\d+) by (-?\d+) (-?\d+)")


def hangs(one: game.Game, room: str, door: tuple[int, int], oid: str, by: tuple[int, int], pace: str, gives: bool) -> tuple[float, float]:
    """She goes out of this door straight to there: seconds in which she hardly gets on, and how far she was in the leaf, cm."""
    orders = ["let go", room, "set view = behind", "set stealth = 0", "her unhurt on", f"set door_gives = {int(gives)}", f"leaf open {oid}", "wait 0.1", "mark", f"hold toward {by[0]} {by[1]} {pace}"]
    for _ in range(30):
        orders += ["wait 0.1", "facts her.x", "facts her.z", "facts door.in"]
    now, ways = {}, []
    for order, _, _, listed in one.ask([*orders, "let go"], 60.0):
        for line in listed:
            if found := re.match(r"\s*(her\.x|her\.z|door\.in) is (-?[\d.]+)", line):
                now[found[1]] = float(found[2])
        if order == "facts door.in" and len(now) == 3:
            ways.append((now["her.x"], now["her.z"], now["door.in"]))
    stood, deep, usual = 0, 0.0, 21.0 if pace == "walk" else 42.0          # cm in a tenth of a second
    for i, (was, at) in enumerate(zip(ways, ways[1:])):
        deep = at[2]
        if math.dist(at[:2], door) > 170 or math.dist(at[:2], by) < 45:     # past the leaf, or there
            break
        stood += i >= 2 and math.dist(was[:2], at[:2]) < usual / 3          # she sets off from standing
    return stood / 10, deep


def across(chapters: list[int], gives: bool) -> int:
    """The open leaf of every door that opens into the room: does it stand in a way from there?"""
    import rooms                                        # noqa: PLC0415
    one, names, rows, doors = game.Game("leaves"), rooms.load(), [], 0
    kept = {tuple(line.split("\t")[:4]): line.split("\t") for line in ACROSS.read_text().splitlines()[1:]} if ACROSS.is_file() else {}
    for chapter in chapters:
        for number in sorted(r for c, r in names if c == chapter):
            one.open()
            here = f"room {chapter} {number}"
            try:
                oids = [m[1] for _, _, _, listed in one.ask(["fast on", here, "doors"], 40.0) for text in listed if (m := LEAF.search(text)) and m[9] == "seen"]
                said = [listed for order, _, _, listed in one.ask([o for oid in oids for o in (f"leaf open {oid}", "wait 0.1", "leaf ways")], 40.0) if order == "leaf ways"] if oids else []
                for listed in said:
                    leaf = OPENS.search(listed[0]) if listed else None
                    if not leaf or leaf[4] != "in":
                        continue
                    doors += 1
                    met = [m for text in listed if (m := WAY.search(text))]
                    for way in {(m[4], m[5]): m for m in reversed(met)}.values():      # one push of the stick for all that lie behind the same corner
                        by = (int(way[4]), int(way[5]))
                        key = (str(chapter), str(number), f"{leaf[2]} {leaf[3]}", f"{by[0]} {by[1]}")
                        old = kept.get(key, [*key, *[""] * 9])
                        old[4:7] = [way[1].split()[0], leaf[5], leaf[6]]
                        seen = [hangs(one, here, (int(leaf[2]), int(leaf[3])), leaf[1], by, pace, gives) for pace in ("walk", "run")]
                        at = 10 if gives else 7
                        old[at:at + 3] = [f"{seen[0][0]:.1f}", f"{seen[1][0]:.1f}", f"{max(s[1] for s in seen):.0f}"]
                        kept[key] = old
                        rows.append(key)
                        print("\t".join(old), flush=True)
            except (OSError, ConnectionError):
                print(f"{here}: no answer", flush=True)
                one.stop()
    ACROSS.write_text("\n".join(["chapter\troom\tdoor\tway by\tto a\topen\troom for\twalk before\trun before\tin before\twalk\trun\tin", *("\t".join(v[:13]) for _, v in sorted(kept.items(), key=lambda kv: [int(x) for x in " ".join(kv[0]).split()]))]) + "\n")
    print(f"{doors} doors open into a room; {len(rows)} ways lead across a leaf, from {len({r[:3] for r in rows})} doors: {ACROSS.relative_to(ROOT)}")
    return 0


def loose(chapters: list[int]) -> int:
    """What lies about in every room when a chapter begins there."""
    def line(chapter: int, room: int, text: str) -> str:
        m = LOOSE.search(text)
        return f"{{ {chapter}, {room}, {{ 0x{m[1]}, {{ {m[2]}f, {m[3]}f, {m[4]}f }}, {{ {m[5]}f, {m[6]}f, {m[7]}f }}, {m[8]}, {m[9]}f }} }}," if m else ""
    keeps("rooms_loose.inc", "/* What lies about in every room when a chapter begins: chapter, room, its figure, the place, its turn, its motion and the moment of it (tools/doors.py loose). */", chapters,
          visits(chapters, "loose", line), lambda s: ([int(x) for x in s[1:].split(",")[:2]], s))
    return 0


def through(starts: list[tuple[str, int]], rosepan: str | None = None) -> int:
    folder = playtest.HOME.parent / "doors"
    folder.mkdir(parents=True, exist_ok=True)
    with ThreadPoolExecutor(2) as pool:
        said = [line for lines in pool.map(lambda s: walk(s[0], s[1], folder, rosepan, True), starts) for line in lines]
    new = passages(said)
    open_ = [d for d in new if d["to"]]
    if not open_:
        print("She went through no door. Does the game run?")
        return 1
    keep(new)
    steps = sorted(int(d["steps"]) for d in open_)
    print(f"{len(open_)} doors: usually {steps[len(steps) // 2] / 30:.1f} s until she can move again, the slowest {steps[-1] / 30:.1f} s. "
          f"{len(new) - len(open_)} stayed shut. All of them: {FILE.relative_to(ROOT)}. Pictures: {folder}/walk-…")
    for d in new:
        if d["to"] and int(d["steps"]) > SLOW or not d["to"] and d["how"] != "shut":
            print(f"  chapter {d['chapter']}, room {d['room']} to {d['to'] or '?'}: {int(d['steps'] or 0) / 30:.1f} s, {d['how']}")
    return 0


def loud() -> int:
    """One door from both sides at every pace: how loud it is, in dB under the loudest there is. A silent game writes what one would hear into a file; the file
    grows a megabyte at a time, so the end of it tells which moment is where."""
    rate, marks = 48000, []
    with tempfile.TemporaryDirectory() as folder:
        file = Path(folder) / "sound"
        os.environ["ROSEPAN_AUDIO_DUMP"] = str(file)
        one = game.Game("loud")
        one.stop()
        try:
            one.open()
            for side, room, x, to, near in (("push", 173, 40, 250, "> 172"), ("pull", 171, -120, -300, "< -222")):
                z = 0 if room == 173 else 300
                for pace in ("walk", "run", "sprint"):
                    said = list(one.ask(["let go", "fast off", f"room 1 {room}", "set stealth = 0", "set view = behind", "set door_known = 0", f"her at {x} {z} facing {to} {z}",
                                         "wait 0.4", f"hold toward {to} {z} {pace}", f"until her.x {near} within 5"], 60))
                    began = time.time()
                    said += list(one.ask(["press CROSS 1", "wait 1.2"], 60))
                    marks.append((f"{side} {pace}", began, time.time() + 0.2))
                    if wrong := [line for line, good, *_ in said if not good]:
                        print("  went wrong:", *wrong)
            size = file.stat().st_size
            while file.stat().st_size == size:
                time.sleep(0.002)
            now, end = time.time(), file.stat().st_size // 4
            sound = array.array("h")
            with file.open("rb") as f:
                sound.frombytes(f.read(end * 4))
        finally:
            one.stop()
            os.environ.pop("ROSEPAN_AUDIO_DUMP")
    for name, a, b in marks:
        part = sound[2 * max(int(end - (now - a) * rate), 0):2 * int(end - (now - b) * rate)]
        pieces = [math.sqrt(sum(v * v for v in part[i:i + rate // 10]) / (rate // 10)) / 32768 for i in range(0, len(part) - rate // 10, rate // 10)]
        print(f"{name:12s} {20 * math.log10(max(max(pieces, default=0), 1e-6)):6.1f} dB")
    return 0


def main(words: list[str]) -> int:
    rosepan = None
    if "--rosepan" in words[:-1]:
        at = words.index("--rosepan")
        rosepan, words = words[at + 1], words[:at] + words[at + 2:]
    if words[:1] == ["test"]:
        picked = [(w.split(":")[0], int(w.split(":")[1])) for w in words[1:]]
        return test(picked or list(START.items()), rosepan)
    if words[:1] == ["story"]:
        only = [w for w in words[1:] if re.fullmatch(r"\d+-\d+", w)]
        paces = [w for w in words[1:] if w.isalpha()] or ["stand", "sprint"]
        return story_doors([int(w) for w in words[1:] if w.isdigit()] or [1, 2, 3, 4, 5], paces, only)
    if words[:1] == ["leaves"]:
        return leaves([int(w) for w in words[1:]] or [1, 2, 3, 4, 5])
    if words[:1] == ["across"]:
        return across([int(w) for w in words[1:] if w.isdigit()] or [1, 2, 3, 4, 5], "--was" not in words)
    if words[:1] == ["loose"]:
        return loose([int(w) for w in words[1:]] or [1, 2, 3, 4, 5])
    if words[:1] == ["loud"]:
        return loud()
    if words[:1] == ["joined"]:
        return joined([(w.split(":")[0], int(w.split(":")[1])) for w in words[1:]] or list(START.items()), rosepan)
    if words[:1] == ["through"]:
        return through([(w.split(":")[0], int(w.split(":")[1])) for w in words[1:]] or list(START.items()), rosepan)
    every = measured()
    if words[:1] == ["fit"]:
        text = table(every)
        if words[1:2] == ["--write"] and len(words) == 3:
            Path(words[2]).expanduser().write_text(text)
            print(f"{text.count('} },')} pairs of rooms written.")
        else:
            print(text, end="")
        return 0
    if words:
        print(__doc__)
        return 2
    count = Counter(fits(gap) for doors in every.values() for *_, gap in doors)
    print(f"{sum(count.values())} doors are measured from both sides: {count['good']} meet, {count['moved']} are a little off, {count['never']} lead somewhere far.")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
