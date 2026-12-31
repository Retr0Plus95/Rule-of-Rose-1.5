#!/usr/bin/env python3
"""Write the table of all buttons in docs/11-ror.md from the game's own list, src/ror15/controls.def.

Usage: python3 tools/controls.py            # writes it
       python3 tools/controls.py --check    # only says whether it is up to date
"""
from __future__ import annotations

import re
import sys
from pathlib import Path

import playtest

DOC = Path(__file__).resolve().parent.parent / "docs/11-ror.md"
BEGIN, END = "<!-- controls: from controls.def, by tools/controls.py -->", "<!-- /controls -->"
KEYS = {"TRIANGLE": "E", "CROSS": "Space", "SQUARE": "Q", "CIRCLE": "C", "L1": "R", "L2": "Z", "R1": "F", "R2": "X", "START": "Esc", "SELECT": "Tab", "L3": "Shift", "R3": "V",
        "LS": "WASD", "RS": "IJKL or mouse", "ANY": "any of the four", "HOLD": "held", "MARK": "F12", "SINK": "Ctrl", "SEES": "V", "CAPS": "Caps Lock", "SHEET": "F9", "TOOLS": "F3"}
PAD = {"LS": "left stick", "RS": "right stick", "ANY": "any of the four", "HOLD": "held", "MARK": "Select + R1", "SINK": "R3", "SEES": "Select + R3", "CAPS": "the stick, a little", "SHEET": "Select held, Triangle", "TOOLS": "Select held"}
WHEN = {"WALK": "Walking", "FIGHT": "Weapon up", "HELD": "Somebody holds her", "SCENE": "A scene", "READS": "Something to read", "MENU": "A menu", "HIDES": "Hiding", "FLOOR": "On the floor"}


def table(text: str) -> str:
    rows, last = [BEGIN, "", "| What it does | Controller | Keyboard |", "|---|---|---|"], ""
    for when, keys, words in re.findall(r'^CONTROL\(\w+,\s*(\w+),\s*KEYS\(([^)]*)\).*"([^"]+)"\)$', text, re.M):
        if when != last:
            rows.append(f"| **{WHEN[when]}** | | |")
            last = when
        names = [key.strip() for key in keys.split(",")]
        rows.append(f"| {words} | {' + '.join(PAD.get(n, n.capitalize() if len(n) > 2 else n) for n in names)} | {' + '.join(KEYS[n] for n in names)} |")
    return "\n".join([*rows, "", END])


def main() -> int:
    fresh = table((playtest.game_folder() / "src/ror15/controls.def").read_text(encoding="utf-8"))
    said = DOC.read_text(encoding="utf-8")
    now = said[:said.index(BEGIN)] + fresh + said[said.index(END) + len(END):]
    if now == said:
        print("up to date")
        return 0
    if "--check" in sys.argv:
        print("docs/11-ror.md has an older table: python3 tools/controls.py")
        return 1
    DOC.write_text(now, encoding="utf-8")
    print("written")
    return 0


if __name__ == "__main__":
    sys.exit(main())
