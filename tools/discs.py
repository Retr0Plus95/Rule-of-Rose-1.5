#!/usr/bin/env python3
"""Two of YOUR discs side by side: what the European one (SLES-54218) has that the American one (SLUS-21448) hasn't. The first step towards playing with both.

Usage:
    python3 tools/discs.py american.iso european.iso            how many files are alike, and which folders differ
    python3 tools/discs.py american.iso european.iso files      every file that differs, with both sizes
    python3 tools/discs.py american.iso european.iso files evt  only those below a folder: here DATA/EVT, whatever stands before it

Each of the two is an image (.iso) or a folder with everything that is on the disc. Nothing is written, and only names, sizes and "the same or not" are shown: nothing of the game itself.
"""

from __future__ import annotations

import argparse
import re
import struct
import sys
from collections import defaultdict
from dataclasses import dataclass
from pathlib import Path

SECTOR, BLOCK, MOST_FOLDER = 2048, 1 << 20, 16 << 20
PROGRAM = re.compile(r"S[A-Z]{3}_\d{3}\.\d{2}")


@dataclass(frozen=True)
class File:
    path: Path                      # the image, or the file itself
    at: int
    size: int


def plain(name: str) -> str:
    return name.split(";")[0].rstrip(".").upper()


def from_folder(top: Path) -> dict[str, File]:
    return {"/".join(plain(part) for part in p.relative_to(top).parts): File(p, 0, p.stat().st_size) for p in top.rglob("*") if p.is_file()}


def from_image(image: Path) -> dict[str, File]:
    """An ISO 9660 image: sector 16 says where the first folder lies, and each folder is a list of names with place and size (as src/ror15/image.cpp reads it)."""
    files: dict[str, File] = {}
    whole = image.stat().st_size
    with image.open("rb") as disc:
        disc.seek(16 * SECTOR)
        head = disc.read(SECTOR)
        if len(head) < SECTOR or head[:6] != b"\x01CD001":
            sys.exit(f"{image.name} is no image of a disc that can be read here. It has to be an .iso with 2048 bytes in each sector.")
        todo, seen = [("", *struct.unpack("<I4xI", head[158:170]))], set()
        while todo:
            above, at, size = todo.pop()
            if at in seen or size > MOST_FOLDER:            # a broken image may name a folder as its own
                continue
            seen.add(at)
            disc.seek(at * SECTOR)
            b, p = disc.read(size), 0
            while p + 34 <= len(b):
                if (length := b[p]) == 0:                   # the rest of this sector is empty
                    p = (p // SECTOR + 1) * SECTOR
                    continue
                name = b[p + 33:p + 33 + b[p + 32]]
                start, many = struct.unpack("<I4xI", b[p + 2:p + 14])
                folder = b[p + 25] & 2
                p += length
                if name in (b"\0", b"\1"):                  # itself, and the one above
                    continue
                path = above + plain(name.decode("latin-1"))
                if folder:
                    todo.append((path + "/", start, many))
                elif start * SECTOR + many > whole:
                    sys.exit(f"{image.name} is cut short: {path} lies behind its end.")
                else:
                    files[path] = File(image, start * SECTOR, many)
    return files


def read(disc: Path) -> dict[str, File]:
    if not disc.exists():
        sys.exit(f"{disc} isn't there.")
    return from_folder(disc) if disc.is_dir() else from_image(disc)


def program(files: dict[str, File]) -> str:
    return next((name for name in sorted(files) if PROGRAM.fullmatch(name)), "no PS2 program")


def alike(a: File, b: File) -> bool:
    if a.size != b.size:
        return False
    with a.path.open("rb") as one, b.path.open("rb") as other:
        one.seek(a.at), other.seek(b.at)
        left = a.size
        while left:
            many = min(left, BLOCK)
            if one.read(many) != other.read(many):
                return False
            left -= many
    return True


def compare(one: dict[str, File], other: dict[str, File]) -> dict[str, str]:
    """Each path, and how it is: same, differs, first (only on the first disc), second."""
    return {path: "first" if path not in other else "second" if path not in one else "same" if alike(one[path], other[path]) else "differs" for path in sorted({*one, *other})}


def main() -> None:
    asks = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    asks.add_argument("first", type=Path)
    asks.add_argument("second", type=Path)
    asks.add_argument("what", nargs="?", choices=["files"])
    asks.add_argument("below", nargs="?", default="")
    args = asks.parse_args()
    one, other = read(args.first), read(args.second)
    names = program(one), program(other)
    print(f"first: {names[0]}, {len(one)} files\nsecond: {names[1]}, {len(other)} files\n")
    found = compare(one, other)
    if args.what:
        below = args.below.strip("/").upper()
        for path, how in found.items():
            if how != "same" and (not below or f"/{below}/" in f"/{path}"):
                sizes = " / ".join(f"{d[path].size:,}" if path in d else "-" for d in (one, other))
                print(f"{how:8} {path}   {sizes}")
        return
    folders: dict[str, dict[str, int]] = defaultdict(lambda: defaultdict(int))
    for path, how in found.items():
        folders["/".join(path.split("/")[:-1][:2]) or "(top)"][how] += 1
    print(f"{'folder':28}{'same':>8}{'differs':>9}{'first':>8}{'second':>8}")
    for folder, many in [*sorted(folders.items()), ("all", {how: list(found.values()).count(how) for how in ("same", "differs", "first", "second")})]:
        print(f"{folder:28}{many.get('same', 0):8}{many.get('differs', 0):9}{many.get('first', 0):8}{many.get('second', 0):8}")


if __name__ == "__main__":
    main()
