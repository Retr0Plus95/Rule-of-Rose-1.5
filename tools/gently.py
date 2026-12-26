"""How much the tests may take of this PC, over all project folders together, so that playing stays smooth.

Hidden test games stay open between two tests, which saves their start. But every one of them holds memory on the graphics card, and four
folders at work once had 14 open while somebody played. So: only so many at a time, whoever isn't at work closes first, and building
takes fewer threads while somebody plays. Four copies beside the game that is played, the tester's own one among them.
ROR15_GAMES=NUMBER sets another limit.
"""

from __future__ import annotations

import contextlib
import fcntl
import json
import os
import shutil
import signal
import subprocess
import tempfile
import threading
import time
from pathlib import Path

import playtest

GAMES = playtest.HOME / "games"                         # game.py's: NAME.json for each open game
LINE = playtest.HOME / "waits"                         # one small file for each program that waits its turn
MOST, MOST_PLAYING = 5, 4
AWAY = 60 * 60                                          # seconds without a key: nobody plays, the window is only open
IDLE_PLAYING = 20                                       # the same while somebody plays
IDLE = 120                                              # seconds without a question: it closes
WAITS = 90                                              # seconds for a free place, then it goes on anyway
OLD = 3 * 3600                                          # seconds until the folder of a hidden game goes
MARK = "made-by-playtest"                               # only folders with this in them are ever removed


def played() -> bool:
    """Does somebody play? A window of the game is open, and a key, the mouse or the controller was used in it a short time ago. The game
    touches the file (look.cpp); without one, from an older build, an open window counts."""
    try:
        if time.time() - (playtest.HOME / "played").stat().st_mtime > AWAY:
            return False
    except OSError:
        pass
    return window_open()


def window_open() -> bool:
    """Is there a game in a window? A hidden one is a child of its own kwin."""
    for entry in Path("/proc").iterdir():
        if not entry.name.isdigit():
            continue
        with contextlib.suppress(OSError, IndexError):
            if not (entry / "cmdline").read_bytes().split(b"\0")[0].endswith(b"build/RosePan/RosePan"):
                continue
            parent = (entry / "stat").read_text().rsplit(")", 1)[1].split()[1]
            if not (Path("/proc") / parent / "cmdline").read_bytes().startswith(b"kwin_wayland"):
                return True
    return False


def tester() -> bool:
    """Is the tester's hidden game open? It goes from room to room by itself and asks nobody for a place."""
    for entry in Path("/proc").iterdir():
        if entry.name.isdigit():
            with contextlib.suppress(OSError):
                words = (entry / "cmdline").read_bytes().split(b"\0")
                if b"the tester" in words and any(word.endswith(b"playtest.py") for word in words):
                    return True
    return False


def most() -> int:
    return int(os.environ.get("ROR15_GAMES") or (MOST_PLAYING - tester() if played() else MOST))


def behind(pid: int) -> None:
    """This process has just been given a session of its own; all of it now gives way to whatever the person at the PC does. Linux shares the
    processor between sessions first, and "nice" counts only inside one: a hidden game or a build with nice 15 still took as much as the game
    that somebody plays."""
    for _ in range(20):
        try:
            Path(f"/proc/{pid}/autogroup").write_text("19", encoding="ascii")
            return
        except FileNotFoundError:                       # it has ended, or this Linux doesn't share like that
            return
        except OSError:                                 # it takes only one such wish at a time
            time.sleep(0.11)


def jobs() -> int:
    """Threads for building."""
    return 2 if played() else 6


_mine = threading.local()


def _place(held: contextlib.ExitStack) -> bool:
    """One of the places on this PC, when one is free: a file each, locked as long as the work goes on."""
    for number in range(1, max(1, most()) + 1):
        lock = (playtest.QUEUE / f"place-{number}").open("a")
        try:
            fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
        except BlockingIOError:
            lock.close()
            continue
        held.enter_context(lock)
        return True
    return False


@contextlib.contextmanager
def alone(what: str):
    """While somebody plays, only so many heavy things at a time on the whole PC, over all folders (most()): a build, a test, or a hidden
    window. The next one waits here. Nobody plays: it doesn't wait. What the person at the PC has asked for in ROR never does (ROR15_MINE)."""
    if getattr(_mine, "has", False) or os.environ.get("ROR15_MINE") or not played():
        yield
        return
    playtest.QUEUE.mkdir(parents=True, exist_ok=True)
    with contextlib.ExitStack() as held:
        asked = time.monotonic()
        if not _place(held):                        # the television says so: a picture that stands still looks broken
            note = LINE / f"{os.getpid()}"
            with contextlib.suppress(OSError):
                LINE.mkdir(parents=True, exist_ok=True)
                note.write_text(f"{Path(__file__).resolve().parent.parent.name}\t{int(time.time())}\t{what}", encoding="utf-8")
            try:
                while not _place(held) and played():
                    time.sleep(0.5)
            finally:
                note.unlink(missing_ok=True)
        if (waited := time.monotonic() - asked) > 2:
            print(f"waited {waited:.0f} s with {what}: somebody plays, and every place was taken", flush=True)
        _mine.has = True
        try:
            yield
        finally:
            _mine.has = False


@contextlib.contextmanager
def spare(name: str):
    """For something nobody waits for, a run for the television: a place that is free right now, or none (False). It never waits, and no other
    game is closed for it."""
    playtest.QUEUE.mkdir(parents=True, exist_ok=True)
    with contextlib.ExitStack() as held:
        _mine.has = not waiting() and sum(other != name for _, other, _ in _open()) < most() and _place(held)
        try:
            yield _mine.has
        finally:
            _mine.has = False


def waiting() -> bool:
    """Does anybody stand in the line for a place?"""
    return any(stands(note) for note in LINE.glob("*"))


def stands(note: Path) -> bool:
    """Is it still there? A program that was stopped hard leaves its note behind, and days later its number may belong to a browser."""
    try:
        return note.name.isdigit() and b"python" in Path("/proc", note.name, "cmdline").read_bytes()
    except OSError:
        return False


def wait_for(game, seconds: float, sock: str) -> int:
    """Until a hidden game ends, or its time is up. While somebody plays, one that nobody asks anything goes by itself: standing there it
    still takes a quarter of a processor core from the game that is played."""
    end, busy = time.monotonic() + seconds, GAMES / f"{Path(sock).stem}.busy" if sock else None
    began = time.time()
    while time.monotonic() < end:
        with contextlib.suppress(subprocess.TimeoutExpired):
            return game.wait(timeout=min(5, max(0.1, end - time.monotonic())))
        if busy is None or not played():
            continue
        used = max(began, busy.stat().st_mtime if busy.exists() else 0)
        if time.time() - used > IDLE_PLAYING:
            with busy.open("a") as lock:                                # not while a long test is asking
                with contextlib.suppress(OSError):
                    fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
                    return 0
    raise subprocess.TimeoutExpired("the game", seconds)


def close_idle() -> None:
    """Before a build while somebody plays: hidden games that nobody asks anything go. Those at work stay beside it."""
    if played():
        for _, name, pid in _open():
            _close(name, pid)


@contextlib.contextmanager
def at_work(name: str):
    """While this game is asked something, nobody closes it."""
    GAMES.mkdir(parents=True, exist_ok=True)
    with (GAMES / f"{name}.busy").open("w") as lock:
        fcntl.flock(lock, fcntl.LOCK_SH)
        yield


def is_game(pid: int) -> bool:
    """Whether this process is a hidden game of ours. The card of a game that ended badly stays, and its number may belong to any other program by then."""
    try:
        return b"playtest.py" in Path(f"/proc/{pid}/cmdline").read_bytes()
    except OSError:
        return False


def _open() -> list[tuple[float, str, int]]:
    """The open games of all folders: when last used, name, process."""
    found = []
    for card in GAMES.glob("*.json"):
        with contextlib.suppress(OSError, ValueError, KeyError):
            pid = json.loads(card.read_text(encoding="utf-8"))["pid"]
            if not is_game(pid):
                continue
            busy = GAMES / f"{card.stem}.busy"
            found.append((max(card.stat().st_mtime, busy.stat().st_mtime if busy.exists() else 0), card.stem, pid))
    return sorted(found)


def _close(name: str, pid: int) -> bool:
    """Closes it, unless it is at work."""
    with (GAMES / f"{name}.busy").open("a") as lock:
        try:
            fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
        except OSError:
            return False
        with contextlib.suppress(OSError):
            if is_game(pid):
                os.kill(pid, signal.SIGTERM)            # playtest.py closes its game
        for end in (".json", ".sock"):
            (GAMES / f"{name}{end}").unlink(missing_ok=True)
        playtest.feed_of(name).unlink(missing_ok=True)
        return True


def make_room(name: str = "") -> None:
    """Before a game opens: those that nobody has asked for long close, then the oldest idle ones until there is a place."""
    end = time.monotonic() + WAITS
    while True:
        others = [one for one in _open() if one[1] != name]
        for used, other, pid in list(others):
            if time.time() - used > IDLE and _close(other, pid):
                others.remove((used, other, pid))
        for used, other, pid in list(others):
            if len(others) < most():
                break
            if _close(other, pid):
                others.remove((used, other, pid))
        if len(others) < most() or time.monotonic() > end:
            return
        time.sleep(1)


def tidy() -> None:
    """Folders of hidden games that ended long ago: they lie in the memory."""
    used = set()
    for card in GAMES.glob("*.json"):
        with contextlib.suppress(OSError, ValueError):          # another folder closes its game right now, or writes its card
            used.add(Path(json.loads(card.read_text(encoding="utf-8")).get("folder", "")).name)
    for folder in Path(tempfile.gettempdir()).glob("ror15-playtest-*"):
        with contextlib.suppress(OSError):
            log = folder / "game.log"
            if folder.name not in used and (folder / MARK).is_file() and time.time() - (log if log.exists() else folder).stat().st_mtime > OLD:
                shutil.rmtree(folder)
