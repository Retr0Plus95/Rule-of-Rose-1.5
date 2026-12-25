"""What must not stand in this repository, by general patterns: python3 page/private.py [FILES]

Addresses, folders of somebody's own PC, talk with an agent, times of day, keys. No private word stands here: whoever takes files over
gives page/takeover.py a list of such words from outside. A line that is right in spite of it ends with the mark  private: fine, and why.
"""

from __future__ import annotations

import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
FINE = re.compile(r"private: fine\b|^\W*Copyright \(c\) ")                 # who made a font stands in the font, with an address: its licence asks for that
MONTHS = "January|February|March|April|May|June|July|August|September|October|November|December"
PATTERNS = {
    "a mail address": re.compile(r"(?<![\w.+-])(?!noreply@)[\w.+-]+@(?!(?:users\.noreply\.github|noreply\.github|example)\.(?:com|org)\b)[\w-]+(?:\.[\w-]+)*\.[a-z]{2,}\b", re.I),
    "a folder of somebody's PC": re.compile(r"(?<![\w.])/(?:home|Users|mnt|media|run/media)/(?!runner\b)\w+|\b[A-Z]:\\\\Users\\\\|~/(?:Projects|Documents|Desktop|Pictures|Videos)\b"),
    "talk about the user": re.compile(r"\bthe user(?:'s (?:words?|mark|wish|list|rule|own (?:words|case|game)|minute|aim))?\b(?=\s*(?:said|says|wanted|wants|asked|asks|chose|wrote|played|plays|likes|saw|did|marked|had|has|decided|,\s*20\d\d|,?\s*\"|:|\)|\())|\bthe user's (?:words?|mark|wish|list|rule|own (?:words|case|game)|minute|aim)\b|\bwith the user\b", re.I),
    "a remark with quotes": re.compile(r"\(\s*(?:the )?(?:user|player|he|she|they)\s*:\s*\"", re.I),
    "an order to an agent": re.compile(r"\b(?:tell|ask|let) (?:Claude|the agent)\b|\b(?:sub)?agents? (?:for|named|called)\b|\bmain chat\b|\bhand-?off note\b", re.I),
    "a day with a time": re.compile(rf"\b20\d\d-\d\d-\d\d[ ,T]+(?:at )?\d{{1,2}}[:-]\d\d|\b(?:\d{{1,2}} (?:{MONTHS})|(?:{MONTHS}) \d{{1,2}})(?: 20\d\d)?,? (?:at )?[0-2]?\d:[0-5]\d\b|\b1[0-2]-[0-3]\d,? [0-2]\d:[0-5]\d\b"),
    "a key": re.compile(r"\b(?:gh[pousr]_[A-Za-z0-9]{20,}|github_pat_\w{20,}|sk-[A-Za-z0-9_-]{20,}|AKIA[0-9A-Z]{16})\b|-----BEGIN [A-Z ]*PRIVATE KEY-----"),
    "an address in a home network": re.compile(r"\b(?:192\.168|10\.\d{1,3}|172\.(?:1[6-9]|2\d|3[01])|100\.(?:6[4-9]|[7-9]\d|1[01]\d|12[0-7]))\.\d{1,3}\.\d{1,3}\b"),
}
PICTURE = re.compile(rb"(?:Exif\x00\x00|<x:xmpmeta|GPSLatitude|<sodipodi:|inkscape:export-filename)")


def without_picture(data: bytes) -> bytes:
    """A PNG without the packed picture itself: those bytes are chance, and now and then they look like an address. Its notes stay."""
    if data[:8] != b"\x89PNG\r\n\x1a\n":
        return data
    kept, at = b"", 8
    while at + 8 <= len(data):
        long, kind = int.from_bytes(data[at:at + 4], "big"), data[at + 4:at + 8]
        if kind != b"IDAT":
            kept += b"\0" + data[at + 8:at + 8 + long]
        at += 12 + long
        if kind == b"IEND":
            break
    return kept + b"\0" + data[at:]                                     # what hangs behind its end, too


def look(name: str, data: bytes, more: list[str] = ()) -> list[str]:
    """Every doubtful place: "file:line: what: the line"."""
    found = []
    words = [re.compile(w, re.I) for w in more]
    if any(w.search(name) for w in words):
        found.append(f"{name}: a private word in the file's name")
    if PICTURE.search(data):
        found.append(f"{name}: a picture with notes about where or how it was made")
    try:
        lines = data.decode("utf-8").splitlines()
    except UnicodeDecodeError:
        if data[:4] in (b"\0\1\0\0", b"OTTO"):
            return found                                                # a font: no words but its maker's
        data = without_picture(data)
        lines = [run.decode("ascii") for run in re.findall(rb"[\x20-\x7e]{6,}", data)]          # the words in a file that isn't text
    for number, line in enumerate(lines, 1):
        if FINE.search(line):
            continue
        for what, pattern in PATTERNS.items():
            if pattern.search(line):
                found.append(f"{name}:{number}: {what}: {line.strip()[:160]}")
        for word in words:
            if word.search(line):
                found.append(f"{name}:{number}: a private word: {line.strip()[:160]}")
    return found


def tracked() -> list[Path]:
    """What git has or would take."""
    out = subprocess.run(["git", "-C", str(ROOT), "ls-files", "-z", "--cached", "--others", "--exclude-standard"], check=True, capture_output=True).stdout
    return [ROOT / n for n in out.decode().split("\0") if n and (ROOT / n).is_file()]


def main() -> int:
    paths = [Path(p).resolve() for p in sys.argv[1:]] or tracked()
    found = []
    for path in paths:
        name = str(path.relative_to(ROOT)) if path.is_relative_to(ROOT) else path.name
        found += [] if name == "page/private.py" else look(name, path.read_bytes())
    print("\n".join(found) if found else f"Nothing private in {len(paths)} files.")
    return 1 if found else 0


if __name__ == "__main__":
    sys.exit(main())
