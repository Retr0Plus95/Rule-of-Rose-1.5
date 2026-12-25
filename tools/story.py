#!/usr/bin/env python3
"""The way of the story, read from the scripts on YOUR disc before anybody walks it: what each step needs and what can stop her.

Usage:
    python3 tools/story.py 2                    chapter 2, step by step: room, place, button, thing, flags, what it gives, scenes, films
    python3 tools/story.py 2 locks              what can hold her: Start and the bag left shut, waits without an end, shut doors, flags nobody sets
    python3 tools/story.py 2 room 10            every place in room 10 that waits for her
    python3 tools/story.py 2 flag 7506          who sets this flag, who clears it, who asks for it (a number or a part of its name)
    python3 tools/story.py 2 thing 2666         where a thing comes from and what it is good for
    python3 tools/story.py 2 way 3 32           the rooms between two rooms, and what their doors ask for
    python3 tools/story.py 0 needs              every thing, and the chapters whose doors, scripts and scents ask for it (all chapters)
    python3 tools/story.py 2 fights             every room whose scripts bring enemies: how many, and what waits until they lie there
    python3 tools/story.py 2 script 10 ae74     one script in short: its calls in order

Nothing is written down and nothing of the game goes into this folder: all of it is read again each time (a chapter takes about two seconds).
How it reads: every script is worked through from top to bottom, both sides of each "if", with real numbers in the registers. So a place, a flag
or a thing is exact, but whether an "if" is taken is not known: such lines say "asks".
"""

from __future__ import annotations

import argparse
import re
import struct
import sys
from collections import defaultdict, deque
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import maps
import playtest

CODE, SMALL, GLOBALS, BITS, STACK = 0x408160, 0x2000000, 0x3000000, 0x4000000, 0x5000000
STEP = 0x27
INSIDE, FACING, CROSS, FLAGS, USED, HIGH, TOOK, NEAR, FACES, COMPARE, BIT, CORNERS = 1, 8, 0x10, 0x20, 0x40, 0x100, 0x200, 0x1000, 0x4000, 0x8000, 0x10000, 0x40000
TAKEN = 0x100004                                # the pause that shuts Start and her bag
SYSTEM = re.compile("SFN|FLG_CMN")             # flags of the machinery: fades, menus, doors
WAITS = {4: "a script", 9: "a button", 10: "an answer", 12: "someone's movement", 15: "a system message", 16: "a script", 17: "someone's movement", 18: "flag 62"}


def signed(x: int, bits: int = 16) -> int:
    return x - (1 << bits) if x >> (bits - 1) & 1 else x


def as_float(x: int) -> float:
    return struct.unpack("<f", struct.pack("<I", x & 0xffffffff))[0]


def as_bits(x: float) -> int:
    try:
        return struct.unpack("<I", struct.pack("<f", x))[0]
    except OverflowError:
        return 0


class Script:
    """One script of the disc: its functions, and what each of them does in order."""

    def __init__(self, image: bytes):
        self.image = image
        head = struct.unpack_from("<12I", image, 0)
        self.data, self.link = head[5], head[9]
        self.end = head[5] + head[6]
        self.small = signed(head[3], 32) + self.end + 0x8000
        self.words = struct.unpack_from(f"<{(self.data - 0x30) // 4}I", image, 0x30)
        starts = [i for i, w in enumerate(self.words) if w & 0xffff8000 == 0x27bd8000] + [len(self.words)]
        self.functions = {CODE + a * 4: (a, b) for a, b in zip(starts, starts[1:])}
        self.told: dict[int, list] = {}
        self.stays: dict[int, tuple[set, set]] = {}

    def offset(self, address: int) -> int | None:
        if SMALL <= address < SMALL + len(self.image):
            return address - SMALL
        off = address - self.link + self.data
        return off if self.data <= off < len(self.image) else None

    def text(self, address: int) -> str | None:
        off = self.offset(address & 0xffffffff)
        if off is None:
            return None
        end = self.image.find(b"\0", off)
        raw = self.image[off:end]
        return raw.decode("shift_jis", "replace") if len(raw) > 1 and all(c >= 0x20 or c in (9, 10) for c in raw) else None

    def does(self, start: int) -> list:
        """The calls of one function, from top to bottom: (place, kind, values)."""
        if start in self.told:
            return self.told[start]
        out: list = []
        self.told[start] = out
        first, last = self.functions[start]
        r = [0] * 32
        f = [0] * 32
        r[28], r[29] = SMALL + self.small, STACK
        memory: dict[int, int] = {}
        asked: dict[int, int] = {}              # a register that holds a word of the flags
        hi = lo = 0

        def load(address: int, size: int = 4) -> int:
            address &= 0xffffffff
            if address in memory:
                return memory[address]
            off = self.offset(address)
            if off is None or off + size > len(self.image):
                return 0
            if off == self.end - 0x20:
                return GLOBALS
            if off == self.end - 0x10:
                return BITS
            return int.from_bytes(self.image[off:off + size], "little")

        def one(i: int) -> None:
            nonlocal hi, lo
            w = self.words[i]
            op, s, t, d, sh, fn = w >> 26, w >> 21 & 31, w >> 16 & 31, w >> 11 & 31, w >> 6 & 31, w & 63
            imm = signed(w & 0xffff)
            where = CODE + i * 4
            to = value = None
            if op in (8, 9, 0x18, 0x19):
                to, value = t, r[s] + imm
            elif op == 0xf:
                to, value = t, (w & 0xffff) << 16
            elif op == 0xd:
                to, value = t, r[s] | w & 0xffff
            elif op == 0xc:
                to, value = t, r[s] & w & 0xffff
                if s in asked:
                    self.flag_asked(out, where, asked[s], w & 0xffff)
            elif op == 0xe:
                to, value = t, r[s] ^ w & 0xffff
            elif op in (0xa, 0xb):
                to, value = t, int(signed(r[s] & 0xffffffff, 32) < imm)
                self.global_asked(out, where, asked.get(s), "<", imm)
            elif op in (0x23, 0x21, 0x25, 0x20, 0x24, 0x37):
                size = {0x23: 4, 0x21: 2, 0x25: 2, 0x20: 1, 0x24: 1, 0x37: 4}[op]
                address = r[s] + imm & 0xffffffff
                to, value = t, load(address, size)
                asked.pop(t, None)
                if BITS <= address < BITS + 0x1000 or GLOBALS <= address < GLOBALS + 0x1000:
                    asked[t] = address
                r[t] = value & 0xffffffff if t else 0
                return
            elif op in (0x2b, 0x29, 0x28, 0x3f):
                address = r[s] + imm & 0xffffffff
                memory[address] = r[t]
                if GLOBALS <= address < GLOBALS + 0x1000:
                    out.append((where, "global", ((address - GLOBALS) // 4, signed(r[t], 32))))
            elif op == 0x31:
                f[t] = load(r[s] + imm)
            elif op == 0x39:
                memory[r[s] + imm & 0xffffffff] = f[t]
            elif op == 0x11:
                if s == 4:
                    f[d] = r[t]
                elif s == 0:
                    to, value = t, f[d]
                elif s == 20 and fn == 32:
                    f[sh] = as_bits(float(signed(f[d], 32)))
                elif s == 16 and fn in (0, 1, 2, 3, 6, 7):
                    a, b = as_float(f[d]), as_float(f[t])
                    f[sh] = as_bits({0: a + b, 1: a - b, 2: a * b, 3: a / b if b else 0.0, 6: a, 7: -a}[fn])
            elif op == 0:
                a, b = r[s], r[t]
                if fn in (0x21, 0x2d):
                    to, value = d, a + b
                elif fn in (0x23, 0x2f):
                    to, value = d, a - b
                elif fn == 0x25:
                    to, value = d, a | b
                elif fn == 0x24:
                    to, value = d, a & b
                    for q, other in ((s, b), (t, a)):
                        if q in asked:
                            self.flag_asked(out, where, asked[q], other)
                elif fn == 0:
                    to, value = d, b << sh
                elif fn == 2:
                    to, value = d, b >> sh
                elif fn == 3:
                    to, value = d, signed(b, 32) >> sh
                elif fn == 0x2a:
                    to, value = d, int(signed(a, 32) < signed(b, 32))
                elif fn == 0x2b:
                    to, value = d, int(a < b)
                elif fn == 0x18:
                    product = signed(a, 32) * signed(b, 32)
                    hi, lo = product >> 32, product & 0xffffffff
                    to, value = d, lo
                elif fn == 0x10:
                    to, value = d, hi
                elif fn == 0x12:
                    to, value = d, lo
            elif op in (4, 5, 0x14, 0x15):
                for q, other in ((s, r[t]), (t, r[s])):
                    self.global_asked(out, where, asked.get(q), "is", signed(other, 32))
            if to:
                r[to] = value & 0xffffffff
                asked.pop(to, None)

        i = first
        while i < last:
            w = self.words[i]
            if w >> 26 == 3:
                if i + 1 < last:
                    one(i + 1)
                target = (w & 0x3ffffff) << 2
                values = tuple(signed(x, 32) for x in r[4:10])
                if 0x400144 <= target < CODE:
                    n = (target - 0x400144) // 0x40
                    out.append((CODE + i * 4, "native", (n, *values)))
                    if n == 23 and 1 <= values[0] <= 5:
                        out[-1] = (CODE + i * 4, "place", self.place([load(r[5] + k) for k in range(0, 0x74, 4)]))
                elif target in self.functions:
                    out.append((CODE + i * 4, "call", (target,)))
                asked.clear()
                r[2] = 0
                i += 2
                continue
            one(i)
            i += 1
        return out

    @staticmethod
    def flag_asked(out: list, where: int, address: int, mask: int) -> None:
        mask &= 0xffffffff
        if address >= BITS and mask and mask & mask - 1 == 0:
            out.append((where, "asks flag", ((address - BITS) // 4 * 32 + mask.bit_length() - 1,)))

    @staticmethod
    def global_asked(out: list, where: int, address: int | None, how: str, value: int) -> None:
        if address is not None and GLOBALS <= address < BITS and not value & 0x1000000:
            out.append((where, "asks global", ((address - GLOBALS) // 4, how, value)))

    @staticmethod
    def place(w: list[int]) -> dict:
        box = [as_float(x) for x in w[:4]]
        if w[8] & 0x103:
            box = [min(box[0], box[2]), min(box[1], box[3]), max(box[0], box[2]), max(box[1], box[3])]
        return {"box": box, "y": as_float(w[5]), "angle": as_float(w[6]), "flags": w[8], "key": w[9], "id": w[11], "entry": w[13], "radius": as_float(w[15]),
                "who": w[17], "bit": w[21], "value": w[22], "global": w[23], "op": w[24], "thing": w[25] & 0xffff}

    def whole(self, start: int, deep: int = 12, seen: set | None = None) -> list:
        """What a function does, with the functions and scripts it starts."""
        seen = set() if seen is None else seen
        if start in seen or start not in self.functions or deep < 0:
            return []
        seen.add(start)
        out = []
        for event in self.does(start):
            out.append(event)
            where, kind, v = event
            if kind == "call":
                out += self.whole(v[0], deep - 1, seen)
            elif kind == "native" and v[0] == 110 and v[1] in (1, 30):
                out += self.whole(v[2], deep - 1, seen)
        return out

    def leaves(self, start: int, deep: int = 0) -> tuple[set, set]:
        """How a function ends when Start was free, and when it was shut: {(shut, how it ends)} for both."""
        if start in self.stays:
            return self.stays[start]
        self.stays[start] = ({(False, "ends")}, {(True, "ends")})
        first, last = self.functions[start]
        does = {where: (kind, v) for where, kind, v in self.does(start) if kind in ("native", "call")}
        both = []
        for shut in (False, True):
            ends, todo, seen = set(), [(first, shut)], set()
            while todo:
                i, state = todo.pop()
                if (i, state) in seen or not first <= i < last:
                    continue
                seen.add((i, state))
                w = self.words[i]
                op = w >> 26
                if op == 3:
                    kind, v = does.get(CODE + i * 4, ("", ()))
                    if kind == "native" and v[0] == 21 and v[2] & TAKEN and v[1] in (1, 2):
                        todo.append((i + 2, v[1] == 2))
                    elif kind == "native" and v[0] in (29, 40):
                        ends.add((state, f"goes to room {v[2]}" if v[0] == 29 and v[1] in (1, 2) else "goes to another chapter" if v[0] == 29 else "ends"))
                    elif kind == "call" and deep < 6:
                        for after, how in self.leaves(v[0], deep + 1)[state]:
                            if how == "ends":
                                todo.append((i + 2, after))
                            else:
                                ends.add((after, how))
                    else:
                        todo.append((i + 2, state))
                elif op == 0 and w & 63 == 8:
                    ends.add((state, "ends"))
                elif op in (4, 5, 6, 7, 1, 0x14, 0x15) or op == 0x11 and w >> 21 & 31 == 8:
                    todo.append((i + 1 + signed(w & 0xffff), state))
                    if not (op == 4 and w >> 16 & 0x3ff == 0):
                        todo.append((i + 2, state))
                elif op == 2:
                    todo.append((((w & 0x3ffffff) * 4 - CODE) // 4, state))
                else:
                    todo.append((i + 1, state))
            both.append(ends)
        self.stays[start] = (both[0], both[1])
        return self.stays[start]

    def loops(self, start: int) -> list[tuple[int, list]]:
        """Loops that hand on to the next frame: a script waiting for something it looks at itself."""
        first, last = self.functions[start]
        out = []
        for i in range(first, last):
            w = self.words[i]
            op = w >> 26
            if op in (4, 5, 6, 7, 1) and signed(w & 0xffff) < 0:
                back = i + 1 + signed(w & 0xffff)
                body = [e for e in self.does(start) if CODE + back * 4 <= e[0] <= CODE + i * 4]
                if any(kind == "native" and v[0] == 3 for _, kind, v in body):
                    out.append((CODE + back * 4, body))
        return out


def packed(b: bytes) -> bytes | None:
    """The script inside a pack of the disc."""
    if b[:4] == b"ELFR":
        return b
    count, flags, p = struct.unpack_from("<H", b, 0xe)[0], struct.unpack_from("<H", b, 0xa)[0], 0x20
    if flags & 1:
        p += count * 4
    for at in struct.unpack_from(f"<{count}I", b, p):
        if b[at:at + 4] == b"ELFR":
            return b[at:]
    return None


class Things:
    """The disc's table of things: how they are called, and what Brown finds with their scent."""
    SIZES = (0xa0, 0xa0, 0xc0, 0xe0, 0xc0, 0x200, 0xc0, 0xc0, 0xc0, 0xc0)

    def __init__(self, disc: Path):
        b = (disc / "DATA/SEQ/G000.GRB").read_bytes()
        count, flags = struct.unpack_from("<H", b, 0xe)[0], struct.unpack_from("<H", b, 0xa)[0]
        at = struct.unpack_from("<I", b, 0x20 + (count * 4 if flags & 1 else 0))[0]
        self.table, self.start = b, [at + 0x40 + x - struct.unpack_from("<I", b, at + 0x10)[0] for x in struct.unpack_from("<10I", b, at + 0x10)]

    def record(self, thing: int) -> int:
        return self.start[thing >> 9] + (thing & 0x1ff) * self.SIZES[thing >> 9]

    def name(self, thing: int) -> str:
        if not 2560 < thing < 5120:
            return str(thing)
        at = self.record(thing) + 0x20
        raw = self.table[at:at + 0x20].split(b"\0")[0]
        return f"{thing} {raw.decode('ascii', 'replace').strip()}" if raw else str(thing)

    def finds(self, thing: int) -> list[int]:
        """What he looks for with it: up to three others, and one more of its kind."""
        return [x for x in struct.unpack_from("<3H", self.table, self.record(thing) + 0x48) if x > 2560]


class Chapter:
    def __init__(self, number: int, disc: Path):
        self.things = Things(disc)
        folder = disc / f"DATA/SEQ/W{number:03}"
        if not folder.is_dir():
            sys.exit(f"The disc has no scripts for chapter {number} ({folder})")
        self.number = number
        self.scripts: dict[int, Script] = {}            # room -1: the chapter's own script
        for path in [folder / "W000.WRD", *sorted(folder.glob("A*/A*.ARA"))]:
            if path.is_file() and (image := packed(path.read_bytes())):
                self.scripts[-1 if path.suffix == ".WRD" else int(path.stem[1:])] = Script(image)
        self.names: dict[int, str] = {}
        self.sets, self.clears, self.asks = defaultdict(list), defaultdict(list), defaultdict(list)
        self.doors, self.marks = maps.doors(number), defaultdict(list)      # the doors the testers saw; what scripts do with them
        self.places: list[tuple[int, dict, dict]] = []          # room, place, what it does
        self.alone: list[tuple[int, int, dict]] = []            # room, function, what it does: started without a place
        for room, script in self.scripts.items():
            self.read(room, script)

    def read(self, room: int, script: Script) -> None:
        keys: dict[int, list[int]] = defaultdict(list)
        places, entries = [], set()
        for start in script.functions:
            before = None
            for where, kind, v in script.does(start):
                if kind == "place":
                    places.append((start, v))
                    entries.add(v["entry"])
                elif kind == "native" and v[0] == 23 and v[1] == 30:
                    keys[v[2] & 0xffffffff].append(v[3] & 0xffffffff)
                elif kind == "native" and v[0] == 21 and v[1] in (7, 8):
                    before = v[2]
                    (self.sets if v[1] == 7 else self.clears)[v[2]].append((room, start))
                elif kind == "native" and v[0] == 32 and v[1] == 10 and before is not None:
                    if name := re.match(r"\[Set Flag\] (\w+)", script.text(v[2]) or ""):
                        self.names.setdefault(before, name[1].removeprefix("FLAG_"))
                    before = None
                elif kind == "asks flag":
                    self.asks[v[0]].append((room, start))
                elif kind == "native" and v[0] == 38 and v[1] in (1, 2, 4):
                    self.marks[v[2]].append((room, start, v[1], v[3]))
        called = {v[0] for start in script.functions for _, kind, v in script.does(start) if kind == "call"}
        for start, place in places:
            place["needs"] = keys.get(place["key"], []) if place["flags"] & FLAGS else [place["bit"]] if place["flags"] & BIT else []
            for flag in place["needs"]:
                self.asks[flag & 0xffff].append((room, place["entry"]))
            self.places.append((room, place, self.told(script, place["entry"])))
        reached = set()
        for _, place in places:
            reached |= self.under(script, place["entry"])
        for start in script.functions:
            if start not in reached and start not in called:
                self.alone.append((room, start, self.told(script, start)))

    @staticmethod
    def under(script: Script, start: int) -> set[int]:
        seen: set[int] = set()
        script.whole(start, 12, seen)
        return seen

    def told(self, script: Script, start: int) -> dict:
        """The facts of what a place starts."""
        out = defaultdict(list)
        if start not in script.functions:
            return out
        for where, kind, v in script.whole(start):
            if kind == "global" and v[0] == STEP and v[1] > 999:
                out["step"].append(v[1])
            elif kind == "asks flag" and not SYSTEM.match(self.names.get(v[0], "SFN" if v[0] < 256 else "")):
                out[kind].append(v[0])
            elif kind == "native":
                n, op, a = v[0], v[1], v[2]
                if n == 21 and op in (7, 8):
                    out["sets" if op == 7 else "clears"].append(a)
                elif n == 18 and op in (10, 16, 17, 18):
                    out["gives"].append(a & 0xffff)
                elif n == 155 and op in (4, 5):
                    out["lays out"].append((a & 0xffff, v[4] if op == 4 else v[3]))
                elif n == 18 and op in (11, 13, 19):
                    out["takes"].append(a & 0xffff)
                elif n == 18 and op in (12, 25):
                    out["asks thing"].append(a & 0xffff)
                elif n == 18 and op == 70:
                    out["scene"].append(script.text(a) or "?")
                elif n == 18 and op == 3:
                    out["also"].append("saves")
                elif n == 38 and op in (1, 2, 4):
                    out["doors"].append((a, op, v[3]))
                elif n == 26:
                    out["also"].append("a question" if op == 2 else "a list to choose from")
                elif n == 6 and op in (1, 2):
                    out["texts"].append(a)
                elif n == 29 and op in (1, 2):
                    out["to"].append(a)
                elif n == 29 and op == 10:
                    out["chapter"].append(a)
                for x in v[2:4]:
                    if (t := script.text(x)) and t.upper().endswith(".PSS"):
                        out["film"].append(t.split("\\")[-1].split("/")[-1])
        return out

    def flag(self, value: int) -> str:
        n = value & 0xffff
        return f"{n}{' ' + self.names[n] if n in self.names else ''}{' off' if value >> 31 else ' on'}"


SHUT = {1: "locked", 2: "shut by the story", 4: "shut while something goes on"}        # the marks 1, 2 and 4 of a door


def door(chapter: Chapter, number: int, op: int, value: int) -> str:
    rooms = "-".join(map(str, chapter.doors[number]["rooms"])) if number in chapter.doors else "?"
    return f"door {number} ({rooms}) " + (f"wants {chapter.things.name(value)}" if op == 4 else SHUT.get(value, f"mark {value}") if op == 1 else f"no longer {SHUT.get(value, f'mark {value}')}")


def how(chapter: Chapter, p: dict) -> str:
    """What she does there, and when it counts."""
    f = p["flags"]
    b = p["box"]
    out = [f"use {chapter.things.name(p['thing'])} at" if f & USED and p["thing"] != 0xffff else "use something at" if f & USED else "press Cross at" if f & CROSS else "come to"]
    if f & NEAR:
        out.append(f"{p['who']:x} (within {p['radius']:.0f} cm)")
    elif f & (INSIDE | HIGH | CORNERS):
        out.append(f"{(b[0] + b[2]) / 2:.0f} {(b[1] + b[3]) / 2:.0f}" + (f" height {p['y']:.0f}" if f & HIGH else ""))
    else:
        out = [f"after {chapter.things.name(p['thing'])} is taken" if f & TOOK else "press Cross anywhere" if f & CROSS else "use a thing" if f & USED else "by itself"]
    if f & COMPARE:
        low, high = p["value"] & 0xffff, p["value"] >> 16
        names = {0: "is", 1: "isn't", 2: "over", 3: "under", 4: "from", 5: "up to"}
        what = "step" if p["global"] == STEP else f"global {p['global']}"
        out.append(f"when {what} " + (f"{low} to {high}" if p["op"] == 6 else f"not {low} to {high}" if p["op"] == 7 else f"{names.get(p['op'], p['op'])} {p['value']}"))
    if p["needs"]:
        out.append("needs " + ", ".join(chapter.flag(x) for x in p["needs"]))
    return " ".join(out)


def does(chapter: Chapter, d: dict) -> str:
    def once(values): return list(dict.fromkeys(values))
    out = []
    if d["lays out"]:
        out.append("lays out " + ", ".join(f"{chapter.things.name(thing)} in room {room}" for thing, room in once(d["lays out"])[:12]))
    for key, words in (("film", "film"), ("scene", "scene"), ("gives", "gives"), ("takes", "takes"), ("asks thing", "asks for")):
        if d[key]:
            out.append(f"{words} {', '.join(x if isinstance(x, str) else chapter.things.name(x) for x in once(d[key]))}")
    for key in ("sets", "clears", "asks flag"):
        if flags := [str(x) + (" " + chapter.names[x] if x in chapter.names else "") for x in once(d[key]) if not SYSTEM.match(chapter.names.get(x, "SFN" if x < 256 else ""))]:
            out.append(f"{key} {', '.join(flags)}")
    out += [door(chapter, *x) for x in once(d["doors"])]
    if d["texts"]:
        out.append(f"{len(d['texts'])} texts")
    out += once(d["also"])
    if d["to"]:
        out.append(f"to room {', '.join(str(x) for x in once(d['to']))}")
    if d["chapter"]:
        out.append(f"to chapter {d['chapter'][0]}")
    return "; ".join(out)


def name(room: int) -> str:
    return "chapter" if room < 0 else f"room {room}"


def asked(c: Chapter, events: list) -> list[str]:
    """The questions among these calls: steps, flags, things."""
    near = [e for e in events if e[1].startswith("asks") or e[1] == "native" and e[2][:2] in ((18, 12), (18, 25))]
    return list(dict.fromkeys(f"step {v[1]} {v[2]}" if k == "asks global" and v[0] == STEP else f"global {v[0]} {v[1]} {v[2]}" if k == "asks global" else
                              f"flag {c.flag(v[0])[:-3]}" if k == "asks flag" else "has " + c.things.name(v[2]) for _, k, v in near))


def callers(c: Chapter, script: Script, start: int) -> list[str]:
    """What is asked right before a function is called: the nearest questions of whoever calls it."""
    out = []
    for other in script.functions:
        events = script.does(other)
        for n, (_, kind, v) in enumerate(events):
            if kind == "call" and v[0] == start:
                words = asked(c, events[max(0, n - 6):n])
                out.append(f"from {other - 0x400000:x}" + (f" asking {', '.join(words)}" if words else ""))
    return out


def steps(c: Chapter) -> None:
    rows = []
    for room, script in c.scripts.items():
        for start in script.functions:
            for s in dict.fromkeys(v[1] for _, kind, v in script.does(start) if kind == "global" and v[0] == STEP and v[1] > 999):
                here = [p for r, p, _ in c.places if r == room and start in c.under(script, p["entry"])]
                rows += [(s, room, how(c, p), p["entry"], c.told(script, p["entry"])) for p in {p["entry"]: p for p in here}.values()]
                if not here:
                    rows.append((s, room, "by itself: " + ("; ".join(callers(c, script, start)[:3]) or "on entering"), start, c.told(script, start)))
    if not rows:
        sys.exit(f"No script of chapter {c.number} sets a step")
    for s, room, when, start, d in sorted(rows, key=lambda x: x[:2]):
        print(f"{s}  {name(room):<9} {start - 0x400000:<6x} {when}\n{'':22}{does(c, d) or '-'}")
    found = {s for s, *_ in rows}
    print(f"\n{len(found)} steps, {len(c.scripts)} scripts, {len(c.places)} places")
    wanted = {p["value"] & 0xffff if p["op"] == 6 else p["value"] for _, p, _ in c.places if p["flags"] & COMPARE and p["global"] == STEP}
    if lost := sorted(s for s in wanted - found if s > c.number * 1000):
        print(f"asked for, but set by no script of this chapter: {', '.join(map(str, lost))}")


def locks(c: Chapter) -> None:
    print("START AND THE BAG STAY SHUT (the script ends without giving her back)")
    done = set()
    for room, p, _ in c.places:
        script = c.scripts[room]
        if p["entry"] not in script.functions or (room, p["entry"]) in done:
            continue
        done.add((room, p["entry"]))
        ends = sorted({h for shut, h in script.leaves(p["entry"])[0] if shut})
        if any(h == "ends" for h in ends):
            print(f"  {name(room):<9} {p['entry'] - 0x400000:<6x} {how(c, p)}: {', '.join(ends)}")
    print("\nSCRIPTS WITHOUT AN END WHILE START IS SHUT (they wait for something they look at themselves)")
    told: list[str] = []
    for room, script in c.scripts.items():
        for start in script.functions:
            shuts = [where for where, kind, v in script.does(start) if kind == "native" and v[0] == 21 and v[1] == 2 and v[2] & TAKEN]
            for back, body in script.loops(start):
                if not any(where < back for where in shuts) or any(where in shuts for where, *_ in body):
                    continue
                what = [f"flag {c.flag(v[0])[:-3]}" if k == "asks flag" else f"global {v[0]} {v[1]} {v[2]}" if k == "asks global" else f"native {v[0]} op {v[1]}"
                        for _, k, v in body if k in ("asks flag", "asks global") or k == "native" and v[0] not in (3, 32, 151, 20, 33) and v[:2] != (252, 80)]
                if what:                        # 252 op 80, a voice that speaks, ends by itself
                    told.append(f"  {name(room):<9} {start - 0x400000:<6x} at {back - 0x400000:x}: {', '.join(list(dict.fromkeys(what))[:9])}")
    print("\n".join(dict.fromkeys(told)) or "  none")
    print("\nDOORS THAT SCRIPTS SHUT, AND WHAT OPENS THEM")
    for number, all_marks in sorted(c.marks.items()):
        marks = dict.fromkeys(all_marks)
        if not any(op == 1 for *_, op, _ in marks):
            continue
        print("  " + door(c, number, 1, 0).rsplit(" mark", 1)[0])
        for room, start, op, value in marks:
            at = [how(c, p) for r, p, _ in c.places if r == room and start in c.under(c.scripts[room], p["entry"])]
            print(f"     {door(c, number, op, value).split(') ', 1)[1]:<40} {name(room)} {start - 0x400000:x} {at[0] if at else 'by itself'}")
        for value in sorted({v for *_, op, v in marks if op == 1} - {v for *_, op, v in marks if op == 2}):
            wanted = [v for *_, op, v in marks if op == 4]
            print(f"     {'only by ' + c.things.name(wanted[0]) if value == 1 and wanted else 'NOTHING HERE opens it (' + SHUT.get(value, str(value)) + ')'}")
    print("\nFLAGS A PLACE NEEDS ON, BUT NO SCRIPT OF THE CHAPTER SETS")
    for flag in sorted({x & 0xffff for _, p, _ in c.places for x in p["needs"] if not x >> 31}):
        if flag not in c.sets:
            who = [f"{name(room)} {p['entry'] - 0x400000:x}" for room, p, _ in c.places if flag in p["needs"]]
            print(f"  {c.flag(flag)[:-3]}: {', '.join(who[:6])}")


def one_room(c: Chapter, room: int) -> None:
    if room not in c.scripts:
        sys.exit(f"Chapter {c.number} has no script for room {room}")
    for where, p, d in c.places:
        if where == room:
            print(f"{p['entry'] - 0x400000:<6x} {how(c, p)}\n       {('step ' + ', '.join(map(str, dict.fromkeys(d['step']))) + '; ' if d['step'] else '') + does(c, d) or '-'}")


def one_flag(c: Chapter, word: str) -> None:
    found = [int(word, 0)] if re.fullmatch(r"\d+|0x[0-9a-fA-F]+", word) else [n for n, s in c.names.items() if word.upper() in s]
    for flag in sorted(found):
        print(c.flag(flag)[:-3])
        for title, where in (("set by", c.sets), ("cleared by", c.clears), ("asked by", c.asks)):
            for room, start in dict.fromkeys(where[flag]):
                script = c.scripts[room]
                at = [how(c, p) for r, p, _ in c.places if r == room and start in c.under(script, p["entry"])]
                print(f"  {title:<11} {name(room):<9} {start - 0x400000:<6x} {at[0] if at else 'by itself'}")


def one_thing(c: Chapter, thing: int) -> None:
    print(c.things.name(thing))
    if led := c.things.finds(thing):
        print(f"{'scent of':<11} {', '.join(c.things.name(x) for x in led)}")
    for other in range(2561, 3072):
        if thing in c.things.finds(other):
            print(f"{'found with':<11} {c.things.name(other)}")
    for home, script in c.scripts.items():
        for start in script.functions:
            events = script.does(start)
            for n, (_, kind, v) in enumerate(events):
                if kind == "native" and v[0] == 155 and v[1] in (4, 5) and v[2] & 0xffff == thing:
                    room, near = v[4] if v[1] == 4 else v[3], asked(c, events[max(0, n - 8):n]) or callers(c, script, start)[:2]
                    at = [how(c, p) for r, p, _ in c.places if r == home and start in c.under(script, p["entry"])]
                    print(f"{'lies in':<11} room {room}, laid out by {name(home)} {start - 0x400000:x}" + (f" ({at[0]})" if at else "") + (f", asked before: {'; '.join(near)}" if near else ""))
    for number, marks in c.marks.items():
        if any(op == 4 and value == thing for *_, op, value in marks):
            print(f"{'opens':<11} {door(c, number, 4, thing).split(') ')[0]})")
    for room, p, d in c.places:
        for key in ("gives", "takes", "asks thing"):
            if thing in d[key]:
                print(f"{key:<11} {name(room):<9} {p['entry'] - 0x400000:<6x} {how(c, p)}")
        if p["flags"] & USED and p["thing"] == thing:
            print(f"{'used':<11} {name(room):<9} {p['entry'] - 0x400000:<6x} {how(c, p)}")
    for room, start, d in c.alone:
        for key in ("gives", "takes", "asks thing"):
            if thing in d[key]:
                print(f"{key:<11} {name(room):<9} {start - 0x400000:<6x} by itself")


def needs(disc) -> None:
    """Every thing and where it is asked for: up to its last chapter she has to have it, or to get it back."""
    need, names = defaultdict(lambda: defaultdict(set)), {}
    for number in (1, 2, 3, 4, 5, 6, 7, 8, 10):
        c = Chapter(number, disc)
        lies = {v[2] & 0xffff for script in c.scripts.values() for start in script.functions for _, kind, v in script.does(start)
                if kind == "native" and v[0] == 155 and v[1] in (4, 5)}
        for marks in c.marks.values():
            for *_, op, value in marks:
                if op == 4:
                    need[value][number].add("opens")
        for d in [d for _, _, d in c.places] + [d for *_, d in c.alone]:
            for key in ("takes", "asks thing"):
                for thing in d[key]:
                    need[thing][number].add(key.split()[0])
        for _, p, _ in c.places:
            if p["flags"] & USED:
                need[p["thing"]][number].add("used")
        for thing in range(0xa01, 0xc00):
            names[thing] = c.things.name(thing)
            if set(c.things.finds(thing)) & lies:
                need[thing][number].add("scent")
    for thing in sorted(t for t in need if t >= 0xa01):
        print(f"{names.get(thing, thing):<18} ({thing:x})  " + "; ".join(f"{n} {'+'.join(sorted(how))}" for n, how in sorted(need[thing].items())))


def way(c: Chapter, start: int, end: int) -> None:
    doors = defaultdict(list)
    for number, d in sorted(c.doors.items()):
        a, b = d["rooms"]
        doors[a].append((b, f"door {number}", number))
        doors[b].append((a, f"door {number}", number))
    for room, p, d in c.places:
        for to in d["to"]:
            doors[room].append((to, how(c, p), None))
    came, todo = {start: None}, deque([start])
    while todo and end not in came:
        room = todo.popleft()
        for to, by, number in doors[room]:
            if to >= 0 and to not in came:
                came[to] = (room, by, number)
                todo.append(to)
    if end not in came:
        sys.exit(f"No doors lead from {start} to {end}; from {start} she gets to {', '.join(map(str, sorted(came)))}")
    line, at = [], end
    while came[at]:
        room, by, number = came[at]
        shut = [f"{name(r)} {f - 0x400000:x}: {door(c, number, op, v).split(') ', 1)[1]}" for r, f, op, v in dict.fromkeys(c.marks[number])] if number is not None else []
        line.append(f"{room} -> {at}: {by}" + (f" ({'; '.join(shut)})" if shut else ""))
        at = room
    print("\n".join(reversed(line)))


def fights(c: Chapter) -> None:
    """Who the scripts bring, and which of them the story asks about: is he alive, may he move. A blow must not change what these scripts see."""
    def enemy(x: object) -> bool:
        return isinstance(x, int) and (x & 0xffffffff) >> 23 & 0x1ff == 0x122        # an object of the kind "enemy"

    for room, script in sorted(c.scripts.items()):
        bring, ask, still = {}, {}, {}
        for start in script.functions:
            for _, kind, v in script.does(start):
                if kind != "native":
                    continue
                if v[0] == 27 and any(enemy(x) for x in v[1:]):
                    bring.setdefault(start, set()).update(x & 0x1ff for x in v[1:] if enemy(x))
                elif v[0] == 212 and v[1] in (20, 40):
                    ask[start] = ask.get(start, 0) + 1
                elif v[0] == 212 and v[1] == 10:
                    still[start] = still.get(start, 0) + 1
        if not bring and not ask and not still:
            continue
        print(f"{name(room)}: brings {sum(map(len, bring.values()))} in {len(bring)} scripts" + (f", holds them still or lets them go in {len(still)}" if still else ""))
        for start in ask:
            d = c.told(script, start)
            says = [f"step {n}" for n in d["step"]] + [f"sets {c.flag(n)}" for n in d["sets"]] + [f"scene {n}" for n in d["scene"]] + [door(c, *x) for x in d["doors"]]
            print(f"    {start - 0x400000:<6x} waits for the end of {ask[start]}: then " + ("; ".join(dict.fromkeys(says)) or "look: script " + f"{room} {start - 0x400000:x}"))


def one_script(c: Chapter, room: int, start: int) -> None:
    script = c.scripts[room]
    start += 0x400000 if start < 0x400000 else 0
    if start not in script.functions:
        sys.exit(f"{name(room)} has no function {start - 0x400000:x}")
    for where, kind, v in script.does(start):
        if kind == "native":
            words = [f'"{t[:60]}"' if (t := script.text(x)) and x > 0x10000 else str(x) if abs(x) < 0x10000 else f"{x & 0xffffffff:x}" for x in v[1:]]
            while words and words[-1] == "0":
                words.pop()
            print(f"  {where - 0x400000:x} native {v[0]} {', '.join(words)}")
        elif kind == "place":
            print(f"  {where - 0x400000:x} place {v['entry'] - 0x400000:x}: {how(c, {**v, 'needs': []})}")
        elif kind == "call":
            print(f"  {where - 0x400000:x} calls {v[0] - 0x400000:x}")
        elif kind != "global" or v[0] == STEP:
            print(f"  {where - 0x400000:x} {'step becomes ' + str(v[1]) if kind == 'global' else kind + ' ' + ' '.join(map(str, v))}")


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("chapter", type=int)
    ap.add_argument("what", nargs="?", default="steps", choices=("steps", "locks", "room", "flag", "thing", "way", "fights", "script", "needs"))
    ap.add_argument("words", nargs="*")
    ap.add_argument("--rosepan")
    ap.add_argument("--data")
    args = ap.parse_args()
    if args.what == "needs":
        return needs(playtest.find_paths(args)[1])
    c = Chapter(args.chapter, playtest.find_paths(args)[1])
    w = args.words
    try:
        if args.what in ("steps", "locks"):
            (steps if args.what == "steps" else locks)(c)
        elif args.what == "room":
            one_room(c, int(w[0]))
        elif args.what == "flag":
            one_flag(c, w[0])
        elif args.what == "thing":
            one_thing(c, int(w[0], 0))
        elif args.what == "way":
            way(c, int(w[0]), int(w[1]))
        elif args.what == "fights":
            fights(c)
        else:
            one_script(c, int(w[0]), int(w[1], 16))
    except (IndexError, ValueError):
        sys.exit(f"Not understood: {args.what} {' '.join(w)}. The top of this file has examples: python3 tools/story.py --help")


if __name__ == "__main__":
    main()
