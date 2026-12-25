#!/usr/bin/env python3
"""Every question in a chapter (a list to choose from, yes or no), from the disc's scripts, as short tests with two imps in the room.

    python3 tools/lists.py                  # chapters 1 to 3: each question by itself, its last answer, and "yes" as well when it opens the chest
    python3 tools/lists.py 4 5              # these chapters
    python3 tools/lists.py 2 --room 54      # only one room
    python3 tools/lists.py 2 --show         # only what there is, nothing is played

One line for each: good, or the first thing that went wrong. "not here": who asks isn't in the room at that step.
"""
from __future__ import annotations

import argparse
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import game
import playtest
import story

STEP = {1: 1013, 2: 2013, 3: 3012, 4: 4005, 5: 5005, 6: 6005, 8: 8005}       # when a question names no step of its own
CHEST = 0x10002
SAVES = 3                                                                   # native 18, op 3: the page for saving; tests/play/save-places.txt has those


FROM = {(3, 53): 49}                                                        # a jump puts her on the stairs that lead out again: by the door then
ELSEWHERE = {                                                               # looked up once, so that nobody has to again
    (1, 173): "chapter 1 has no storage bins", (1, 193): "chapter 1 has no storage bins",
    (2, 44): "no door leads there in chapter 2, the lift is for 10 and 11", (2, 102): "no door leads there in chapter 2, the lift is for 10 and 11",
    (3, 55): "in another chapter", (3, 56): "in another chapter",
    (2, 10): "at the open cage only: way-2 answers it", (2, 64): "in her first talk only: way-2 answers it",
}


def questions(number: int, disc) -> list[dict]:
    chapter, found = story.Chapter(number, disc), {}
    for room, place, _ in chapter.places:
        if not place["flags"] & story.CROSS:
            continue
        script, entry = chapter.scripts[room], place["entry"]
        natives = [v for start in chapter.under(script, entry) for _, kind, v in script.does(start) if kind == "native"]
        asked = [v for v in natives if v[0] == 26 and v[1] in (1, 2)]
        if not asked or any(v[0] == 18 and v[1] == SAVES for v in natives):
            continue
        answers = [sum(bool(part.strip(" \u3000")) for part in (script.text(v[2]) or "?").split("#0#0")) for v in asked]
        step = re.search(r"step (?:is )?(\d{4})", story.how(chapter, place))
        found[(room, entry)] = {"chapter": number, "room": room, "place": f"{entry - 0x400000:x}", "answers": answers,
                                "step": int(step[1]) if step else STEP[number], "chest": any(v[0] == 18 and CHEST in v for v in natives)}
    return list(found.values())


def play(this: game.Game, q: dict, answer: int) -> tuple[str, str]:
    first = FROM.get((q["chapter"], q["room"]))
    lines = ["fast on", f"room {q['chapter']} {first or q['room']} step {q['step']}", "wait 1", *([f"door to {q['room']}", "on skip"] if first else []), "her life 3000", "enemy 2 imp", "wait 0.3", f"touch {q['place']}",
             f"list {answer}", "expect moves is 1"]
    this.open()
    said, wrong = "", ""
    try:
        for line, good, words, _ in this.ask(lines, 60):
            if line.startswith("list "):
                said = words
            if not good and not line.startswith("enemy") and not wrong:
                wrong = "not here" if "isn't in the room now" in words else f"{line}: {words}"
    except (ConnectionError, TimeoutError) as error:
        wrong = f"THE GAME IS GONE at {error}"
    if wrong and wrong != "not here":
        this.stop()                             # the next one gets a fresh game
    return ("good", said) if not wrong else ("--  ", wrong) if wrong == "not here" else ("WRONG", wrong)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("chapters", nargs="*", type=int, default=[1, 2, 3])
    parser.add_argument("--room", type=int)
    parser.add_argument("--show", action="store_true")
    parser.add_argument("--rosepan")
    parser.add_argument("--data")
    args = parser.parse_args()
    disc = playtest.find_paths(args)[1]
    all_of = [q for number in args.chapters for q in questions(number, disc) if args.room in (None, q["room"])]
    this, wrong = game.Game("a"), 0
    for q in all_of:
        for answer in sorted({max(q["answers"])} | ({1} if q["chest"] else set())):
            what = f"{q['chapter']}:{q['room']:<3} {q['place']:<6} step {q['step']}, answer {answer} of {'/'.join(map(str, q['answers']))}{', the chest' if q['chest'] else ''}"
            if args.show:
                print(what)
                continue
            if why := ELSEWHERE.get((q["chapter"], q["room"])):
                print(f"--    {what}: {why}")
                break
            how, words = play(this, q, answer)
            if how == "WRONG":                  # the imps move as they like, one may have stood in her way
                how, words = play(this, q, answer)
                words += " (the second time)" * (how == "good")
            wrong += how == "WRONG"
            print(f"{how:<5} {what}: {words[:110]}", flush=True)
    if not args.show:
        this.stop()
        print(f"{len(all_of)} questions, {wrong} went wrong")
    return wrong > 0


if __name__ == "__main__":
    sys.exit(main())
