#!/usr/bin/env python3
"""The labels of .github/labels.yml as commands for GitHub's own program: python3 page/labels.py. It only prints them."""

import re
import shlex
from pathlib import Path


def labels(text: str) -> list[dict[str, str]]:
    found: list[dict[str, str]] = []
    for line in text.splitlines():
        if m := re.fullmatch(r"(- |  )(name|color|description): \"([^\"]*)\"", line):
            if m[1] == "- ":
                found.append({})
            found[-1][m[2]] = m[3]
        elif line.strip() and not line.startswith("#"):
            raise ValueError(f"labels.yml: not understood: {line}")
    return found


if __name__ == "__main__":
    for one in labels((Path(__file__).resolve().parent.parent / ".github/labels.yml").read_text(encoding="utf-8")):
        print(shlex.join(["gh", "label", "create", one["name"], "--force", "--color", one["color"], "--description", one["description"]]))
