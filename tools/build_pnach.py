#!/usr/bin/env python3
"""Build Rule of Rose 1.5 patch modules into PCSX2 2.x patch files.

Reads   patches/<SERIAL>/game.txt          (serial, crc, gametitle)
        patches/<SERIAL>/**/*.pnach        (one module per file, see docs/05-writing-patches.md)
Writes  dist/<SERIAL>_<CRC>.pnach          (each module becomes a toggle in PCSX2)

Usage:
    python tools/build_pnach.py                         # tested modules only
    python tools/build_pnach.py --include-experimental  # also experimental modules
    python tools/build_pnach.py --check                 # validate only, write nothing
"""

from __future__ import annotations

import argparse
import re
import sys
from dataclasses import dataclass, field
from pathlib import Path

PROJECT = "Rule of Rose 1.5"
REPO_URL = "https://github.com/Retr0Plus95/Rule-of-Rose-1.5"

CATEGORIES = ("Combat", "Movement", "Aiming", "Brown", "Weapons", "Graphics", "Fixes", "Debug")
STATUSES = ("experimental", "tested", "broken")
REQUIRED_KEYS = ("id", "name", "category", "author", "status", "description")
LIST_KEYS = ("conflicts", "requires")

HEADER_RE = re.compile(r"^//\s*@([a-z]+)\s*:\s*(.*?)\s*$")
PATCH_RE = re.compile(
    r"^patch=(?P<when>[0-2]),(?P<cpu>EE|IOP),(?P<addr>[0-9A-Fa-f]{8}),"
    r"(?P<type>byte|short|word|double|extended|beshort|beword|bedouble),(?P<value>[0-9A-Fa-f]{1,16})$"
)
ID_RE = re.compile(r"^[a-z0-9]+(\.[a-z0-9][a-z0-9-]*)+$")
SERIAL_RE = re.compile(r"^[A-Z]{4}-\d{5}$")
CRC_RE = re.compile(r"^[0-9A-F]{8}$")

# Width in bytes written by each patch type (extended codes: assume a 32-bit write).
TYPE_WIDTH = {"byte": 1, "short": 2, "beshort": 2, "word": 4, "beword": 4, "extended": 4, "double": 8, "bedouble": 8}
MAX_VALUE_DIGITS = {"byte": 2, "short": 4, "beshort": 4, "word": 8, "beword": 8, "extended": 8, "double": 16, "bedouble": 16}


class BuildError(Exception):
    pass


@dataclass
class PatchLine:
    text: str
    cpu: str
    addr: int
    width: int
    lineno: int


@dataclass
class Module:
    path: Path
    meta: dict[str, str]
    patches: list[PatchLine] = field(default_factory=list)

    @property
    def id(self) -> str:
        return self.meta["id"]

    def listed(self, key: str) -> set[str]:
        raw = self.meta.get(key, "")
        return {item.strip() for item in raw.split(",") if item.strip()}


@dataclass
class Game:
    serial: str
    crc: str
    gametitle: str


def read_game(serial_dir: Path) -> Game:
    path = serial_dir / "game.txt"
    if not path.is_file():
        raise BuildError(f"{serial_dir}: missing game.txt")
    values: dict[str, str] = {}
    for raw in path.read_text(encoding="utf-8").splitlines():
        line = raw.strip()
        if not line or line.startswith("#"):
            continue
        key, sep, value = line.partition("=")
        if not sep:
            raise BuildError(f"{path}: expected key=value, got {raw!r}")
        values[key.strip()] = value.strip()
    for key in ("serial", "crc", "gametitle"):
        if not values.get(key):
            raise BuildError(f"{path}: missing '{key}'")
    serial, crc = values["serial"], values["crc"].upper()
    if not SERIAL_RE.match(serial):
        raise BuildError(f"{path}: serial {serial!r} should look like SLUS-21448")
    if serial != serial_dir.name:
        raise BuildError(f"{path}: serial {serial!r} doesn't match folder name {serial_dir.name!r}")
    if not CRC_RE.match(crc):
        raise BuildError(f"{path}: crc {crc!r} should be 8 hex digits")
    return Game(serial=serial, crc=crc, gametitle=values["gametitle"])


def parse_module(path: Path) -> Module:
    meta: dict[str, str] = {}
    patches: list[PatchLine] = []
    errors: list[str] = []

    for lineno, raw in enumerate(path.read_text(encoding="utf-8").splitlines(), start=1):
        line = raw.strip()
        if not line:
            continue
        header = HEADER_RE.match(line)
        if header:
            key, value = header.groups()
            if key in meta:
                errors.append(f"line {lineno}: duplicate @{key}")
            meta[key] = value
            continue
        if line.startswith("//"):
            continue
        code = line.split("//", 1)[0].strip()
        match = PATCH_RE.match(code)
        if not match:
            errors.append(f"line {lineno}: not a valid patch line: {raw.strip()!r}")
            continue
        ptype, value = match["type"], match["value"]
        if len(value) > MAX_VALUE_DIGITS[ptype]:
            errors.append(f"line {lineno}: value {value} is too wide for type '{ptype}'")
            continue
        addr = int(match["addr"], 16)
        if ptype == "extended":
            addr &= 0x0FFFFFFF  # top nibble is the code type
        patches.append(PatchLine(text=code, cpu=match["cpu"], addr=addr, width=TYPE_WIDTH[ptype], lineno=lineno))

    for key in REQUIRED_KEYS:
        if not meta.get(key):
            errors.append(f"missing @{key}")
    if meta.get("id") and not ID_RE.match(meta["id"]):
        errors.append(f"@id {meta['id']!r} should look like 'combat.hitstun-cap'")
    if meta.get("category") and meta["category"] not in CATEGORIES:
        errors.append(f"@category {meta['category']!r} must be one of: {', '.join(CATEGORIES)}")
    if meta.get("status") and meta["status"] not in STATUSES:
        errors.append(f"@status {meta['status']!r} must be one of: {', '.join(STATUSES)}")
    if not patches:
        errors.append("module has no patch lines")

    if errors:
        raise BuildError(f"{path}:\n  " + "\n  ".join(errors))
    return Module(path=path, meta=meta, patches=patches)


def select_modules(modules: list[Module], include_experimental: bool) -> tuple[list[Module], list[str]]:
    """Validate the module set and return (included modules, warnings)."""
    by_id: dict[str, Module] = {}
    for module in modules:
        if module.id in by_id:
            raise BuildError(f"duplicate @id {module.id!r} in {by_id[module.id].path} and {module.path}")
        by_id[module.id] = module

    for module in modules:
        for key in LIST_KEYS:
            for ref in module.listed(key):
                if ref not in by_id:
                    raise BuildError(f"{module.path}: @{key} refers to unknown module {ref!r}")

    allowed = {"tested", "experimental"} if include_experimental else {"tested"}
    included = [m for m in modules if m.meta["status"] in allowed]
    included_ids = {m.id for m in included}
    warnings = [f"skipped {m.id} ({m.meta['status']})" for m in modules if m.id not in included_ids]

    for module in included:
        missing = module.listed("requires") - included_ids
        if missing:
            raise BuildError(
                f"{module.id} requires {', '.join(sorted(missing))}, which is not included "
                f"(is it experimental or broken?)"
            )

    # Two included modules writing the same bytes must declare each other as conflicts.
    for i, a in enumerate(included):
        for b in included[i + 1 :]:
            declared = b.id in a.listed("conflicts") or a.id in b.listed("conflicts")
            for pa in a.patches:
                for pb in b.patches:
                    overlap = pa.cpu == pb.cpu and pa.addr < pb.addr + pb.width and pb.addr < pa.addr + pa.width
                    if overlap and not declared:
                        raise BuildError(
                            f"{a.id} (line {pa.lineno}) and {b.id} (line {pb.lineno}) both write "
                            f"{pa.cpu} 0x{max(pa.addr, pb.addr):08X}. Declare @conflicts or merge them."
                        )
    return included, warnings


def render(game: Game, modules: list[Module]) -> str:
    lines = [
        f"gametitle={game.gametitle}",
        f"// {PROJECT} patch pack, built by tools/build_pnach.py",
        f"// {REPO_URL}",
        "// Enable cheats for this game in PCSX2, then toggle modules under Properties > Cheats.",
        "",
    ]
    order = {name: i for i, name in enumerate(CATEGORIES)}
    for module in sorted(modules, key=lambda m: (order[m.meta["category"]], m.meta["name"].lower())):
        meta = module.meta
        description = meta["description"]
        if meta["status"] == "experimental":
            description = f"[EXPERIMENTAL] {description}"
        conflicts = sorted(module.listed("conflicts"))
        if conflicts:
            description += f" Don't combine with: {', '.join(conflicts)}."
        lines.append(f"[{PROJECT}\\{meta['category']}\\{meta['name']}]")
        lines.append(f"description={description}")
        lines.append(f"author={meta['author']}")
        lines.extend(p.text for p in module.patches)
        lines.append("")
    return "\n".join(lines)


def build(patches_dir: Path, out_dir: Path, include_experimental: bool, check_only: bool) -> list[Path]:
    written: list[Path] = []
    serial_dirs = sorted(p for p in patches_dir.iterdir() if p.is_dir() and not p.name.startswith(("_", ".")))
    for serial_dir in serial_dirs:
        game = read_game(serial_dir)
        modules = [parse_module(p) for p in sorted(serial_dir.rglob("*.pnach"))]
        included, warnings = select_modules(modules, include_experimental)
        for warning in warnings:
            print(f"  note: {game.serial}: {warning}")
        if not included:
            print(f"{game.serial}: no modules to build yet")
            continue
        target = out_dir / f"{game.serial}_{game.crc}.pnach"
        if check_only:
            print(f"{game.serial}: {len(included)} module(s) OK")
            continue
        out_dir.mkdir(parents=True, exist_ok=True)
        target.write_text(render(game, included), encoding="utf-8")
        print(f"{game.serial}: wrote {target} ({len(included)} module(s))")
        written.append(target)
    return written


def main(argv: list[str] | None = None) -> int:
    root = Path(__file__).resolve().parent.parent
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--patches-dir", type=Path, default=root / "patches")
    parser.add_argument("--out", type=Path, default=root / "dist")
    parser.add_argument("--include-experimental", action="store_true")
    parser.add_argument("--check", action="store_true", help="validate only, write nothing")
    args = parser.parse_args(argv)

    try:
        build(args.patches_dir, args.out, args.include_experimental, args.check)
    except BuildError as exc:
        print(f"error: {exc}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
