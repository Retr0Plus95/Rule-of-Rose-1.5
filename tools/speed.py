#!/usr/bin/env python3
"""How smoothly every room, scene and test runs: tests/speed.tsv. The tester writes it while it plays (src/ror15/watch.cpp measures).

Usage:
    python3 tools/speed.py              the slowest places
    python3 tools/speed.py 40           more of them
    python3 tools/speed.py 1:171        everything about one room

low is what a player feels: one picture in a hundred comes slower than that. late counts pictures that missed their turn, own
those of them the game itself was too slow for; the others waited for the graphics card, a file, or a busy PC. usual is the
game's normal work on a picture in ms: over 16.7 it can't reach 60 a second. busy: other programs were running, so only own
and usual say something.
"""

from __future__ import annotations

import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import plays

FILE = plays.ROOT / "tests/speed.tsv"
COLUMNS = ("chapter", "room", "kind", "id", "average", "low", "late", "own", "pictures", "worst", "work", "x", "z", "usual", "why", "busy",
           "before", "version", "when")
LINE = re.compile(r"^ror15speed (\d+) (\d+) (room|scene|test) (\S+) average ([\d.]+) low ([\d.]+) late (\d+) own (\d+) long \d+ of (\d+) "
                  r"worst (\d+) work (\d+) at (-?\d+) (-?\d+) usual ([\d.]+) why (.+)$")
SAME = 6.0                      # pictures a second: less is only chance
OWN_FAULT = 0.01                # so many of its pictures late by its own work: worth fixing


def read(line: str) -> dict[str, str] | None:
    """One line of the game's log."""
    if not (m := LINE.match(line)):
        return None
    row = dict(zip(("chapter", "room", "kind", "id", "average", "low", "late", "own", "pictures", "worst", "work", "x", "z", "usual", "why"), m.groups()))
    if row["kind"] != "test":
        row["id"] = ""
    row["why"] = re.sub(r"^read .*/", "read ", row["why"]).replace("\t", " ")[:60]
    return row


def key(row: dict[str, str]) -> tuple[str, ...]:
    return row["chapter"], row["room"], row["kind"], row["id"]


def keep(new: dict[str, str], version: str, busy: bool, when: str, path: Path = FILE) -> dict[str, str]:
    """The newest measurement of a place stays; one from a busy PC never replaces a good one of the same version."""
    rows = plays.load(path, COLUMNS)
    old = next((r for r in rows if key(r) == key(new)), None)
    new = {**new, "busy": "yes" if busy else "", "version": version, "when": when, "before": ""}
    if old:
        if busy and not old["busy"] and old["version"] == version:
            return old
        same = abs(float(old["low"]) - float(new["low"])) < SAME and too_slow(old) == too_slow(new)
        if same and (busy or not old["busy"]):
            return old                          # the list only changes when a place does
        new["before"] = old["before"] if old["version"] == version or old["busy"] else old["low"]
    rows = [r for r in rows if key(r) != key(new)] + [new]
    plays.save(path, COLUMNS, sorted(rows, key=lambda r: (int(r["chapter"]), int(r["room"]), r["kind"], r["id"])))
    return new


def too_slow(row: dict[str, str]) -> bool:
    """By its own work, whatever else runs on the PC."""
    return int(row["pictures"]) >= 300 and int(row["own"]) >= max(3, int(row["pictures"]) * OWN_FAULT)


def words(row: dict[str, str]) -> str:
    kind = {"room": "", "scene": "a scene", "test": f"test {row['id']}"}[row["kind"]]
    return (f"{row['chapter']}:{row['room']:<4} {kind:9} slowest {row['low']:>4}, average {row['average']:>4}, late {row['late']:>3} (own {row['own']}) of {row['pictures']}, "
            f"longest {row['worst']} ms at {row['x']} {row['z']}: {row['why']}; usual work {row['usual']} ms"
            + (f", was {row['before']}" if row["before"] else "") + ("  [busy PC]" if row["busy"] else ""))


def main(argv: list[str]) -> int:
    rows = plays.load(FILE, COLUMNS)
    if argv and ":" in argv[0]:
        rows = [r for r in rows if f"{r['chapter']}:{r['room']}" == argv[0]]
    elif argv and not argv[0].isdigit():
        print(__doc__.strip())
        return 2
    rows.sort(key=lambda r: (-int(r["own"]) / max(1, int(r["pictures"])), bool(r["busy"]), float(r["low"])))
    for row in rows[:int(argv[0]) if argv and argv[0].isdigit() else 20]:
        print(words(row))
    if not rows:
        print("Nothing is measured yet.")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
