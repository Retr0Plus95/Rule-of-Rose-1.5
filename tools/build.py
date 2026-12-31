#!/usr/bin/env python3
"""Build the game that belongs to this folder, then run quick tests. One build at a time on this PC, whoever asks.

    python3 tools/build.py                          # build only
    python3 tools/build.py step-aside dive          # build, then these tests of tests/play
    python3 tools/build.py --changed                # build, then the tests that touch what has changed (tools/touch.py)
    python3 tools/build.py --all                    # build, then all quick tests
    python3 tools/build.py --watched [TEST...]      # the program with the address sanitizer beside it, RosePan-watched, for a crash that comes once in a hundred rounds.
                                                    # What it sees goes into watched.txt.NUMBER in build/watched; play with it yourself: ROR15_PROGRAM=RosePan-watched

Rule-of-Rose-1.5 builds RosePan, Rule-of-Rose-1.5-NAME builds RosePan-NAME. New source files are found by themselves.
Only errors are printed; everything the compiler said stands in ~/.local/share/rule-of-rose-1.5/build-logs/.
"""
from __future__ import annotations

import argparse
import contextlib
import fcntl
import os
import shutil
import signal
import subprocess
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import gently
import playtest
import whose

TOOLS = Path.home() / ".local/share/ror-build/bin"
LOGS = playtest.HOME.parent / "build-logs"


QUEUE = LOGS / "queue"                          # one small file for everybody who builds or waits: folder, asked, began (0: it waits)


def waiting() -> list[tuple[str, int, int]]:
    """Who builds and who waits, in their order. The Team page says it in words."""
    rows = []
    for card in (c for c in QUEUE.glob("*") if c.name.isdigit()):
        try:
            folder, asked, began = card.read_text(encoding="utf-8").split("\t")
            os.kill(int(card.name), 0)
            rows.append((folder, int(asked), int(began)))
        except (OSError, ValueError):           # it is over, or was stopped halfway
            card.unlink(missing_ok=True)
    return sorted(rows, key=lambda row: (row[2] == 0, row[1]))


def build(folder: Path, jobs: int, watched: bool = False) -> bool:
    QUEUE.mkdir(parents=True, exist_ok=True)
    card, asked = QUEUE / str(os.getpid()), int(time.time())

    def write(began: int) -> None:              # whole or not at all: others read it at any moment
        fresh = card.with_suffix(".new")
        fresh.write_text(f"{folder.name}\t{asked}\t{began}", encoding="utf-8")
        fresh.replace(card)

    write(0)
    try:
        return build_now(folder, jobs, lambda: write(int(time.time())), watched)
    finally:
        card.unlink(missing_ok=True)


def run(command: list[str], folder: Path, env: dict, out) -> bool:
    """In a session of its own, so all of it gives way to the game somebody plays (gently.behind). It ends with this program."""
    made = subprocess.Popen(command, cwd=folder, env=env, stdout=out, stderr=out, start_new_session=True)
    try:
        gently.behind(made.pid)
        return made.wait() == 0
    finally:
        if made.poll() is None:
            os.killpg(made.pid, signal.SIGTERM)


def version(folder: Path) -> None:
    """Beside the program: the commit it was built from, how many files were changed since, and when. A mark writes it down (src/ror15/report.cpp)."""
    def git(*words: str) -> str:
        return subprocess.run(["git", "-C", str(folder), *words], capture_output=True, text=True, check=False).stdout.strip()
    program = folder / "build/RosePan/RosePan"
    if program.is_file():
        changed = len([line for line in git("status", "--porcelain", "--", "src").splitlines() if line])
        (program.parent / "version.txt").write_text(f"{git('rev-parse', '--short', 'HEAD') or 'unknown'} {changed} {int(program.stat().st_mtime)}\n", encoding="utf-8")


WATCHED_FLAGS = "-fsanitize=address -fsanitize-recover=address -fno-omit-frame-pointer -g1"


def build_now(folder: Path, jobs: int, begins, watched: bool = False) -> bool:
    env = {**os.environ, "PATH": f"{TOOLS}:{os.environ['PATH']}"}
    LOGS.mkdir(parents=True, exist_ok=True)
    log, cache = LOGS / f"{folder.name}.txt", TOOLS / "ror-ccache"
    place = "build/watched" if watched else "build"
    with (LOGS / "one-at-a-time.lock").open("a", encoding="utf-8") as lock, contextlib.ExitStack() as held:
        asked = time.monotonic()
        fcntl.flock(lock, fcntl.LOCK_EX)
        held.enter_context(gently.alone("a build"))
        gently.close_idle()
        if (waited := time.monotonic() - asked) > 2:
            print(f"waited {waited:.0f} s for another build")
        began = time.monotonic()
        begins()
        with log.open("w", encoding="utf-8") as out:
            configure = ["cmake", "-G", "Ninja", "-S", ".", "-B", place, f"-DCMAKE_C_COMPILER_LAUNCHER={cache}", f"-DCMAKE_CXX_COMPILER_LAUNCHER={cache}"]
            if not (folder / place / "CMakeCache.txt").is_file():
                # the first time: as the main folder is built, with the libraries it has already fetched, so nothing is downloaded or built twice
                main = playtest.main_folder() / "build"
                known = [line.split("=", 1) for line in (main / "CMakeCache.txt").read_text(encoding="utf-8").splitlines() if "=" in line and ":" in line.split("=", 1)[0]]
                configure += [f"-D{name}={value}" for name, value in known if name.startswith("CMAKE_BUILD_TYPE:") or (name.startswith("ROSEPAN_") and name.endswith(":BOOL"))]
                configure += [f"-DFETCHCONTENT_SOURCE_DIR_{source.name.removesuffix('-src').upper()}={source}" for source in (main / "_deps").glob("*-src")]
                if watched:
                    configure += [f"-DCMAKE_{what}_FLAGS={WATCHED_FLAGS}" for what in ("C", "CXX")] + ["-DCMAKE_CXX_FLAGS_RELEASE=-O1 -DNDEBUG", "-DCMAKE_EXE_LINKER_FLAGS=-fsanitize=address"]
            good = all(run(command, folder, env, out)
                       for command in (configure, ["nice", "ninja", "-k", "0", "-j", str(jobs or gently.jobs()), "-C", place]))
    if good and watched:
        shutil.copy2(folder / place / "RosePan/RosePan", folder / "build/RosePan/RosePan-watched")
        print(f"built {folder.name}, watched, in {time.monotonic() - began:.0f} s")
        return True
    if good:
        version(folder)
        if folder == playtest.main_folder():        # a joined state: tests can be played with it later (tools/game.py whose)
            whose.keep(folder)
        print(f"built {folder.name} in {time.monotonic() - began:.0f} s")
        return True
    wrong = [line for line in log.read_text(encoding="utf-8", errors="replace").splitlines() if any(word in line for word in ("error", "FAILED", "undefined", "Error"))]
    print("\n".join(line[:240] for line in wrong[:25]) or f"see {log}")
    print(f"NOT BUILT {folder.name}")
    return False


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("tests", nargs="*")
    parser.add_argument("--all", action="store_true", help="all quick tests afterwards")
    parser.add_argument("--changed", action="store_true", help="the tests that touch what has changed")
    parser.add_argument("--jobs", type=int, default=0, help="threads; without it 6, and 2 while somebody plays")
    parser.add_argument("--watched", action="store_true", help="the program with the address sanitizer, in a folder of its own")
    args = parser.parse_args()
    signal.signal(signal.SIGTERM, lambda *_: sys.exit(143))     # "timeout" asks like that: the build ends too
    if not build(playtest.game_folder(), args.jobs, args.watched):
        return 1
    if not args.tests and not args.all and not args.changed:
        return 0
    env = dict(os.environ)
    if args.watched:            # it goes on after a fault, so one run tells all of them; the graphics driver needs the gap in the shadow
        env |= {"ROR15_PROGRAM": "RosePan-watched", "ASAN_OPTIONS": "halt_on_error=0:detect_leaks=0:protect_shadow_gap=0:alloc_dealloc_mismatch=0:"
                f"log_path={playtest.game_folder() / 'build/watched/watched.txt'}"}
    return subprocess.run([sys.executable, str(Path(__file__).with_name("game.py")), "run", *(["--changed"] if args.changed else args.tests)], env=env, check=False).returncode


if __name__ == "__main__":
    sys.exit(main())
