#!/usr/bin/env python3
"""Weapons and things for the game, from a file that Blender can open and save (.glb).

Usage:
    python3 tools/models.py list                     every weapon she can hold, and every other thing the game has
    python3 tools/models.py show ironpipe            its size, its parts and its points
    python3 tools/models.py export ironpipe          a .glb of it, to compare with. For you alone: it is the game's art, never share it
    python3 tools/models.py make poker.glb ironpipe  our own model takes the place of the pipe: mods/ror15/models/ironpipe.mdl
    python3 tools/models.py undo ironpipe            the game's own is back
    python3 tools/models.py measure game.log         how she holds every weapon, from a start of the game with ROR15_GRIPS=1 (for HELD)

In Blender one metre is one metre. Every weapon lies the same way there, whichever it takes the place of: her right palm at the middle
of the world, the tip along the green line (Y), the edge up, room for her left hand 9 cm behind. Empty objects named p_hit (at the tip),
p_hit1 and so on say where it hits; without them they are put along its length. One picture for the whole model, up to 256 x 256.
"""

from __future__ import annotations

import json
import math
import struct
import sys
import zlib
from dataclasses import dataclass, field
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import playtest

ROOT = Path(__file__).resolve().parent.parent
OURS = ROOT / "mods/ror15/models"
PLACED = OURS / "placed.tsv"
EXPORTS = playtest.HOME.parent / "models"
# How she holds each weapon: its name in her bag, her right palm, which way its tip and its edge point, seen from the weapon.
# Measured by the game: tools/models.py measure
HELD = {
    "knife": ("Knife", (-0.2, 6.1, -1.4), "-y", "+x"),
    "ironpipe": ("Iron pipe", (-4.3, 0.7, -16.2), "+z", "+x"),
    "itaburistick": ("Stick", (2.1, 0.5, -0.8), "-y", "+z"),
    "icepick": ("Ice pick", (-3.5, 0.1, 2.1), "+x", "-y"),
    "scoop": ("Shovel", (-0.9, 15.9, -2.1), "-y", "+x"),
    "enemax": ("Ax", (-1.0, -8.3, -13.9), "+z", "+y"),
    "enmhammer": ("Hammer", (1.6, 1.9, -10.9), "+z", "-y"),
    "sickle": ("Sickle", (-1.9, -19.1, 1.2), "+y", "+x"),
    "enemsaw": ("Saw", (-1.5, -4.1, 18.7), "-z", "-x"),
    "scissors": ("Scissors", (8.9, -30.8, 1.0), "+y", "-x"),
    "mop": ("Dustpan", (0.1, 8.6, 1.1), "-y", "-x"),
    "houki": ("Broom", (-1.7, 2.1, 0.3), "+x", "-y"),
    "brush": ("Deck brush", (2.4, -1.4, -3.3), "-y", "-x"),
    "frknife": ("Small knife", (-4.4, -0.4, -2.2), "+x", "+y"),
}
UNIT = (1.0, 0.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 0.0, 1.0)


class Wrong(ValueError):
    """Something the person at the PC can put right."""


@dataclass
class Node:
    name: str
    parent: int = -1
    local: tuple[float, ...] = UNIT         # rows, as the game has it: the last one is the place


@dataclass
class Model:
    """Triangles of (place, normal, u v) for three corners, in the game's centimetres with y down, in the space of their node."""
    name: str
    nodes: list[Node] = field(default_factory=list)
    node: int = 0                           # the node the triangles hang on, the first of them
    triangles: list[tuple] = field(default_factory=list)
    picture: tuple[int, int, bytes] = (1, 1, b"\xff\xff\xff\xff")           # width, height, RGBA
    texture: str = "own"


# ---------------------------------------------------------------- packs

def read_pack(data: bytes, at: int = 0) -> list[tuple[str, bytes]]:
    magic, total, _, flags, _, num = struct.unpack_from("<4sIhhhh", data, at)
    if magic != b"RTPK":
        raise Wrong("This is not a pack of the game.")
    p, size = at + 0x20, None
    if flags & 1:
        size = struct.unpack_from(f"<{num}I", data, p)
        p += 4 * num
    offset = struct.unpack_from(f"<{num}I", data, p)
    p += 4 * num
    for bit in (0x10, 0x20, 0x40, 0x80, 0x100, 0x200):
        p += 2 * num if flags & bit else 0
    names = [str(i) for i in range(num)]
    if flags & 0x8000:
        for i in range(num):
            end = data.index(b"\0", p)
            names[i], p = data[p:end].decode("latin1"), end + 1
    ends = [offset[i] + size[i] if size else (offset[i + 1] if i + 1 < num else total) for i in range(num)]
    return [(names[i], data[at + offset[i]:at + ends[i]]) for i in range(num)]


def write_pack(files: list[tuple[str, bytes]], named: bool = True, step: int = 0x40) -> bytes:
    names = b"".join(n.encode("latin1") + b"\0" for n, _ in files) if named else b""
    at = up(0x20 + 8 * len(files) + len(names), step)
    offsets, body = [], b""
    for _, data in files:
        offsets.append(at + len(body))
        body += data.ljust(up(len(data), step), b"\0")
    head = struct.pack("<4sIhhhhI12x", b"RTPK", at + len(body), 0, 3 - (0x8000 if named else 0), step, len(files), len(names))
    head += struct.pack(f"<{len(files)}I", *(len(d) for _, d in files)) + struct.pack(f"<{len(files)}I", *offsets) + names
    return head.ljust(at, b"\0") + body


def up(n: int, step: int = 16) -> int:
    return (n + step - 1) // step * step


# ---------------------------------------------------------------- pictures

def read_tim2(data: bytes) -> tuple[int, int, bytes]:
    if data[:4] != b"TIM2":
        raise Wrong("This is not a picture of the game.")
    at = 0x80 if data[5] == 1 else 0x10
    _, clut_size, image_size, head, colours, _, _, _, kind, width, height = struct.unpack_from("<IIIHHBBBBHH", data, at)
    image = data[at + head:at + head + image_size]
    clut_kind = data[at + 0x12]

    def colour(raw: bytes) -> bytes:
        return raw[:3] + bytes([min(255, raw[3] * 2)])              # 128 is solid on the PS2
    if kind == 3:
        return width, height, b"".join(colour(image[i:i + 4]) for i in range(0, width * height * 4, 4))
    if kind == 2:
        return width, height, b"".join(image[i:i + 3] + b"\xff" for i in range(0, width * height * 3, 3))
    clut = data[at + head + image_size:at + head + image_size + clut_size]
    if kind not in (4, 5) or clut_kind & 0x3f not in (1, 2, 3):
        raise Wrong("This kind of picture can't be read yet.")
    if clut_kind & 0x3f == 1:                                       # 5 bits a colour, one bit for clear or solid
        short = struct.unpack_from(f"<{colours}H", clut)
        table = [bytes([(v & 31) * 255 // 31, (v >> 5 & 31) * 255 // 31, (v >> 10 & 31) * 255 // 31, 255 if v >> 15 else 0]) for v in short]
    else:
        table = [colour(clut[i * 4:i * 4 + 4]) if clut_kind & 0x3f == 3 else clut[i * 3:i * 3 + 3] + b"\xff" for i in range(colours)]
    if colours == 256 and not clut_kind & 0x80:                     # the PS2 keeps its 256 colours in blocks that are swapped
        table = [table[i & ~0x18 | (i & 8) << 1 | (i & 16) >> 1] for i in range(256)]
    if kind == 4 and colours > 16:                                  # and 16 as two blocks of eight, the second one lies further on
        table = [table[i & 7 | (i & 8) << 1] for i in range(16)]
    dots = image if kind == 5 else bytes(v for b in image for v in (b & 15, b >> 4))
    return width, height, b"".join(table[i] for i in dots[:width * height])


def write_tim2(width: int, height: int, rgba: bytes) -> bytes:
    image = bytearray(rgba)
    image[3::4] = bytes((v + 1) // 2 for v in rgba[3::4])
    tex0 = up(width, 64) // 64 << 14 | int(math.log2(width)) << 26 | int(math.log2(height)) << 30 | 1 << 34 | 0 << 20
    head = struct.pack("<IIIHHBBBBHHQQII", 0x30 + len(image), 0, len(image), 0x30, 0, 0, 1, 0, 3, width, height, tex0, 0x260, 0, 0)
    return struct.pack("<4sBBHII", b"TIM2", 4, 0, 1, 0, 0) + head + bytes(image)


def read_png(data: bytes) -> tuple[int, int, bytes]:
    if data[:8] != b"\x89PNG\r\n\x1a\n":
        raise Wrong("The picture in the model has to be a PNG.")
    at, parts, palette, clear = 8, b"", b"", b""
    width = height = depth = kind = lace = 0
    while at < len(data):
        size, name = struct.unpack_from(">I4s", data, at)
        body = data[at + 8:at + 8 + size]
        if name == b"IHDR":
            width, height, depth, kind, _, _, lace = struct.unpack(">IIBBBBB", body)
        elif name == b"IDAT":
            parts += body
        elif name == b"PLTE":
            palette = body
        elif name == b"tRNS":
            clear = body
        at += 12 + size
    if depth not in (8, 16) or lace:
        raise Wrong("The picture has to be a PNG with 8 bits a colour, not interlaced.")
    channels = {0: 1, 2: 3, 3: 1, 4: 2, 6: 4}[kind]
    step = channels * depth // 8
    raw, row, rows, p = zlib.decompress(parts), bytearray(width * step), [], 0
    for _ in range(height):
        how, line = raw[p], bytearray(raw[p + 1:p + 1 + width * step])
        p += 1 + width * step
        for i in range(len(line)):
            a, b, c = line[i - step] if i >= step else 0, row[i], row[i - step] if i >= step else 0
            if how == 1:
                guess = a
            elif how == 2:
                guess = b
            elif how == 3:
                guess = (a + b) // 2
            elif how == 4:
                pa, pb, pc = abs(b - c), abs(a - c), abs(a + b - 2 * c)
                guess = a if pa <= pb and pa <= pc else b if pb <= pc else c
            else:
                guess = 0
            line[i] = (line[i] + guess) & 255
        rows.append(line)
        row = line
    dots = b"".join(bytes(r) for r in rows)
    if depth == 16:
        dots = dots[::2]
    if kind == 6:
        return width, height, dots
    out = bytearray()
    for i in range(width * height):
        if kind == 3:
            n = dots[i]
            out += palette[n * 3:n * 3 + 3] + (clear[n:n + 1] or b"\xff")
        elif kind == 2:
            out += dots[i * 3:i * 3 + 3] + b"\xff"
        elif kind == 4:
            out += dots[i * 2:i * 2 + 1] * 3 + dots[i * 2 + 1:i * 2 + 2]
        else:
            out += dots[i:i + 1] * 3 + b"\xff"
    return width, height, bytes(out)


def write_png(width: int, height: int, rgba: bytes) -> bytes:
    def part(name: bytes, body: bytes) -> bytes:
        return struct.pack(">I", len(body)) + name + body + struct.pack(">I", zlib.crc32(name + body))
    raw = b"".join(b"\0" + rgba[y * width * 4:(y + 1) * width * 4] for y in range(height))
    return (b"\x89PNG\r\n\x1a\n" + part(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0)) + part(b"IDAT", zlib.compress(raw, 9))
            + part(b"IEND", b""))


# ---------------------------------------------------------------- the game's model file, reading

class Item:
    """One entry of the tree a model file is made of: a kind, its own bytes, its children. All its places count from the root."""

    def __init__(self, data: bytes, at: int) -> None:
        self.file, self.at = data, at
        self.data, info, children, name = struct.unpack_from("<4I", data, at)
        self.kind = info >> 24 & 0x7F
        self.kids = [0x10 + children + 16 * i for i in range(info & 0xFFFFFF)] if children else []
        self.data = 0x10 + self.data if self.data else 0
        self.name = text(data, 0x10 + name) if name else ""

    def __getitem__(self, i: int) -> Item:
        return Item(self.file, self.kids[i])

    def __iter__(self):
        return (Item(self.file, at) for at in self.kids)

    def get(self, form: str, at: int = 0) -> tuple:
        return struct.unpack_from("<" + form, self.file, self.data + at)


def text(data: bytes, at: int) -> str:
    return data[at:data.index(b"\0", at)].decode("latin1")


def unpack_block(slot: Item, rows: int) -> list[tuple[float, float, float, float]]:
    """The numbers of one block: plain rows, or packed as the PS2's VIF unpacks them."""
    if not slot.kids:
        return [(0.0,) * 4] * rows
    block = slot[0]
    start, qwc, count, kind = block.get("IHHB")
    at, end = block.data + start, block.data + start + qwc * 16
    if kind == 0:
        return [struct.unpack_from("<4f", block.file, at + 16 * i) for i in range(min(qwc, rows))]
    mem: dict[int, list[float]] = {}
    row, col, mask, cl, wl, first = [0.0] * 4, [1.0] * 4, 0, 1, 1, None
    d = block.file
    while at < end:
        code = struct.unpack_from("<I", d, at)[0]
        what, num = code >> 24 & 0x7F, code >> 16 & 0xFF
        at += 4
        if what & 0x60 == 0x60:
            num, addr = num or 256, code & 0x3FF
            first = addr if first is None else first
            parts, bits = (what >> 2 & 3) + 1, (32, 16, 8, 5)[what & 3]
            size, begin, read = parts * bits // 8, at, 0
            for n in range(num):
                in_cycle = n % wl if wl else 0
                line = n // wl * cl + in_cycle if wl and cl >= wl else n
                fill = wl > cl and in_cycle >= cl
                values = [0.0] * 4
                if not fill:
                    if bits == 32:
                        values[:parts] = struct.unpack_from(f"<{parts}f", d, at)
                    else:
                        raw = struct.unpack_from(f"<{parts}{'h' if bits == 16 else 'b'}", d, at)
                        values[:parts] = [struct.unpack("<f", struct.pack("<i", v))[0] for v in raw]
                    at += size
                    read += size
                    if parts == 1:
                        values = values[:1] * 4
                old = mem.setdefault(addr - first + line, [0.0] * 4)
                for k in range(4):
                    how = mask >> (min(in_cycle, 3) * 8 + k * 2) & 3 if what & 0x10 else 0
                    old[k] = values[k] if how == 0 else row[k] if how == 1 else col[min(in_cycle, 3)] if how == 2 else old[k]
            at = begin + (read + 3) // 4 * 4
        elif what == 0x01:
            cl, wl = code & 0xFF, code >> 8 & 0xFF
        elif what == 0x20:
            mask = struct.unpack_from("<I", d, at)[0]
            at += 4
        elif what in (0x30, 0x31):
            values = list(struct.unpack_from("<4f", d, at))
            row, col = (values, col) if what == 0x30 else (row, values)
            at += 16
        elif what != 0:
            raise Wrong(f"The model has a block of a kind that isn't known yet ({what:02x}).")
    return [tuple(mem.get(i, [0.0] * 4)) for i in range(rows)]


def read_model(data: bytes, name: str, picture: tuple[int, int, bytes] | None = None) -> Model:
    """A thing that doesn't bend: the triangles that hang on one node."""
    if data[:8] != b"I3D_BIN\0":
        raise Wrong("This is not a model of the game.")
    root = Item(data, 0x10)
    local, _, textures, index, names = root.get("5I", 0x10)
    num_tex, num_names = root.get("2H", 0x2C)
    called = {root.get("H", index + 2 * i)[0]: text(data, root.data + root.get("I", names + 4 * i)[0]) for i in range(num_names)}
    model = Model(name)
    if picture:
        model.picture = picture
    if num_tex:
        model.texture = text(data, root.data + root.get("I", textures)[0])
    hung: dict[int, list[tuple]] = {}                   # the parts, by the node they hang on
    for i, node in enumerate(root[3]):
        model.nodes.append(Node(called.get(i, f"node{i}"), node.get("h")[0], root.get("16f", local + 64 * i)))
        for entry in node[1]:
            mesh = root[2][entry.get("h", 4)[0]]
            if mesh[0].kids and mesh[0].data:
                raise Wrong(f"{name} bends with bones. Only stiff things can be read so far.")
            for group in mesh[1][1]:
                for part in group[0]:
                    for batch in part[0]:
                        hung.setdefault(i, []).extend(read_batch(batch))
    model.node = min(hung, default=0)
    back = turned_back(stand(model.nodes, model.node))
    for i, triangles in hung.items():                   # a pair of scissors has two: put together, seen from the first
        by = times(stand(model.nodes, i), back)
        model.triangles += triangles if i == model.node else [tuple((spot(p, by), turned(n, by), uv) for p, n, uv in t) for t in triangles]
    return model


def read_batch(batch: Item) -> list[tuple]:
    places, normals, found = unpack_block(batch[4], 80), unpack_block(batch[2], 80), []
    for strip in batch[0][0][0]:
        start, _, count = strip.get("IBB")
        corners = [strip.get("2H", start + 4 * v) for v in range(count)]
        stq = unpack_block(strip[1], count)
        for v in range(2, count):
            if corners[v][0] & 0x8000:
                continue
            order = (v - 2, v - 1, v) if corners[v][1] & 0x8000 else (v - 2, v, v - 1)
            found.append(tuple((places[corners[o][0] & 0x7FFF][:3], normals[corners[o][0] & 0x7FFF][:3],
                                (stq[o][0] / (stq[o][2] or 1.0), stq[o][1] / (stq[o][2] or 1.0))) for o in order))
    return found


# ---------------------------------------------------------------- the game's model file, writing

class Part:
    """An entry to be written. The same bytes object given to two of them is written once, as the game does it."""

    def __init__(self, kind: int, kids: list[Part] | None = None, data: bytes = b"", name: str = "") -> None:
        self.kind, self.kids, self.data, self.name = kind, kids or [], data, name


def write_tree(root: Part) -> bytes:
    """The file: a head, the entries, their bytes, their names. A second entry with the same bytes is marked, so that the game puts
    their inner places right only once."""
    lists, at, first = [(root, 0)], 16, {}
    places: dict[int, int] = {}
    for part, _ in lists:                               # grows while it runs: every list of children lies in one piece
        if part.kids:
            places[id(part)] = at
            lists += [(kid, at + 16 * i) for i, kid in enumerate(part.kids)]
            at += 16 * len(part.kids)
    blobs, names, order = [], {}, []

    def walk(part: Part) -> None:                       # in the order in which the game goes through it
        order.append(part)
        for kid in part.kids:
            walk(kid)
    walk(root)
    shared = set()
    for part in order:
        if part.data:
            if id(part.data) in first:
                shared.add(id(part))
            else:
                first[id(part.data)] = at
                blobs.append(part.data)
                at += up(len(part.data))
    for part in order:
        if part.name and part.name not in names:
            names[part.name] = at
            at += len(part.name) + 1
    out = bytearray(at)
    for part, where in lists:
        info = (0x80000000 if id(part) in shared else 0) | part.kind << 24 | len(part.kids)
        struct.pack_into("<4I", out, where, first[id(part.data)] if part.data else 0, info, places.get(id(part), 0), names.get(part.name, 0))
    for blob in blobs:
        out[first[id(blob)]:first[id(blob)] + len(blob)] = blob
    for name, where in names.items():
        out[where:where + len(name)] = name.encode("latin1")
    return struct.pack("<8sII", b"I3D_BIN\0", 0x00100001, 0) + bytes(out)


def rows(values: list[tuple[float, ...]]) -> Part:
    """A block of plain rows of four numbers, for so many corners."""
    body = b"".join(struct.pack("<4f", *v) for v in values)
    return Part(0x33, [Part(0x02)], struct.pack("<IHHI4x", 16, len(values), len(values), 0) + body)


def box(points: list[tuple]) -> tuple[bytes, tuple[float, ...]]:
    """Three half sides and the middle; and the ball around it, for what lies outside the picture."""
    low, high = [min(p[k] for p in points) for k in range(3)], [max(p[k] for p in points) for k in range(3)]
    middle, half = [(a + b) / 2 for a, b in zip(low, high)], [max((b - a) / 2, 0.01) for a, b in zip(low, high)]
    data = struct.pack("<16f", half[0], 0, 0, 0, 0, half[1], 0, 0, 0, 0, half[2], 0, *middle, 1)
    return data, (*middle, max(math.dist(p, middle) for p in points))


def batches(triangles: list[tuple]) -> list[list[tuple]]:
    """In bites of at most 80 different corners, which is what the PS2 could hold."""
    found, now, seen = [], [], set()
    for triangle in triangles:
        new = {(c[0], c[1]) for c in triangle}
        if now and len(seen | new) > 80:
            found.append(now)
            now, seen = [], set()
        now.append(triangle)
        seen |= new
    return [*found, now] if now else found


def write_model(model: Model) -> bytes:
    if not model.triangles:
        raise Wrong("There are no triangles in it.")
    white = {n: rows([(1.0, 1.0, 1.0, 1.0)] * n) for n in range(3, 19, 3)}
    entries = []
    empty = bytes(16)
    for batch in batches(model.triangles):
        corners: dict[tuple, int] = {}
        strips = []
        for at in range(0, len(batch), 6):              # six triangles that don't touch, in one strip of eighteen corners
            some, index, uv = batch[at:at + 6], b"", []
            for triangle in some:
                for i, (place, normal, st) in enumerate(triangle):
                    k = corners.setdefault((place, normal), len(corners))
                    index += struct.pack("<HH", k | (0x8000 if i < 2 else 0), 0x8000)
                    uv.append((*st, 1.0, 0.0))
            head = struct.pack("<IBB10x", 16, up(len(index)) // 16, len(uv))
            strips.append(Part(0x47, [Part(0x03, [white[len(uv)]]), Part(0x03, [rows(uv)])], head + index.ljust(up(len(index)), b"\0")))
        around, _ = box([c[0] for c in corners])
        entries.append(Part(0x56, [Part(0x02, [Part(0x30, [Part(0x02, strips)], empty)]), Part(0x03),
                                   Part(0x03, [rows([(*n, 0.0) for _, n in corners])]), Part(0x37, data=around),
                                   Part(0x03, [rows([(*p, 1.0) for p, _ in corners])]), Part(0x02)],
                            struct.pack("<IIBBHI", 12, 0, 1, len(corners), 0, 0)))
    around, ball = box([c[0] for t in model.triangles for c in t])
    whole = Part(0x37, data=around)
    mesh = Part(0x4D, [Part(0x02, entries), Part(0x35), Part(0x37, data=around)],
                struct.pack("<IIIhBB", 0x14, 0x10, 0x15, 0, 1, 16) + struct.pack("<I", 0x25) + b"\0\0" + b"\xff" * 15 + b"0\0")
    texture = model.texture.encode("latin1") + b"\0"
    layer = (struct.pack("<4fIII i", 0, 0, 0, 1, 0, 0x38, 0x3A, -1) + bytes.fromhex("00000000 10000000 00000000 00000000 00010100 00000101")
             + b"0\0" + texture)
    over = Part(0x4A, [Part(0x49, data=struct.pack("<3I4x", 8, 1, 8))], bytes(16))
    material = Part(0x25, [Part(0x02, [Part(0x26, [Part(0x28), Part(0x29), over, Part(0x02)], layer)])], bytes(16), model.texture)
    combined = Part(0x2D, [Part(0x46), Part(0x45, [whole, Part(0x02, [Part(0x4B, [Part(0x02, [mesh])], bytes(16))])], struct.pack("<4f", *ball))],
                    bytes(16), "Mesh0")
    nodes = []
    for i, node in enumerate(model.nodes):
        hangs = [Part(0x59, [Part(0x02)], struct.pack("<IhHB7x", 0, 0, 0, 1), "Part0")] if i == model.node else []
        nodes.append(Part(0x2A, [Part(0x2B), Part(0x03, hangs)], struct.pack("<h14x", node.parent)))
    buffer = Part(0x53, data=struct.pack("<II8x", 16, 1) + bytes(16))
    return write_tree(Part(0x52, [Part(0x03, [material]), Part(0x35), Part(0x03, [combined]), Part(0x02, nodes), whole, Part(0x35), buffer, Part(0x54)],
                           root_data(model, ball)))


def times(a: tuple[float, ...], b: tuple[float, ...]) -> tuple[float, ...]:
    return tuple(sum(a[r * 4 + k] * b[k * 4 + c] for k in range(4)) for r in range(4) for c in range(4))


def root_data(model: Model, ball: tuple[float, ...]) -> bytes:
    """The ball around all of it, where every node stands, and the names of nodes and picture."""
    count, whole = len(model.nodes), []
    for node in model.nodes:
        whole.append(times(node.local, whole[node.parent]) if node.parent >= 0 else node.local)
    centre = times((1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, *ball[:3], 1), whole[model.node])[12:15]
    named = sorted((node.name.encode("latin1"), i) for i, node in enumerate(model.nodes))
    local = 0x30 + 16
    rest = local + 64 * count
    textures = rest + 64 * count
    names = textures + 4
    index = names + 4 * count
    words = index + 2 * count
    text_, places = b"", []
    for name in [model.texture.encode("latin1"), *(n for n, _ in named)]:
        places.append(words + len(text_))
        text_ += name + b"\0"
    head = struct.pack("<4f7I2H", *centre, ball[3], local, rest, textures, index, names, 0, 0, 1, count)
    return (head.ljust(local, b"\0") + b"".join(struct.pack("<16f", *n.local) for n in model.nodes) + b"".join(struct.pack("<16f", *m) for m in whole)
            + struct.pack(f"<{count + 1}I", *places) + struct.pack(f"<{count}H", *(i for _, i in named)) + text_)


def write_thing(model: Model) -> bytes:
    """The whole thing, as the game finds it on the disc: the picture and the model."""
    return write_pack([("0", write_pack([(model.texture, write_tim2(*model.picture))])), ("1", write_model(model))], named=False, step=0x40)


# ---------------------------------------------------------------- .glb, which Blender opens and saves

def write_glb(model: Model) -> bytes:
    """In metres, y up. The pipe's length lies along Blender's green line."""
    corners: dict[tuple, int] = {}
    index = [corners.setdefault(c, len(corners)) for t in model.triangles for c in t]
    places = [(p[0] / 100, -p[1] / 100, -p[2] / 100) for p, _, _ in corners]
    normals = []
    for _, n, _ in corners:
        long = math.hypot(*n) or 1.0
        normals.append((n[0] / long, -n[1] / long, -n[2] / long))
    parts = [b"".join(struct.pack("<3f", *v) for v in places), b"".join(struct.pack("<3f", *v) for v in normals),
             b"".join(struct.pack("<2f", *uv) for _, _, uv in corners), struct.pack(f"<{len(index)}I", *index), write_png(*model.picture)]
    views, body = [], b""
    for part in parts:
        views.append({"buffer": 0, "byteOffset": len(body), "byteLength": len(part)})
        body += part.ljust(up(len(part), 4), b"\0")
    kids = [{"name": n.name, "translation": [n.local[12] / 100, -n.local[13] / 100, -n.local[14] / 100]}
            for n in model.nodes if n.parent == model.node]
    scene = {
        "asset": {"version": "2.0", "generator": "Rule of Rose 1.5, tools/models.py"}, "scene": 0, "scenes": [{"nodes": [0]}],
        "nodes": [{"name": model.name, "mesh": 0, **({"children": list(range(1, len(kids) + 1))} if kids else {})}, *kids],
        "meshes": [{"name": model.name, "primitives": [{"attributes": {"POSITION": 0, "NORMAL": 1, "TEXCOORD_0": 2}, "indices": 3, "material": 0}]}],
        "materials": [{"name": model.texture, "doubleSided": True, "pbrMetallicRoughness": {
            "baseColorTexture": {"index": 0}, "metallicFactor": 0, "roughnessFactor": 1}}],
        "textures": [{"source": 0}], "images": [{"name": model.texture, "bufferView": 4, "mimeType": "image/png"}],
        "accessors": [
            {"bufferView": 0, "componentType": 5126, "count": len(places), "type": "VEC3",
             "min": [min(p[k] for p in places) for k in range(3)], "max": [max(p[k] for p in places) for k in range(3)]},
            {"bufferView": 1, "componentType": 5126, "count": len(places), "type": "VEC3"},
            {"bufferView": 2, "componentType": 5126, "count": len(places), "type": "VEC2"},
            {"bufferView": 3, "componentType": 5125, "count": len(index), "type": "SCALAR"}],
        "bufferViews": views, "buffers": [{"byteLength": len(body)}]}
    told = json.dumps(scene, separators=(",", ":")).encode()
    told = told.ljust(up(len(told), 4))
    return (struct.pack("<4sII", b"glTF", 2, 28 + len(told) + len(body)) + struct.pack("<I4s", len(told), b"JSON") + told
            + struct.pack("<I4s", len(body), b"BIN\0") + body)


def read_glb(data: bytes, name: str) -> Model:
    if data[:4] != b"glTF":
        raise Wrong("This is not a .glb file. In Blender: File, Export, glTF 2.0, and the format glTF Binary.")
    size = struct.unpack_from("<I", data, 12)[0]
    scene, body = json.loads(data[20:20 + size]), data[28 + size:]

    def numbers(which: int) -> list[tuple]:
        a = scene["accessors"][which]
        if "bufferView" not in a or "sparse" in a:
            raise Wrong("The file is packed in a way that isn't known here. Export it without compression.")
        view, n = scene["bufferViews"][a["bufferView"]], {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4}[a["type"]]
        letter, bytes_ = {5120: ("b", 1), 5121: ("B", 1), 5122: ("h", 2), 5123: ("H", 2), 5125: ("I", 4), 5126: ("f", 4)}[a["componentType"]]
        at, step = view.get("byteOffset", 0) + a.get("byteOffset", 0), view.get("byteStride") or n * bytes_
        found = [struct.unpack_from(f"<{n}{letter}", body, at + i * step) for i in range(a["count"])]
        most = {5120: 127, 5121: 255, 5122: 32767, 5123: 65535}.get(a["componentType"])
        return [tuple(v / most for v in row) for row in found] if a.get("normalized") and most else found

    pictures, plain = [], []                            # the model's pictures; and its plain colours, which become one

    def look(material: int | None) -> tuple[str, int]:
        skin = (scene["materials"][material] if material is not None else {}).get("pbrMetallicRoughness", {})
        if "baseColorTexture" in skin:
            image = scene["textures"][skin["baseColorTexture"]["index"]]["source"]
            if image not in pictures:
                pictures.append(image)
            return "picture", pictures.index(image)
        colour = bytes(round(255 * max(0.0, min(1.0, v)) ** (1 / 2.2)) for v in skin.get("baseColorFactor", [0.8, 0.8, 0.8, 1])[:3]) + b"\xff"
        if colour not in plain:
            plain.append(colour)
        return "plain", plain.index(colour)

    model, found, hits = Model(name), [], []

    def visit(which: int, over: tuple[float, ...]) -> None:
        node = scene["nodes"][which]
        here = times(shape(node), over)
        if (node.get("name") or "").split(".")[0].startswith("p_hit"):
            hits.append((node["name"], here[12:15]))
        if "mesh" in node:
            for piece in scene["meshes"][node["mesh"]]["primitives"]:
                if piece.get("mode", 4) != 4:
                    raise Wrong("Only triangles can be read.")
                if piece.get("extensions", {}).get("KHR_draco_mesh_compression"):
                    raise Wrong("The model is compressed. Export it without compression.")
                have = piece["attributes"]
                places = [times((1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, *p, 1), here)[12:15] for p in numbers(have["POSITION"])]
                normals = [turned(n, here) for n in numbers(have["NORMAL"])] if "NORMAL" in have else None
                kind, number = look(piece.get("material"))
                uv = numbers(have["TEXCOORD_0"]) if kind == "picture" and "TEXCOORD_0" in have else None
                order = [i for i, in numbers(piece["indices"])] if "indices" in piece else list(range(len(places)))
                for i in range(0, len(order) - 2, 3):
                    three = order[i:i + 3]
                    flat = None if normals else straight(*(places[k] for k in three))
                    found.append((kind, number, [(places[k], normals[k] if normals else flat, uv[k] if uv else (0.0, 0.0)) for k in three]))
        for kid in node.get("children", []):
            visit(kid, here)

    for top in scene["scenes"][scene.get("scene", 0)]["nodes"]:
        visit(top, UNIT)
    if len(pictures) > 1 or pictures and plain:
        raise Wrong(f"The model has {len(pictures)} pictures and {len(plain)} plain colours. It can have one picture for everything, or only plain colours.")
    if pictures:
        view = scene["bufferViews"][scene["images"][pictures[0]]["bufferView"]]
        model.picture = fitting(*read_png(body[view.get("byteOffset", 0):view.get("byteOffset", 0) + view["byteLength"]]))
    else:
        side = max(8, 8 * 2 ** math.ceil(math.log2(max(1, len(plain))))) if plain else 8
        model.picture = (side, 8, b"".join((plain[x // 8] if x // 8 < len(plain) else plain[0]) for x in range(side)) * 8)
    for kind, number, three in found:
        if kind == "plain":
            three = [(p, n, ((number * 8 + 4) / model.picture[0], 0.5)) for p, n, _ in three]
        model.triangles.append(tuple(((p[0] * 100, -p[1] * 100, -p[2] * 100), (n[0], -n[1], -n[2]), tuple(uv)) for p, n, uv in three))
    points = [c[0] for t in model.triangles for c in t]
    if not points:
        raise Wrong("There is no model in this file.")
    if not hits:
        low, high = min(p[2] for p in points), max(p[2] for p in points)
        hits = [("p_hit" + (str(i) if i else ""), (0.0, 0.0, -(high - (high - max(low, 0.0)) * i * 0.23) / 100)) for i in range(5)]
    model.nodes = [Node("ROOTNODE"), Node(name, 0), *(Node("p_hit" + (str(i) if i else ""), 1, (*UNIT[:12], p[0] * 100, -p[1] * 100, -p[2] * 100, 1.0))
                                                     for i, (_, p) in enumerate(sorted(hits)[:8]))]
    model.node = 1
    return model


def shape(node: dict) -> tuple[float, ...]:
    """Where a node of the .glb stands, in rows."""
    if "matrix" in node:
        return tuple(node["matrix"])                    # columns there are the rows here
    x, y, z, w = node.get("rotation", (0, 0, 0, 1))
    s, t = node.get("scale", (1, 1, 1)), node.get("translation", (0, 0, 0))
    turn = ((1 - 2 * (y * y + z * z), 2 * (x * y + z * w), 2 * (x * z - y * w)), (2 * (x * y - z * w), 1 - 2 * (x * x + z * z), 2 * (y * z + x * w)),
            (2 * (x * z + y * w), 2 * (y * z - x * w), 1 - 2 * (x * x + y * y)))
    return (*(v * s[0] for v in turn[0]), 0.0, *(v * s[1] for v in turn[1]), 0.0, *(v * s[2] for v in turn[2]), 0.0, *t, 1.0)


def turned(n: tuple, by: tuple[float, ...]) -> tuple[float, float, float]:
    v = [sum(n[k] * by[k * 4 + c] for k in range(3)) for c in range(3)]
    long = math.hypot(*v) or 1.0
    return v[0] / long, v[1] / long, v[2] / long


def straight(a: tuple, b: tuple, c: tuple) -> tuple[float, float, float]:
    u, v = [b[k] - a[k] for k in range(3)], [c[k] - a[k] for k in range(3)]
    n = (u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0])
    long = math.hypot(*n) or 1.0
    return n[0] / long, n[1] / long, n[2] / long


def fitting(width: int, height: int, rgba: bytes) -> tuple[int, int, bytes]:
    """A picture whose sides are 8, 16 ... 256: the game takes no others."""
    w, h = (min(256, max(8, 2 ** round(math.log2(side)))) for side in (width, height))
    if (w, h) == (width, height):
        return width, height, rgba
    out = bytearray()
    for y in range(h):
        ys = range(y * height // h, max((y + 1) * height // h, y * height // h + 1))
        for x in range(w):
            xs = range(x * width // w, max((x + 1) * width // w, x * width // w + 1))
            for c in range(4):
                out.append(sum(sum(rgba[(row * width + xs[0]) * 4 + c:(row * width + xs[-1]) * 4 + c + 1:4]) for row in ys) // (len(ys) * len(xs)))
    return w, h, bytes(out)


# ---------------------------------------------------------------- into her hand

def turned_back(m: tuple[float, ...]) -> tuple[float, ...]:
    """What undoes a place and a turn (and a size)."""
    a, b, c = m[0:3], m[4:7], m[8:11]
    big = a[0] * (b[1] * c[2] - b[2] * c[1]) - a[1] * (b[0] * c[2] - b[2] * c[0]) + a[2] * (b[0] * c[1] - b[1] * c[0])
    rows_ = [((b[1] * c[2] - b[2] * c[1]) / big, (a[2] * c[1] - a[1] * c[2]) / big, (a[1] * b[2] - a[2] * b[1]) / big),
             ((b[2] * c[0] - b[0] * c[2]) / big, (a[0] * c[2] - a[2] * c[0]) / big, (a[2] * b[0] - a[0] * b[2]) / big),
             ((b[0] * c[1] - b[1] * c[0]) / big, (a[1] * c[0] - a[0] * c[1]) / big, (a[0] * b[1] - a[1] * b[0]) / big)]
    place = [-sum(m[12 + k] * rows_[k][i] for k in range(3)) for i in range(3)]
    return (*rows_[0], 0.0, *rows_[1], 0.0, *rows_[2], 0.0, *place, 1.0)


def laid(name: str) -> tuple[float, ...]:
    """From the way every model lies in Blender to the way this weapon of the game lies."""
    if name not in HELD:
        return UNIT
    _, palm, tip, edge = HELD[name]
    z, y = way(tip), tuple(-v for v in way(edge))
    x = (y[1] * z[2] - y[2] * z[1], y[2] * z[0] - y[0] * z[2], y[0] * z[1] - y[1] * z[0])
    return (*x, 0.0, *y, 0.0, *z, 0.0, *map(float, palm), 1.0)


def way(word: str) -> tuple[float, float, float]:
    return tuple((1.0 if word[0] == "+" else -1.0) if axis == word[1] else 0.0 for axis in "xyz")


def spot(p: tuple, by: tuple[float, ...]) -> tuple[float, float, float]:
    return tuple(p[0] * by[k] + p[1] * by[4 + k] + p[2] * by[8 + k] + by[12 + k] for k in range(3))


def stand(nodes: list[Node], which: int) -> tuple[float, ...]:
    here = nodes[which].local
    while nodes[which].parent >= 0:
        which = nodes[which].parent
        here = times(here, nodes[which].local)
    return here


def hits_of(model: Model) -> list[tuple[float, float, float]]:
    """The places that hit, from the tip on, seen from the model."""
    back = turned_back(stand(model.nodes, model.node))
    named = sorted((n.name, i) for i, n in enumerate(model.nodes) if n.name.startswith("p_hit"))
    return [times(stand(model.nodes, i), back)[12:15] for _, i in named]


def lay(model: Model, by: tuple[float, ...]) -> list[tuple]:
    return [tuple((spot(p, by), turned(n, by), uv) for p, n, uv in t) for t in model.triangles]


def in_the_place_of(ours: Model, theirs: Model) -> Model:
    """Our shape and picture on the joints of the game's own thing, so that its moves and her hands still fit."""
    by = laid(theirs.name)
    made = Model(theirs.name, list(theirs.nodes), theirs.node, lay(ours, by), ours.picture, "own")
    hits = [spot(p, by) for p in hits_of(ours)]
    whole = stand(theirs.nodes, theirs.node)
    slots = [i for _, i in sorted((n.name, i) for i, n in enumerate(theirs.nodes) if n.name.startswith("p_hit"))]
    for k, i in enumerate(slots):                       # as many as the game's thing has, spread over ours
        at = k * (len(hits) - 1) / max(1, len(slots) - 1)
        a, b = hits[int(at)], hits[min(int(at) + 1, len(hits) - 1)]
        point = spot(tuple(a[c] + (b[c] - a[c]) * (at - int(at)) for c in range(3)), whole)
        node = theirs.nodes[i]
        made.nodes[i] = Node(node.name, node.parent, (*node.local[:12], *spot(point, turned_back(stand(theirs.nodes, node.parent))), 1.0))
    return made


def measure(lines: list[str]) -> dict[str, tuple]:
    """HELD, from what the game said about her hands ("ror15grip a39 ironpipe wrist ... palm ... p_hit ...")."""
    found = {}
    for words in (line.split() for line in lines if line.startswith("ror15grip ") and " palm " in line):
        def after(what: str) -> tuple[float, float, float]:
            return tuple(map(float, words[words.index(what) + 1:words.index(what) + 4]))
        name, palm, wrist = words[2], after("palm"), after("wrist")
        tip = [a - b for a, b in zip(after("p_hit"), palm)]
        long = max(range(3), key=lambda k: abs(tip[k]))
        model, side = thing(name), [k for k in range(3) if k != long]
        points = [c[0] for t in model.triangles for c in t if (c[0][long] - palm[long]) * tip[long] > 0]
        out = {k: max((p[k] - palm[k] for p in points), key=abs, default=0.0) for k in side}
        wide = max(side, key=lambda k: abs(out[k]))
        if abs(out[wide]) < 9.0:                        # as round as a pipe: the edge is where her knuckles are
            out = {k: palm[k] - wrist[k] for k in side}
            wide = max(side, key=lambda k: abs(out[k]))
        found[name] = (palm, "-+"[tip[long] > 0] + "xyz"[long], "-+"[out[wide] > 0] + "xyz"[wide])
    return found


# ---------------------------------------------------------------- the commands

def things() -> dict[str, bytes]:
    """The weapons and things on your own disc."""
    disc = Path(json.loads(playtest.PATHS.read_text())["data"])
    found = next((p for p in (disc / "DATA/CH/CHARA.RPK", disc / "data/ch/chara.rpk", disc / "data/ch/CHARA.RPK") if p.exists()), None)
    if found is None:
        raise Wrong(f"No CHARA.RPK in {disc}.")
    return dict(read_pack(dict(read_pack(found.read_bytes()))["ITEM"]))


def thing(name: str) -> Model:
    every = things()
    if name not in every:
        raise Wrong(f"The game has no {name}. All names: python3 tools/models.py list")
    parts = read_pack(dict(read_pack(every[name]))[name + ".mdl"])
    texture, picture = read_pack(parts[0][1])[0]
    model = read_model(parts[1][1], name, read_tim2(picture))
    model.texture = texture
    return model


def as_in_blender(model: Model) -> Model:
    back = turned_back(laid(model.name))
    hits = [Node("p_hit" + (str(i) if i else ""), 1, (*UNIT[:12], *spot(p, back), 1.0)) for i, p in enumerate(hits_of(model))]
    return Model(model.name, [Node("ROOTNODE"), Node(model.name, 0), *hits], 1, lay(model, back), model.picture, model.texture)


def told(model: Model) -> str:
    points = [c[0] for t in model.triangles for c in t]
    size = [max(p[k] for p in points) - min(p[k] for p in points) for k in range(3)]
    hits = sum(n.name.startswith("p_hit") for n in model.nodes)
    return f"{size[0]:.0f} x {size[1]:.0f} x {size[2]:.0f} cm, {len(model.triangles)} triangles, picture {model.picture[0]} x {model.picture[1]}, {hits} places that hit"


def make(ours: Path, name: str) -> str:
    """Our .glb takes the place of the game's thing."""
    if name not in things():
        raise Wrong(f"The game has no {name}. All names: python3 tools/models.py list")
    model = in_the_place_of(read_glb(ours.read_bytes(), name), thing(name))
    OURS.mkdir(parents=True, exist_ok=True)
    fresh = OURS / f"{name}.new"
    fresh.write_bytes(write_thing(model))
    fresh.replace(OURS / f"{name}.mdl")                 # whole or not at all: the game may be reading
    note(name, ours)
    return f"{told(model)}."


def undo(name: str) -> str:
    (OURS / f"{name}.mdl").unlink(missing_ok=True)
    note(name, None)
    return f"{HELD[name][0] if name in HELD else name}: the game's own again."


def export(name: str) -> Path:
    model = as_in_blender(thing(name))
    EXPORTS.mkdir(parents=True, exist_ok=True)
    (EXPORTS / f"{name}.glb").write_bytes(write_glb(model))
    return EXPORTS / f"{name}.glb"


def note(name: str, ours: Path | None) -> None:
    """Which of our files stands where: name, file. ROR's Workshop reads it."""
    lines = [line for line in PLACED.read_text().splitlines() if line.split("\t")[0] != name] if PLACED.exists() else []
    if ours is not None:
        ours = ours.resolve()
        lines.append(f"{name}\t{ours.relative_to(ROOT) if ours.is_relative_to(ROOT) else ours}")
    if lines or PLACED.exists():
        PLACED.write_text("".join(line + "\n" for line in sorted(lines)))


def main(words: list[str]) -> int:
    try:
        if words == ["list"]:
            print("In her hands:")
            for name, held in HELD.items():
                print(f"  {name:<14}{held[0]}")
            print("Other things:\n  " + "  ".join(n for n in things() if n not in HELD))
        elif words[:1] == ["show"] and len(words) == 2:
            print(f"{words[1]}: {told(thing(words[1]))}.")
        elif words[:1] == ["export"] and len(words) == 2:
            print(f"{export(words[1])}\nFor you alone: it is the game's art. Never put it into the project or share it.")
        elif words[:1] == ["make"] and len(words) == 3:
            print(make(Path(words[1]).expanduser(), words[2]), "It shows the next time she takes it into her hand.")
        elif words[:1] == ["undo"] and len(words) == 2:
            print(undo(words[1]))
        elif words[:1] == ["measure"] and len(words) == 2:
            for name, (palm, tip, edge) in measure(Path(words[1]).read_text(errors="replace").splitlines()).items():
                print(f'    "{name}": ("", {palm}, "{tip}", "{edge}"),')
        else:
            print(__doc__)
            return 2
    except (Wrong, OSError) as e:
        print(e, file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
