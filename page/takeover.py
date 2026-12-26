#!/usr/bin/env python3
"""Brings our own code over from the working folders: only what page/allowed.txt names, and only when nothing in it is doubtful.

    python3 page/takeover.py --game DIR --tools DIR --words FILE            take over anew
    python3 page/takeover.py --game DIR --tools DIR --words FILE --look     only say what would happen

FILE holds words that must never be public, one pattern a line; it stays outside of this repository. General patterns are in page/private.py,
the same ones the check on GitHub uses. Is anything doubtful, it names file and line, changes nothing, and ends with 1.

A folder under git gives its last commit, never work that isn't finished. What lies between the marks "public: leave out" and
"public: go on" in a source is cut out. In ROADMAP.md it carries over ticks and "Now", never text: --roadmap FILE is the private one,
--keys FILE says which of its lines belongs to which of ours. It never ticks anything that isn't ticked there.
"""

from __future__ import annotations

import argparse
import fnmatch
import re
import subprocess
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import private

ROOT = Path(__file__).resolve().parent.parent
OURS = ("src/ror15", "tools", "tests", "art", "mods")                    # all of it comes from there: what isn't allowed any more goes
OWN = {"tests/test_page.py"}                                             # but these were written here
OUT, ON = re.compile(r"\bpublic: leave out\b"), re.compile(r"\bpublic: go on\b")


class Source:
    """A working folder: its last commit, or simply its files when it isn't under git."""

    def __init__(self, folder: Path):
        self.folder = folder
        names = self.git("ls-tree", "-r", "-z", "--name-only", "HEAD") if (folder / ".git").exists() else None
        self.names = [n for n in names.decode().split("\0") if n] if names is not None else \
                     [str(p.relative_to(folder)) for p in sorted(folder.rglob("*")) if p.is_file()]
        self.committed = names is not None

    def git(self, *words: str) -> bytes:
        return subprocess.run(["git", "-C", str(self.folder), *words], check=True, capture_output=True).stdout

    def read(self, name: str) -> bytes:
        return self.git("show", f"HEAD:{name}") if self.committed else (self.folder / name).read_bytes()


def allowed(sources: dict[str, Source]) -> dict[str, tuple[str, str]]:
    """Our path: whose file it is."""
    found: dict[str, tuple[str, str]] = {}
    for number, line in enumerate((ROOT / "page/allowed.txt").read_text().splitlines(), 1):
        words = line.split("#")[0].split()
        if not words:
            continue
        if words[0] not in sources or len(words) not in (2, 3) or (len(words) == 3 and words[1] != "-"):
            sys.exit(f"page/allowed.txt:{number}: not understood: {line}")
        fits = [n for n in sources[words[0]].names if fnmatch.fnmatchcase(n, words[-1]) and n.count("/") == words[-1].count("/")]
        if not fits:
            sys.exit(f"page/allowed.txt:{number}: there is no {words[-1]} any more")
        for name in fits:
            if len(words) == 3:
                found.pop(name, None)
            else:
                found[name] = (words[0], name)
    return found


def cut(name: str, text: str) -> tuple[str, int]:
    """Without what lies between the marks, and how many lines that were."""
    kept, out, gone = [], 0, 0
    for number, line in enumerate(text.splitlines(True), 1):
        if OUT.search(line):
            if out:
                raise ValueError(f"{name}:{number}: \"leave out\" twice, without \"go on\" between")
            out = number
        elif ON.search(line):
            if not out:
                raise ValueError(f"{name}:{number}: \"go on\" without \"leave out\"")
            out = 0
        elif out:
            gone += 1
        else:
            kept.append(line)
    if out:
        raise ValueError(f"{name}:{out}: \"leave out\" never ends")
    return "".join(kept), gone


def plain(words: str) -> str:
    return re.sub(r"\W+", " ", words).strip().lower()


# The PC's list of keys names our lines as they were first. These have other words since the roadmap is sorted by what it is about.
SAID_ANEW = {
    "Our test program gets through each chapter, from start to end": "Our test program gets through chapters 1 to 3, each from start to end",
    "Fair fights up to there, the first boss too": "Fair fights in chapters 1 to 3, the first boss too",
}

# One line of ours that became two, and how the lines there begin that they belong to. The list of keys still names the one.
NOW_TWO = {"A treasure hunt in chapter 1, and hide and seek upstairs": (("A treasure hunt in chapter 1", "The treasure hunt"), ("Hide and seek upstairs", "Hide and seek"))}


def carry(text: str, theirs: str, keys: str) -> tuple[str, list[str]]:
    """Our roadmap with their ticks and their "Now". What changed, in words."""
    state = []                                                          # its words, done, whether it is what goes on now
    for m in re.finditer(r"^\s*- \[([ x])\] (\*\*Now:\*\* )?(.+)$", theirs, re.M):
        state.append((plain(m[3]), m[1] == "x", bool(m[2])))
    said, pairs = [], []
    for number, line in enumerate(keys.splitlines(), 1):
        if not line.strip() or line.startswith("#"):
            continue
        ours, _, begins = line.partition("\t")
        two = next((two for old, two in NOW_TWO.items() if ours and old.startswith(ours) and two[1][0] in text), ((ours, begins),))
        pairs += [(number, line, *pair) for pair in two if pair not in [p[2:] for p in pairs]]
    for number, line, ours, begins in pairs:
        ours = next((new for old, new in SAID_ANEW.items() if ours and old.startswith(ours) and new in text), ours)
        here = re.search(rf"^- \[([ x])\] (\*\*Now:\*\* )?({re.escape(ours)}.*)$", text, re.M)
        there = [(done, now) for words, done, now in state if words.startswith(plain(begins))]
        if here is None or len(there) != 1 or not plain(begins):
            raise ValueError(f"roadmap keys, line {number}: {'our line is gone' if here is None else f'{len(there)} lines there begin so'}: {line}")
        done, now = there[0][0], there[0][1] and not there[0][0]
        fresh = f"- [{'x' if done else ' '}] {'**Now:** ' if now else ''}{here[3]}"
        if fresh != here[0]:
            said.append(f"{'done' if done else 'now' if now else 'open'}: {ours}")
            text = text[:here.start()] + fresh + text[here.end():]
    return text, said


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    for name in ("game", "tools", "words"):
        parser.add_argument(f"--{name}", type=Path, required=True)
    parser.add_argument("--roadmap", type=Path)
    parser.add_argument("--keys", type=Path)
    parser.add_argument("--look", action="store_true")
    args = parser.parse_args()
    sources = {"game": Source(args.game), "tools": Source(args.tools)}
    more = [line for line in args.words.read_text().splitlines() if line.strip() and not line.startswith("#")]
    doubts, new, cuts = [], {}, 0
    for name, (where, path) in sorted(allowed(sources).items()):
        data = sources[where].read(path)
        try:
            text, gone = cut(name, data.decode("utf-8"))
            cuts += gone
            data = text.encode("utf-8")
        except UnicodeDecodeError:
            pass                                                        # no text: private.py looks through its bytes
        except ValueError as wrong:
            doubts.append(str(wrong))
        doubts += private.look(name, data, more)
        new[name] = data
    roadmap, said = (ROOT / "ROADMAP.md").read_text(), []
    if args.roadmap and args.keys:
        try:
            roadmap, said = carry(roadmap, args.roadmap.read_text(), args.keys.read_text())
        except ValueError as wrong:
            doubts.append(str(wrong))
    for doubt in doubts:
        print(doubt)
    if doubts:
        print(f"{len(doubts)} doubtful places. Nothing was changed.")
        return 1
    here = {str(p.relative_to(ROOT)) for folder in OURS for p in (ROOT / folder).rglob("*") if p.is_file() and "__pycache__" not in p.parts}
    gone = sorted(here - set(new) - OWN)
    fresh = [n for n, data in new.items() if not (ROOT / n).is_file() or (ROOT / n).read_bytes() != data]
    if not args.look:
        for name in fresh:
            (ROOT / name).parent.mkdir(parents=True, exist_ok=True)
            (ROOT / name).write_bytes(new[name])
        for name in gone:
            (ROOT / name).unlink()
        (ROOT / "ROADMAP.md").write_text(roadmap)
    print(f"{len(new)} files are allowed, {len(fresh)} {'would be' if args.look else 'were'} brought over, {len(gone)} went, {cuts} lines were left out at the marks.")
    for line in said:
        print("Roadmap,", line)
    return 0


if __name__ == "__main__":
    sys.exit(main())
