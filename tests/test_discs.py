#!/usr/bin/env python3
"""tools/discs.py: two discs side by side. The discs are made here, out of nothing of the game."""

from __future__ import annotations

import struct
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "tools"))
import discs


def record(name: bytes, at: int, size: int, folder: bool) -> bytes:
    body = struct.pack("<BI", 0, at) + struct.pack(">I", at) + struct.pack("<I", size) + struct.pack(">I", size) + bytes(7) + bytes([2 if folder else 0, 0, 0, 1, 0, 0, 1, len(name)]) + name
    body += bytes((len(body) + 1) % 2)
    return bytes([len(body) + 1]) + body


def image(files: dict[str, bytes]) -> bytes:
    """A small ISO 9660 image with these files at its top and in one folder, DATA."""
    top, data, sectors = b"", b"", []
    for name, words in files.items():
        entry = record(name.split("/")[-1].encode() + b";1", 20 + len(sectors), len(words), False)
        assert len(words) <= 2048
        sectors.append(words.ljust(2048, b"\0"))
        if "/" in name:
            data += entry
        else:
            top += entry
    dots = lambda at: record(b"\0", at, 2048, True) + record(b"\1", 18, 2048, True)
    top, data = dots(18) + record(b"DATA", 19, 2048, True) + top, dots(19) + data
    head = (b"\x01CD001\x01" + bytes(149) + record(b"\0", 18, 2048, True)).ljust(2048, b"\0")
    return bytes(16 * 2048) + head + bytes(2048) + top.ljust(2048, b"\0") + data.ljust(2048, b"\0") + b"".join(sectors)


class Discs(unittest.TestCase):
    ONE = {"SLUS_214.48": b"us", "DATA/ROOM.RPK": b"room", "DATA/WORDS.BIN": b"hello", "DATA/ATLUS.BIN": b"a"}
    OTHER = {"SLES_542.18": b"eu", "DATA/ROOM.RPK": b"room", "DATA/WORDS.BIN": b"salut", "DATA/FRENCH.BIN": b"f"}
    FOUND = {"SLUS_214.48": "first", "SLES_542.18": "second", "DATA/ROOM.RPK": "same", "DATA/WORDS.BIN": "differs", "DATA/ATLUS.BIN": "first", "DATA/FRENCH.BIN": "second"}

    def setUp(self):
        self.held = tempfile.TemporaryDirectory()
        self.addCleanup(self.held.cleanup)
        self.top = Path(self.held.name)

    def test_two_images(self):
        for name, files in (("one.iso", self.ONE), ("other.iso", self.OTHER)):
            (self.top / name).write_bytes(image(files))
        one, other = discs.read(self.top / "one.iso"), discs.read(self.top / "other.iso")
        self.assertEqual((discs.program(one), discs.program(other)), ("SLUS_214.48", "SLES_542.18"))
        self.assertEqual(discs.compare(one, other), self.FOUND)

    def test_an_image_and_a_folder(self):
        (self.top / "one.iso").write_bytes(image(self.ONE))
        for name, words in self.OTHER.items():
            file = self.top / "disc" / name.lower()
            file.parent.mkdir(parents=True, exist_ok=True)
            file.write_bytes(words)
        self.assertEqual(discs.compare(discs.read(self.top / "one.iso"), discs.read(self.top / "disc")), self.FOUND)

    def test_what_is_no_disc(self):
        whole = image(self.ONE)
        for words in (b"no disc", bytes(2352 * 40), whole[:-2048 - 1]):
            (self.top / "bad.iso").write_bytes(words)
            with self.assertRaises(SystemExit):
                discs.read(self.top / "bad.iso")


if __name__ == "__main__":
    unittest.main()
