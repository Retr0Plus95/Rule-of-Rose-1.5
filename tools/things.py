#!/usr/bin/env python3
"""What can be set down in a room, with a small picture of each: for the Build tab of ROR. All of it comes from YOUR disc and stays on this PC,
in ~/.local/share/rule-of-rose-1.5/things/ (LEGAL.md); nothing of it goes into this folder.

    python3 tools/things.py needs [1 2 ...]      what the scripts of a chapter want from each room, so that nothing is built in the way
    python3 tools/things.py pictures furniture   a picture of every piece of furniture the game loads by name (394)
    python3 tools/things.py pictures small       the same for small things
    python3 tools/things.py pictures o2_old ...  of every piece that can be cut out of these rooms (their names on the disc)
    python3 tools/things.py pictures chapter 1   of all rooms of this chapter
    python3 tools/things.py names                plain words for the things, from things-words.txt, after a change of that file
    python3 tools/things.py list                 what there is already

Pictures are made by the hidden test game, sixty at a time; what is there already isn't made again (--again does). list.tsv: what, group, words, size in cm.
"""
from __future__ import annotations

import argparse
import re
import sys
from pathlib import Path

from PIL import Image, ImageChops

sys.path.insert(0, str(Path(__file__).resolve().parent))
import playtest

HERE = playtest.HOME.parent / "things"
PICTURES = HERE / "pictures"
LIST = HERE / "list.tsv"
PACKS = {"furniture": ("FIX",), "small": ("ITEM",)}
WIDE, TALL = 176, 132


def disc() -> Path:
    return playtest.find_paths(argparse.Namespace(rosepan=None, data=None))[1]


def heads(f, at: int, most: int = 0x4000) -> list[tuple[str, int]]:
    """The names in a pack and where they lie."""
    import struct
    f.seek(at)
    data = f.read(most)
    _, _, _, flags, _, count = struct.unpack_from("<4sIhhhh", data)
    p = 0x20 + 4 * count * (flags & 1)
    places = struct.unpack_from(f"<{count}I", data, p)
    p += 4 * count + sum(2 * count for bit in (0x10, 0x20, 0x40, 0x80, 0x100, 0x200) if flags & bit)
    names = data[p:].split(b"\0")[:count] if flags & 0x8000 else [b""] * count
    return [(n.decode("latin1"), at + o) for n, o in zip(names, places)]


def models(group: str) -> list[str]:
    with (disc() / "DATA/CH/CHARA.RPK").open("rb") as f:
        packs = dict(heads(f, 0))
        return [n for pack in PACKS[group] for n, _ in heads(f, packs[pack])]


def known() -> dict[str, list[str]]:
    try:
        return {row[0]: row for line in LIST.read_text(encoding="utf-8").splitlines() if len(row := line.split("\t")) == 4}
    except OSError:
        return {}


def picture_of(what: str) -> Path:
    return PICTURES / (what.replace("/", "_") + ".png")          # the game reads these


def small(big: Path, to: Path) -> bool:
    """Cut to the thing, as bright as it can be seen; False: there is nothing in it."""
    picture = Image.open(big).convert("RGB")
    black = Image.new("RGB", picture.size, picture.getpixel((2, 2)))
    box = ImageChops.difference(picture, black).convert("L").point(lambda v: 255 if v > 9 else 0).getbbox()
    if box is None or box[2] - box[0] < 8 or box[3] - box[1] < 8:
        return False
    middle, half = ((box[0] + box[2]) / 2, (box[1] + box[3]) / 2), max((box[2] - box[0]) / WIDE, (box[3] - box[1]) / TALL) * 0.56
    cut = picture.crop((round(middle[0] - WIDE * half), round(middle[1] - TALL * half), round(middle[0] + WIDE * half), round(middle[1] + TALL * half))).resize((WIDE, TALL), Image.LANCZOS)
    light = sorted(v for v in cut.convert("L").get_flattened_data() if v > 12)
    if light:
        gain = min(max(190 / max(light[len(light) * 9 // 10], 1), 0.8), 4.0)
        cut = cut.point(lambda v: min(255, round(v * gain)))
    to.parent.mkdir(parents=True, exist_ok=True)
    cut.quantize(128).save(to, optimize=True)
    return True


def own_words() -> dict[str, str]:
    """name on the disc: plain words, from things-words.txt; the same words twice get a number. "-": left out."""
    found: dict[str, str] = {}
    for line in (Path(__file__).resolve().parent / "things-words.txt").read_text(encoding="utf-8").splitlines():
        words, _, names = line.rpartition(": ")
        if words and not line.startswith("#"):
            many = names.split()
            for n, name in enumerate(many):
                found[name] = words if words == "-" or len(many) == 1 else f"{words} {n + 1}"
    return found


def names() -> None:
    """The plain words anew into the list, for pictures that are there already."""
    rows, words = known(), own_words()
    for what, row in rows.items():
        if (own := words.get(what)) is not None:
            row[1:3] = ["nothing" if own == "-" else row[1], row[2] if own == "-" else own]
    write(rows)
    print(f"{sum(what in words for what in rows)} of {len(rows)} have words of our own")


def write(rows: dict[str, list[str]]) -> None:
    LIST.parent.mkdir(parents=True, exist_ok=True)
    new = LIST.with_suffix(".new")
    new.write_text("".join("\t".join(r) + "\n" for r in rows.values()), encoding="utf-8")
    new.replace(LIST)


def words_of(name: str) -> str:
    words = re.sub(r"[_\d]+", " ", name).strip()
    for part, word in (("chair", "chair"), ("chest", "chest"), ("shelf", "shelf"), ("sofa", "sofa"), ("bed", "bed"), ("stove", "stove"), ("table", "table"), ("desk", "desk"), ("tukue", "desk"),
                       ("isu", "chair"), ("tana", "shelf"), ("hako", "box"), ("box", "box"), ("door", "door"), ("doll", "doll"), ("book", "book"), ("lamp", "lamp"), ("trunk", "trunk"), ("snowman", "snowman")):
        if part in name.lower():
            return word
    return words or name


def pictures(groups: list[str], again: bool) -> None:
    import game
    rows = known()
    test = game.Game("things")

    def ask(orders: list[str]) -> list[tuple[bool, str]]:
        test.open()
        return [(good, "\n".join(listed)) for _, good, _, listed in test.ask(orders)]

    ask(["room 1 200"])
    own = own_words()
    for group in groups:
        if group in PACKS:
            wanted = [(name, group, own.get(name) or words_of(name)) for name in models(group) if own.get(name) != "-"]
        else:
            good, said = ask([f"build pieces {group}"])[0]
            wanted = [(f"{group}/{m[1]}", group, m[2]) for m in re.finditer(r"^  (\d+) (.*?): ", said, re.M)] if good else []
        wanted = [w for w in wanted if again or w[0] not in rows]
        print(f"{group}: {len(wanted)} to do", flush=True)
        for at in range(0, len(wanted), 60):
            part = wanted[at:at + 60]
            orders = []
            for n, (what, _, _) in enumerate(part):
                orders += [f"build show {what}", "wait 0.07", f"picture t{n}"]
            said = ask(["room 1 200", *orders, "build show"])[1:]
            there = shots(test)
            for n, (what, name, words) in enumerate(part):
                good, size = said[n * 3]
                shot = there / f"t{n}.png"
                if good and shot.exists() and small(shot, picture_of(what)):
                    rows[what] = [what, name, words, " ".join(size.split()[:3])]
                else:
                    rows[what] = [what, "nothing", words, ""]          # not asked for again
                shot.unlink(missing_ok=True)
            write(rows)
            print(f"  {min(at + 60, len(wanted))} of {len(wanted)}", flush=True)


def units(chapters: list[int]) -> list[str]:
    """The rooms of these chapters by their names on the disc."""
    import game
    import story
    test = game.Game("things")
    test.open()
    said = next("\n".join(listed) for order, _, _, listed in test.ask(["room 1 200", "build units"]) if order.startswith("build"))
    named = {int(m[1]): m[2] for m in re.finditer(r"^\s*(\d+) (\S+)$", said, re.M)}
    return list(dict.fromkeys(named[room] for n in chapters for room in sorted(story.Chapter(n, disc()).scripts) if room in named))


def shots(test) -> Path:
    return Path(test.known()["folder"]) / "shots"


# ---------------------------------------------------------------- what the story needs

def needs(chapters: list[int]) -> None:
    import story
    out = HERE / "needs"
    out.mkdir(parents=True, exist_ok=True)
    for number in chapters:
        chapter = story.Chapter(number, disc())
        rooms: dict[int, set[str]] = {}
        for room, place, does in chapter.places:
            f, b = place["flags"], place["box"]
            if not f & (story.INSIDE | story.HIGH | story.CORNERS):
                continue
            words = ("where a scene begins" if does["scene"] else "where a film begins" if does["film"] else "where she finds something" if does["gives"] else
                     "where something is used" if does["takes"] or does["asks thing"] else "where the story goes on" if does["step"] or does["chapter"] else
                     "where the game is saved" if "saves" in does["also"] else "something she can look at" if does["texts"] else
                     "where something of the story happens" if does["lays out"] or does["sets"] or does["clears"] else "")
            if not words:
                continue                        # it only changes the camera, or is a door: the game knows its doors itself
            high = f"{place['y']:.0f}" if f & story.HIGH else "-"
            rooms.setdefault(room, set()).add(f"{b[0]:.0f} {b[1]:.0f} {b[2]:.0f} {b[3]:.0f} {high}\t{words}")
        for old in out.glob(f"{number}-*.tsv"):
            old.unlink()
        for room in chapter.scripts:
            (out / f"{number}-{room}.tsv").write_text("".join(sorted(line + "\n" for line in rooms.get(room, ()))), encoding="utf-8")
        print(f"chapter {number}: {sum(map(len, rooms.values()))} places in {len(rooms)} rooms")


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("what", choices=["needs", "pictures", "names", "list"])
    parser.add_argument("which", nargs="*")
    parser.add_argument("--again", action="store_true", help="also what is there already")
    args = parser.parse_args()
    if args.what == "needs":
        needs([int(n) for n in args.which] or list(range(1, 6)))
    elif args.what == "pictures":
        which = args.which or ["furniture"]
        pictures(units([int(n) for n in which[1:]]) if which[0] == "chapter" else which, args.again)
    elif args.what == "names":
        names()
    else:
        groups: dict[str, int] = {}
        for row in known().values():
            groups[row[1]] = groups.get(row[1], 0) + 1
        print("\n".join(f"{n:5} {g}" for g, n in groups.items()) or "Nothing yet: things.py pictures furniture")


if __name__ == "__main__":
    main()
