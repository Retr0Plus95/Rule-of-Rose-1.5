#!/usr/bin/env python3
"""Identify a Rule of Rose version from the game executable on YOUR OWN disc.

Prints the CRC that PCSX2 uses to identify the game (the XOR of every 32-bit
little-endian word in the executable) and a SHA-256 hash. Nothing is uploaded
or written anywhere.

Usage:
    python tools/pcsx2_crc.py path/to/SLUS_214.48
"""

from __future__ import annotations

import argparse
import hashlib
import struct
import sys
from pathlib import Path

# CRC -> (serial, region). These match the file names in PCSX2's patch database
# (github.com/PCSX2/pcsx2_patches). Add entries as contributors verify them.
KNOWN_VERSIONS: dict[str, tuple[str, str]] = {
    "F3FD313E": ("SLUS-21448", "NTSC-U (North America)"),
    "52585249": ("SLES-54218", "PAL (Europe)"),
    "72588D1A": ("SCPS-15093", "NTSC-J (Japan)"),
}

ELF_MAGIC = b"\x7fELF"


def pcsx2_crc(data: bytes) -> str:
    """Return the PCSX2-style CRC: XOR of all complete 32-bit little-endian words."""
    crc = 0
    usable = len(data) - (len(data) % 4)
    for (word,) in struct.iter_unpack("<I", data[:usable]):
        crc ^= word
    return f"{crc:08X}"


def identify(path: Path) -> dict[str, str]:
    data = path.read_bytes()
    crc = pcsx2_crc(data)
    serial, region = KNOWN_VERSIONS.get(crc, ("unknown", "unknown"))
    return {
        "file": path.name,
        "size": str(len(data)),
        "is_elf": "yes" if data[:4] == ELF_MAGIC else "NO (is this the right file?)",
        "pcsx2_crc": crc,
        "sha256": hashlib.sha256(data).hexdigest(),
        "serial": serial,
        "region": region,
    }


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("elf", type=Path, help="the game executable named in SYSTEM.CNF (e.g. SLUS_214.48)")
    args = parser.parse_args(argv)

    if not args.elf.is_file():
        print(f"error: {args.elf} is not a file", file=sys.stderr)
        return 2

    info = identify(args.elf)
    width = max(len(k) for k in info)
    for key, value in info.items():
        print(f"{key.ljust(width)}  {value}")

    if info["serial"] == "unknown":
        print(
            "\nThis CRC isn't in the known-version table yet. If this is a Rule of Rose disc,"
            "\nplease open an issue with the serial, CRC and SHA-256 (never the file itself).",
        )
    return 0


if __name__ == "__main__":
    sys.exit(main())
