#!/usr/bin/env python3
"""Small films of the hidden tests, for the television on ROR's Team page: there is always something to watch, without Claude and without a game running.

    python3 tools/films.py              what is there: whose, when, which test, how it went
    python3 tools/films.py clear        throws all of them away

tools/game.py makes one of each test while it is played: it takes a picture of the hidden game now and then out of the shared memory (src/ror15/feed.cpp)
and gives it to ffmpeg, in a process of its own that has to wait for everything else. MPEG-2, because the game can already read that: the films of 2006
are made so. ROR plays them (src/ror15/ui/films.cpp). Each member keeps the last ten, all together at most 300 MB; the oldest goes by itself."""
from __future__ import annotations

import json
import mmap
import os
import shutil
import struct
import subprocess
import sys
import threading
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import playtest

FILMS = playtest.HOME / "films"
REST = 120                                              # seconds without a new film of one member. Ten are kept: a film of each test of a round was 330 thrown away, and half the work
KEEPS, MOST = 10, 300 << 20                             # films of each member; bytes of all together
WIDTH, HEIGHT = 1280, 720                               # as feed.cpp hands them over
PICTURE, HEAD, PLACES = WIDTH * HEIGHT * 4, 4096, 3
COUNT, ONCE = 16, 48 + 8 * 480                          # places in its head: pictures so far; until so many have come somebody wants single ones


def whose(game: str) -> str:
    """Of a hidden game by its name, "a-fights", as ownerOf in page_tv.cpp: it ends like the folder it belongs to."""
    import team                                             # it needs this file too
    end = game[game.find("-"):] if "-" in game else ""
    return team.ends().get(end) or ("Night shift" if game.startswith("shift") else team.owner(f"RosePan{end}"))


def shared(game: str) -> mmap.mmap:
    """The memory of this game's pictures. Whoever looks first makes it."""
    file, whole = playtest.feed_of(game), HEAD + PLACES * PICTURE
    try:
        handle = os.open(file, os.O_RDWR | os.O_CREAT | os.O_EXCL, 0o600)
        os.ftruncate(handle, whole)
        os.pwrite(handle, b"ROR15FD1", 0)
    except FileExistsError:
        handle = os.open(file, os.O_RDWR | os.O_NOFOLLOW)
    try:
        return mmap.mmap(handle, whole)
    finally:
        os.close(handle)


def every(pictures: int) -> float:
    """Seconds to the next one. A short test gets many, so that it is a film too; a long one fewer and fewer, so that its end is in it."""
    return 0.035 if pictures < 80 else 0.12 if pictures < 160 else 0.5 if pictures < 240 else 2.0


def due(game: str) -> bool:
    """Has this member had no new film for a while, and is none being made?"""
    folder, now = FILMS / whose(game), time.time()
    return not any(now - int(f.stem) / 1000 < REST for f in [*folder.glob("*.m2v"), *folder.glob("*.part")] if f.stem.isdigit())


class NoFilm:
    """In place of one: nothing is drawn for it."""

    def done(self, how: str, seconds: float, why: str) -> None:
        pass


class Film:
    """One test. It never disturbs it: when something is missing, there is no film."""

    def __init__(self, game: str, test: str, about: str) -> None:
        self.about, self.test, self.over, self.taken = about, test, threading.Event(), 0
        self.file = FILMS / whose(game) / f"{int(time.time() * 1000)}.m2v"
        self.end: dict[str, object] = {}
        self.thread = threading.Thread(target=self.make, args=(game,))
        if shutil.which("ffmpeg"):
            self.thread.start()

    def done(self, how: str, seconds: float, why: str) -> None:
        self.end = {"how": how, "seconds": f"{seconds:.1f}", "why": why[:160]}
        self.over.set()

    def make(self, game: str) -> None:
        part = self.file.with_suffix(".part")
        try:
            memory = shared(game)
            self.file.parent.mkdir(parents=True, exist_ok=True)
            maker = subprocess.Popen(["nice", "-n", "19", "ffmpeg", "-hide_banner", "-loglevel", "error", "-y", "-f", "rawvideo", "-pix_fmt", "rgb0",
                                      "-s", f"{WIDTH}x{HEIGHT}", "-r", "25", "-i", "pipe:0", "-an", "-vf", "scale=640:360:flags=area", "-pix_fmt", "yuv420p",
                                      "-c:v", "mpeg2video", "-q:v", "5", "-g", "25", "-bf", "0", "-threads", "1", "-f", "mpeg2video", str(part)],
                                     stdin=subprocess.PIPE, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, start_new_session=True)
            self.pictures(memory, maker.stdin)
            maker.stdin.close()
            maker.wait(20)
            memory.close()
            if self.taken < 8 or maker.returncode != 0:
                part.unlink(missing_ok=True)
                return
            card = {"test": self.test, "about": self.about, "at": time.strftime("%H:%M"), "day": time.strftime("%Y-%m-%d"), "pictures": self.taken, **self.end}
            self.file.with_suffix(".json").write_text(json.dumps(card, ensure_ascii=False), encoding="utf-8")
            part.replace(self.file)                     # last: what ends in .m2v is whole
            tidy()
        except (OSError, ValueError, subprocess.SubprocessError):
            part.unlink(missing_ok=True)

    def pictures(self, memory: mmap.mmap, to) -> None:
        last, wants = struct.unpack_from("=Q", memory, COUNT)[0], True
        while not self.over.is_set() and threading.main_thread().is_alive():      # nobody ended it: the test was stopped
            count = struct.unpack_from("=Q", memory, COUNT)[0]
            if count != last:
                last, wants = count, True
                start = HEAD + (count - 1) % PLACES * PICTURE
                to.write(memory[start:start + PICTURE])
                self.taken += 1
                self.over.wait(every(self.taken))
            elif wants:
                struct.pack_into("=Q", memory, ONCE, count + 1)
                wants = False
            else:
                time.sleep(0.004)


def tidy() -> None:
    """Ten of each, and not more than the limit; a film whose maker was ended goes after an hour."""
    for folder in FILMS.iterdir():
        for old in sorted(folder.glob("*.m2v"))[:-KEEPS]:
            away(old)
        for part in folder.glob("*.part"):
            if time.time() - part.stat().st_mtime > 3600:
                part.unlink(missing_ok=True)
    films = sorted(FILMS.glob("*/*.m2v"), key=lambda f: f.name)
    size = sum(f.stat().st_size for f in films)
    for old in films:
        if size <= MOST:
            break
        size -= old.stat().st_size
        away(old)


def away(film: Path) -> None:
    film.unlink(missing_ok=True)
    film.with_suffix(".json").unlink(missing_ok=True)


def main() -> None:
    films = sorted(FILMS.glob("*/*.m2v"))
    if sys.argv[1:] == ["clear"]:
        for film in films:
            away(film)
        return print(f"{len(films)} films are gone.")
    for film in films:
        card = json.loads(film.with_suffix(".json").read_text(encoding="utf-8"))
        print(f"{film.parent.name:12} {card['at']}  {card['test']:20} {card['how']:6} {card['seconds']:>6} s  {card['pictures']:>3} pictures  {film.stat().st_size >> 10:>5} kB")
    print(f"{len(films)} films, {sum(f.stat().st_size for f in films) / (1 << 20):.1f} MB in {FILMS}")


if __name__ == "__main__":
    main()
