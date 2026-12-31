#!/usr/bin/env python3
"""Which tests touch what has changed: after a change only those need to be played, not all of them.

Usage:
    python3 tools/touch.py              # the tests that run the lines changed since the map was made, and changed places no test reaches
    python3 tools/touch.py learn        # makes the map: every quick test once, in a program that counts its lines. After each new main version
    python3 tools/build.py --changed    # what it is for: build, then play these

The map says for every test which lines of src/ror15 ran in it. It is made from a commit, so it also fits the folders of the others, whose work grew out
of that commit. A change outside src/ror15 touches everything.
"""
from __future__ import annotations

import collections
import json
import os
import re
import shlex
import shutil
import subprocess
import sys
import tempfile
import time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import gently
import playtest

OUT = playtest.HOME.parent / "touch"            # the counting program's parts, and the map
MAP = OUT / "map.json"
OURS = "src/ror15/"
PROGRAM = "RosePan-touch"
LAUNCHER = OURS + "launcher"                    # off in every test but its own, and those are click tests
Lines = dict[str, set[int]]


def git(folder: Path, *words: str) -> str:
    return subprocess.run(["git", "-C", str(folder), *words], capture_output=True, text=True, check=True).stdout


# ---- what has changed ----

def changed(diff: str) -> Lines:
    """From "git diff -U0": the lines of the old version that were changed, taken out, or stand right beside something new."""
    out: Lines = collections.defaultdict(set)
    name = ""
    for line in diff.splitlines():
        if line.startswith("--- "):
            name = line[6:] if line.startswith("--- a/") else ""
        elif line.startswith("+++ ") and not name:
            name = line[6:]                     # a new file: nothing of it is known
            out[name].add(0)
        elif m := re.match(r"@@ -(\d+)(?:,(\d+))? \+", line):
            first, many = int(m[1]), int(m[2] or 1)
            if name and first:
                out[name] |= set(range(first, first + many)) if many else {first, first + 1}
    return out


def ranges(lines: set[int]) -> str:
    out: list[list[int]] = []
    for line in sorted(lines):
        if out and out[-1][1] == line - 1:
            out[-1][1] = line
        else:
            out.append([line, line])
    return ",".join(str(a) if a == b else f"{a}-{b}" for a, b in out)


def numbers(text: str) -> set[int]:
    return {n for part in text.split(",") if part for a, _, b in [part.partition("-")] for n in range(int(a), int(b or a) + 1)}


def touched_by(where: Lines, tests: dict[str, dict[str, str]], counted: dict[str, str]) -> tuple[list[str] | None, dict[str, set[int]]]:
    """The tests that run one of these lines (None: all of them have to be played), and what no test runs. Lines without code (a comment, a brace) don't count."""
    hit, reached = set(), collections.defaultdict(set)
    for file, lines in where.items():
        if not file.startswith("src/") or file.startswith(LAUNCHER):
            continue
        if not file.startswith(OURS) or 0 in lines or file not in counted:
            if file.startswith(OURS + "ui/"):               # the windows have click tests
                continue
            return None, {}                                 # also a table like doors_leafs.inc: it is built in, and the map doesn't know it
        for name, its in tests.items():
            if file in its and (both := lines & numbers(its[file])):
                hit.add(name)
                reached[file] |= both
    missing = {file: rest for file, lines in where.items() if file in counted and (rest := (lines & numbers(counted[file])) - reached[file])}
    return sorted(hit), missing


def selection(folder: Path, tests: Path) -> tuple[list[str] | None, str]:
    """The tests to play for this folder, and why in one line. None: all."""
    if not MAP.is_file():
        return None, "there is no map yet (tools/touch.py learn)"
    known = json.loads(MAP.read_text(encoding="utf-8"))
    try:
        diff = git(folder, "diff", "-U0", known["commit"], "--", "src")
        fresh = git(folder, "ls-files", "--others", "--exclude-standard", "--", "src").split()
    except subprocess.CalledProcessError:
        return None, "this folder doesn't know the version the map was made from"
    where = changed(diff)
    for name in fresh:
        where[name].add(0)
    hit, missing = touched_by(where, known["tests"], known["counted"])
    if hit is None:
        return None, "something changed that isn't on the map"
    new = [path.stem for path in tests.glob("*.txt") if path.stem not in known["tests"] or path.stat().st_mtime > known["when"]]
    said = f"{len(where)} files have changed" + "".join(f"\n  no test runs {Path(file).name} {ranges(lines)}" for file, lines in sorted(missing.items()))
    return sorted({*hit, *new}), said


# ---- the map ----

def build(folder: Path) -> Path:
    """The same program with our files counting their lines. Only those are compiled; the rest is taken from the last build."""
    parts, program = OUT / "parts", folder / "build/RosePan" / PROGRAM
    shutil.rmtree(parts, ignore_errors=True)
    parts.mkdir(parents=True)
    env = {**os.environ, "PATH": f"{playtest.HOME.parent.parent / 'ror-build/bin'}:{os.environ['PATH']}"}
    ours, swap = [], {}
    for one in json.loads((folder / "build/compile_commands.json").read_text(encoding="utf-8")):
        if f"/{OURS}" not in one["file"]:
            continue
        words = shlex.split(one["command"])
        words = words[next(i for i, word in enumerate(words) if word.endswith(("c++", "g++", "clang++"))):]
        at = words.index("-o") + 1
        part = parts / (one["file"].split(f"/{OURS}")[1].replace("/", "_") + ".o")
        swap[words[at]] = str(part)
        words[at] = str(part)
        ours.append((words + ["--coverage", "-fprofile-update=single", "-O1", "-DROR15_TOUCH"], one["directory"]))
    with gently.alone("a build"), ThreadPoolExecutor(gently.jobs()) as pool:
        for done in pool.map(lambda one: subprocess.run(["nice", "-n", "19", *one[0]], cwd=one[1], capture_output=True, text=True, check=False), ours):
            if done.returncode:
                sys.exit(done.stderr[-800:])
        links = subprocess.run(["ninja", "-C", "build", "-t", "commands", "RosePan/RosePan"], cwd=folder, env=env, capture_output=True, text=True, check=True).stdout.splitlines()[-1]
        link = next(part for part in links.split(" && ") if " -o RosePan/RosePan " in part + " ")
        words = [swap.get(word, word) for word in shlex.split(link) if not word.startswith("-Wl,--dependency-file")]
        words[words.index("-o") + 1] = f"RosePan/{PROGRAM}"
        done = subprocess.run([*words, "--coverage"], cwd=folder / "build", capture_output=True, text=True, check=False)
        if done.returncode:
            sys.exit(done.stderr[-800:])
    for part in parts.glob("*.o"):
        part.unlink()                           # what it can count stays (.gcno)
    return program


def read(counts: Path) -> tuple[dict[str, str], dict[str, str]]:
    """What ran in one test, and what could have: file by file."""
    ran, could = collections.defaultdict(set), collections.defaultdict(set)
    said = subprocess.run(["nice", "-n", "19", "gcov", "--json-format", "--stdout", *sorted(p.name for p in counts.glob("*.gcda"))], cwd=counts, capture_output=True, check=False).stdout
    for text in said.splitlines():
        for file in json.loads(text)["files"]:
            if OURS in file["file"]:
                name = OURS + file["file"].split(OURS)[1]
                could[name] |= {line["line_number"] for line in file["lines"]}
                ran[name] |= {line["line_number"] for line in file["lines"] if line["count"]}
    return {k: ranges(v) for k, v in ran.items() if v}, {k: ranges(v) for k, v in could.items()}


def learn(names: list[str]) -> int:
    import game
    folder = playtest.game_folder()
    if git(folder, "status", "--porcelain", "--", "src").strip():
        sys.exit("Commit first: the map belongs to a commit.")
    commit, began = git(folder, "rev-parse", "HEAD").strip(), time.time()
    build(folder)
    print(f"built in {time.time() - began:.0f} s", flush=True)
    paths = [game.TESTS / f"{name}.txt" for name in names] or [path for path in sorted(game.TESTS.glob("*.txt")) if not game.is_long(path)]
    tests, counted = {}, {}
    with tempfile.TemporaryDirectory(prefix="ror15-touch-") as own, ThreadPoolExecutor(2) as pool:
        os.environ |= {"ROR15_PROGRAM": PROGRAM, "GCOV_PREFIX": own + "/now", "GCOV_PREFIX_STRIP": "99"}
        its, waiting = game.Game("touch"), {}
        its.stop()

        def counts_of(name: str) -> tuple[dict[str, str], dict[str, str]]:
            both = read(Path(own) / name)
            shutil.rmtree(Path(own) / name)
            return both

        for path in paths:
            game.play(its, path.stem, ["touched reset", *game.lines_of(path), "touched"], True, False)
            if not (now := Path(own) / "now").is_dir():
                continue                        # the game ended in the middle
            now.rename(Path(own) / path.stem)
            for part in (OUT / "parts").glob("*.gcno"):
                (Path(own) / path.stem / part.name).symlink_to(part)
            waiting[path.stem] = pool.submit(counts_of, path.stem)
        its.stop()
        for name, one in waiting.items():
            tests[name], could = one.result()
            for file, lines in could.items():
                counted[file] = ranges(numbers(counted.get(file, "")) | numbers(lines))
    if names and MAP.is_file() and (old := json.loads(MAP.read_text(encoding="utf-8")))["commit"] == commit:
        tests, counted = {**old["tests"], **tests}, {**old["counted"], **counted}
    fresh = MAP.with_suffix(".new")
    fresh.write_text(json.dumps({"commit": commit, "when": began, "tests": tests, "counted": counted}), encoding="utf-8")
    fresh.replace(MAP)
    print(f"{len(tests)} tests are on the map, {time.time() - began:.0f} s")
    return 0


def main() -> int:
    if sys.argv[1:2] == ["learn"]:
        return learn(sys.argv[2:])
    if sys.argv[1:]:
        print(__doc__.strip())
        return 0 if sys.argv[1] in ("-h", "--help") else 2
    names, why = selection(playtest.game_folder(), Path(__file__).resolve().parent.parent / "tests/play")
    print(why)
    print("All tests." if names is None else f"{len(names)} tests: {' '.join(names)}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
