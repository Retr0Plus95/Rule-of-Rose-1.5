#!/usr/bin/python3
"""One move of hers in every view, on one sheet: a row for each camera, a column for each moment.

    /usr/bin/python3 tools/looks.py OUT.jpg "press CROSS 2"                      every camera, against an imp right before her. More than one order: the last one is the move
    /usr/bin/python3 tools/looks.py OUT.jpg "press SQUARE 2" --views eyes,far    only these
    ... --columns 9 --every 2        so many pictures, one every so many steps (1/30 of a second)
    ... --kind pig --gap 86          who stands before her and how far, cm; --kind none: nobody
    ... --before "set own_fists = 0" more orders before the move, as often as wanted
    ... --after "wait 0.5"           and right after the button, before the pictures: the second blow of a row, say
    ... --view behind                with which view the move is made when a camera stands apart from her (behind)
    ... --spot "173 150 58 -25 58"   not in the open but there: room of chapter 1 (or 3:36), where she stands, where she looks. As often as wanted, a row for each.
                                     The views are then eyes,behind,original unless --views says others: walls and furniture stand where they stand

    eyes, behind, original     the three views of the game
    side, front, back, above   a camera that stands there, two metres away; as a fixed camera of a small room
    far                        five metres away, half high: a big room
"""
from __future__ import annotations

import argparse
import math
import re
import subprocess
import sys
from pathlib import Path

from PIL import Image, ImageDraw, ImageEnhance

HERE = Path(__file__).resolve().parent
CAMERAS = {"side": "stage 90 330 10 30", "other": "stage 270 330 10 30", "front": "stage 25 330 20 20", "back": "stage 205 330 60 20", "above": "stage 150 170 330 30", "far": "stage 60 560 200 20"}
CUTS = {"eyes": (0.12, 0.1, 0.88, 1.0), "behind": (0.2, 0.15, 0.8, 0.95), "original": (0.0, 0.0, 1.0, 1.0), "far": (0.3, 0.25, 0.7, 0.8)}


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("out", type=Path)
    parser.add_argument("move", nargs="+")
    parser.add_argument("--views", default="")
    parser.add_argument("--columns", type=int, default=9)
    parser.add_argument("--every", type=int, default=2)
    parser.add_argument("--spot", action="append", default=[])
    parser.add_argument("--kind", default="imp")
    parser.add_argument("--gap", type=int, default=86)
    parser.add_argument("--weapon", default="a00")
    parser.add_argument("--before", action="append", default=[])
    parser.add_argument("--after", action="append", default=[])
    parser.add_argument("--view", default="behind")
    parser.add_argument("--wide", type=int, default=230)
    parser.add_argument("--light", type=float, default=2.4)
    parser.add_argument("--game", default="a")
    parser.add_argument("--looks", default="", help="JAB,SLAP,...: one row for each look and camera (src/ror15/brawl.def)")
    args = parser.parse_args()
    views = (args.views or ("eyes,behind,original" if args.spot else "eyes,behind,side,front,above,far")).split(",")
    rows = [(look, v, spot) for look in (args.looks.split(",") if args.looks else [""]) for spot in args.spot or ["168 900 1700 900 1620"] for v in views]
    orders = []
    for n, (look, v, spot) in enumerate(rows):
        room, *numbers = spot.split()
        x, z, to_x, to_z = map(float, numbers)
        far = math.hypot(to_x - x, to_z - z)
        he = f"{x + (to_x - x) * args.gap / far:.0f} {z + (to_z - z) * args.gap / far:.0f}"
        orders += [f"room {room.replace(':', ' ') if ':' in room else '1 ' + room}", "set stealth = 0", "set attack_turns = 0", f"set view = {v if v in ('eyes', 'behind', 'original') else args.view}", f"her holds {args.weapon}",
                   f"her at {x:.0f} {z:.0f} facing {to_x:.0f} {to_z:.0f}", "her unhurt on"]
        if args.kind != "none":
            orders += [f"enemy 1 {args.kind} at {he}", "enemy life 60000"]
        orders += [*args.before, *([f"her strikes {look}"] if look else []), "hold R1", "wait 0.4"]
        orders += args.move[:-1]                        # what leads up to it
        if v in CAMERAS:
            orders.append(CAMERAS[v])
        orders += [args.move[-1], *args.after, f"strip look{n} {args.columns} {args.every}", "wait 0.4", "let go", "stage off"]
    done = subprocess.run([sys.executable, HERE / "game.py", "--game", args.game, "ask", "--light", "1", *orders], capture_output=True, text=True, timeout=400)
    for line in done.stdout.splitlines():
        if re.search(r"\bNO\b|rror", line):
            print(line.strip()[:200])
    folders = re.findall(r"/tmp/ror15-playtest-[a-z0-9_]+/shots", done.stdout)
    if not folders:
        sys.exit("no pictures: " + (done.stdout + done.stderr)[-400:])
    stands: dict[str, tuple[float, float, float]] = {}
    log = Path(folders[-1]).parent / "game.log"
    if log.exists():                                    # which look it was, at whom, how far away
        for line in [l for l in log.read_text(errors="replace").splitlines() if l.startswith("ror15brawl")][-len(rows) * len([m for m in args.move if m.startswith("press")]):]:
            print("  " + line)
        stands = {name: (float(x), float(y), float(h)) for name, x, y, h in re.findall(r"^ror15strip (\S+) (\S+) (\S+) (\S+)", log.read_text(errors="replace"), re.M)}
    size = args.wide
    sheet = Image.new("RGB", (args.columns * size + 60, len(rows) * size))
    draw = ImageDraw.Draw(sheet)
    for y, (look, v, spot) in enumerate(rows):
        draw.text((4, y * size + size // 2), v, fill="white")
        draw.text((4, y * size + size // 2 - 14), look, fill="yellow")
        draw.text((4, y * size + size // 2 + 14), spot.split()[0] if args.spot else "", fill="orange")
        for x in range(args.columns):
            path = Path(folders[-1]) / f"look{y}-{x + 1:02d}.png"
            if not path.exists():
                continue
            picture = Image.open(path).convert("RGB")
            w, h = picture.size
            l, t, r, b = CUTS.get(v, (0.2, 0.1, 0.8, 0.95))
            if v == "original" and f"look{y}-{x + 1:02d}" in stands:                # she is small there: cut round her, as big as 2.2 of her
                across, up, tall = stands[f"look{y}-{x + 1:02d}"]
                half = min(0.5, max(0.12, tall / 2 * 1.1))
                mx, my = min(1 - half * 0.75, max(half * 0.75, (across + 1) / 2)), min(1 - half, max(half, (1 - up) / 2))
                l, t, r, b = mx - half * 0.75, my - half, mx + half * 0.75, my + half
            picture = picture.crop((int(w * l), int(h * t), int(w * r), int(h * b))).resize((size, size))
            sheet.paste(ImageEnhance.Brightness(picture).enhance(args.light), (60 + x * size, y * size))
            draw.text((64 + x * size, y * size + 2), str((x + 1) * args.every), fill="yellow")
    sheet.save(args.out, quality=88)
    print(args.out)


if __name__ == "__main__":
    main()
