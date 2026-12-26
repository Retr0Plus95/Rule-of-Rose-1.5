#!/usr/bin/env python3
"""Draws and links everything on the page anew: the title, the board from ROADMAP.md, the diary, what's new.

    python3 page/build.py            do it
    python3 page/build.py check      only say whether something is out of date (nothing is changed)
"""

from __future__ import annotations

import subprocess
import sys

import board
import diary
import draw
import heads
import news
import topics
from blocks import fill, pic, write
from ink import ROOT


def boards() -> None:
    """The board with its words, on the front page and in the roadmap."""
    alt = board.in_words(board.read(board.SOURCE.read_text(encoding="utf-8")))
    for name, link in (("README.md", "ROADMAP.md"), ("ROADMAP.md", "")):
        file = ROOT / name
        write(file, fill(file.read_text(encoding="utf-8"), "board", pic("board", alt, True, link=link)))


def main() -> None:
    if sys.argv[1:] == ["check"]:
        look = lambda: {p: p.read_bytes() for top in ("pictures", "docs/diary", "docs/new") for p in (ROOT / top).rglob("*") if p.is_file()} | {ROOT / n: (ROOT / n).read_bytes() for n in ("README.md", "ROADMAP.md", "CHANGELOG.md")}
        before = look()
        subprocess.run([sys.executable, __file__], check=True)
        after = look()
        late = [p for p in after if before.get(p) != after[p]]
        for p in late:                                               # put back: a check changes nothing
            p.write_bytes(before[p]) if p in before else p.unlink()
        print("\n".join(f"{p.relative_to(ROOT)} is out of date: run python3 page/build.py" for p in late) or "Everything is drawn from what stands in the files.")
        sys.exit(1 if late else 0)
    draw.main()
    heads.main()
    topics.main()
    sys.argv[1:] = []
    board.main()
    boards()
    diary.main()
    news.main()


if __name__ == "__main__":
    main()
