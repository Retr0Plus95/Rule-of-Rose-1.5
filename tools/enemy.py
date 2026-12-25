#!/usr/bin/env python3
"""Everything the game knows about the enemies of a place, in one go: read this before changing how one of them fights.

Usage:
    python3 tools/enemy.py 3 36 3022                # chapter, room, step of the story: who is there
    python3 tools/enemy.py 3 36 3022 --moves all    # measures every move, not only the blows (a minute instead of seconds)
    python3 tools/enemy.py 3 36 --only script       # one part: who, moves, room, script or code
    python3 tools/enemy.py 1 168 --bring pig        # nobody is there, so this one is put there (imp, pig, goat)
    python3 tools/enemy.py 3 36 3022 --before "her at -208 109" --before "wait 3"      # orders of tools/game.py until he is there

Five parts:
    who      each enemy with its numbers: life, strength, how far it sees, what it holds
    moves    each move: how long, how far it carries it, and from the model itself the steps in which a limb is fast enough to hit,
             how far out it is then and how high (the body alone: what he holds comes on top). A step is 1/30 of a second at the enemy's
             own pace, a picture is the number the tables of the source count in, lengths are cm
    room     how much floor there is, the roomiest places, the doors
    script   what the room's own script does: steps and flags of the story, what is said, and what is waited for around them
    code     the tables of 2006 for this kind and what each of its states does, from the source

The first two and the room come from the running game (hidden, tools/game.py), the script from your own disc's files.
"""

from __future__ import annotations

import argparse
import json
import os
import re
import subprocess
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import playtest

HERE = Path(__file__).resolve().parent
KINDS = {0: ("imp", "emy_dwf"), 1: ("pig", "emy_pig"), 2: ("goat", "emy_got"), 3: ("type 3", "emy_fsh"), 4: ("type 4", "emy_bds"), 5: ("type 5", "emy_bdl"), 6: ("Hoffman", "emy_hfm"),
         7: ("type 7", "emy_mrt"), 8: ("Clara", "emy_clr"), 9: ("Gregory", "emy_grg"), 10: ("type 10", "emy_nor")}       # emy_manager.cpp, addEmy
FAST = 9.0                                      # cm a step: slower doesn't count as a blow (src/ror15/hits.cpp)
JUMP = 3                                        # steps in which the limbs still come from the move before
BLOWS = re.compile(r"atk|hold|catch|bite|slash|throw|dash|jump|punch|kick|grab|counter", re.I)
PARTS = ("who", "moves", "room", "script", "code")


def game(orders: list[str], name: str = "a") -> str:
    done = subprocess.run([sys.executable, HERE / "game.py", "--game", name, "ask", *orders], capture_output=True, text=True, timeout=600)
    return done.stdout + done.stderr


def log(name: str = "a") -> Path:
    return Path(subprocess.run([sys.executable, HERE / "game.py", "--game", name, "log"], capture_output=True, text=True).stdout.strip())


def fields(line: str) -> dict[str, str]:
    return dict(part.split("=", 1) for part in re.findall(r"\w+=\S*(?: (?!\w+=)\S+)*", line))


def kind_name(kind: int) -> str:
    return KINDS[kind][0] if kind in KINDS else f"type {kind}"


def show_who(enemies: list[dict[str, str]]) -> None:
    print(f"WHO: {len(enemies)} here")
    for e in enemies:
        print(f"  {kind_name(int(e['type']))} (kind {e['kind']}) at {e['x']} {e['z']}: life {e['life']} of {e['most']}, strength {e['strength']}, armour {e['armour']}, sees {e['sees']} cm, "
              f"holds {e['holds'] if e['holds'] not in ('0', 'a00') else 'nothing'}, {e['tall']} cm tall, plays its moves at {e['pace']} times their speed")
        print(f"      numbers of 2006 with no known name: " + ", ".join(f"{k} {e[k]}" for k in ("p5b", "p5a", "p5e", "p63", "p68", "p69", "row", "attr", "state") if k in e))


def steps_of(move: dict[str, str]) -> float:
    """An enemy's move goes on by its own pace each step (a number in its data), not by the clock."""
    return float(move["frames"]) / max(float(move["pace"]), 0.1)


def measure(place: list[str], moves: list[dict[str, str]]) -> dict[tuple[int, int], list[dict[str, str]]]:
    """Plays each move once and reads what the game measured on the model."""
    orders = list(place)
    for m in moves:
        orders += [f"enemy plays {m['n']} type {m['type']}", f"wait {max(steps_of(m) / 30 + 0.15, 0.3):.2f}"]
    path = log()
    before = path.stat().st_size if path.exists() else 0
    game([*orders, "enemy plays on"])
    after = log()
    with after.open(errors="replace") as file:
        file.seek(before if after == path else 0)
        lines = [fields(line) | {"what": line[5:9].strip()} for line in file if line.startswith(("scan pose", "scan way"))]
    ways, found = {}, {}
    run: list[dict[str, str]] = []
    runs = {}                                                       # the last time each move was played
    for line in lines:
        if line["what"] == "way":
            ways[line["n"]] = line["ahead"]
            continue
        if line.get("step") == "0" or not run:
            run = runs[line["n"]] = []
        run.append(line)
    for m in moves:                                                 # two kinds that share a number are measured one kind at a time (main)
        m["way"] = ways.get(m["n"], "?")
        if m["n"] in runs:
            found[int(m["type"]), int(m["n"])] = runs[m["n"]][: round(steps_of(m)) + 3]
    return found


def show_moves(moves: list[dict[str, str]], runs: dict[tuple[int, int], list[dict[str, str]]], every: bool) -> None:
    print("\nMOVES: number, name, length in steps; carries: how far it goes ahead; then when a limb is fast enough to hit")
    for m in moves:
        steps = round(steps_of(m))
        run = runs.get((int(m["type"]), int(m["n"])))
        text = f"  {kind_name(int(m['type']))} {m['n']:>3} {m['name']:<26} {steps:>4} steps, {float(m['frames']):>3.0f} pictures"
        if run:
            fast = [r for r in run[JUMP:] if float(r["fast"]) >= FAST]
            text += f"  carries {m['way']:>4} cm"
            if fast:
                peak = max(fast, key=lambda r: float(r["fast"]))
                out = max(fast, key=lambda r: float(r["reach"]))
                text += (f"  fast from step {fast[0]['step']} to {fast[-1]['step']}, most at {peak['step']} = picture {peak['frame']} ({peak['node'].replace('Bip01 ', '')}, {float(peak['fast']):.0f} cm a step)"
                         f", reaches {float(out['reach']):.0f} cm ahead at {out['step']}, {float(peak['low']):.0f} to {float(peak['high']):.0f} cm high")
        elif not every and not BLOWS.search(m["name"]):
            text += "  (not measured: --moves all)"
        print(text)


def show_room(place: list[str], chapter: int, room: int) -> None:
    told = game([*place, "places", "who", "triggers"])
    print(f"\nROOM {chapter}:{room}")
    places = re.findall(r"place \d+.*", told)
    for line in places[:8]:
        print("  " + line.strip())
    for line in re.findall(r"Door to room.*", told):
        print("  " + re.sub(r"; number \d+", "", line).split(", height")[0])
    waits = [line.strip() for line in told.splitlines() if re.match(r"\s+[0-9a-f]{4}\b", line)]
    if waits:
        print("  its script waits for her at (address, where, what else):")
        for line in waits[:20]:
            print("    " + line[:170])


def meanings(source: Path) -> dict[tuple[int, int], str]:
    """(native, first argument) -> what the source says about it."""
    text = (source / "src/sequence/seqcall.cpp").read_text(errors="replace")
    found: dict[tuple[int, int], str] = {}
    for m in re.finditer(r"seqFunc(\d{3})\([^)]*\)\s*\{(.*?)\n\}", text, re.S):
        for case in re.finditer(r"case (\d+|0x[0-9a-f]+):\s*//\s*(.+)", m[2]):
            found[int(m[1]), int(case[1], 0)] = case[2].strip()
    for m in re.finditer(r"((?://[^\n]*\n)+)(?:static )?intptr_t seqFunc(\d{3})", text):
        note = " ".join(line.lstrip("/ ") for line in m[1].splitlines() if "ROR 0x" not in line and "───" not in line and "callcheck" not in line)
        if note.strip():
            found.setdefault((int(m[2]), -1), note.strip()[:110])
    return found


def show_script(source: Path, data: Path, chapter: int, room: int) -> None:
    print(f"\nSCRIPT of room {chapter}:{room}: the functions in which the story moves on, somebody speaks, or an enemy is asked for")
    done = subprocess.run([sys.executable, "seqdis.py", f"W{chapter:03d}", f"A{room:03d}"], cwd=source / "tools/reverse", env={**os.environ, "ROSEPAN_DATA": str(data)},
                          capture_output=True, text=True)
    if done.returncode != 0:
        print("  can't be read:", (done.stderr or done.stdout).strip().splitlines()[-1:])
        return
    known = meanings(source)
    steps = [int(n, 16) for n in re.findall(r"(?:ori v[01],v[01],|zero,)(0x[0-9a-f]+)\b", done.stdout)]
    steps = sorted({n for n in steps if chapter * 1000 < n < chapter * 1000 + 100})
    print("  steps of the story it asks for or sets: " + (", ".join(map(str, steps)) or "none") + " (at any other step the story waits for nothing here)")
    begun: dict[int, set[str]] = {}
    for part in done.stdout.split("; ---- function ")[1:]:
        for address in re.findall(r"&0x40([0-9a-f]{4})|jal 0x0040([0-9a-f]{4})", part):
            begun.setdefault(int("".join(address), 16), set()).add(part.split()[0])
    for part in done.stdout.split("; ---- function ")[1:]:
        lines = part.splitlines()
        strings = [s for s in re.findall(r'; "(.*)"', part) if not s.startswith((">", "[playable", "[unplayable", "[Area"))]
        if not strings:
            continue
        waits, a0 = [], None
        for i, line in enumerate(lines):
            if (m := re.search(r"addiu a0,zero,(-?0x[0-9a-f]+)", line)):
                a0 = int(m[1], 16)
            if re.search(r"move a0,zero", line):
                a0 = 0
            if (m := re.search(r"native (\d+)", line)):
                native = int(m[1])
                after = lines[i + 1] if i + 1 < len(lines) else ""
                if (late := re.search(r"addiu a0,zero,(-?0x[0-9a-f]+)", after)):
                    a0 = int(late[1], 16)
                note = known.get((native, a0 if a0 is not None else -1)) or known.get((native, -1))
                if note and (not waits or waits[-1] != note):
                    waits.append(note)
        by = sorted(begun.get(int(lines[0].split()[0], 16), ()))
        print(f"  {lines[0].strip()}" + (f" (begun from {', '.join(by[:4])})" if by else "") + "  " + " | ".join(s.replace("\\n", "").replace("#n", " ") for s in strings)[:230])
        short = [w for w in waits if re.search(r"while|until|wait|enemy|life|kill|dead|object", w, re.I)]
        if short:
            print("      " + "; ".join(dict.fromkeys(short))[:330])


def show_code(source: Path, kinds: list[int]) -> None:
    for kind in kinds:
        stem = KINDS[kind][1] if kind in KINDS else None
        if stem is None or not (source / f"src/emy/{stem}.cpp").exists():
            print(f"\nCODE: no file known for type {kind}")
            continue
        code = (source / f"src/emy/{stem}.cpp").read_text(errors="replace")
        print(f"\nCODE src/emy/{stem}.cpp: the tables of 2006")
        for m in re.finditer(r"^static const (?:float|int|short|u_short|u_int|u_char)\s+(\w+)((?:\[[^\]]*\])+)\s*=\s*(\{.*?\});", code, re.M | re.S):
            values = re.sub(r"\s+", " ", m[3])
            print(f"  {m[1]}{m[2]} = {values[:190]}{' ...' if len(values) > 190 else ''}")
        print("  what its states do, as the source says it:")
        for m in re.finditer(r"((?:^//[^\n]*\n)+)\n?^int (\w+)::Exec\(\)", code, re.M):
            note = " ".join(line.lstrip("/ ") for line in m[1].splitlines() if not re.search(r"ROR 0x|───|callcheck", line))
            print(f"    {m[2]}: {note.strip()[:420]}")


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("chapter", type=int)
    parser.add_argument("room", type=int)
    parser.add_argument("step", type=int, nargs="?")
    parser.add_argument("--only", choices=PARTS, action="append")
    parser.add_argument("--moves", choices=("blows", "all"), default="blows")
    parser.add_argument("--bring", metavar="KIND")
    parser.add_argument("--before", metavar="ORDER", action="append", default=[])
    args = parser.parse_args()
    parts = args.only or PARTS
    source = playtest.game_folder()
    data = Path(json.loads(playtest.PATHS.read_text(encoding="utf-8"))["data"])

    place = [f"room {args.chapter} {args.room}" + (f" step {args.step}" if args.step else ""), "her unhurt on", *args.before]
    if args.bring:
        place.append(f"enemy 1 {args.bring}")
    enemies: list[dict[str, str]] = []
    if set(parts) & {"who", "moves", "code"}:
        told = game([*place, "wait 0.3", "scan"])
        enemies = [fields(line) for line in re.findall(r"scan enemy (.*)", told)]
        moves = [fields(line) for line in re.findall(r"scan move (.*)", told)]
        if not enemies:
            print("Nobody is there" + ("; what went wrong: " + " / ".join(re.findall(r"NO .*", told)) if "NO " in told else ". --before brings the scene to where he is, --bring puts one there."))
        elif "who" in parts:
            show_who(enemies)
        if enemies and "moves" in parts:
            pace = {e["type"]: e["pace"] for e in enemies}
            for m in moves:
                m["pace"] = pace.get(m["type"], "1")
            chosen = [m for m in moves if args.moves == "all" or BLOWS.search(m["name"])]
            runs = {}
            for kind in dict.fromkeys(m["type"] for m in chosen):
                runs |= measure(place, [m for m in chosen if m["type"] == kind])
            show_moves(moves, runs, args.moves == "all")
    if "room" in parts:
        show_room(place, args.chapter, args.room)
    if "script" in parts:
        show_script(source, data, args.chapter, args.room)
    if "code" in parts and enemies:
        show_code(source, sorted({int(e["type"]) for e in enemies}))


if __name__ == "__main__":
    main()
