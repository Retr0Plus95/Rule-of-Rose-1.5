#!/usr/bin/env python3
"""What do the named sounds of the disc really hold? Many names have nothing behind them, and a name says little about the length.

    python3 tools/sounds.py laugh giggle cry      # every name with one of these words in it
    python3 tools/sounds.py ""                    # all of them

One line each: name, the pack it lies in (a pack comes with a chapter or a room), seconds, and how loud it is in every fifth of a second (0 to 32767; EMPTY: nothing in it).
Any of them can be played in every chapter: src/ror15/cuts.cpp takes a single sound out of the pack of another one. Nothing is played or written here.
"""
from __future__ import annotations

import math
import struct
import sys
from pathlib import Path

DISC = Path.home() / ".local/share/rule-of-rose-1.5/disc/DATA/SND/XV"
FILTERS = ((0, 0), (60, 0), (115, -52), (98, -55), (122, -60))


def samples(pack: bytes, at: int) -> list[float]:
    """The game's sound format: blocks of 16 bytes, 28 samples each."""
    out: list[float] = []
    p = q = 0.0
    while at + 16 <= len(pack):
        shift, kind, flag = min(pack[at] & 15, 12), min(pack[at] >> 4, 4), pack[at + 1]
        for i in range(28):
            n = (pack[at + 2 + i // 2] >> (4 * (i & 1))) & 15
            v = (n - 16 if n > 7 else n) * (1 << (12 - shift)) + (p * FILTERS[kind][0] + q * FILTERS[kind][1]) / 64
            q, p = p, v
            out.append(v)
        at += 16
        if flag & 1:
            break
    return out


def heard(pack: bytes, program: int, note: int) -> tuple[list[float], float]:
    head = struct.unpack_from("<12I", pack, 0)
    group = struct.unpack_from("<I", pack, head[8] + 4 + 4 * program)[0]
    entry = struct.unpack_from("<I", pack, group + 4 + 4 * note)[0]
    played = pack[struct.unpack_from("<I", pack, entry + 4)[0] + 1]
    tones = pack.find(b"TGSP", 0x30) + 8
    for j in range(struct.unpack_from("<I", pack, tones - 4)[0] // 36):
        tone = tones + 36 * j
        if pack[tone + 4] <= played <= pack[tone + 5]:
            return samples(pack, len(pack) - head[6] + struct.unpack_from("<I", pack, tone + 0x14)[0]), 48000 * 2 ** ((played - pack[tone + 6]) / 12)
    return [], 48000.0


def main(words: list[str]) -> int:
    if not words or words[0] in ("-h", "--help"):
        print(__doc__)
        return 0
    table = (DISC / "G000_TBL.BIN").read_bytes()
    for at in range(0, len(table) - 0x37, 0x38):
        name = table[at:at + 0x1C].split(b"\0")[0].decode("latin1")
        if not any(word.lower() in name.lower() for word in words):
            continue
        which, bank, program, note = struct.unpack_from("<iHHH", table, at + 0x1C)
        file = DISC / f"{bank:02d}{which >> 16 & 255:02d}.SE"
        if not file.exists():
            print(f"{name:28} no pack {file.name}")
            continue
        try:
            sound, rate = heard(file.read_bytes(), program, note)
        except struct.error:
            print(f"{name:28} {file.name} can't be read")
            continue
        piece = max(int(rate / 5), 1)
        loud = [int(math.sqrt(sum(v * v for v in sound[j:j + piece]) / piece)) for j in range(0, len(sound), piece)]
        print(f"{name:28} {file.name} {len(sound) / rate:5.2f} s", "EMPTY" if len(sound) < 120 else loud[:14])
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
