#!/usr/bin/env python3
"""How smoothly does an open game run? Read from the times it writes into the head of its picture feed; nothing is asked of the game.

Usage: python3 tools/beats.py [SECONDS] [FEED]       # without FEED the game in the window
"""
from __future__ import annotations

import contextlib
import mmap
import struct
import sys
import time
from pathlib import Path

import playtest

NUMBER, AT = 480, 48                       # src/ror15/feed.cpp: struct Head


def main() -> int:
    seconds = float(sys.argv[1]) if len(sys.argv) > 1 else 5.0
    if len(sys.argv) < 3 and (said := playtest.HOME / "runs.txt").is_file() and time.time() - said.stat().st_mtime < 12:
        print("Your game:", said.read_text(encoding="utf-8").strip())       # the game in the window writes it every five seconds
        return 0
    feed = Path(sys.argv[2]) if len(sys.argv) > 2 else playtest.FEED
    if not feed.exists():
        sys.exit("No game is open.")
    with feed.open("rb") as file, mmap.mmap(file.fileno(), 4096, access=mmap.ACCESS_READ) as head:
        owner = struct.unpack_from("<q", head, 32)[0]           # the game that opened it last; a hidden one may have taken it over
        with contextlib.suppress(OSError):
            parent = (Path("/proc") / str(owner) / "stat").read_text(encoding="ascii").rsplit(")", 1)[1].split()[1]
            hidden = (Path("/proc") / parent / "cmdline").read_bytes().startswith(b"kwin_wayland")
            print(f"process {owner}, {'a hidden game' if hidden else 'the game in the window'}")

        def beats() -> int:
            return struct.unpack_from("<Q", head, 40)[0]
        kept, last, gaps, works = NUMBER, beats(), [], []
        began = time.monotonic()
        while time.monotonic() - began < seconds:
            time.sleep(0.5)
            now = beats()
            for n in range(max(last, now - kept), now):
                gap, work = struct.unpack_from("<ff", head, AT + n % kept * 8)
                gaps.append(gap)
                works.append(work)
            last = now
    if not gaps:
        print("It draws no pictures: it stands, or its window is away.")
        return 0
    late, order = sum(gap > 25 for gap in gaps), sorted(gaps)
    print(f"{len(gaps) / seconds:.1f} pictures a second. {late} of {len(gaps)} came late, the longest wait {order[-1]:.0f} ms, 99 of 100 within {order[len(order) * 99 // 100]:.0f} ms. "
          f"The game's own work: {sum(works) / len(works):.1f} ms a picture, at most {max(works):.0f}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
