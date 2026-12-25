#!/usr/bin/env python3
"""Repository guard for Rule of Rose 1.5.

1. Blocks game files: disc images, executables, BIOS dumps, save states,
   memory cards, texture dumps, and anything that looks like an ELF.
2. Validates symbol maps in re/symbols/ (Ghidra ImportSymbolsScript format).

Runs in CI on every push and pull request. Run it yourself before committing:
    python tools/check_repo.py
"""

from __future__ import annotations

import re
import subprocess
import sys
from pathlib import Path

MAX_FILE_BYTES = 2 * 1024 * 1024

BLOCKED_EXTENSIONS = {
    ".iso", ".bin", ".img", ".cso", ".zso", ".chd", ".mdf", ".mds", ".nrg", ".ecm",  # disc images
    ".elf", ".irx",                                                                  # executables, IOP modules
    ".p2s",                                                                          # PCSX2 save states
    ".ps2", ".mcd", ".max", ".psu",                                                  # memory cards / saves
    ".rom0", ".rom1", ".erom", ".nvm", ".mec",                                       # BIOS files
    ".pss", ".vag", ".vgs",                                                          # PS2 video / audio
    ".rpk", ".mdl", ".mot", ".tm2",                                                  # the game's packs, models, moves, pictures
}
EXECUTABLE_NAME = re.compile(r"^(SLUS|SLES|SCUS|SCES|SCPS|SLPS|SLPM|SCAJ|SLKA|SCKA|SCED|SLED)_\d{3}\.\d{2}$", re.I)
DUMP_DIRS = {"dumps", "replacements"}
IMAGE_EXTENSIONS = {".png", ".dds", ".jpg", ".jpeg", ".bmp", ".tga"}

SYMBOL_LINE = re.compile(r"^([A-Za-z_][A-Za-z0-9_:~$]*) (0x[0-9A-Fa-f]{1,8})(?: ([fl]))?$")

ROOT = Path(__file__).resolve().parent.parent


def tracked_files(root: Path) -> list[Path]:
    try:
        out = subprocess.run(
            ["git", "ls-files", "--cached", "--others", "--exclude-standard", "-z"],
            cwd=root, check=True, capture_output=True,
        ).stdout
        names = [n for n in out.decode("utf-8").split("\0") if n]
        return [root / n for n in names if (root / n).is_file()]
    except (OSError, subprocess.CalledProcessError):
        skip = {".git", "dist", "build", "__pycache__"}
        return [p for p in root.rglob("*") if p.is_file() and not (set(p.relative_to(root).parts) & skip)]


def check_game_files(root: Path, files: list[Path]) -> list[str]:
    problems: list[str] = []
    for path in files:
        rel = path.relative_to(root)
        suffix = path.suffix.lower()
        if suffix in BLOCKED_EXTENSIONS:
            problems.append(f"{rel}: '{suffix}' files are not allowed (see LEGAL.md)")
            continue
        if EXECUTABLE_NAME.match(path.name):
            problems.append(f"{rel}: looks like a game executable (see LEGAL.md)")
            continue
        if suffix in IMAGE_EXTENSIONS and DUMP_DIRS & {part.lower() for part in rel.parts}:
            problems.append(f"{rel}: texture dumps and replacements are not allowed in the repo (see LEGAL.md)")
            continue
        size = path.stat().st_size
        if size > MAX_FILE_BYTES:
            problems.append(f"{rel}: {size // 1024} KiB is over the {MAX_FILE_BYTES // 1024} KiB limit")
            continue
        with path.open("rb") as handle:
            start = handle.read(4)
        if start == b"\x7fELF":
            problems.append(f"{rel}: is an ELF executable (see LEGAL.md)")
        elif start in (b"RTPK", b"I3D_", b"TIM2"):
            problems.append(f"{rel}: is a file in the game's own format (see LEGAL.md); keep the .glb or the script it is made from")
    return problems


def check_symbol_file(path: Path, root: Path) -> list[str]:
    """Ghidra's ImportSymbolsScript.py reads 'name address [f|l]' per line; no comments or blank lines."""
    rel = path.relative_to(root)
    problems: list[str] = []
    names: dict[str, int] = {}
    addresses: dict[int, int] = {}
    for lineno, line in enumerate(path.read_text(encoding="utf-8").splitlines(), start=1):
        match = SYMBOL_LINE.match(line)
        if not match:
            problems.append(f"{rel}:{lineno}: expected 'Name 0x00123456 f' (single spaces, no comments), got {line!r}")
            continue
        name, addr_text, _kind = match.groups()
        addr = int(addr_text, 16)
        if name in names:
            problems.append(f"{rel}:{lineno}: name {name!r} already used on line {names[name]}")
        else:
            names[name] = lineno
        if addr in addresses:
            problems.append(f"{rel}:{lineno}: address {addr_text} already named on line {addresses[addr]}")
        else:
            addresses[addr] = lineno
        if not 0x00000000 <= addr <= 0x01FFFFFF and not 0x70000000 <= addr <= 0x70003FFF:
            problems.append(f"{rel}:{lineno}: {addr_text} is outside EE RAM and scratchpad")
    return problems


def main(root: Path = ROOT) -> int:
    files = tracked_files(root)
    problems = check_game_files(root, files)
    symbols_dir = root / "re" / "symbols"
    if symbols_dir.is_dir():
        for path in sorted(symbols_dir.glob("*.txt")):
            problems.extend(check_symbol_file(path, root))

    if problems:
        print("Repository check FAILED:\n")
        for problem in problems:
            print(f"  - {problem}")
        return 1
    print(f"Repository check passed ({len(files)} files).")
    return 0


if __name__ == "__main__":
    sys.exit(main())
