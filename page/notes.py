#!/usr/bin/env python3
"""The notes of a release, from docs/new: python3 page/notes.py v1.5.0. It prints them, nothing else.

CHANGELOG.md names the versions under "Versions", the newest first: "- **1.5.0**, 3 March 2027". To a version belongs all that is new up to its day and since the one before it.
"""

from __future__ import annotations

import re
import sys

import news


def notes(text: str, topics: list[news.Topic], tag: str) -> str:
    name = tag.removeprefix("v")
    versions = [(m[1], news.to_day(m[2])) for m in re.finditer(r"^- \*\*([^*]+)\*\*, (.+)$", text.partition("\n## Versions\n")[2], re.M)]
    if bad := [v for v, day in versions if not day]:
        raise ValueError(f"CHANGELOG.md: the day of {bad[0]} should look like 3 March 2027")
    if name not in (names := [v for v, _ in versions]):
        raise ValueError(f"CHANGELOG.md doesn't name {name} under \"Versions\". Put a line there first: - **{name}**, 3 March 2027")
    k = names.index(name)
    until, since = versions[k][1], versions[k + 1][1] if k + 1 < len(versions) else ""
    out = []
    for t in topics:
        lines = [line for day, lines in t.days if since < day <= until for line in lines]
        if lines:
            out.append(f"### {t.step.head}\n\n" + "\n".join(f"- {line}" for line in lines))
    if not out:
        raise ValueError(f"Nothing in docs/new belongs to {name}: no line is from its day or before it, and newer than the version before")
    return "\n\n".join(out) + "\n\n---\n\nYou need your own original disc of *Rule of Rose*. Built on [RosePan](https://github.com/wagrenier/RosePan) by wagrenier.\n"


if __name__ == "__main__":
    try:
        print(notes(news.LIST.read_text(encoding="utf-8"), news.all_topics(), sys.argv[1]), end="")
    except (ValueError, IndexError) as wrong:
        sys.exit(str(wrong) if isinstance(wrong, ValueError) else __doc__)
