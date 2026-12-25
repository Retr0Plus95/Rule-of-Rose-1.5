#!/usr/bin/env python3
"""The diary: one page a day in docs/diary/2026-12-25.md, written like a scientific paper.

    python3 page/diary.py                     the links between the pages, the index, the newest page on the front page
    python3 page/diary.py new 2026-12-26      an empty page to fill in
    python3 page/diary.py seen 2026-12-25     takes the word "draft" off a page

Whoever writes a page writes its text. This file adds what can be known by itself, between marks that say so: the way to the page before
and after, the figure, the steps of the roadmap that were finished on that day, and the teacher's remark (from the line <!-- teacher: ... -->).
"""

from __future__ import annotations

import re
import sys
from datetime import date

import board
import figures
from blocks import anchor, fill, pic, write
from ink import DARK, LIGHT, ROOT, save

FOLDER = ROOT / "docs/diary"
DRAFT = " · **draft**"
EMPTY = """# On ...

*by the makers of 1.5 · {words}*{draft}

<!-- pages: begin -->
<!-- pages: end -->

> **Abstract.** What we asked, and the answer, in two or three sentences.

## 1. Method

## 2. Results

<!-- figure: begin -->
<!-- figure: end -->

## 3. What went wrong

## 4. What follows

## References

<!-- finished: begin -->
<!-- finished: end -->

<!-- teacher: Well done. -->
<!-- remark: begin -->
<!-- remark: end -->
"""


def in_words(day: str) -> str:
    d = date.fromisoformat(day)
    return f"{d.day} {d.strftime('%B')} {d.year}"


def days() -> list[str]:
    return sorted(f.stem for f in FOLDER.glob("????-??-??.md"))


def title(text: str) -> str:
    return text.splitlines()[0].removeprefix("# ").strip()


def caption(text: str) -> str:
    """The words of the figure, from the line below it."""
    m = re.search(r"^\*Fig\. 1\. (.+?)\*$", text, re.M)
    return m[1] if m else ""


def draw(day: str, text: str, up: str) -> tuple[str, str]:
    """The figure and the remark of a page, as Markdown."""
    shown, said = "", ""
    if drawer := figures.figure(day):
        alt = "Figure 1. " + caption(text)
        save(f"diary/{day}-figure", drawer(LIGHT, alt), drawer(DARK, alt))
        shown = pic(f"diary/{day}-figure", alt, more='width="430"', up=up)
    if m := re.search(r"<!-- teacher: (.+?) -->", text):
        save(f"diary/{day}-remark", figures.remark(LIGHT, m[1]), figures.remark(DARK, m[1]))
        said = pic(f"diary/{day}-remark", f"The teacher has written below it in red: {m[1]}", more='width="390"', up=up)
    return shown, said


def finished(day: str, up: str) -> str:
    out = [f"- [Roadmap, step {s.number}]({up}ROADMAP.md#{anchor(f'{s.number}. {s.head}')}): {i.words}"
           for s in board.read(board.SOURCE.read_text(encoding="utf-8")) for i in s.items if i.done and i.day == day]
    return "Finished on this day:\n\n" + "\n".join(out) if out else ""


def way(all_days: list[str], day: str) -> str:
    k = all_days.index(day)
    parts = [f"[← {in_words(all_days[k - 1])}]({all_days[k - 1]}.md)"] if k else []
    parts.append("[All pages](README.md)")
    parts += [f"[{in_words(all_days[k + 1])} →]({all_days[k + 1]}.md)"] if k + 1 < len(all_days) else []
    return " · ".join(parts)


def for_front(day: str, text: str) -> str:
    """A page as it stands on the front page: smaller headings, and links that begin at the top folder."""
    text = re.sub(r"<!-- pages: begin -->.*?<!-- pages: end -->\n*", "", text, flags=re.S)
    text = re.sub(r"<!--.*?-->\n?", "", text)
    text = re.sub(r"^# (.+)$", rf"### [\1](docs/diary/{day}.md)", text, count=1, flags=re.M)
    text = re.sub(r"^## (\d\. .+)\n+", r"**\1.** ", text, flags=re.M)
    text = re.sub(r"^## (?!References)(.+)\n+", r"**\1.** ", text, flags=re.M)
    text = re.sub(r"^## (.+)$", r"**\1.**", text, flags=re.M)
    text = text.replace("../../", "")
    return re.sub(r"\n{3,}", "\n\n", text).strip()


def main() -> None:
    if sys.argv[1:2] == ["new"]:
        day = date.fromisoformat(sys.argv[2]).isoformat()
        file = FOLDER / f"{day}.md"
        if file.exists():
            sys.exit(f"The page for {in_words(day)} is there already.")
        file.write_text(EMPTY.format(words=in_words(day), draft=DRAFT), encoding="utf-8")
    elif sys.argv[1:2] == ["seen"]:
        file = FOLDER / f"{date.fromisoformat(sys.argv[2]).isoformat()}.md"
        file.write_text(file.read_text(encoding="utf-8").replace(DRAFT, "", 1), encoding="utf-8")
    all_days = days()
    index = []
    for day in all_days:
        file = FOLDER / f"{day}.md"
        text = file.read_text(encoding="utf-8")
        shown, said = draw(day, text, "../../")
        for name, new in (("pages", way(all_days, day)), ("figure", shown), ("finished", finished(day, "../../")), ("remark", said)):
            if f"<!-- {name}: begin -->" in text:
                text = fill(text, name, new)
        write(file, text)
        index.append(f"- **{in_words(day)}**: [{title(text)}]({day}.md){' (draft)' if DRAFT in text else ''}")
        abstract = re.search(r"^> \*\*Abstract\.\*\* (.+)$", text, re.M)
        index.append(f"  <br>{abstract[1]}" if abstract else "")
    head = "# The diary\n\nEvery day of work gets a page, written like a scientific paper and handed in to be marked. The newest one comes first.\n\n"
    pairs = [index[i:i + 2] for i in range(0, len(index), 2)][::-1]
    write(FOLDER / "README.md", head + "\n".join("\n".join(p for p in pair if p) for pair in pairs) + "\n\n[Back to the front page](../../README.md)\n")
    if all_days:
        front = ROOT / "README.md"
        newest = all_days[-1]
        write(front, fill(front.read_text(encoding="utf-8"), "diary", for_front(newest, (FOLDER / f"{newest}.md").read_text(encoding="utf-8"))))


if __name__ == "__main__":
    main()
