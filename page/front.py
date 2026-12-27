"""The two parts of the front page that would grow old by themselves: the newest news, and the six pictures that each open a page.

    python3 page/front.py

The news is the newest day in docs/new. The part with a line like this under that day comes first, with that headline and that picture out of pictures/:

    <!-- front: Somebody hides in chapter 1 | yard -->

Without such a line it is the part with the most news on that day, under its own name and with its own drawing.
"""

from __future__ import annotations

import html
import re

import board
import diary
import figures
import news
import topics
from blocks import fill, pic, write
from ink import ROOT

FRONT = ROOT / "README.md"
TOLD = 2                                                            # so many lines of the first part are told
PLATES = {                                                          # the pictures a headline can have besides those of docs/new
    "yard": "A girl with a lantern stands in a yard. A child hides behind the washing on the line; its shadow and its feet give it away.",
    "door": "A girl stands in an open door. Light falls out of the room behind it.",
    "run": "A girl runs through falling leaves, a dog behind her.",
    "rose": "A rose that loses its petals.",
}


def say(words: str) -> str:
    return html.escape(words, quote=False)


def headline(topic: news.Topic, day: str) -> tuple[str, str]:
    """The words and the picture that the line under this day asks for."""
    part = re.search(rf"^## {re.escape(diary.in_words(day))}$(.*?)(?=^## |\Z)", topic.text, re.M | re.S)
    asked = re.search(r"<!-- front: (.+?) \| ([\w-]+) -->", part[1]) if part else None
    if not asked:
        return "", ""
    if asked[2] not in PLATES and asked[2] not in topics.TOPICS:
        raise ValueError(f"docs/new/{topic.name}.md: no picture is called {asked[2]}. There are: {', '.join([*PLATES, *topics.TOPICS])}")
    return asked[1], asked[2]


def newest(found: list[news.Topic]) -> str:
    day = max(d for t in found for d, _ in t.days)
    fresh = [(t, dict(t.days)[day], *headline(t, day)) for t in found if day in dict(t.days)]
    fresh.sort(key=lambda f: (not f[2], -len(f[1])))
    first, lines, words, picture = fresh[0]
    name = picture or first.name
    shown = pic(name if name in PLATES else f"new/{name}", PLATES.get(name) or topics.TOPICS[name][1], more='align="left" width="38%"')
    parts = " · ".join(f"[{t.step.head}](docs/new/{t.name}.md)" for t, *_ in fresh)
    return "\n\n".join(['<div class="newest">', shown, f"**{diary.in_words(day)}**", f"## {words or first.step.head}", *lines[:TOLD], f"New on this day: {parts}", "[Everything that is new](CHANGELOG.md)", '<br clear="all">', "</div>"])


def card(to: str, shown: str, head: str, words: str) -> str:
    return f'<td align="center" valign="top" width="33%">\n<a href="{to}">\n{shown}\n<br><b>{say(head)}</b></a>\n<br>{say(words)}\n</td>'


def ways(steps: list[board.Step]) -> str:
    wide = 'width="250"'
    now = next((i.words for s in steps for i in s.items if i.now), "")
    day = diary.days()[-1]
    text = (diary.FOLDER / f"{day}.md").read_text(encoding="utf-8")
    figure = pic(f"diary/{day}-figure", f"Figure 1. {diary.caption(text)}", more=wide) if figures.figure(day) else pic("writing-phone", "A girl writes at a desk, and her dog sleeps beside it.", more=wide)
    head = lambda name, alt: pic(f"{name}-phone", alt, more=wide)
    cells = [
        card("CHANGELOG.md", head("changed", "The same old house twice: dark in 2006, with light in its windows in 1.5."), "What's new", "What is different from 2006, day by day and in nine parts."),
        card("ROADMAP.md", pic("board-small", board.small_words(steps), more=wide), "Roadmap", f"Now: {now[0].lower()}{now[1:]}." if now else "What is done, and what is still to come."),
        card("docs/diary/README.md", figure, "Diary", f"The latest paper: {diary.title(text)}."),
        card("docs/app.md", head("testing", "A girl rings the moon in a picture on an easel, and a dog watches."), "The app", "What we build and test it with, and one key for when something feels wrong."),
        card("FAQ.md", head("questions", "A girl and her dog look at each other. Between them grows a question mark with a rose as its dot."), "Questions", "When can I play it? Which disc do I need?"),
        card("CONTRIBUTING.md", head("helpers", "Four children on their way to the house, with a pencil, a book, a magnifying glass and a lantern."), "How to help", "You don't have to write code."),
    ]
    rows = ["<tr>\n" + "\n".join(cells[i:i + 3]) + "\n</tr>" for i in range(0, len(cells), 3)]
    return '<table class="cards">\n' + "\n".join(rows) + "\n</table>"


def main() -> None:
    text = FRONT.read_text(encoding="utf-8")
    text = fill(text, "newest", newest(news.all_topics()))
    write(FRONT, fill(text, "ways", ways(board.read(board.SOURCE.read_text(encoding="utf-8")))))


if __name__ == "__main__":
    main()
