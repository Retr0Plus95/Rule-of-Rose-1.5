#!/usr/bin/env python3
"""Whether the game can be downloaded: every sentence about it, in both forms. There is no day yet, so nothing counts down.

    python3 page/out.py soon    the pages say that it comes
    python3 page/out.py now     it is out: the download stands there
    python3 page/out.py         say how it is; wrong when the pages disagree with each other
"""

from __future__ import annotations

import sys
from pathlib import Path

from blocks import pic
from midnight import WORDS

ROOT = Path(__file__).resolve().parent.parent
WHEN = ""          # day and hour with its zone, as the page's script reads them: then the front page counts down to it. Empty: no day is known, nothing counts
LINK = "https://github.com/Retr0Plus95/Rule-of-Rose-1.5/releases/latest"
PICTURE = pic("midnight", WORDS, True)
DOOR = pic("playing", "The door of an old house stands open. A girl stands in its light, her dog comes after her, and roses grow beside the door.", True)
COUNTER = "https://img.shields.io/github/downloads/Retr0Plus95/Rule-of-Rose-1.5/total?label=downloads&color=8b1e2d&style=for-the-badge"
SENTENCES = {
    "README.md": (f'<div class="countdown">\n\n{PICTURE}\n\n**Coming soon**\n\nAn early version for Linux and the Steam Deck, and a test version for Windows: nobody has played that one through yet, so tell us how it runs. You need your own original American disc (SLUS-21448): [how to play it](docs/play.md)\n\n</div>',
                  f'<div class="countdown out">\n\n<a href="{LINK}">\n{DOOR}\n</a>\n\n**[Download the early version]({LINK})**\n\n![How often it has been downloaded]({COUNTER})\n\n'
                  f"For Linux and the Steam Deck, and a test version for Windows: nobody has played that one through yet, so tell us how it runs. You need your own original American disc (SLUS-21448). Unpack it, start it, show it your disc: [how that goes](docs/play.md)\n\n</div>"),
    "FAQ.md": ("Soon, as an early version. There is no day yet: first we play chapters 1 to 5 from start to end and mend what we find. [How to play it](docs/play.md) is there already.", f"Now, as an early version. [How to play it](docs/play.md), and [the download]({LINK})."),
    "docs/play.md": ("**The download will be here soon**,", f"**[Download it]({LINK})**"),
    "CHANGELOG.md": ("The download comes soon.", f"[The download]({LINK})."),
    "CONTRIBUTING.md": ("- The download comes soon. It will stand on the [front page](README.md).", f"- The game to play is [the download]({LINK})."),
    "SECURITY.md": ("The first download comes soon. If you find something in the code or in the checks of this repository that could harm somebody,", "If you find something in the game, in its code or in the checks of this repository that could harm somebody,"),
}
OLD = {"CHANGELOG.md": "Nothing of this can be downloaded yet.", "CONTRIBUTING.md": "- There is no download yet. When there is one, it will stand on the [front page](README.md).",
       "SECURITY.md": "There is no download yet, so nothing of ours runs on your computer today. If you still find something in the code or in the checks of this repository that could harm somebody,"}


def state() -> str:
    seen = {name: [form for form, words in zip(("soon", "now"), both) if words in (ROOT / name).read_text(encoding="utf-8")] for name, both in SENTENCES.items()}
    forms = {tuple(s) for s in seen.values()}
    if len(forms) != 1 or len(next(iter(forms))) != 1:
        sys.exit(f"The pages disagree: {seen}")
    form = next(iter(forms))[0]
    links = [name for name in SENTENCES if LINK in (ROOT / name).read_text(encoding="utf-8")]
    if form == "soon" and links:
        sys.exit(f"Not out yet, but the download is linked in {links}")
    return form


def turn(to: str) -> None:
    for name, both in SENTENCES.items():
        file, new = ROOT / name, both[("soon", "now").index(to)]
        text = file.read_text(encoding="utf-8")
        if new in text:
            continue
        old = next((w for w in (*both, OLD.get(name)) if w and w in text), None)
        if old is None:
            sys.exit(f"{name}: the sentence about the download isn't there any more")
        file.write_text(text.replace(old, new, 1), encoding="utf-8")


if __name__ == "__main__":
    if len(sys.argv) > 1:
        if sys.argv[1] not in ("soon", "now"):
            sys.exit(__doc__)
        turn(sys.argv[1])
    print(state())
