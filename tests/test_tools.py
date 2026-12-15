"""Tests for the project's tools. Uses only synthetic data, never game files."""

from __future__ import annotations

import struct
import sys
import tempfile
import textwrap
import unittest
import zlib
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "tools"))

import build_pnach  # noqa: E402
import check_repo  # noqa: E402
import pcsx2_crc  # noqa: E402

GAME_TXT = "serial=SLUS-21448\ncrc=F3FD313E\ngametitle=Rule of Rose (NTSC-U) (SLUS-21448)\n"


def module(mid: str, name: str, addr: str, status: str = "tested", extra: str = "", ptype: str = "word") -> str:
    value = "00" if ptype == "byte" else "0000000C"
    return textwrap.dedent(
        f"""\
        // @id: {mid}
        // @name: {name}
        // @category: Combat
        // @author: tester
        // @status: {status}
        // @description: Test module.
        {extra}
        patch=1,EE,{addr},{ptype},{value}   // test
        """
    )


class Pcsx2CrcTests(unittest.TestCase):
    def test_xor_of_words(self):
        data = struct.pack("<III", 0x11111111, 0x22222222, 0x0F0F0F0F)
        self.assertEqual(pcsx2_crc.pcsx2_crc(data), f"{0x11111111 ^ 0x22222222 ^ 0x0F0F0F0F:08X}")

    def test_trailing_bytes_ignored(self):
        self.assertEqual(pcsx2_crc.pcsx2_crc(struct.pack("<I", 0xDEADBEEF) + b"\x01\x02"), "DEADBEEF")

    def test_identify_unknown(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "FAKE.ELF"
            path.write_bytes(b"\x7fELF" + b"\x00" * 60)
            info = pcsx2_crc.identify(path)
            self.assertEqual(info["is_elf"], "yes")
            self.assertEqual(info["serial"], "unknown")

    def test_recomp_identity(self):
        # A minimal 32-bit little-endian ELF header with entry point 0x00100008.
        header = bytearray(0x34)
        header[:4] = b"\x7fELF"
        header[4], header[5] = 1, 1
        struct.pack_into("<I", header, 0x18, 0x00100008)
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "FAKE.ELF"
            path.write_bytes(bytes(header))
            info = pcsx2_crc.identify(path)
            self.assertEqual(info["elf_entry"], "0x00100008")
            self.assertEqual(info["file_crc32"], f"0x{zlib.crc32(bytes(header)):08X}")

    def test_entry_not_elf(self):
        self.assertEqual(pcsx2_crc.elf_entry(b"not an elf at all, just text"), "n/a")

    def test_identify_known_versions(self):
        expected = {"F3FD313E": "SLUS-21448", "52585249": "SLES-54218", "72588D1A": "SCPS-15093"}
        magic = struct.unpack("<I", b"\x7fELF")[0]
        for crc, serial in expected.items():
            with self.subTest(crc=crc), tempfile.TemporaryDirectory() as tmp:
                path = Path(tmp) / "FAKE.ELF"
                # The ELF magic word XORed with this word gives exactly the target CRC.
                path.write_bytes(b"\x7fELF" + struct.pack("<I", magic ^ int(crc, 16)))
                info = pcsx2_crc.identify(path)
                self.assertEqual(info["pcsx2_crc"], crc)
                self.assertEqual(info["serial"], serial)


class BuildPnachTests(unittest.TestCase):
    def setUp(self):
        self._tmp = tempfile.TemporaryDirectory()
        self.root = Path(self._tmp.name)
        self.patches = self.root / "patches"
        self.serial = self.patches / "SLUS-21448"
        (self.serial / "combat").mkdir(parents=True)
        (self.serial / "game.txt").write_text(GAME_TXT)
        (self.patches / "_template").mkdir()
        (self.patches / "_template" / "x.pnach").write_text("this is not valid and must be skipped")
        self.out = self.root / "dist"

    def tearDown(self):
        self._tmp.cleanup()

    def write(self, name: str, text: str):
        (self.serial / "combat" / name).write_text(text)

    def build(self, experimental: bool = False):
        return build_pnach.build(self.patches, self.out, experimental, check_only=False)

    def test_builds_tested_module(self):
        self.write("a.pnach", module("combat.a", "Module A", "0012ABCD"))
        written = self.build()
        self.assertEqual([p.name for p in written], ["SLUS-21448_F3FD313E.pnach"])
        text = written[0].read_text()
        self.assertIn("gametitle=Rule of Rose (NTSC-U) (SLUS-21448)", text)
        self.assertIn("[Rule of Rose 1.5\\Combat\\Module A]", text)
        self.assertIn("patch=1,EE,0012ABCD,word,0000000C", text)
        self.assertNotIn("// test", text)

    def test_experimental_only_with_flag(self):
        self.write("a.pnach", module("combat.a", "Module A", "0012ABCD", status="experimental"))
        self.assertEqual(self.build(), [])
        text = self.build(experimental=True)[0].read_text()
        self.assertIn("[EXPERIMENTAL]", text)

    def test_broken_never_built(self):
        self.write("a.pnach", module("combat.a", "Module A", "0012ABCD", status="broken"))
        self.assertEqual(self.build(experimental=True), [])

    def test_overlapping_writes_rejected(self):
        self.write("a.pnach", module("combat.a", "Module A", "0012ABCC"))
        self.write("b.pnach", module("combat.b", "Module B", "0012ABCE", ptype="byte"))
        with self.assertRaises(build_pnach.BuildError):
            self.build()

    def test_overlap_allowed_when_conflict_declared(self):
        self.write("a.pnach", module("combat.a", "Module A", "0012ABCC", extra="// @conflicts: combat.b"))
        self.write("b.pnach", module("combat.b", "Module B", "0012ABCC"))
        text = self.build()[0].read_text()
        self.assertIn("Don't combine with: combat.b", text)

    def test_missing_requirement_rejected(self):
        self.write("a.pnach", module("combat.a", "Module A", "0012ABCC", extra="// @requires: combat.b"))
        self.write("b.pnach", module("combat.b", "Module B", "00200000", status="experimental"))
        with self.assertRaises(build_pnach.BuildError):
            self.build()

    def test_bad_patch_line_rejected(self):
        self.write("a.pnach", module("combat.a", "Module A", "12AB"))
        with self.assertRaises(build_pnach.BuildError):
            self.build()

    def test_value_too_wide_rejected(self):
        self.write("a.pnach", module("combat.a", "Module A", "0012ABCD").replace("word,0000000C", "byte,0C0C"))
        with self.assertRaises(build_pnach.BuildError):
            self.build()

    def test_missing_header_rejected(self):
        self.write("a.pnach", module("combat.a", "Module A", "0012ABCD").replace("// @author: tester\n", ""))
        with self.assertRaises(build_pnach.BuildError):
            self.build()

    def test_duplicate_ids_rejected(self):
        self.write("a.pnach", module("combat.a", "Module A", "0012ABCD"))
        self.write("b.pnach", module("combat.a", "Module B", "00200000"))
        with self.assertRaises(build_pnach.BuildError):
            self.build()

    def test_empty_serial_writes_nothing(self):
        self.assertEqual(self.build(), [])


class CheckRepoTests(unittest.TestCase):
    def setUp(self):
        self._tmp = tempfile.TemporaryDirectory()
        self.root = Path(self._tmp.name)

    def tearDown(self):
        self._tmp.cleanup()

    def problems(self, name: str, content: bytes) -> list[str]:
        path = self.root / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(content)
        return check_repo.check_game_files(self.root, [path])

    def test_blocks_disc_image(self):
        self.assertTrue(self.problems("game.iso", b"x"))

    def test_blocks_executable_name(self):
        self.assertTrue(self.problems("SLUS_214.48", b"x"))

    def test_blocks_elf_magic(self):
        self.assertTrue(self.problems("innocent.dat", b"\x7fELF" + b"\x00" * 16))

    def test_blocks_texture_dump(self):
        self.assertTrue(self.problems("textures/SLUS-21448/dumps/abc.png", b"x"))

    def test_blocks_large_file(self):
        self.assertTrue(self.problems("big.txt", b"x" * (check_repo.MAX_FILE_BYTES + 1)))

    def test_allows_docs(self):
        self.assertEqual(self.problems("docs/readme.md", b"# hello"), [])

    def symbol_problems(self, text: str) -> list[str]:
        path = self.root / "SLUS-21448.txt"
        path.write_text(text)
        return check_repo.check_symbol_file(path, self.root)

    def test_symbols_valid(self):
        self.assertEqual(self.symbol_problems("Jennifer_ApplyDamage 0x0012ABCD f\ng_Jennifer 0x003F0000 l\n"), [])

    def test_symbols_empty_file_ok(self):
        self.assertEqual(self.symbol_problems(""), [])

    def test_symbols_reject_comments_and_duplicates(self):
        self.assertTrue(self.symbol_problems("# comment\n"))
        self.assertTrue(self.symbol_problems("A 0x00100000 f\nA 0x00100004 f\n"))
        self.assertTrue(self.symbol_problems("A 0x00100000 f\nB 0x00100000 f\n"))

    def test_symbols_reject_out_of_range(self):
        self.assertTrue(self.symbol_problems("A 0x80000000 f\n"))


if __name__ == "__main__":
    unittest.main()
