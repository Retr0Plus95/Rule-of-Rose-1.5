#!/usr/bin/env python3
"""The list of every room and how far testing it has come: tests/rooms.tsv.

Usage:
    python tools/rooms.py                 how many rooms are done, per chapter
    python tools/rooms.py add-log LOG…    add the rooms a hidden test visited (ROSEPAN_EVENT_TEST=rooms:1, see playtest.py)

Two columns say how a room is: `loads` comes from the hidden test (yes / waits / ""), `played` from a person who walked
through it (ok / broken / ""), with a note. The menu writes the second one.
"""

from __future__ import annotations

import csv
import re
import sys
from pathlib import Path

FILE = Path(__file__).resolve().parent.parent / "tests/rooms.tsv"
COLUMNS = ("chapter", "room", "loads", "played", "note")


def load(path: Path = FILE) -> dict[tuple[int, int], dict[str, str]]:
    if not path.is_file():
        return {}
    with path.open(encoding="utf-8", newline="") as f:
        return {(int(r["chapter"]), int(r["room"])): r for r in csv.DictReader(f, delimiter="\t", quoting=csv.QUOTE_NONE)}


def save(rooms: dict[tuple[int, int], dict[str, str]], path: Path = FILE) -> None:
    new = path.with_suffix(".new")
    with new.open("w", encoding="utf-8", newline="") as f:
        out = csv.DictWriter(f, COLUMNS, delimiter="\t", lineterminator="\n", restval="",
                             quoting=csv.QUOTE_NONE, quotechar=None)
        out.writeheader()
        out.writerows(rooms[key] for key in sorted(rooms))
    new.replace(path)


def mark(chapter: int, room: int, path: Path = FILE, **what: str) -> None:
    rooms = load(path)
    row = rooms.setdefault((chapter, room), {"chapter": str(chapter), "room": str(room)})
    row.update({k: " ".join(v.split()) for k, v in what.items()})       # one line, no tabs
    save(rooms, path)


def next_room(chapter: int, after: int, path: Path = FILE) -> int | None:
    """The next room of the chapter nobody has played yet, starting over at its end."""
    left = sorted(room for (c, room), row in load(path).items() if c == chapter and not row.get("played"))
    return next((r for r in left if r > after), left[0] if left else None)


def progress(chapter: int, path: Path = FILE) -> str:
    rows = [row for (c, _), row in load(path).items() if c == chapter]
    broken = sum(row.get("played") == "broken" for row in rows)
    done = sum(bool(row.get("played")) for row in rows)
    return f"Chapter {chapter}: {done} of {len(rows)} rooms played" + (f", {broken} broken" if broken else "")


def add_log(text: str, path: Path = FILE) -> int:
    """Rooms from a sweep's log: "sweep: 26/102 A030 …" goes in, "sweep: left W002 room 30 … arrived" came out."""
    rooms, chapter, seen = load(path), None, 0
    for line in text.splitlines():
        left = re.search(r"sweep: left W(\d+) room (\d+) .*?: ?(arrived|still waiting)", line)
        if left:
            chapter, room = int(left[1]), int(left[2])
            row = rooms.setdefault((chapter, room), {"chapter": str(chapter), "room": str(room)})
            row["loads"] = "yes" if left[3] == "arrived" else "waits"
            seen += 1
    save(rooms, path)
    return seen


def main(words: list[str]) -> int:
    if words and words[0] == "add-log":
        for name in words[1:]:
            print(f"{add_log(Path(name).read_text(encoding='utf-8', errors='replace'))} rooms from {name}")
    elif words:
        print(__doc__.strip())
        return 2
    for chapter in sorted({c for c, _ in load()}):
        print(progress(chapter))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
