"""Pictures in Markdown for day and night, and the parts of a file that the tools write themselves."""

from __future__ import annotations

import re
from pathlib import Path


def pic(name: str, alt: str, phone: bool = False, more: str = 'width="830"', link: str = "", up: str = "", small: str = "") -> str:
    """A picture for light and dark, and one more pair for narrow screens: its own, or the one named small. up: the way from the file to the top folder."""
    at = f"{up}pictures/{name}"
    alt = alt.replace("&", "&amp;").replace('"', "&quot;")
    lines = ["<picture>"]
    if phone or small:
        thin = f"{up}pictures/{small}" if small else f"{at}-phone"
        lines += [f'  <source media="(max-width: 600px) and (prefers-color-scheme: dark)" srcset="{thin}-dark.svg">',
                  f'  <source media="(max-width: 600px)" srcset="{thin}-light.svg">']
    lines += [f'  <source media="(prefers-color-scheme: dark)" srcset="{at}-dark.svg">', f'  <img alt="{alt}" src="{at}-light.svg" {more}>', "</picture>"]
    return "\n".join([f'<a href="{link}">', *lines, "</a>"] if link else lines)


def fill(text: str, name: str, new: str) -> str:
    """The text with the part between <!-- name: begin --> and <!-- name: end --> written anew."""
    begin, end = f"<!-- {name}: begin -->", f"<!-- {name}: end -->"
    if text.count(begin) != 1 or text.count(end) != 1:
        raise ValueError(f"needs {begin} and {end}, once each")
    head, rest = text.split(begin)
    return f"{head}{begin}\n{new.strip()}\n{end}{rest.split(end)[1]}"


def write(file: Path, text: str) -> bool:
    """Writes only what is new. True when something was."""
    if file.is_file() and file.read_text(encoding="utf-8") == text:
        return False
    file.write_text(text, encoding="utf-8")
    return True


def anchor(head: str) -> str:
    """The address GitHub gives a heading."""
    return re.sub(r"[^\w\- ]", "", head.lower()).replace(" ", "-")
