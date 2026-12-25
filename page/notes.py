#!/usr/bin/env python3
"""The notes of a release, from CHANGELOG.md: python3 page/notes.py v1.5.0. It prints them, nothing else."""

import re
import sys
from pathlib import Path


def notes(text: str, tag: str) -> str:
    """The part under "## 1.5.0" or "## 1.5.0 (day)", in front of the next "## "."""
    parts = re.split(r"^## (.+)$", text, flags=re.M)
    for head, body in zip(parts[1::2], parts[2::2]):
        if head.split()[0].lstrip("v") == tag.lstrip("v"):
            if not body.strip():
                break
            return body.strip() + "\n\n---\n\nYou need your own original disc of *Rule of Rose*. Built on [RosePan](https://github.com/wagrenier/RosePan) by wagrenier.\n"
    raise ValueError(f"CHANGELOG.md has nothing to say about {tag}. Rename \"Unreleased\" to \"{tag.lstrip('v')}\" first.")


if __name__ == "__main__":
    try:
        print(notes((Path(__file__).resolve().parent.parent / "CHANGELOG.md").read_text(encoding="utf-8"), sys.argv[1]), end="")
    except (ValueError, IndexError) as wrong:
        sys.exit(str(wrong) if isinstance(wrong, ValueError) else __doc__)
