#!/usr/bin/env python3
"""What's new, sorted like the roadmap: every part has a page of its own in docs/new, and CHANGELOG.md leads to them.

    python3 page/news.py                                               put the pages together anew
    python3 page/news.py add combat "She can duck."                    write a line under today
    python3 page/news.py add combat "She can duck." 2026-12-27         or under another day

By hand: the lines under a day ("## 26 December 2026", the newest first), the sentence at the top of a page, the pictures. What stands between two marks
is put together here: the newest lines and the pictures of all parts in CHANGELOG.md, what is still to come from ROADMAP.md, and the way from page to page.
"""

from __future__ import annotations

import html
import re
import sys
from dataclasses import dataclass, field
from datetime import date

import board
import topics
from blocks import anchor, fill, pic, write
from diary import in_words
from ink import ROOT

FOLDER, LIST = ROOT / "docs/new", ROOT / "CHANGELOG.md"
ROADMAP_ONLY = ("chapters",)                                         # parts of the roadmap that are no part of what's new
MONTHS = [in_words(f"2026-{m:02}-01").split()[1] for m in range(1, 13)]
FIRST = 6                                                           # so many lines stand under "Latest", at most one from each part


@dataclass
class Topic:
    step: board.Step
    name: str                                                       # combat, for docs/new/combat.md
    text: str
    about: str = ""
    days: list[tuple[str, list[str]]] = field(default_factory=list)      # the newest first

    @property
    def lines(self) -> int:
        return sum(len(lines) for _, lines in self.days)


def to_day(words: str) -> str:
    """"26 December 2026" as 2026-12-26, and nothing for any other heading."""
    m = re.fullmatch(r"(\d{1,2}) (\w+) (\d{4})", words.strip())
    return date(int(m[3]), MONTHS.index(m[2]) + 1, int(m[1])).isoformat() if m and m[2] in MONTHS else ""


def read(step: board.Step, name: str, text: str) -> Topic:
    topic, file = Topic(step, name, text), f"docs/new/{name}.md"
    bare = re.sub(r"<!-- (\w+): begin -->.*?<!-- \1: end -->", "", text, flags=re.S)
    top, *parts = re.split(r"^## (.+)$", bare, flags=re.M)
    topic.about = " ".join(line for line in top.splitlines() if line.strip() and not line.startswith("#"))
    if not topic.about:
        raise ValueError(f"{file}: needs a sentence under its heading")
    for head, body in zip(parts[::2], parts[1::2]):
        if day := to_day(head):
            lines = [re.sub(r"\n\s+", " ", line) for line in re.findall(r"^- (.+(?:\n  .+)*)", body, re.M)]
            if not lines:
                raise ValueError(f"{file}: nothing stands under {head}")
            if "](" in "".join(lines):
                raise ValueError(f"{file}: no links in the lines, please: they are shown on other pages too, and would lead nowhere there")
            topic.days.append((day, lines))
    if [d for d, _ in topic.days] != sorted({d for d, _ in topic.days}, reverse=True):
        raise ValueError(f"{file}: every day once, and the newest first")
    return topic


def all_topics() -> list[Topic]:
    """One for each part of the roadmap, in its order, but for those that only stand there."""
    steps = [step for step in board.read(board.SOURCE.read_text(encoding="utf-8")) if anchor(step.head) not in ROADMAP_ONLY]
    names, there = [anchor(step.head) for step in steps], {file.stem for file in FOLDER.glob("*.md")}
    if missing := [name for name in names if name not in there or name not in topics.TOPICS]:
        raise ValueError(f"The roadmap has a part that needs a page in docs/new and a drawing in page/topics.py: {', '.join(missing)}")
    if left := sorted(there - set(names)):
        raise ValueError(f"No part of the roadmap is called like these pages in docs/new: {', '.join(left)}")
    return [read(step, name, (FOLDER / f"{name}.md").read_text(encoding="utf-8")) for step, name in zip(steps, names)]


def newest(found: list[Topic]) -> Topic:
    """The part with the most news on the newest day; with none at all the first one."""
    day = max((d for t in found for d, _ in t.days), default="")
    return max(found, key=lambda t: len(dict(t.days).get(day, [])))


def latest(found: list[Topic]) -> str:
    """The newest line of each part, the newest day first."""
    out, seen = [], set()
    for day in sorted({d for t in found for d, _ in t.days}, reverse=True):
        fresh = [(t, lines[0]) for t in found for d, lines in t.days if d == day and t.name not in seen][:FIRST - len(seen)]
        seen |= {t.name for t, _ in fresh}
        if fresh:
            out.append(f"**{in_words(day)}**\n\n" + "\n".join(f"- **[{t.step.head}](docs/new/{t.name}.md)** {line}" for t, line in fresh))
    return '<div class="latest">\n\n' + "\n\n".join(out) + "\n\n</div>"


def cards(found: list[Topic]) -> str:
    """A picture for each part, the one with the newest news wide above the others. GitHub shows a table; the site makes tiles of it, and a list on a phone."""
    cells, wide, day = [], newest(found), max((d for t in found for d, _ in t.days), default="")
    for t in [wide, *(t for t in found if t is not wide)]:
        many = f"{t.lines} {'change' if t.lines == 1 else 'changes'} · {in_words(t.days[0][0]).rpartition(' ')[0]}" if t.days else "Nothing yet"
        if t is wide:
            shown = pic(f"new/{t.name}-wide", topics.TOPICS[t.name][1], more='width="790"', small=f"new/{t.name}")
            top = f'<tr>\n<td class="wide" align="center" valign="top" colspan="4">\n<a href="docs/new/{t.name}.md">\n{shown}\n<br><b>{html.escape(t.step.head)}</b></a>\n<br>{html.escape(t.about, quote=False)}\n<br><sub>{"New · " if day else ""}{many}</sub>\n</td>\n</tr>'
            continue
        shown = pic(f"new/{t.name}", topics.TOPICS[t.name][1], more='width="185"')
        cells.append(f'<td align="center" valign="top" width="25%">\n<a href="docs/new/{t.name}.md">\n{shown}\n<br><b>{html.escape(t.step.head)}</b></a>\n<br>{html.escape(t.about, quote=False)}\n<br><sub>{many}</sub>\n</td>')
    rows = ["<tr>\n" + "\n".join(cells[i:i + 4]) + "\n</tr>" for i in range(0, len(cells), 4)]
    return '<table class="cards four">\n' + "\n".join([top, *rows]) + "\n</table>"


def to_come(t: Topic) -> str:
    todo = sorted((i for i in t.step.items if not i.done), key=lambda i: not i.now)
    lines = "\n".join(f"- {'**Now:** ' if i.now else ''}{i.words}" for i in todo) or "- Nothing more is planned here."
    return f"{lines}\n\nFrom the [roadmap](../../ROADMAP.md#{anchor(f'{t.step.number}. {t.step.head}')})."


def way(found: list[Topic], here: Topic) -> str:
    return " · ".join(["[All that's new](../../CHANGELOG.md)", *(f"**{t.step.head}**" if t is here else f"[{t.step.head}]({t.name}.md)" for t in found)])


def with_line(text: str, words: str, day: str) -> str:
    """The page with one more line, first under its day. A new day goes where it belongs."""
    head = f"## {in_words(day)}"
    if re.search(rf"^{head}$", text, re.M):
        return re.sub(rf"^{head}\n+", lambda m: f"{m[0]}- {words}\n", text, count=1, flags=re.M)
    heads = [(to_day(m[1]), m.start()) for m in re.finditer(r"^## (.+)$", text, re.M)]
    older = [spot for known, spot in heads if known and known < day]
    last = [k for k, (known, _) in enumerate(heads) if known]
    later = older[0] if older else heads[last[-1] + 1][1] if last else heads[0][1]      # before an older day, else behind the last day, else before the first heading
    return f"{text[:later]}{head}\n\n- {words}\n\n{text[later:]}"


def main() -> None:
    if sys.argv[1:2] == ["add"]:
        if len(sys.argv) not in (4, 5):
            sys.exit(__doc__)
        file, day = FOLDER / f"{sys.argv[2]}.md", date.fromisoformat(sys.argv[4]) if sys.argv[4:] else date.today()
        if not file.is_file():
            sys.exit(f"There is no {sys.argv[2]}. There are: {', '.join(sorted(f.stem for f in FOLDER.glob('*.md')))}")
        write(file, with_line(file.read_text(encoding="utf-8"), sys.argv[3], day.isoformat()))
    found = all_topics()
    for t in found:
        shown = pic(f"new/{t.name}-wide", topics.TOPICS[t.name][1], up="../../", small=f"new/{t.name}")
        text = fill(fill(fill(t.text, "picture", shown), "next", to_come(t)), "way", way(found, t))
        write(FOLDER / f"{t.name}.md", text)
    write(LIST, fill(fill(LIST.read_text(encoding="utf-8"), "latest", latest(found)), "cards", cards(found)))


if __name__ == "__main__":
    main()
