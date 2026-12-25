#!/usr/bin/env python3
"""Every motion on the disc in numbers, to find parts for new moves: poses, weight shifts, flights, landings, arm swings. Reads your
own disc files, needs no game. The first run reads them all (about two minutes) and remembers the numbers.

Usage:
    python3 tools/motions.py find flight                the most of it first: flight, crouch, side, lean, fast, arms, split, kneel
    python3 tools/motions.py find flight --who pc       only names with "pc" in them (more words: all of them must be in the name)
    python3 tools/motions.py show run__x                step by step: hips, feet, how far she leans, her knees and arms
    python3 tools/motions.py picture run__x             stick figures from the side and from the front, in /tmp

Everything is measured in legs of the one who moves (hips to ankle, standing: 100), so children and grown-ups can be compared.
    flight  most steps in a row with both feet off the ground        crouch  how far the hips go down
    side    furthest place of the hips beside the feet               lean    most degrees of the back away from upright
    fast    fastest step of the hips                                 arms    highest hand over the shoulders
    split   furthest apart the feet get                              kneel   lowest knee
"""

from __future__ import annotations

import argparse
import functools
import hashlib
import json
import math
import multiprocessing
import os
import pickle
import struct
import subprocess
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import models
import playtest

KNOWN = Path.home() / ".cache/ror15/motions.pickle"
PARENT = {"Bip01": None, "Bip01 Pelvis": "Bip01", "Bip01 Spine": "Bip01", "Bip01 Spine1": "Bip01 Spine", "Bip01 Neck": "Bip01 Spine1", "Bip01 Head": "Bip01 Neck"}
for side in "LR":
    PARENT |= {f"Bip01 {side} Thigh": "Bip01 Pelvis", f"Bip01 {side} Calf": f"Bip01 {side} Thigh", f"Bip01 {side} Foot": f"Bip01 {side} Calf", f"Bip01 {side} Toe0": f"Bip01 {side} Foot",
               f"Bip01 {side} Clavicle": "Bip01 Spine1", f"Bip01 {side} UpperArm": f"Bip01 {side} Clavicle", f"Bip01 {side} Forearm": f"Bip01 {side} UpperArm", f"Bip01 {side} Hand": f"Bip01 {side} Forearm"}
NEEDED = [f"Bip01 {s} {b}" for s in "LR" for b in ("Thigh", "Calf", "Foot", "UpperArm", "Hand")] + ["Bip01", "Bip01 Spine", "Bip01 Neck"]
MARKS = ("flight", "crouch", "side", "lean", "fast", "arms", "split", "kneel")


def files(data: bytes, name: str = ""):
    """Every file in a pack and in the packs in it."""
    if data[:4] == b"RTPK":
        try:
            inside = models.read_pack(data)
        except (struct.error, ValueError, IndexError):
            return
        for part, content in inside:
            yield from files(content, f"{name}/{part}")
    elif data[:7] == b"I3D_I3M":
        yield name, data


def keys(data: bytes) -> tuple[float, dict]:
    """The keys of each bone: times, places, turns."""
    flags, _, count = struct.unpack_from("<HHH", data, 0x10)
    length, nodes, vectors, floats, packed = struct.unpack_from("<fIIII", data, 0x18)
    scale, offset = struct.unpack_from("<4f", data, 0x30), struct.unpack_from("<4f", data, 0x40)

    def place(i: int) -> tuple:
        if not flags & 8:
            return struct.unpack_from("<3f", data, vectors + 16 * i)
        raw = struct.unpack_from("<3h", data, packed + 8 * i)
        return tuple(offset[k] + raw[k] / 32768.0 * scale[k] for k in range(3))

    def turn(i: int) -> tuple:
        return tuple(v / 32768.0 for v in struct.unpack_from("<4h", data, packed + 8 * i)) if flags & 1 else struct.unpack_from("<4f", data, vectors + 16 * i)

    found = {}
    for i in range(count):
        name, stride, _, many, at = struct.unpack_from("<IBBHI", data, nodes + 12 * i)
        word = data[name:data.index(b"\0", name)].decode("latin1")
        if word not in PARENT or many == 0:
            continue
        table = [struct.unpack_from("<4H", data, at + 2 * stride * k) for k in range(many)]
        found[word] = ([struct.unpack_from("<f", data, floats + 4 * t[0])[0] for t in table], [place(t[2]) for t in table], [turn(t[3]) for t in table])
    return length, found


def by(v: tuple, q: tuple) -> tuple:
    """A place turned by a turn, as the game's matrices do it."""
    x, y, z, w = q
    a, b, c = 2 * (y * v[2] - z * v[1]), 2 * (z * v[0] - x * v[2]), 2 * (x * v[1] - y * v[0])
    return v[0] + w * a + y * c - z * b, v[1] + w * b + z * a - x * c, v[2] + w * c + x * b - y * a


def after(p: tuple, q: tuple) -> tuple:
    """The turn q inside the turn p."""
    a, b, c, d = p
    x, y, z, w = q
    return d * x + a * w + b * z - c * y, d * y - a * z + b * w + c * x, d * z + a * y - b * x + c * w, d * w - a * x - b * y - c * z


def places(data: bytes, step: float = 1 / 60) -> dict[str, list[tuple]] | None:
    """Where every bone is, step by step (60 to the second of a motion): x to the right, y down, z ahead."""
    length, bones = keys(data)
    if any(b not in bones for b in NEEDED) or not 0.05 <= length < 60:
        return None
    count = int(length / step) + 1
    out: dict[str, list[tuple]] = {}
    turns: dict[str, list[tuple]] = {}
    for name, parent in PARENT.items():
        if name not in bones:
            continue
        while parent is not None and parent not in out:
            parent = PARENT[parent]
        times, at, turn = bones[name]
        k, last = 0, len(times) - 1
        spots, ways = [], []
        for i in range(count):
            t = i * step
            while k < last - 1 and times[k + 1] <= t:
                k += 1
            n = min(k + 1, last)
            part = min(max((t - times[k]) / max(times[n] - times[k], 1e-6), 0.0), 1.0)
            u, v, p, q = at[k], at[n], turn[k], turn[n]
            near = part if p[0] * q[0] + p[1] * q[1] + p[2] * q[2] + p[3] * q[3] >= 0 else -part
            q = tuple(a * (1 - part) + b * near for a, b in zip(p, q))
            size = math.sqrt(sum(a * a for a in q)) or 1.0
            q = tuple(a / size for a in q)
            spot = tuple(a * (1 - part) + b * part for a, b in zip(u, v))
            if parent is not None:
                over = turns[parent][i]
                spot = tuple(a + b for a, b in zip(by(spot, over), out[parent][i]))
                q = after(over, q)
            spots.append(spot)
            ways.append(q)
        out[name], turns[name] = spots, ways
    return {name: [(-x, -z, -y) for x, y, z in spots] for name, spots in out.items()}          # the file has z up


def floor(p: dict) -> float:
    low = sorted(max(a[1], b[1]) for a, b in zip(p["Bip01 L Foot"], p["Bip01 R Foot"]))
    return low[int(len(low) * 0.9)] if len(low) > 1 else low[0]


def marks(p: dict[str, list[tuple]]) -> dict[str, tuple[float, int]] | None:
    """The numbers of a motion, each with the step where it is reached."""
    leg = sum(math.dist(p[f"Bip01 L {a}"][0], p[f"Bip01 L {b}"][0]) for a, b in (("Thigh", "Calf"), ("Calf", "Foot")))
    if not 20 < leg < 200:
        return None
    hips, left, right, ground = p["Bip01"], p["Bip01 L Foot"], p["Bip01 R Foot"], floor(p)
    count = len(hips)
    run = best = end = 0
    for i in range(count):
        run = run + 1 if ground - max(left[i][1], right[i][1]) > 0.05 * leg else 0
        if run > best:
            best, end = run, i

    def most(what, unit: float = 100.0 / leg) -> tuple[float, int]:
        values = [what(i) for i in range(count)]
        top = max(values)
        return round(top * unit, 1), values.index(top)

    def leans(i: int) -> float:
        a, b = p["Bip01 Spine"][i], p["Bip01 Neck"][i]
        return math.degrees(math.atan2(math.hypot(b[0] - a[0], b[2] - a[2]), a[1] - b[1]))
    return {"flight": (float(best), end), "crouch": most(lambda i: hips[i][1] - (ground - leg * 1.04)),
            "side": most(lambda i: math.hypot(hips[i][0] - (left[i][0] + right[i][0]) / 2, hips[i][2] - (left[i][2] + right[i][2]) / 2)),
            "lean": most(leans, 1.0), "fast": most(lambda i: math.hypot(hips[i][0] - hips[max(i - 1, 0)][0], hips[i][2] - hips[max(i - 1, 0)][2])),
            "arms": most(lambda i: max(p[f"Bip01 {s} UpperArm"][i][1] - p[f"Bip01 {s} Hand"][i][1] for s in "LR")),
            "split": most(lambda i: math.hypot(left[i][0] - right[i][0], left[i][2] - right[i][2])),
            "kneel": most(lambda i: -(ground - max(p["Bip01 L Calf"][i][1], p["Bip01 R Calf"][i][1]))), "steps": (float(count), 0)}


def disc() -> Path:
    return Path(json.loads(playtest.PATHS.read_text())["data"])


def measured(one: tuple[str, bytes]) -> tuple[str, dict | None]:
    try:
        p = places(one[1], 1 / 30)
        return one[0], p and marks(p)
    except (struct.error, ValueError, IndexError, KeyError):
        return one[0], None


def every_one():
    seen = set()
    for pack in sorted(disc().rglob("*")):
        if pack.suffix.lower() == ".rpk":
            for name, data in files(pack.read_bytes(), pack.name):
                if (mark := hashlib.md5(data).digest()) not in seen:
                    seen.add(mark)
                    yield name, data


@functools.cache
def everything() -> dict[str, dict]:
    if KNOWN.exists():
        return pickle.loads(KNOWN.read_bytes())
    known: dict[str, dict] = {}
    with multiprocessing.Pool(4, os.nice, (15,)) as pool:           # quiet: somebody may be playing
        for name, numbers in pool.imap(measured, every_one(), chunksize=16):
            if numbers:
                known[name] = {k: (v[0], v[1] * 2) for k, v in numbers.items()} | {"flight": (numbers["flight"][0] * 2, numbers["flight"][1] * 2), "steps": (numbers["steps"][0] * 2, 0)}
                known[name]["fast"] = (numbers["fast"][0] / 2, numbers["fast"][1] * 2)
    KNOWN.parent.mkdir(parents=True, exist_ok=True)
    KNOWN.write_bytes(pickle.dumps(known))
    return known


def motion(name: str) -> tuple[str, dict[str, list[tuple]]]:
    whole = next((n for n in everything() if n == name), None) or next((n for n in sorted(everything(), key=len) if n.endswith(name)), None) or next((n for n in everything() if name in n), None)
    if whole is None:
        raise SystemExit(f"No motion has {name} in its name.")
    pack = next(p for p in disc().rglob("*") if p.name == whole.split("/")[0])
    data = next(d for n, d in files(pack.read_bytes(), pack.name) if n == whole)
    return whole, places(data)


def picture(name: str, p: dict[str, list[tuple]], out: Path, every: int, start: int, count: int) -> None:
    """From the side and from the front, drawn with the feet of each step where they are beside the hips."""
    steps = list(range(start, len(p["Bip01"]), every))[:count]
    wide, high = 150, 210
    parts = [f'<svg xmlns="http://www.w3.org/2000/svg" width="{wide * len(steps)}" height="{high * 2}"><rect width="100%" height="100%" fill="white"/>']
    ground = floor(p) + 6
    for column, i in enumerate(steps):
        hips = p["Bip01"][i]
        for row, axis in enumerate((2, 0)):
            def spot(v: tuple) -> tuple[float, float]:
                return wide * column + wide / 2 + (v[axis] - hips[axis]) * (1 if row == 0 else -1) * 0.95, high * row + high - 14 + (v[1] - ground) * 0.95

            parts.append(f'<path d="M{wide * column} {high * row + high - 14}h{wide - 4}" stroke="#ccc"/>')
            for bone, parent in PARENT.items():
                while parent is not None and parent not in p:
                    parent = PARENT[parent]
                if bone in p and parent is not None:
                    (a, b), (c, d) = spot(p[parent][i]), spot(p[bone][i])
                    parts.append(f'<path d="M{a:.1f} {b:.1f}L{c:.1f} {d:.1f}" stroke="{"#c03020" if " R " in bone else "#2050b0" if " L " in bone else "black"}" stroke-width="4" stroke-linecap="round"/>')
            if "Bip01 Head" in p:
                x, y = spot(p["Bip01 Head"][i])
                parts.append(f'<circle cx="{x:.1f}" cy="{y - 8:.1f}" r="8" fill="none" stroke="black" stroke-width="2"/>')
        parts.append(f'<text x="{wide * column + 4}" y="12" font-size="12">{i}</text>')
    text = out.with_suffix(".svg")
    text.write_text("".join(parts) + "</svg>")
    if out.suffix != ".svg":
        subprocess.run(["magick", str(text), str(out)], check=True)


def main() -> int:
    ask = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ask.add_argument("what", choices=("find", "show", "picture"))
    ask.add_argument("name")
    ask.add_argument("--who", nargs="*", default=[])
    ask.add_argument("--not", dest="without", nargs="*", default=[])
    ask.add_argument("--steps", type=int, default=100000, help="find: only motions this short")
    ask.add_argument("--from", dest="start", type=int, default=0)
    ask.add_argument("--every", type=int, default=2)
    ask.add_argument("--count", type=int, default=16)
    ask.add_argument("--out", type=Path, help="picture: an .svg or, with ImageMagick, a .png")
    args = ask.parse_args()
    if args.what == "find":
        if args.name not in MARKS:
            ask.error("one of " + ", ".join(MARKS))
        some = {n: m for n, m in everything().items() if all(w.lower() in n.lower() for w in args.who) and not any(w.lower() in n.lower() for w in args.without) and m["steps"][0] <= args.steps}
        print(f"{len(some)} motions. What each is: python3 tools/motions.py -h\n  steps   " + "".join(f"{m:>12}" for m in MARKS) + "   (at step)")
        for name, m in sorted(some.items(), key=lambda one: -one[1][args.name][0])[:args.count]:
            print(f"  {m['steps'][0]:5.0f}   " + "".join(f"{m[k][0]:>7.0f}@{m[k][1]:<4}" for k in MARKS) + f"   {name}")
        return 0
    name, p = motion(args.name)
    if args.what == "picture":
        out = args.out or Path("/tmp") / f"motion-{name.split('/')[-1]}.png"
        picture(name, p, out, args.every, args.start, args.count)
        print(f"{name}, {len(p['Bip01'])} steps: {out}   (above from the side, she looks to the right; below from the front; red is her right)")
        return 0
    m = marks(p)
    ground = floor(p)
    print(f"{name}: " + ", ".join(f"{k} {v[0]:.0f} at {v[1]}" for k, v in m.items()) + "\n  step  hips high, right, ahead   right foot up, right, ahead   left foot up, right, ahead   (feet beside the hips, cm)")
    for i in range(args.start, len(p["Bip01"]), args.every):
        h = p["Bip01"][i]
        print(f"  {i:4d}  {ground - h[1]:6.1f} {h[0]:6.1f} {h[2]:6.1f}   " + "   ".join(f"{ground - f[1]:8.1f} {f[0] - h[0]:6.1f} {f[2] - h[2]:6.1f}" for f in (p["Bip01 R Foot"][i], p["Bip01 L Foot"][i])))
    return 0


if __name__ == "__main__":
    sys.exit(main())
