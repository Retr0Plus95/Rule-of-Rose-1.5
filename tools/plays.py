#!/usr/bin/env python3
"""The tests that can be played again: short pieces of play, each with comments on what to improve.

ROR's Tests page records, plays and comments on them. They live in tests/plays.tsv and tests/comments.tsv.

Usage:
    python3 tools/plays.py                                       the list, with the open comments
    python3 tools/plays.py add "NAME" 1:171 "0:LSUP*60,70:L3*3"  a test from written presses: frame, button, * how many frames
    python3 tools/plays.py play 3                                show it in the test window, again and again
    python3 tools/plays.py run 3 [FOLDER]                        the same, and print what the game logged in one pass;
                                                                 its pictures, several a second, go to the folder
    python3 tools/plays.py comment 3 "turns too stiffly"
"""

from __future__ import annotations

import csv
import re
import shutil
import subprocess
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import playtest

ROOT = Path(__file__).resolve().parent.parent
PLAYS, COMMENTS = ROOT / "tests/plays.tsv", ROOT / "tests/comments.tsv"
PLAY_COLUMNS = ("id", "name", "chapter", "room", "feel", "made", "script")
COMMENT_COLUMNS = ("play", "when", "done", "text")
ORDER = playtest.HOME / "play.txt"          # what the test window should play now; the game looks at it three times a second
LOG = playtest.HOME / "test-log.txt"        # where the test window's log is

# The pad as the game reads it: a pressed button's bit is 0, a stick at rest is 0x7f.
BUTTONS = {name: 1 << bit for name, bit in dict(UP=12, DOWN=14, LEFT=15, RIGHT=13, TRIANGLE=4, CROSS=6, SQUARE=7, CIRCLE=5, L1=2,
                                                L2=0, R1=3, R2=1, START=11, SELECT=8, L3=9, R3=10).items()}
STICK = {"LSUP": (5, 0x00), "LSDOWN": (5, 0xFF), "LSLEFT": (4, 0x00), "LSRIGHT": (4, 0xFF),
         "RSUP": (3, 0x00), "RSDOWN": (3, 0xFF), "RSLEFT": (2, 0x00), "RSRIGHT": (2, 0xFF)}
STEP = re.compile(r"[0-9a-f]{12}\*[1-9]\d{0,4}")


def load(path: Path, columns: tuple[str, ...]) -> list[dict[str, str]]:
    if not path.is_file():
        return []
    with path.open(encoding="utf-8", newline="") as f:
        return [{c: row.get(c) or "" for c in columns} for row in csv.DictReader(f, delimiter="\t", quoting=csv.QUOTE_NONE)]


def save(path: Path, columns: tuple[str, ...], rows: list[dict[str, str]]) -> None:
    new = path.with_suffix(".new")
    with new.open("w", encoding="utf-8", newline="") as f:
        out = csv.DictWriter(f, columns, delimiter="\t", lineterminator="\n", quoting=csv.QUOTE_NONE, quotechar=None)
        out.writeheader()
        out.writerows(rows)
    new.replace(path)


def words(text: str, longest: int) -> str:
    """One line without tabs: it goes into a table."""
    return " ".join(text.split())[:longest]


def script(presses: str) -> str:
    """Written presses, "0:LSUP*60,70:L3*3", as the pad's bytes: "fffff7f7f00*60,…"."""
    held: list[tuple[int, int, str]] = []
    for press in presses.replace(" ", "").split(","):
        match = re.fullmatch(r"(\d+):([A-Z0-9]+)(?:\*(\d+))?", press)
        if not match or match[2] not in BUTTONS and match[2] not in STICK:
            raise ValueError(f"Not a press: {press!r}. Say frame:BUTTON*frames, such as 0:LSUP*60.")
        held.append((int(match[1]), int(match[1]) + int(match[3] or 3), match[2]))
    edges = sorted({0, *(t for start, end, _ in held for t in (start, end))})
    steps = []
    for start, end in zip(edges, edges[1:]):
        pad, bits = [0xFF, 0xFF, 0x7F, 0x7F, 0x7F, 0x7F], 0xFFFF
        for on, off, name in held:
            if on <= start < off:
                if name in STICK:
                    pad[STICK[name][0]] = STICK[name][1]
                else:
                    bits &= ~BUTTONS[name]
        pad[:2] = bits >> 8, bits & 0xFF
        steps.append(bytes(pad).hex() + f"*{end - start}")
    return ",".join(steps)


def add(name: str, chapter: int, room: int, feel: str, steps: str, path: Path | None = None) -> str:
    """Put a test on the list. Returns its number."""
    path = path or PLAYS
    if not steps or not all(STEP.fullmatch(s) for s in steps.split(",")):
        raise ValueError("Nothing was recorded.")
    rows = load(path, PLAY_COLUMNS)
    number = str(max((int(r["id"]) for r in rows), default=0) + 1)
    rows.append({"id": number, "name": words(name, 80) or f"Test {number}", "chapter": str(chapter), "room": str(room),
                 "feel": words(feel, 200), "made": time.strftime("%Y-%m-%d %H:%M"), "script": steps})
    save(path, PLAY_COLUMNS, rows)
    return number


def find(number: str) -> dict[str, str]:
    for row in load(PLAYS, PLAY_COLUMNS):
        if row["id"] == number:
            return row
    raise ValueError(f"There is no test {number}.")


def remove(number: str) -> None:
    save(PLAYS, PLAY_COLUMNS, [r for r in load(PLAYS, PLAY_COLUMNS) if r["id"] != number])
    save(COMMENTS, COMMENT_COLUMNS, [c for c in load(COMMENTS, COMMENT_COLUMNS) if c["play"] != number])


def comment(number: str, text: str) -> None:
    find(number)
    if not words(text, 500):
        raise ValueError("Write the comment first.")
    rows = load(COMMENTS, COMMENT_COLUMNS)
    rows.append({"play": number, "when": time.strftime("%Y-%m-%d %H:%M"), "done": "", "text": words(text, 500)})
    save(COMMENTS, COMMENT_COLUMNS, rows)


def settle(number: str, text: str, done: bool) -> None:
    rows = load(COMMENTS, COMMENT_COLUMNS)
    for row in rows:
        if (row["play"], row["text"]) == (number, text):
            row["done"] = "yes" if done else ""
    save(COMMENTS, COMMENT_COLUMNS, rows)


def order(number: str | None) -> None:
    """Tell the test window what to play from now on; None: walk through the rooms."""
    cells = [str(time.time_ns())]
    if number is None:
        cells.append("wander")
    else:
        row = find(number)
        cells += ["play", *(row[c] for c in ("id", "name", "chapter", "room", "feel", "script"))]
    new = ORDER.with_suffix(".new")
    playtest.HOME.mkdir(parents=True, exist_ok=True)
    new.write_text("\t".join(cells) + ";\n", encoding="utf-8")
    new.replace(ORDER)


def window() -> None:
    """The tester and, unless somebody closed it, the window that shows it. Both only when they aren't there yet."""
    if playtest.WATCH.exists():
        import testwindow           # it needs this file too
        testwindow.start()
    subprocess.Popen([sys.executable, str(ROOT / "tools/tester.py")], start_new_session=True, stdin=subprocess.DEVNULL,
                     stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)


def run(number: str, pictures: Path | None = None, seconds: int = 110) -> int:
    """Play it in the test window and print what the game logged in one whole pass."""
    before = Path(LOG.read_text(encoding="utf-8").strip()) if LOG.is_file() else Path("none")
    size = before.stat().st_size if before.is_file() else 0
    order(number)
    window()
    until = time.time() + seconds
    while time.time() < until:
        time.sleep(0.5)
        log = Path(LOG.read_text(encoding="utf-8").strip()) if LOG.is_file() else Path("none")
        if not log.is_file():
            continue
        with log.open("rb") as f:
            f.seek(size if log == before else 0)
            text = f.read().decode("utf-8", "replace")
        match = re.search(rf"^ror15play start {number}$(.*?)^ror15play end {number}$", text, re.M | re.S)
        if match:
            print(match[1].strip())
            if pictures:
                pictures.mkdir(parents=True, exist_ok=True)
                for name in re.findall(r"\[shot\] (\S+\.png)$", match[1], re.M):
                    if Path(name).is_file():
                        shutil.copy(name, pictures)
            return 0
    print("It didn't finish in time. Is the test window open?", file=sys.stderr)
    return 1


def show() -> None:
    comments = load(COMMENTS, COMMENT_COLUMNS)
    for row in load(PLAYS, PLAY_COLUMNS):
        frames = sum(int(s.split("*")[1]) for s in row["script"].split(","))
        print(f"{row['id']:>3}  {row['chapter']}:{row['room']}  {frames / 30:.0f} s  {row['name']}")
        for c in comments:
            if c["play"] == row["id"] and not c["done"]:
                print(f"       - {c['text']}  ({c['when']})")


def main(argv: list[str]) -> int:
    match argv:
        case []:
            show()
        case ["add", name, place, presses, *feel] if re.fullmatch(r"\d+:\d+", place):
            print(add(name, *map(int, place.split(":")), " ".join(feel), script(presses)))
        case ["play", number]:
            order(number)
            window()
        case ["run", number, *folder] if len(folder) < 2:
            return run(number, Path(folder[0]) if folder else None)
        case ["comment", number, text]:
            comment(number, text)
        case _:
            print(__doc__.strip())
            return 2
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main(sys.argv[1:]))
    except ValueError as e:
        sys.exit(str(e))
