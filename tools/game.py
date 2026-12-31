#!/usr/bin/env python3
"""Ask the running game, and run tests that are small text files, in one hidden game that stays open.

    python3 tools/game.py ask "room 5 171" "brown here" who       # orders and questions, one after the other
    python3 tools/game.py run brown-scent dodge                   # tests/play/NAME.txt; no name: all of them
    python3 tools/game.py run --changed                           # only the tests that touch what has changed (tools/touch.py)
    python3 tools/game.py try hits.REACH=40,55 dodge              # the test with other numbers, without building (src/ror15/tuned.h)
    python3 tools/game.py run --slow brown-scent                  # at the pace of play, to watch it in the test window
    python3 tools/game.py compare fight "set dodge = 0"           # plays it as it is and with this order: where do the two part?
    python3 tools/game.py left yard-hunt text-windows             # what the first leaves behind in the game: where does the second go another way? --long: the shortest piece of the first that does it
    python3 tools/game.py whose                                   # after a round, for each wrong test: was it wrong before the last change too? Names: only these (tools/whose.py)
    python3 tools/game.py rooms 1 2                               # goes to every room of these chapters: tests/standing.tsv
    python3 tools/game.py show dodge leap                         # for the television of the stream page: at the pace of play, only on a free place
    python3 tools/game.py stop

The first call opens the game, without a window or sound; the next ones find it open. A new build opens it anew, and it closes by
itself when nobody asks for a quarter of an hour. Between two calls it stands still. Two tests at the same time: --game b for one.

What can be said stands at the top of src/ror15/ask.cpp in the game's project; docs/11-ror.md has examples. A test is good when
every line of it is: each "expect" and "until" is a check. Words after # are for the reader.
"""
from __future__ import annotations

import argparse
import bisect
import collections
import fcntl
import functools
import json
import os
import re
import shutil
import signal
import socket
import subprocess
import sys
import threading
import time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import crash
import films
import gently
import playtest
import touch
import tuned
import watcher
import whose

ROOT = Path(__file__).resolve().parent.parent
TESTS = ROOT / "tests/play"
GAMES = playtest.HOME / "games"         # NAME.sock and NAME.json for each open game
STANDING = ROOT / "tests/standing.tsv"    # every room: how many good places, the best one, where she starts
HERE, BOTH = threading.local(), threading.Lock()   # what one test says while two are played; one at a time in the files
FEEL = "# Tests play with 1.5 as it is meant, not with the numbers ROR is set to.\nview = behind\nhints = 0\nrecord_sessions = 0\n"
QUICK = playtest.HOME / "quick.tsv"      # name, how it went, seconds, what was wrong, when
STARTS, LIMIT, TURN = 40, 170, 40                 # seconds: until it can be asked; for one call; for one turn of a round while somebody plays


def program() -> Path:
    return playtest.game_folder() / "build/RosePan" / os.environ.get("ROR15_PROGRAM", "RosePan")


class Game:
    def __init__(self, name: str = "a", its: Path | None = None, short: bool = False) -> None:
        name += playtest.suffix()           # every folder has games of its own
        self.socket, self.card = GAMES / f"{name}.sock", GAMES / f"{name}.json"
        self.name = name
        self.its = its                      # another program than this folder's (tools/whose.py)
        self.patience: float = LIMIT        # seconds for one order
        self.wrong = ""                     # the first wrong line of the last test
        self.short, self.folders = short, set[str]()        # short: only for some pictures, so its folder goes when it is closed (gently.only_for_me)

    def known(self) -> dict:
        try:
            return json.loads(self.card.read_text(encoding="utf-8"))
        except (OSError, ValueError):
            return {}

    def runs(self) -> bool:
        known = self.known()
        return bool(known) and gently.is_game(known["pid"], self.name) and self.reach() is not None

    def reach(self) -> socket.socket | None:
        line = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
        try:
            line.connect(str(self.socket))
            return line
        except OSError:
            line.close()
            return None

    def stop(self) -> None:
        known = self.known()
        if known and gently.is_game(known["pid"], self.name):
            os.kill(known["pid"], signal.SIGTERM)       # playtest.py: it closes its game
            for _ in range(60):
                if not gently.is_game(known["pid"], self.name):
                    break
                time.sleep(0.05)
        for path in (self.socket, self.card, playtest.feed_of(self.name)):
            path.unlink(missing_ok=True)
        for folder in {*self.folders, *([known["folder"]] if known.get("folder") else [])}:
            gently.clears(folder)               # only one that was short
        self.folders.clear()

    def open(self) -> dict:
        """The open game; a new one when there is none, or when it isn't the newest build."""
        known = self._open()
        if self.short and known["folder"] not in self.folders:
            gently.only_for_me(known["folder"])
            self.folders.add(known["folder"])
        return known

    def _open(self) -> dict:
        built = (self.its or program()).stat().st_mtime
        known = self.known()
        if known and known.get("built") == built and not known.get("tried") and self.runs():
            return known
        self.stop()
        GAMES.mkdir(parents=True, exist_ok=True)
        gently.make_room(self.name)             # only so many at a time, over all folders
        shutil.rmtree(GAMES / f"{self.name}-sessions", ignore_errors=True)
        said, feel = GAMES / f"{self.name}.txt", GAMES / "feel.txt"
        feel.write_text(FEEL, encoding="utf-8")
        env = {**os.environ, "ROR15_ASK": str(self.socket), "ROR15_FEEL": str(feel), "ROR15_LOG": "1", "ROSEPAN_SHOT_EVERY": "1000000000",
               "ROR15_STARTS": str(playtest.HOME / "starts"),       # the clean saves (tools/starts.py): only read
               "ROR15_SESSIONS": str(GAMES / f"{self.name}-sessions"),     # one test switches the recording on
               **({"ROR15_PROGRAM": str(self.its)} if self.its else {}),
               "ROR15_FEED": str(playtest.feed_of(self.name))}       # ROR makes this file when somebody wants to look; until then nothing is copied
        with said.open("w", encoding="utf-8") as out:
            keeper = subprocess.Popen([sys.executable, str(ROOT / "tools/playtest.py"), "--pad", "", "--hidden", "86400", "--name", "a test game", *(["--size", os.environ["ROR15_TEST_SIZE"]] if "ROR15_TEST_SIZE" in os.environ else [])],
                                      stdout=out, stderr=subprocess.STDOUT, stdin=subprocess.DEVNULL, env=env, start_new_session=True)
        end = time.monotonic() + STARTS
        while time.monotonic() < end and keeper.poll() is None:
            folder = re.search(r"^Folder: (.+)$", said.read_text(encoding="utf-8"), re.M)
            if folder and (line := self.reach()) is not None:
                line.close()
                known = {"pid": keeper.pid, "built": built, "folder": folder[1]}
                self.card.write_text(json.dumps(known), encoding="utf-8")
                return known
            time.sleep(0.05)
        if keeper.poll() is None:
            os.kill(keeper.pid, signal.SIGTERM)
        sys.exit(f"The game didn't open:\n{said.read_text(encoding='utf-8')[-600:]}")

    def tried(self, on: bool) -> None:
        """Other numbers are in it than in the source (tools/poses.py). Whoever opens it then, after somebody was stopped halfway, gets a fresh one."""
        if known := self.known():
            self.card.write_text(json.dumps({**known, "tried": on}), encoding="utf-8")

    def used_by(self, name: str) -> None:
        """The last test that was played in it, and all before it."""
        if known := self.known():
            self.card.write_text(json.dumps({**known, "used": name, "played": [*known.get("played", []), name], "doing": name, "since": int(time.time()), "count": getattr(HERE, "count", "")}), encoding="utf-8")

    def asked_by_hand(self, orders: list[str]) -> None:
        """No test, single orders: ROR shows the first ones above the picture."""
        if known := self.known():
            self.card.write_text(json.dumps({**known, "doing": "by hand: " + ", ".join(orders)[:80], "since": int(time.time()), "count": ""}), encoding="utf-8")

    def ask(self, lines: list[str], limit: float = 0):
        """Sends all lines at once and gives each back with its answer: (line, good, words, what it listed)."""
        line = self.reach()
        if line is None:
            raise ConnectionError("no game")
        line.settimeout(limit or self.patience)
        with gently.at_work(self.name), line, line.makefile("r", encoding="utf-8", errors="replace") as answers:
            line.sendall("".join(text.replace("\n", " ") + "\n" for text in lines).encode())
            for text in lines:
                listed = []
                for answer in answers:
                    if answer.startswith("  "):
                        listed.append(answer.rstrip("\n"))
                        continue
                    good, _, words = answer.rstrip("\n").partition(" ")
                    yield text, good == "ok", words, listed
                    break
                else:
                    raise ConnectionError(text)
            line.shutdown(socket.SHUT_RDWR)


def log_of(known: dict) -> Path:
    return Path(known["folder"]) / "game.log"


def why_it_ended(known: dict) -> str:
    time.sleep(0.3)
    text = log_of(known).read_text(encoding="utf-8", errors="replace")
    return crash.explain(text) or "The game ended without a word. Its log: " + str(log_of(known))


def where_time_went(ways: list[str]) -> list[str]:
    """The ways the profiler noted, as names: the share of time in each function itself, and in it with all it calls."""
    split = [way.split()[1:] for way in ways if way.strip().startswith("way")]
    table = []                                      # the whole list of names once: asking addr2line for each takes minutes
    for line in subprocess.run(["nm", "-C", "--defined-only", str(program())], capture_output=True, text=True).stdout.splitlines():
        at, kind, name = line.split(" ", 2)
        if kind in "tTwW":
            table.append((int(at, 16), name.replace("(anonymous namespace)::", "").split("(")[0]))
    table.sort()
    starts = [at for at, _ in table]

    @functools.cache
    def named_as(step: str) -> str:
        return table[max(0, bisect.bisect_right(starts, int(step, 16)) - 1)][1] if step.startswith("+0x") else step

    own, whole = collections.Counter(), collections.Counter()
    for way in split:
        named = [named_as(step) for step in way]
        own.update(named[:1])
        whole.update(set(named))
    all_of_it = max(1, len(split))
    line = lambda name, count: f"  {count * 100 / all_of_it:5.1f}%  {name[:90]}"
    return ([f"  {len(split)} ms of work. In the function itself:"] + [line(*x) for x in own.most_common(14)]
            + ["  With everything it calls:"] + [line(*x) for x in whole.most_common(45)])


def try_numbers(game: Game, words: list[str]) -> bool:
    """Plays tests with other numbers, without building. "hits.REACH=40,55" plays them twice; what stands in the source is played first. How a change is written: tools/tuned.py."""
    known = tuned.every(playtest.game_folder() / "src/ror15", program())
    was = tuned.built(program(), known)
    changes, names = [word for word in words if "=" in word or "*" in word], [word for word in words if "=" not in word and "*" not in word]
    try:
        wanted = [" ".join(row) for row in zip(*(tuned.tries(word, known) for word in changes))]
        rows = [("As it was built", {}), *((words_, tuned.changes(words_, known, was)) for words_ in wanted)]
    except tuned.Wrong as wrong:
        sys.exit(str(wrong))
    if not wanted or not names:
        sys.exit("try NAME=NUMBER[,NUMBER...] TEST...")
    good = True
    before: dict[str, tuple[float, ...]] = {}
    for words_, numbers in rows:
        orders = tuned.orders(known, {**was, **before}, {**{name: was[name] for name in before}, **numbers})
        before = numbers
        print(words_)
        for name in names:
            good &= play(game, name, [*orders, *lines_of(TESTS / f"{name}.txt")], True, False)
    game.stop()                                     # the next test gets the numbers of the source again
    return good


def lines_of(path: Path) -> list[str]:
    """The orders of a test. "like OTHER with NAME = VALUE" stands for all orders of another test, with that switch set after every "room" (which sets all switches back): one way through the game, in every view."""
    found = []
    for raw in path.read_text(encoding="utf-8").splitlines():
        line = raw.split("#")[0].strip()
        if like := re.fullmatch(r"like (\S+) with (.+)", line):
            for its in lines_of(path.with_name(f"{like[1]}.txt")):
                found += [its, f"set {like[2]}"] if its.startswith("room ") else [its]
        elif line:
            found.append(line)
    return found


def through(lines: list[str], view: str) -> list[str]:
    """The same orders in another view: eyes, behind or original."""
    out = []
    for line in lines:
        out += [f"set view = {view}"] if line.startswith("set view =") else [line, f"set view = {view}"] if line.startswith("room ") else [line]
    return out


def begins_with(path: Path, word: str) -> bool:
    return any(line.strip().lower() == f"# {word}" for line in path.read_text(encoding="utf-8").splitlines()[:5])


def is_long(path: Path) -> bool:
    """A test that begins with a line "# long": the quick round leaves it out, the night shift plays it."""
    return begins_with(path, "long")


def tell_others(name: str) -> None:
    """The tester closes its game while a test runs, as with every other test. Between them this one stands still."""
    playtest.TESTING.write_text(f"{os.getpid()}\n{name}\n", encoding="utf-8")


def took() -> dict[str, float]:
    """How long each test took last time."""
    rows = [line.split("\t") for line in (QUICK.read_text(encoding="utf-8").splitlines() if QUICK.is_file() else [])]
    return {row[0]: float(row[2]) for row in rows if len(row) == 5 and row[2]}


def remember(name: str, how: str, seconds: float, wrong: str) -> None:
    """ROR's Tests page shows how each went last (Quick). Tests that were never played stand there as well."""
    with BOTH:
        known = {row[0]: row for line in (QUICK.read_text(encoding="utf-8").splitlines() if QUICK.is_file() else []) if len(row := line.split("\t")) == 5}
        if name in (names := [path.stem for path in sorted(TESTS.glob("*.txt"))]):
            known[name] = [name, how, f"{seconds:.1f}", wrong.replace("\t", " "), time.strftime("%Y-%m-%d %H:%M")]
            fresh = QUICK.with_suffix(f".{os.getpid()}")
            fresh.write_text("".join("\t".join(known.get(n, [n, "", "", "", ""])) + "\n" for n in names), encoding="utf-8")
            fresh.replace(QUICK)


def say(words: str) -> None:
    """Two games play at once: what one test says stays together."""
    kept = getattr(HERE, "said", None)
    if kept is None:
        print(words)
    else:
        kept.append(words)


def on_one_sheet(name: str, pictures: list[Path], light: float) -> None:
    """More than one picture: all of them on one, so nobody has to open each."""
    there = [path for path in pictures if path.is_file()]
    if len(there) < 2:
        return
    out = there[0].parent / f"sheet-{re.sub(r'[^a-z0-9-]+', '-', name.lower())}.png"
    made = subprocess.run(["/usr/bin/python3", str(ROOT / "tools/sheet.py"), str(out), *map(str, there), "--light", str(light)], capture_output=True, text=True, check=False)
    say(f"  All {len(there)} pictures: {out}" if made.returncode == 0 else f"  No sheet: {made.stderr.strip()[-200:]}")


def judge(game: Game, path: Path, fast: bool, wordy: bool, light: float = 1.0) -> bool:
    """One test of a round. A wrong one leaves the game as it got stuck, so the next gets a fresh game. And it plays once more itself when
    others had used its game: right then, it is the others' fault, not the game's. That is said, for it is still something to repair."""
    if begins_with(path, "fresh"):          # what is tested happens only while the game starts
        game.stop()
    known, built = game.known(), program().stat().st_mtime
    used = known.get("used", "")
    if play(game, path.stem, lines_of(path), fast, wordy, light):
        whose.note(path.stem, True, [], "", built)
        return True
    whose.note(path.stem, False, known.get("played", []), game.wrong, built)
    game.stop()
    if not used:
        return False
    say(f"  Once more in a fresh game (before it: {used})")
    good = play(game, path.stem, lines_of(path), fast, wordy, light)
    whose.note(path.stem, good, [], game.wrong, built)
    if good:
        remember(path.stem, "good", took().get(path.stem, 1.0), f"only in a fresh game, wrong after {used}")
        say(f"SHAKY {path.stem}: wrong after {used}, good in a fresh game")
        return True
    game.stop()
    return False


def own_folder(lines: list[str], game: Game) -> list[str]:
    """Two games at once would find each other's things in the room."""
    return [line.replace("build folder /tmp/ror15-rooms-test", f"build folder /tmp/ror15-rooms-test/{game.name}") for line in lines]


def about(name: str) -> str:
    """What a test looks at: the first words of its file."""
    file = TESTS / f"{name}.txt"
    first = file.read_text(encoding="utf-8").partition("\n")[0] if file.is_file() else ""
    return first.lstrip("# ").strip() if first.startswith("#") else ""


def play(game: Game, name: str, lines: list[str], fast: bool, wordy: bool, light: float = 1.0) -> bool:
    """One test. Says what went wrong, or that nothing did."""
    with gently.alone(name):
        return play_now(game, name, lines, fast, wordy, light)


FILLS = 100                                         # so often in one test, and something goes wrong in every step


def complaints(log: Path, begin: int) -> dict[str, int]:
    """The game of 2006 checks itself; a check that fails is a line in the log, and the game goes on. How often each one failed since then."""
    found: dict[str, int] = {}
    if not log.is_file():
        return found
    with log.open("rb") as f:
        f.seek(begin)
        for line in f:
            if line.startswith(b"Assertion Failed: "):
                what = " ".join(line[18:].decode("utf-8", "replace").split()).rsplit("/", 1)[-1]
                found[what] = found.get(what, 0) + 1
    return found


OWN_MIXUPS = re.compile(r"Null of |wo_open_dooro_o_h of 10|\S+ of (12|64)")      # 2006 does that by itself: a name for silence, the handle of a door that its table of the three floors' sounds (utlConvSndId) has left out,
                                                                               # and enemies (12) and weapons (64) that a test has put into another chapter's room


def strange_sounds(log: Path, begin: int) -> list[str]:
    """A sound of ours that nobody would notice in a silent test: out of another pack than its name says (it is another sound then), or with a name the disc doesn't have. Lines "ror15pack" (src/ror15/ears.cpp)."""
    if not log.is_file():
        return []
    with log.open("rb") as f:
        f.seek(begin)
        found = {line[10:].decode("utf-8", "replace").strip() for line in f if line.startswith(b"ror15pack ")}
    return sorted(what for what in found if not OWN_MIXUPS.match(what))


def play_now(game: Game, name: str, lines: list[str], fast: bool, wordy: bool, light: float) -> bool:
    known = game.open()
    game.used_by(name)
    began = time.monotonic()
    log = log_of(known)
    read = log.stat().st_size if log.is_file() else 0
    wrong, first, pictures = 0, "", []
    # The first in a fresh game always: there a wrong one is played once more. At the pace of play it is for somebody who watches
    film = films.Film(game.name, name, about(name)) if not fast or not known.get("used") or films.due(game.name) else films.NoFilm()
    lines = own_folder(lines, game)
    seen = Path(known["folder"]) / "watch.bin" if watcher.wanted(name) else None      # the watcher looks at every step meanwhile, and nothing goes another way by it
    if wordy:
        say(name)
    try:
        for line, good, words, listed in game.ask([*([f"watch begin {seen}"] if seen else []), f"fast {'on' if fast else 'off'}", *lines, *(["watch end"] if seen else [])]):
            if line.startswith("watch ") and line not in lines:
                if wordy and line == "watch end":
                    say(f"      the watcher: {words}")
                continue
            wrong += not good
            if good and line.startswith(("picture ", "strip ")):
                pictures += [Path(words)] if line.startswith("picture ") else sorted(Path(words).parent.glob(Path(words).name + "-[0-9][0-9].png"))
            first = first or ("" if good else f"{line}: {words}")
            if wordy or not good or listed:
                if not wordy and wrong == 1 and not good:
                    say(name)
                say(f"  {'   ' if good else 'NO '} {line}{'  -> ' + words if words else ''}")
                for more in where_time_went(listed) if line == "profile" else listed:
                    say("    " + more)
    except (ConnectionError, TimeoutError) as error:
        ended = not game.runs()
        say(f"{name}\n  NO  {error}\n{why_it_ended(known) if ended else 'It gave no answer in time. Log: ' + str(log_of(known))}")
        game.stop()
        game.wrong = f"The game ended at: {error}"
        remember(name, "wrong", time.monotonic() - began, game.wrong)
        film.done("wrong", time.monotonic() - began, f"The game ended at: {error}")
        return False
    seconds = time.monotonic() - began
    if seen:
        watcher.keep(seen, name)
    for what, often in complaints(log, read).items():
        if often > FILLS:
            wrong += 1
            first = first or f"the log fills: {what}"
        if often > FILLS or wordy:
            say(f"  {'NO ' if often > FILLS else '   '} the game's own check failed {often} times: {what}")
    for what in strange_sounds(log, read):
        wrong += 1
        first = first or f"a sound: {what}"
        say(f"  NO  a sound: {what}")
    on_one_sheet(name, pictures, light)
    say(f"{'good ' if wrong == 0 else 'WRONG'} {name} ({seconds:.1f} s)")
    game.wrong = first
    remember(name, "good" if wrong == 0 else "wrong", seconds, first)
    film.done("good" if wrong == 0 else "wrong", seconds, first)
    return wrong == 0


Steps = dict[int, dict[str, str]]


def steps_of(text: str) -> Steps:
    """The trace in a log: at which step which fact got which value."""
    found: Steps = {}
    for line in text.splitlines():
        if line.startswith("ror15step "):
            number, *changes = line.split("\t")
            found.setdefault(int(number.split()[1]), {}).update(change.split("=", 1) for change in changes)
    return found


def differences(one: Steps, two: Steps) -> list[tuple[int, str, str, str, float, int]]:
    """For each fact that didn't go the same way: the first step, its name, both values there, and for numbers how far apart it got and when."""
    now: list[dict[str, str]] = [{}, {}]
    first: dict[str, tuple[int, str, str]] = {}
    most: dict[str, tuple[float, int]] = {}
    for step in range(min(max(one, default=0), max(two, default=0)) + 1):
        now[0].update(one.get(step, {}))
        now[1].update(two.get(step, {}))
        for name in one.get(step, {}).keys() | two.get(step, {}).keys():
            a, b = (values.get(name, "nothing") for values in now)
            if a == b:
                continue
            first.setdefault(name, (step, a, b))
            try:
                if (gap := abs(float(a) - float(b))) > most.get(name, (0.0, 0))[0]:
                    most[name] = (gap, step)
            except ValueError:
                pass
    return sorted((*first[name][:1], name, *first[name][1:], *most.get(name, (0.0, 0))) for name in first)


def compare(game: Game, name: str, lines: list[str], change: list[str], slow: bool) -> int:
    """Plays the test twice, the second time with these orders after its first line (or slowly), and says where the two part."""
    runs = []
    for extra, fast in (([], True), (change, not slow)):
        at = next((n + 1 for n, line in enumerate(lines) if line.split()[0] in ("room", "scene")), 0)
        log = log_of(game.open())
        before = log.stat().st_size
        play(game, name + (f", with {'; '.join(extra)}" if extra else "" if fast else ", slowly"), [*lines[:at], "trace on", *extra, *lines[at:], "trace off"], fast, False)
        with log.open("rb") as f:
            f.seek(before)
            runs.append(steps_of(f.read().decode("utf-8", "replace")))
    long = [max(run, default=0) / 30 for run in runs]
    found = differences(*runs)
    if not found and abs(long[0] - long[1]) < 0.02:
        print(f"Both go the same way, step by step, for {long[0]:.1f} s.")
        return 0
    if found:
        print(f"The same until {found[0][0] / 30:.2f} s. What went another way, and from when:")
    for step, fact, a, b, gap, when in found[:14]:
        print(f"  {step / 30:6.2f} s  {fact}: {a} | {b}" + (f"   (most apart: {gap:g} at {when / 30:.2f} s)" if gap and when != step else ""))
    if len(found) > 14:
        print(f"  and {len(found) - 14} more")
    print(f"They took {long[0]:.1f} s and {long[1]:.1f} s.")
    return 1


def survey(game: Game, chapters: list[int]) -> int:
    """Goes to every room of these chapters: does she stand on the floor, how many good places are there, how long did it take?"""
    import rooms                                        # noqa: PLC0415
    bad = 0
    for chapter, room in sorted(key for key in rooms.load() if key[0] in chapters):
        began = time.monotonic()
        facts, count, first, how = {}, "", "", ""
        try:
            game.open()
            orders = ["fast on", f"room {chapter} {room}", "places 1", "facts her."]
            game.asked_by_hand(orders)
            for order, good, words, listed in game.ask(orders, 25.0):
                if not good:
                    how = words
                    break
                if order.startswith("places"):
                    count, first = words.split()[0], listed[0].split(":", 1)[1].strip() if listed else ""
                if order.startswith("facts"):
                    facts = dict(line.strip().split(" is ", 1) for line in listed if " is " in line)
        except (OSError, ConnectionError) as wrong:     # socket.timeout is an OSError
            how = "no answer in 25 s" if isinstance(wrong, TimeoutError) else "the game ended"
        if how:
            game.stop()                                 # a room that hangs would take the next one with it
        elif count == "0":
            how = "no floor map"
        elif facts.get("her.floor") != "yes":
            how = "she starts beside the floor"
        else:
            how = "good"
        bad += how != "good"
        row = [str(chapter), str(room), count, first, facts.get("her.x", ""), facts.get("her.z", ""), f"{time.monotonic() - began:.1f}", how]
        if how != "good":
            print(f"{chapter}:{room}  {how}", flush=True)
        with STANDING.with_suffix(".lock").open("w") as lock:       # two of these may run, each with chapters of its own
            fcntl.flock(lock, fcntl.LOCK_EX)
            lines = STANDING.read_text(encoding="utf-8").splitlines()[1:] if STANDING.is_file() else []
            now = {tuple(map(int, line.split("\t")[:2])): line for line in lines}
            now[chapter, room] = "\t".join(row)
            STANDING.write_text("chapter\troom\tplaces\tfirst\tx\tz\tseconds\thow\n" + "".join(now[key] + "\n" for key in sorted(now)), encoding="utf-8")
    STANDING.with_suffix(".lock").unlink(missing_ok=True)
    return bad


def all_of(paths: list[Path], args: argparse.Namespace) -> list[bool]:
    """Plays them in two games at once, the longest first; in one when a second game would take longer to open than it saves.
    The answers come in the order of the paths, whichever was over first."""
    last = took()
    long = {path: last.get(path.stem, 1.0) for path in paths}
    two = len(paths) > 1 and (args.slow or sum(long.values()) > 6 or Game(args.game + "2").runs())
    if not two:
        with gently.alone("a few tests"):
            return [judge(Game(args.game), path, not args.slow, args.all, args.light) for path in paths]
    left, good = sorted(paths, key=lambda path: -long[path]), {}

    def worker(name: str) -> None:
        while left:
            with gently.alone("a round of tests"):          # several in one turn: behind a build each of them would wait for minutes
                end = time.monotonic() + TURN
                while time.monotonic() < end:
                    with BOTH:
                        if not left:
                            return
                        path = left.pop(0)
                        HERE.count = f"{len(paths) - len(left)} of {len(paths)}" if len(paths) >= 10 else ""       # the stream page counts along
                    HERE.said = []
                    fine = judge(Game(name), path, not args.slow, args.all, args.light)
                    with BOTH:
                        good[path] = fine
                        print("\n".join(HERE.said), flush=True)

    names = (args.game,) if gently.most() == 1 else (args.game, args.game + "2")
    with ThreadPoolExecutor(2) as pool:
        for done in [pool.submit(worker, name) for name in names]:
            done.result()
    return [good[path] for path in paths]


BEGINS = ("room ", "chapter ", "scene ", "click ")


def left_behind(game: Game, names: list[str], shorten: bool) -> int:
    """What the tests before leave behind for the last one. It is played twice, in a new game and in one where the others were played before it, and it is said what went another
    way first. When it is wrong only then, the shortest piece of them is looked for after which it still is (--long)."""
    *before, last = [lines_of(TESTS / f"{name}.txt") for name in names]
    every = [line for one in before for line in one]
    begin = next((n + 1 for n, line in enumerate(last) if line.startswith(BEGINS)), 0)

    def played(orders: list[str], check: list[str], trace: bool = False) -> tuple[int, str, Steps]:
        """The first line of the check that is wrong after these orders in a new game, or -1."""
        game.stop()
        log = log_of(game.open())
        game.used_by(names[-1])
        at, words, begun = -1, "", 0
        try:
            for _ in game.ask(["fast on", *orders]):
                pass
            begun = log.stat().st_size
            if trace:
                check = [*check[:begin], "trace on", *check[begin:], "trace off"]
            for n, (line, good, said, _) in enumerate(game.ask(check)):
                if not good and at < 0:
                    at, words = n - (trace and n > begin), f"{line}: {said}"
        except (ConnectionError, TimeoutError) as error:
            at, words = len(check), f"The game ended at: {error}"
        with log.open("rb") as f:
            f.seek(begun)
            return at, words, steps_of(f.read().decode("utf-8", "replace")) if trace else {}

    alone, words, one = played([], last, True)
    if alone >= 0:
        print(f"{names[-1]} is wrong in a new game too, its line {alone + 1}: {words}")
    at, words, two = played(every, last, True)
    print(f"{names[-1]} is {'good' if at < 0 else 'WRONG'} after {', '.join(names[:-1])}{'' if at < 0 else f', its line {at + 1}: {words}'}", flush=True)
    # what only counts on, costs time or tells of what was last says nothing about the play
    if found := [row for row in differences(one, two) if not re.match(r"mark\.(cost|save|seconds|size)|yards\.|ears\.|controls\.|.*\.(ms|cost|part)$|stops$|session$|said$|fist\.|again\.|flags$|hide\.(creaked|steps)|yard\.(last|sound)|hunt\.last", row[1])]:
        print(f"  The same until {found[0][0] / 30:.2f} s. What went another way (alone | after the others):")
        for step, fact, a, b, gap, when in found[:12]:
            print(f"    {step / 30:6.2f} s  {fact}: {a} | {b}" + (f"   (most apart: {gap:g} at {when / 30:.2f} s)" if gap and when != step else ""))
    else:
        print("  It goes the same way, step by step.")
    if at < 0 or alone >= 0 or not shorten:
        game.stop()
        return int(at >= 0)
    last = last[:at + 1]                            # what comes after it says nothing more
    wrong = lambda orders, check=last, line=at: played(orders, check)[0] == line
    starts = [n for n, line in enumerate(every) if line.startswith(BEGINS)]
    kept = every
    if len(starts) > 1 and wrong(every[starts[-1]:]):       # most often it is the end
        kept = every[starts[-1]:]
    low, high = 0, len(kept)                        # after "low" lines it is good, after "high" wrong
    while high - low > 1:
        half = (low + high) // 2
        low, high = (low, half) if wrong(kept[:half]) else (half, high)
    kept = kept[:high]
    for start in reversed([n for n, line in enumerate(kept) if n and line.startswith(BEGINS)]):
        if wrong(kept[start:]):
            kept = kept[start:]
            break
    piece = len(kept) // 2                          # and lines in the middle that do nothing for it
    while piece:
        n = 1
        while n < len(kept) - 1:
            if wrong(fewer := kept[:n] + kept[min(n + piece, len(kept) - 1):]):
                kept = fewer
            else:
                n += piece
        piece //= 2
    print("  The shortest that is wrong:\n    " + "\n    ".join([*kept, "# and then", *last]))
    game.stop()
    return 1


def show(game: Game, names: list[str]) -> int:
    """Nobody waits for it, so it takes nothing from anybody: no place (3) is an answer too. The tester plays on, it isn't counted as a round, and there is
    no small film: the television makes its own."""
    with gently.spare(game.name) as free:
        if not free:
            return 3
        try:
            game.open()
            for name in names:
                game.used_by(name)
                began, good = time.monotonic(), True
                test, _, view = name.partition("@")             # chain-whole@eyes: the same through her own eyes
                orders = lines_of(TESTS / f"{test}.txt")
                for _, one, _, _ in game.ask(["fast off", *(through(orders, view) if view else orders)], 60.0):
                    good &= one
                if told := os.environ.get("ROR15_TV_VERDICT"):          # how it went: viewers guess it (tools/crowd.py)
                    with open(told, "a", encoding="utf-8") as file:
                        file.write(f"{name}\t{'good' if good else 'wrong'}\t{time.monotonic() - began:.1f}\t{int(time.time())}\n")
        except (OSError, ConnectionError):              # socket.timeout is an OSError
            game.stop()
            return 1
    return 0


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("what", choices=["ask", "run", "try", "compare", "left", "whose", "rooms", "show", "stop", "log"])
    parser.add_argument("words", nargs="*")
    parser.add_argument("--game", default="a", help="the name of the game to use, when two run at the same time")
    parser.add_argument("--slow", action="store_true", help="at the pace of play")
    parser.add_argument("--long", action="store_true", help="run without names: the long ones as well; left: look for the shortest piece")
    parser.add_argument("--changed", action="store_true", help="run only what touches the changes (tools/touch.py)")
    parser.add_argument("--all", action="store_true", help="say every line, not only the wrong ones")
    parser.add_argument("--light", type=float, default=1.0, help="the sheet of pictures lighter: 2 for a dark room")
    parser.add_argument("--since", default="", metavar="COMMIT", help="whose: beside the kept program of this commit (python3 tools/whose.py lists them)")
    parser.add_argument("--after", default="", metavar="TEST", help="whose: right after this test (or A,B,C), in the same game; \"round\": after all that were played before it in the round")
    parser.add_argument("--times", type=int, default=whose.TIMES, help="whose: so often at most, for a test that is good and wrong by turns")
    args = parser.parse_args()
    game = Game(args.game)
    if args.what == "stop":
        game.stop()
        return 0
    if args.what == "log":
        if not game.known():
            sys.exit("No game is open.")
        print(log_of(game.known()))
        return 0
    if args.what == "rooms":
        chapters = [int(word) for word in args.words] or list(range(1, 8))
        tell_others(f"every room of chapter {', '.join(map(str, chapters))}")
        print(f"{survey(game, chapters)} rooms are not good. All of them: {STANDING.relative_to(ROOT)}")
        return 0
    if args.what == "compare":
        if not args.words or not (path := TESTS / f"{args.words[0]}.txt").is_file():
            sys.exit("compare TEST [ORDER...]")
        tell_others(f"comparing {args.words[0]}")
        with gently.alone("a comparison"):
            return compare(game, args.words[0], lines_of(path), args.words[1:], args.slow)
    if args.what == "try":
        tell_others("trying numbers")
        return 0 if try_numbers(game, args.words) else 1
    if args.what == "left":
        if len(args.words) < 2 or not all((TESTS / f"{name}.txt").is_file() for name in args.words):
            sys.exit("left TEST [TEST...] TEST: what the ones before leave behind for the last")
        tell_others(f"what {args.words[-2]} leaves behind")
        with gently.alone("what a test leaves behind"):
            return left_behind(game, args.words, args.long)
    if args.what == "whose":
        if missing := [name for name in [*args.words, *(args.after.split(",") if args.after not in ("", "round") else [])] if not (TESTS / f"{name}.txt").is_file()]:
            sys.exit(f"No such test: {', '.join(missing)}")
        tell_others("whose fault it is")
        return whose.whose(args.words, args.since, args.after, args.times)
    if args.what == "show":
        return show(game, args.words)
    if args.what == "ask":
        tell_others("questions")
        return 0 if play(game, "asked", args.words, not args.slow, True, args.light) else 1
    if args.changed:
        names, why = touch.selection(playtest.game_folder(), TESTS)
        print(why if names is not None else f"All tests: {why}")
        if names == []:
            print("No quick test touches what has changed.")
            return 0
        args.words = names or []
    paths = [TESTS / f"{name}.txt" for name in args.words] or [path for path in sorted(TESTS.glob("*.txt")) if args.long or not is_long(path)]
    if missing := [path.stem for path in paths if not path.is_file()]:
        sys.exit(f"No such test: {', '.join(missing)}. There are: {', '.join(sorted(p.stem for p in TESTS.glob('*.txt')))}")
    tell_others(", ".join(path.stem for path in paths)[:60])
    good = all_of(paths, args)
    if len(good) > 1:
        print(f"{sum(good)} of {len(good)} tests are good")
        if program().is_file() and {path.stem for path in paths} & whose.wrong_ones(program().stat().st_mtime).keys():
            print("Whose fault is what was wrong? python3 tools/game.py whose")
    return 0 if all(good) else 1


if __name__ == "__main__":
    sys.exit(main())
