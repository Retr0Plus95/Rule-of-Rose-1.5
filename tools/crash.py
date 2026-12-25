#!/usr/bin/env python3
"""Where did the game crash? Reads the "ror15crash" lines of a game log and names the places in the code.

    python3 tools/crash.py /tmp/ror15-playtest-xyz/game.log

Needs addr2line (binutils) and the program that crashed, as it was built then.
"""
from __future__ import annotations

import re
import subprocess
import sys
from pathlib import Path

STEP = re.compile(r"^(\S*RosePan)\(([^)]*)\)\s*\[0x[0-9a-f]+\]")


def way(text: str) -> tuple[str, str, list[str]]:
    """The crash line, the program, and the addresses on the way there."""
    head, program, addresses = "", "", []
    for line in text.splitlines():
        if line.startswith("ror15crash"):
            head, program, addresses = line, "", []
        elif head and (match := STEP.match(line)):
            program = match[1]
            addresses.append(match[2].removeprefix("+"))
    return head, program, addresses


OURS = re.compile(r"onCrash|^\?\?|__restore_rt|__libc_start|^_start|^main at")


def explain(text: str) -> str:
    """What a game's log says about its crash: where she was, what was asked last, and the way there through the code, the place
    itself first. Empty: it didn't crash."""
    head, program, addresses = way(text)
    if not head:
        return ""
    match = re.search(r"signal (\d+) chapter (-?\d+) room (-?\d+)", head)
    kind = {"11": "it read or wrote where nothing is", "6": "it stopped itself", "8": "it divided by zero"}.get(match[1], f"signal {match[1]}") if match else ""
    lines = [f"CRASH in {match[2]}:{match[3]}: {kind}" if match else head]
    before = text[:text.rindex("ror15crash")].splitlines()
    if asked := [line for line in before if line.startswith("ror15ask ")]:
        lines.append(f"  asked last: {asked[-1].split(' ', 2)[-1]}")
    try:
        names = subprocess.run(["addr2line", "-Cfpse", program, *addresses], capture_output=True, text=True, timeout=60).stdout.splitlines()
    except (OSError, subprocess.TimeoutExpired) as error:
        names = [f"no names: {error}"]
    names = [name.removesuffix(" at ??:?") for name in names if not OURS.search(name)]
    return "\n".join(lines + [f"  {name[:170]}" for name in names[:12]])


def main() -> None:
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    print(explain(Path(sys.argv[1]).read_text(encoding="utf-8", errors="replace")) or "No crash in this log.")


if __name__ == "__main__":
    main()
