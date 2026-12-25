#!/usr/bin/env python3
"""The map of the game, joined from what the running game writes down (src/ror15/map.cpp of the game).

Usage:
    python3 tools/maps.py                 how much of each chapter is on the map
    python3 tools/maps.py join            put the rooms together again (ROR does it by itself)
    python3 tools/maps.py walk            one hidden game visits every room that isn't on the map yet (about 15 seconds each).
                                          One that didn't open has a file CHAPTER-ROOM.none; delete it to try again
                                          (walk --rosepan FOLDER: with the build in there)

Every room has its own coordinates, but a door carries the same number on both sides. So a door that was seen from both rooms
says where the second room lies beside the first, and how high. The files come from your own disc and stay on this computer.
"""

from __future__ import annotations

import fcntl
import os
import re
import shutil
import subprocess
import sys
from collections import defaultdict
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import playtest
import plays
import rooms

MAP = Path(os.environ.get("ROR15_MAP") or playtest.MAP)
STOREY = 150            # centimetres: rooms that lie further apart are on another floor
TALL = 170              # a wall; lower things are furniture
APART = 500             # between parts of a chapter that no door joins


def lines(file: Path) -> list[list[str]]:
    try:
        return [line.split() for line in file.read_text(encoding="utf-8").splitlines() if line.strip()]
    except (OSError, UnicodeDecodeError):
        return []


def backgrounds(chapter: int, folder: Path | None = None) -> dict[int, int]:
    """room: the number of its shape. The one with a floor under her counts more than a neighbour that was loaded too."""
    out: dict[int, tuple[int, int]] = {}
    for row in lines((folder or MAP) / f"rooms-{chapter}.txt"):
        if len(row) == 3 and all(c.lstrip("-").isdigit() for c in row):
            room, shape, under = map(int, row)
            if room not in out or under > out[room][1]:
                out[room] = (shape, under)
    return {room: shape for room, (shape, _) in out.items()}


def doors(chapter: int, folder: Path | None = None) -> dict[int, dict]:
    """number: the two rooms, and where it is in the coordinates of each room it was seen from."""
    out: dict[int, dict] = {}
    for row in lines((folder or MAP) / f"doors-{chapter}.txt"):
        try:
            here, number, a, b, x, z, y = map(int, row)
        except ValueError:
            continue
        door = out.setdefault(number, {"rooms": (a, b), "at": {}})
        door["at"].setdefault(here, (x, z, y))
    return out


def shape(chapter: int, number: int, folder: Path | None = None) -> dict:
    walls, floor = [], []
    for kind, *row in lines((folder or MAP) / f"{chapter}-{number}.txt"):
        try:
            values = [int(v) for v in row]
        except ValueError:
            continue
        if kind == "w" and len(values) == 6:
            walls.append((*values[:4], int(values[5] - values[4] >= TALL)))
        elif kind == "f" and len(values) == 7:
            floor.append(tuple(values))
    return {"walls": walls, "floor": floor}


def places(known: set[int], ways: dict[int, dict]) -> list[dict[int, tuple[int, int, int]]]:
    """The parts of a chapter that doors join: room -> how far it is moved (x, z, height). The biggest part first."""
    beside = defaultdict(list)
    for door in ways.values():
        a, b = door["rooms"]
        if a != b and a in known and b in known and a in door["at"] and b in door["at"]:
            beside[a].append((b, door["at"][a], door["at"][b]))
            beside[b].append((a, door["at"][b], door["at"][a]))
    left, parts = set(known), []
    while left:
        start = max(sorted(left), key=lambda r: len(beside[r]))
        part, queue = {start: (0, 0, 0)}, [start]
        for room in queue:
            x, z, y = part[room]
            for other, mine, its in beside[room]:
                if other not in part:
                    part[other] = (x + mine[0] - its[0], z + mine[1] - its[1], y + mine[2] - its[2])
                    queue.append(other)
        left -= set(part)
        parts.append(part)
    return sorted(parts, key=lambda p: (-len(p), min(p)))


def storeys(heights: list[int]) -> dict[int, int]:
    """height -> floor, 0 the lowest. Up is minus in this game."""
    out, floor, last = {}, 0, None
    for height in sorted(set(heights), reverse=True):
        if last is not None and last - height > STOREY:
            floor += 1
        out[height] = floor
        last = height
    return out


def atlas(chapter: int, folder: Path | None = None) -> dict:
    """The whole chapter in one set of coordinates."""
    known, ways = backgrounds(chapter, folder), doors(chapter, folder)
    shapes = {room: shape(chapter, number, folder) for room, number in known.items()}
    shapes = {room: s for room, s in shapes.items() if s["walls"] or s["floor"]}
    out: dict = {"chapter": chapter, "rooms": [], "doors": []}
    moved, storey_of = {}, {}
    left, top, deep, wide = 0, 0, 0, 0          # the parts stand in rows: the biggest one first, the others below it
    for number, part in enumerate(places(set(shapes), ways)):
        floors, box = storeys([y for _, _, y in part.values()]), []
        for room, (x, z, _) in part.items():
            s = shapes[room]
            xs = [v + x for w in s["walls"] for v in w[0:4:2]] + [v + x for f in s["floor"] for v in f[0:6:2]]
            zs = [v + z for w in s["walls"] for v in w[1:4:2]] + [v + z for f in s["floor"] for v in f[1:6:2]]
            box.append((room, min(xs), min(zs), max(xs), max(zs)))
        across, down = max(b[3] for b in box) - min(b[1] for b in box), max(b[4] for b in box) - min(b[2] for b in box)
        wide = wide or max(across, 9000)
        if left and left + across > wide:
            left, top, deep = 0, top + deep + APART, 0
        dx, dz = left - min(b[1] for b in box), top - min(b[2] for b in box)
        left, deep = left + across + APART, max(deep, down)
        for room, x0, z0, x1, z1 in box:
            x, z, y = part[room]
            moved[room], storey_of[room] = (x + dx, z + dz, y), floors[y]
            out["rooms"].append({"room": room, "storey": floors[y], "move": moved[room], "part": number, "box": (x0 + dx, z0 + dz, x1 + dx, z1 + dz),
                                 "walls": [(w[0] + x + dx, w[1] + z + dz, w[2] + x + dx, w[3] + z + dz, w[4]) for w in shapes[room]["walls"]],
                                 "floor": [(f[0] + x + dx, f[1] + z + dz, f[2] + x + dx, f[3] + z + dz, f[4] + x + dx, f[5] + z + dz) for f in shapes[room]["floor"]]})
    for name, door in sorted(ways.items()):
        for room, (x, z, _) in door["at"].items():
            if room in moved:
                a, b = door["rooms"]
                out["doors"].append({"number": name, "from": room, "to": b if room == a else a, "storey": storey_of[room],
                                     "at": (x + moved[room][0], z + moved[room][1])})
    out["rooms"].sort(key=lambda r: r["room"])
    return out


def chapters(folder: Path | None = None) -> list[int]:
    return sorted(int(f.stem.split("-")[1]) for f in (folder or MAP).glob("rooms-*.txt") if f.stem.split("-")[1].isdigit())


def written(chapter: int, folder: Path) -> float:
    """When something new came in for this chapter."""
    return max((f.stat().st_mtime for f in [*folder.glob(f"{chapter}-*.txt"), folder / f"rooms-{chapter}.txt", folder / f"doors-{chapter}.txt"] if f.is_file()),
               default=0.0)


def join(folder: Path | None = None) -> str:
    """atlas-CHAPTER.txt for ROR's Rooms page, where something new came in. Big pictures become small ones."""
    folder = folder or MAP
    fresh = 0
    for chapter in chapters(folder):
        file = folder / f"atlas-{chapter}.txt"
        if file.is_file() and file.stat().st_mtime > written(chapter, folder):
            continue
        whole, out = atlas(chapter, folder), []
        for r in whole["rooms"]:
            out.append("room " + " ".join(map(str, (r["room"], r["storey"], *r["box"], *r["move"][:2], r["part"]))))
            out += ["f " + " ".join(map(str, f)) for f in r["floor"]] + ["w " + " ".join(map(str, w)) for w in r["walls"]]
        out += [f"door {d['number']} {d['from']} {d['to']} {d['storey']} {d['at'][0]} {d['at'][1]}" for d in whole["doors"]]
        part = file.with_suffix(".new")
        part.write_text("\n".join(out) + "\n", encoding="utf-8")
        part.replace(file)
        fresh += 1
    if big(folder):             # beside this program: nobody waits for pictures
        subprocess.Popen([sys.executable, __file__, "small"], env=dict(os.environ, ROR15_MAP=str(folder)), start_new_session=True,
                         stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    return f"The map of {fresh} chapters is new." if fresh != 1 else "The map of one chapter is new."


def big(folder: Path) -> list[Path]:
    return [f for f in folder.glob("[0-9]*-[0-9]*.png") if f.stat().st_size > 200_000] if shutil.which("ffmpeg") else []


def small(folder: Path) -> None:
    """The game's own size isn't needed for a card: 384x216, and the big one goes. One of these at a time."""
    with (folder / "small.lock").open("w") as lock:
        try:
            fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
        except BlockingIOError:
            return
        for file in big(folder):
            part = file.with_name("small-" + file.name)
            done = subprocess.run(["ffmpeg", "-hide_banner", "-loglevel", "error", "-y", "-i", str(file), "-vf", "scale=384:216:flags=area,format=rgb24",
                                   "-frames:v", "1", str(part)], check=False, stdin=subprocess.DEVNULL)
            if done.returncode == 0:
                part.replace(file)
            else:
                part.unlink(missing_ok=True)


def state(chapter: int) -> dict[int, str]:
    """room: works, broken, found (the tester ran into something) or empty."""
    out = {}
    for row in plays.load(rooms.FILE, ("chapter", "room", "played")):
        if row["chapter"] == str(chapter) and row["room"].isdigit():
            out[int(row["room"])] = {"ok": "works", "broken": "broken"}.get(row["played"], "")
    for row in plays.load(plays.ROOT / "tests/problems.tsv", ("chapter", "room")):
        if row["chapter"] == str(chapter) and row["room"].isdigit() and out.get(int(row["room"])) != "broken":
            out[int(row["room"])] = "found"
    return out


def walk(more: list[str]) -> int:
    MAP.mkdir(parents=True, exist_ok=True)
    env = dict(os.environ, ROR15_MAP=str(MAP), ROR15_MAP_WALK="1", ROR15_FEED="", ROSEPAN_SHOT_EVERY="1000000")
    command = [sys.executable, str(playtest.__file__), "--chapter", "1", "--room", "171", "--hidden", "7200", "--size", "960x540", "--name", "drawing the map", *more]
    text = ""
    for _ in range(80):
        done = subprocess.run(command, env=env, check=False, capture_output=True, text=True)
        log = re.search(r"^Log: (.+)$", done.stdout, re.M)
        text = Path(log[1]).read_text(encoding="utf-8", errors="replace") if log else ""
        went = re.findall(r"^ror15map to (\d+) (\d+)$", text, re.M)
        if "ror15map all rooms seen" in text or not went:
            break
        chapter, room = went[-1]                    # the game stopped by itself: that room is left out, and it goes on behind it
        (MAP / f"{chapter}-{room}.none").write_text(f"the game stopped on the way there: {log[1]}\n", encoding="utf-8")
        print(f"Chapter {chapter}, room {room}: the game stopped on the way there. {log[1]}", flush=True)
    print(join())
    return 0 if "ror15map all rooms seen" in text else 1


def main(words: list[str]) -> int:
    if words[:1] == ["walk"] and (len(words) == 1 or (len(words) == 3 and words[1] == "--rosepan")):
        return walk(words[1:])
    if words == ["small"]:
        small(MAP)
        return 0
    if words == ["join"]:
        print(join())
        return 0
    if words:
        print(__doc__)
        return 2
    for chapter in chapters():
        whole = atlas(chapter)
        joined = sum(d["to"] in {r["room"] for r in whole["rooms"]} for d in whole["doors"])
        print(f"Chapter {chapter}: {len(whole['rooms'])} rooms, {joined} door sides joined, {1 + max((r['storey'] for r in whole['rooms']), default=0)} floors")
    if not chapters():
        print("Nothing yet. python3 tools/maps.py walk draws it.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))
