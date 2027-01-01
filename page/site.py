#!/usr/bin/env python3
"""The small site: the same files as on GitHub, as pages of a storybook. Everything lands in _site/, nothing is fetched from anywhere.

    python3 page/site.py             write _site/
    python3 page/site.py show        write it and show it at http://127.0.0.1:8000 (only on this PC, until Ctrl+C)

README.md becomes the first page, CHANGELOG.md what is new, ROADMAP.md the roadmap, docs/diary the diary, docs/app.md the app, FAQ.md the questions, CREDITS.md the credits; docs/new the parts of what is new; the other papers come along because
these link to them. A link to a file that is no page goes to GitHub.
"""

from __future__ import annotations

import html
import os
import re
import shutil
import sys
from datetime import datetime, timezone
from email.utils import format_datetime
from pathlib import Path, PurePosixPath

import before
import news
import out as out_
from blocks import anchor
from diary import FOLDER as DIARY, days, in_words, title as title_of
from ink import DARK, LIGHT

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "_site"
HOUSE = '<div class="house"></div>'                                       # where news.house() goes
HOME = "https://github.com/Retr0Plus95/Rule-of-Rose-1.5"
BASE = f"/{HOME.rpartition('/')[2]}/"                                    # the folder GitHub Pages puts the site in
SITE = f"https://retr0plus95.github.io{BASE}"
NAV = (("index.html", "Home"), ("before-and-now.html", "Before and now"), ("changelog.html", "What's new"), ("roadmap.html", "Roadmap"), ("diary/index.html", "Diary"), ("app.html", "The app"), ("faq.html", "Questions"), ("credits.html", "Credits"))
ABOUT = "A free fan mod for Rule of Rose (2006): the same story, a better way through it. Built on RosePan by wagrenier."


def places(root: Path) -> dict[str, str]:
    """Our file: its page on the site."""
    found = {"README.md": "index.html"}
    for file in sorted([*root.glob("*.md"), *(root / "docs").rglob("*.md"), *(root / "design").rglob("*.md")]):
        name = file.relative_to(root).as_posix()
        if name in found:
            continue
        way = PurePosixPath(name.removeprefix("docs/").lower())
        found[name] = str(way.with_name("index.html") if way.name == "readme.md" else way.with_suffix(".html"))
    return found


# ---- Markdown, as much of it as we write ----

INLINE = re.compile(r"(?P<code>`[^`\n]+`)|(?P<web><https?://[^\s<>]+>)|(?P<tag><!--.*?-->|</?[a-zA-Z][^<>]*>)|"
                    r"!\[(?P<alt>[^\]]*)\]\((?P<src>[^)\s]+)\)|\[(?P<text>(?:[^\[\]]|\[[^\]]*\])*)\]\((?P<to>[^)\s]+)\)|"
                    r"\*\*\*(?P<both>.+?)\*\*\*|\*\*(?P<bold>.+?)\*\*|(?<![\w*])\*(?P<thin>[^*\s](?:[^*]*[^*\s])?)\*(?!\w)", re.S)


def inline(text: str) -> str:
    out, at = [], 0
    for m in INLINE.finditer(text):
        out.append(html.escape(text[at:m.start()], quote=False).replace("&amp;", "&amp;"))
        at = m.end()
        if m["code"]:
            out.append(f"<code>{html.escape(m['code'][1:-1], quote=False)}</code>")
        elif m["web"]:
            out.append(f"<a href=\"{html.escape(m['web'][1:-1])}\">{html.escape(m['web'][1:-1])}</a>")
        elif m["tag"]:
            out.append("" if m["tag"].startswith("<!--") else m["tag"])
        elif m["src"]:
            out.append(f"<img alt=\"{html.escape(m['alt'])}\" src=\"{html.escape(m['src'])}\">")
        elif m["to"]:
            out.append(f"<a href=\"{html.escape(m['to'])}\">{inline(m['text'])}</a>")
        elif m["both"]:
            out.append(f"<strong><em>{inline(m['both'])}</em></strong>")
        elif m["bold"]:
            out.append(f"<strong>{inline(m['bold'])}</strong>")
        else:
            out.append(f"<em>{inline(m['thin'])}</em>")
    out.append(html.escape(text[at:], quote=False))
    return "".join(out)


def cells(line: str) -> list[str]:
    return [inline(c.strip()) for c in re.split(r"(?<!\\)\|", line.strip().strip("|"))]


def listed(lines: list[str]) -> str:
    """One list; what is further in belongs to the point before."""
    first = re.match(r"(\s*)([-*]|\d+\.) ", lines[0])
    deep, kind = len(first[1]), "ul" if first[2] in "-*" else "ol"
    points: list[list[str]] = []
    for line in lines:
        m = re.match(r"(\s*)([-*]|\d+\.) (.*)", line)
        if m and len(m[1]) <= deep:
            points.append([m[3]])
        else:
            points[-1].append(line[min(len(line) - len(line.lstrip()), deep + len(first[2]) + 1):])
    out = []
    for point in points:
        box = re.match(r"\[([ xX])\] (.*)", point[0])
        head = point[1:] if box else point
        inner = markdown("\n".join([box[2], *head] if box else point))
        inner = re.sub(r"^<p>(.*?)</p>", r"\1", inner, count=1, flags=re.S)
        out.append(f"<li class=\"{'done' if box[1] != ' ' else 'open'}\"><span class=\"box\" role=\"img\" aria-label=\"{'done' if box[1] != ' ' else 'open'}\"></span>{inner}</li>" if box else f"<li>{inner}</li>")
    return f"<{kind}>\n" + "\n".join(out) + f"\n</{kind}>"


def markdown(text: str) -> str:
    text = re.sub(r"<!--.*?-->\n?", "", text, flags=re.S)
    lines, out, k, used = text.splitlines(), [], 0, {}
    while k < len(lines):
        line = lines[k]
        if not line.strip():
            k += 1
        elif m := re.match(r"\s*(```|~~~)(.*)", line):
            end = next((i for i in range(k + 1, len(lines)) if lines[i].strip().startswith(m[1])), len(lines))
            cut = len(line) - len(line.lstrip())
            out.append("<pre><code>" + html.escape("\n".join(l[cut:] for l in lines[k + 1:end]), quote=False) + "</code></pre>")
            k = end + 1
        elif m := re.match(r"(#{1,6}) (.+?)\s*#*$", line):
            name = anchor(re.sub(r"[*`]", "", re.sub(r"\[([^\]]*)\]\([^)]*\)", r"\1", m[2])))
            used[name] = used.get(name, -1) + 1
            name += f"-{used[name]}" if used[name] else ""
            out.append(f"<h{len(m[1])} id=\"{name}\">{inline(m[2])}</h{len(m[1])}>")
            k += 1
        elif re.fullmatch(r"\s*(-{3,}|\*{3,})\s*", line):
            out.append("<hr>")
            k += 1
        elif line.startswith(">"):
            end = k
            while end < len(lines) and lines[end].startswith(">"):
                end += 1
            out.append("<blockquote>" + markdown("\n".join(re.sub(r"^> ?", "", l) for l in lines[k:end])) + "</blockquote>")
            k = end
        elif re.match(r"\s*([-*]|\d+\.) ", line):
            end = k + 1
            while end < len(lines) and (lines[end].startswith("  ") or re.match(r"\s*([-*]|\d+\.) ", lines[end]) or
                                        (not lines[end].strip() and end + 1 < len(lines) and re.match(r"  +\S|\s*([-*]|\d+\.) ", lines[end + 1]))):
                end += 1
            out.append(listed(lines[k:end]))
            k = end
        elif line.lstrip().startswith("|") and k + 1 < len(lines) and re.fullmatch(r"\s*\|?[\s:|-]+\|?\s*", lines[k + 1]):
            end = k + 2
            while end < len(lines) and lines[end].lstrip().startswith("|"):
                end += 1
            head = "".join(f"<th>{c}</th>" for c in cells(line))
            body = "".join("<tr>" + "".join(f"<td>{c}</td>" for c in cells(l)) + "</tr>\n" for l in lines[k + 2:end])
            out.append(f"<div class=\"wide\"><table>\n<thead><tr>{head}</tr></thead>\n<tbody>\n{body}</tbody></table></div>")
            k = end
        elif re.match(r"\s*</?(picture|source|img|p|div|br|table|tr|td|th|details|summary|a|h\d)\b", line, re.I):
            end = k
            while end < len(lines) and lines[end].strip():
                end += 1
            out.append("\n".join(lines[k:end]))
            k = end
        else:
            end = k
            while end < len(lines) and lines[end].strip() and not re.match(r"#{1,6} |>|\s*(```|~~~)|\s*[-*] |\|", lines[end]):
                end += 1
            end = max(end, k + 1)
            out.append("<p>" + inline("\n".join(lines[k:end])) + "</p>")
            k = end
    return "\n".join(out)


# ---- the pages ----

STYLE = """@font-face { font-family: "Patrick Hand"; src: url("fonts/PatrickHand-Regular.ttf"); font-display: swap; }
@font-face { font-family: "Noto Sans"; src: url("fonts/NotoSans-Regular.ttf"); font-display: swap; }
:root { color-scheme: light dark; %(light)s }
@media (prefers-color-scheme: dark) { :root { %(dark)s } }
* { box-sizing: border-box; }
html { background: var(--desk); }
body { margin: 0; color: var(--ink); font: 17px/1.65 "Noto Sans", sans-serif; }
main, nav, footer { max-width: 60rem; margin: 0 auto; padding: 0 2rem; }
main { background: var(--paper); padding: 1.6rem 3rem 3rem; border: 1px solid var(--line); border-radius: 3px 10px 6px 12px / 10px 4px 12px 5px; box-shadow: 0 2px 14px rgb(0 0 0 / .14); }
nav { display: flex; flex-wrap: wrap; gap: .2rem 1.6rem; padding-top: 1rem; padding-bottom: .8rem; font: 1.35rem/1.4 "Patrick Hand", cursive; }
nav a { color: var(--ink); text-decoration: none; padding: .2rem 0; border-bottom: 3px solid transparent; }
nav a:hover, nav a:focus-visible { border-color: var(--line); }
nav a[aria-current] { border-color: var(--rose); }
nav a:last-child { margin-left: auto; }
h1, h2, h3, h4 { font-family: "Patrick Hand", cursive; font-weight: 400; line-height: 1.2; color: var(--ink); text-wrap: balance; }
h1 { font-size: 2.7rem; margin: .6rem 0 .5rem; } h2 { font-size: 2rem; margin: 2.2rem 0 .5rem; } h3 { font-size: 1.6rem; margin: 1.8rem 0 .4rem; }
p, ul, ol, blockquote, .wide, pre { margin: 0 0 1rem; }
p, li, blockquote { max-width: 44rem; }
a { color: var(--link); text-underline-offset: .18em; }
a:focus-visible { outline: 3px solid var(--rose); outline-offset: 3px; }
img { max-width: 100%%; height: auto; }
img[align="left"] { margin: .3rem 1.4rem .6rem 0; }
img[align="right"] { margin: .3rem 0 .6rem 1.4rem; }
picture { display: block; margin: .6rem 0; }
blockquote { border-left: 4px solid var(--rose); padding: .1rem 0 .1rem 1.1rem; }
blockquote p { margin: .4rem 0; }
.wide { overflow-x: auto; }
table { border-collapse: collapse; min-width: 20rem; }
th, td { text-align: left; vertical-align: top; padding: .5rem 1rem .5rem .3rem; border-bottom: 1px solid var(--line); }
th { font: 1.2rem/1.3 "Patrick Hand", cursive; }
code { font-size: .92em; background: var(--soft); padding: .08em .3em; border-radius: 4px; overflow-wrap: anywhere; }
pre { background: var(--soft); padding: .8rem 1rem; overflow-x: auto; border-radius: 6px; } pre code { background: none; padding: 0; }
li { margin: .25rem 0; }
li.done, li.open { list-style: none; position: relative; margin-left: -.9rem; padding-left: 1.6rem; }
.box { position: absolute; left: 0; top: .42em; width: 1em; height: 1em; border: 2px solid var(--ink); border-radius: 4px 2px 5px 3px; opacity: .75; }
li.done .box { background: var(--rose); border-color: var(--rose); opacity: 1; }
li.done .box::after { content: ""; position: absolute; left: .24em; top: .02em; width: .24em; height: .5em; border: solid var(--paper); border-width: 0 .15em .15em 0; transform: rotate(40deg); }
.latest { background: var(--soft); border-left: 4px solid var(--rose); border-radius: 4px 10px 8px 4px; padding: 1rem 1.5rem .7rem; margin: 0 0 1.4rem; }
.latest p { margin: 0 0 .4rem; font: 1.25rem/1.3 "Patrick Hand", cursive; } .latest p strong { font-weight: 400; color: var(--link); } .latest ul { padding: 0; margin: 0 0 .6rem; }
.latest li { list-style: none; margin: .55rem 0; max-width: none; } .latest li strong { font: 1.08rem/1.2 "Patrick Hand", cursive; margin-right: .3rem; }
.latest li a { display: inline-block; text-decoration: none; padding: .1rem .5rem; border: 1.5px solid var(--rose); border-radius: 7px 4px 8px 5px; } .latest li a:hover { background: var(--paper); }
.cards { display: grid; grid-template-columns: repeat(auto-fit, minmax(14rem, 1fr)); gap: 1.6rem 1.4rem; min-width: 0; margin: 0 0 2rem; } .cards tbody, .cards tr { display: contents; } .cards td { display: block; width: auto; border: 0; padding: 0; text-align: center; line-height: 1.5; text-wrap: balance; }
.cards br { display: none; } .cards a { display: block; text-decoration: none; } .cards picture { margin: 0; } .cards img { width: 100%%; display: block; aspect-ratio: 13 / 11; object-fit: contain; } .cards b { display: block; font: 400 1.5rem/1.25 "Patrick Hand", cursive; margin: .4rem 0 .15rem; }
.cards a:hover b { text-decoration: underline; text-underline-offset: .18em; }
.cards sub { display: block; font-size: .85rem; line-height: 1.5; vertical-align: baseline; opacity: .8; margin-top: .2rem; }
.house { --sky1: #ecd8ab; --sky2: #c98d5e; --wall: #2a1c17; --frame: #54392c; --say: #f3e8cd; --dim: #bda68a; --moon: #fbf1d3; max-width: 920px; margin: 1rem auto 1.8rem; padding: 1.7rem 4%% 0; border-radius: 14px; overflow: hidden; background: linear-gradient(var(--sky1), var(--sky2) 60%%); }
@media (prefers-color-scheme: dark) { .house { --sky1: #111827; --sky2: #2b3a57; --wall: #0a0e18; --frame: #1f2a40; --say: #eee4d2; --dim: #98a1b3; --moon: #efe6c9; } }
.roof { display: block; width: 100%%; overflow: visible; } .roof .tiles { fill: var(--wall); } .roof .moon, .roof .glow { fill: var(--moon); } .roof .glow { opacity: .16; } .roof .lamp { fill: #f3c866; }
.walls { margin: -2px 4.4%% 0; padding: .3rem 5%% 0; background: var(--wall); } .windows { display: grid; grid-template-columns: repeat(3, 1fr); gap: 1.6rem 1.4rem; }
.window { display: block; min-width: 0; text-align: center; text-decoration: none; color: var(--say); } .window b { display: block; margin-top: .5rem; font: 400 1.45rem/1.15 "Patrick Hand", cursive; } .window small { display: block; font-size: .82rem; line-height: 1.5; color: var(--dim); } .window:hover b { text-decoration: underline; text-underline-offset: .18em; }
.glass { display: block; overflow: hidden; aspect-ratio: 13 / 11; border: solid var(--frame); border-width: 7px 7px 12px; border-radius: 48%% 48%% 5px 5px / 34%% 34%% 4px 4px; } .glass picture { margin: 0; height: 100%%; } .glass img { display: block; width: 112%%; max-width: none; height: 108%%; margin: -4%% 0 0 -6%%; object-fit: cover; filter: brightness(.5) saturate(.6); transition: filter .3s; }
.window.lit .glass { border-color: #6b4d2b; box-shadow: 0 0 60px 6px rgb(255 205 110 / .42); } .window.lit img, .window:hover img, .window:focus-visible img { filter: none; } .window.lit small { color: #ffdf8f; } .window:focus-visible { outline-color: #ffdf8f; }
.window.top { grid-column: 1 / -1; width: 100%%; max-width: 640px; margin: 0 auto; } .top .glass { aspect-ratio: 830 / 300; } .window.top b { font-size: 1.9rem; }
.step { display: flex; justify-content: center; align-items: flex-end; gap: 1.4rem; margin-top: 2.1rem; } .step p { margin: 0; padding-bottom: 1.1rem; font-size: .88rem; color: var(--dim); } .door { flex: none; position: relative; width: 74px; height: 120px; background: #4a2022; border: solid var(--frame); border-width: 6px 6px 0; border-radius: 36px 36px 0 0; } .door::after { content: ""; position: absolute; right: 9px; top: 62px; width: 8px; height: 8px; border-radius: 50%%; background: #f3c866; }
@media (max-width: 40rem) { .house { padding: 1.2rem 0 0; } .windows { grid-template-columns: 1fr 1fr; gap: 1.2rem .9rem; } .window b { font-size: 1.25rem; } .window.top b { font-size: 1.5rem; } .window:last-child { grid-column: 1 / -1; width: 50%%; margin: 0 auto; } }
@media (prefers-reduced-motion: reduce) { .glass img { transition: none; } }
.newest { display: flow-root; margin: 1.8rem 0 0; } .newest img { width: 40%%; margin: 0; } .newest > p, .newest > h2 { margin-left: 44%%; } .newest h2 { font-size: 2.3rem; margin-top: .1rem; margin-bottom: .5rem; } .newest br { display: none; }
.newest h2 ~ p { max-width: none; } .newest > p:first-of-type { font: 1.35rem/1.3 "Patrick Hand", cursive; color: var(--link); margin-bottom: 0; } .newest > p strong { font-weight: 400; }
.days { display: grid; gap: 2rem; margin: 1.4rem 0; min-width: 0; } .days tbody { display: contents; } .days tr { display: grid; grid-template-columns: 19rem 1fr; gap: 1.8rem; align-items: start; } .days td { display: block; width: auto; border: 0; padding: 0; max-width: 34rem; }
.days picture { margin: 0; } .days img { width: 100%%; display: block; } .days h3 { font-size: 1.9rem; margin: 0 0 .2rem; } .days sub { display: block; font: 1.15rem/1.4 "Patrick Hand", cursive; margin-bottom: .6rem; } .days br { display: none; }
.then, .then tbody { display: block; } .then tr { display: grid; grid-template-columns: 1fr 1fr; gap: 1.2rem; margin-bottom: 1.2rem; } .then td { display: block; width: auto; border: 0; padding: 0; text-align: center; } .then img { width: 100%%; height: auto; border-radius: 6px; }
video.film { display: block; cursor: pointer; max-width: 100%%; margin: .6rem 0; height: auto; border-radius: 6px; background: #000; } .then video.film { margin: 0 0 .6rem; width: 100%%; height: auto; border-radius: 6px; background: #000; } .then i { font-style: normal; color: var(--link); } .onlythere { display: none; }
.vote { display: inline-block; margin-top: .5rem; text-decoration: none; padding: .15rem .8rem; border: 1.5px solid var(--rose); border-radius: 7px 4px 8px 5px; font: 1.15rem/1.5 "Patrick Hand", cursive; } .vote:hover { background: var(--soft); }
.then b { font: 1.35rem/1.3 "Patrick Hand", cursive; } @media (max-width: 600px) { .then tr { grid-template-columns: 1fr; } }
.countdown { text-align: center; background: var(--soft); border: 2px solid var(--rose); border-radius: 14px 8px 12px 9px; padding: 1.1rem 1rem .8rem; margin: 1.8rem 0; } .countdown p { margin: .3rem auto .6rem; }
.countdown > p:has(> strong) { font: 1.7rem/1.2 "Patrick Hand", cursive; color: var(--link); } .countdown > p:has(> strong) strong { font-weight: 400; }
.clock { display: flex; justify-content: center; gap: clamp(.8rem, 4vw, 2.4rem); min-height: 4.6rem; font: 1.7rem/1.2 "Patrick Hand", cursive; } .clock span { display: block; min-width: 3.4rem; } .clock b { display: block; font: 400 3.2rem/1 "Patrick Hand", cursive; font-variant-numeric: tabular-nums; } .clock small { font-size: 1.05rem; }
summary { cursor: pointer; } details { margin: 0 0 1rem; }
.draft { background: var(--rose); color: var(--paper); padding: .5rem 1rem; border-radius: 6px; }
.bigger { display: block; margin: .6rem 0; cursor: zoom-in; } .bigger img { display: block; } .then .bigger { margin: 0 0 .6rem; } .then .bigger + br { display: none; }
.big { width: 100vw; height: 100vh; height: 100dvh; max-width: none; max-height: none; margin: 0; padding: 0; border: 0; background: none; cursor: zoom-out; }
.big::backdrop { background: rgb(12 9 7 / .92); }
.big div { display: flex; width: 100%%; height: 100%%; overflow: auto; }
.big img { flex: none; margin: auto; max-width: 96vw; max-height: 92vh; }
.big button { position: fixed; top: .6rem; right: .6rem; min-height: 44px; padding: 0 1.1rem; font: 1.3rem/1 "Patrick Hand", cursive; color: var(--ink); background: var(--paper); border: 1px solid var(--line); border-radius: 8px; cursor: pointer; }
@media (orientation: portrait) { .big img { max-width: none; height: 62vh; } }
footer { padding-top: 1.4rem; padding-bottom: 2.5rem; font-size: .92rem; color: var(--ink); }
@media (max-width: 40rem) { main { padding: 1rem 1.1rem 2rem; border-radius: 0; border-width: 1px 0; } nav, footer { padding-left: 1.1rem; padding-right: 1.1rem; } nav a:last-child { margin-left: 0; }
  h1 { font-size: 2.2rem; } h2 { font-size: 1.7rem; } .latest { padding: .8rem 1rem .4rem; }
  .newest img { float: none; width: 100%%; margin: 0 0 .8rem; } .newest > p, .newest > h2 { margin-left: 0; } .newest h2 { font-size: 1.9rem; } .days tr { grid-template-columns: 1fr; gap: .7rem; }
  .cards { grid-template-columns: 1fr; gap: 1.1rem; } .cards td { position: relative; min-height: 7.4rem; padding-left: 9.3rem; text-align: left; text-wrap: wrap; } .cards picture { position: absolute; left: 0; top: 0; width: 8.4rem; } .cards b { margin-top: 0; } }
"""
SCRIPT = """// A tap on a screenshot shows it big; on a phone held upright it is pushed along with a finger. Without this script the tap opens the picture itself.
const box = document.createElement("dialog"), room = document.createElement("div"), shut = document.createElement("button"), picture = new Image();
box.className = "big";
shut.textContent = "Close";
room.append(picture);
box.append(shut, room);
document.body.append(box);
box.addEventListener("click", () => box.close());
for (const link of document.querySelectorAll("a.bigger")) {
  link.addEventListener("click", (event) => {
    if (!box.showModal || event.ctrlKey || event.metaKey || event.shiftKey) return;
    event.preventDefault();
    picture.src = link.href;
    picture.alt = link.querySelector("img").alt;
    box.setAttribute("aria-label", picture.alt);
    box.showModal();
    room.scrollTo(0, 0);
  });
}
"""
COUNT = """// Counts down to the release. Without this script the day stands there alone.
const box = document.querySelector(".countdown"), end = Date.parse("WHEN"), row = document.createElement("p"), parts = ["days", "hours", "minutes", "seconds"].map((name) => {
  const part = document.createElement("span"), number = document.createElement("b"), word = document.createElement("small");
  word.textContent = name;
  part.append(number, word);
  row.append(part);
  return number;
});
row.className = "clock";
row.setAttribute("role", "timer");
row.setAttribute("aria-live", "off");
box.querySelector("p strong").parentElement.after(row);
const tick = () => {
  const left = Math.floor((end - Date.now()) / 1000);
  if (left <= 0) {
    row.textContent = "Any moment now.";
    clearInterval(beat);
    return;
  }
  [Math.floor(left / 86400), Math.floor(left / 3600) % 24, Math.floor(left / 60) % 60, left % 60].forEach((n, i) => { parts[i].textContent = String(n).padStart(2, "0"); });
};
const beat = setInterval(tick, 1000);
tick();
""".replace("WHEN", out_.WHEN)
PAGE = """<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">{base}
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>{title}</title>
<meta name="description" content="{about}">
<meta property="og:title" content="{title}">
<meta property="og:description" content="{about}">
<meta property="og:type" content="website">
<meta property="og:url" content="{address}">
<meta property="og:image" content="{site}pictures/social-preview.png">
<meta property="og:image:width" content="1280">
<meta property="og:image:height" content="640">
<meta property="og:image:alt" content="An open picture book: a girl with a lantern and her dog before an old house, and the title Rule of Rose 1.5">
<meta name="twitter:card" content="summary_large_image">
<link rel="stylesheet" href="{up}style.css">
<link rel="icon" href="{up}pictures/icon.svg">
<link rel="alternate" type="application/rss+xml" title="What's new in Rule of Rose 1.5" href="{site}feed.xml">
</head>
<body>
<nav aria-label="Pages">{nav}<a href="{home}">GitHub</a></nav>
<main>
{body}
</main>
<footer>An unofficial fan project, made for free. Not connected to Punchline, Sony Interactive Entertainment, Atlus, 505 Games or any other owner of the game. You need your own disc.</footer>{script}
</body>
</html>
"""


def colours() -> dict[str, str]:
    say = lambda c, desk, soft: f"--paper: {c['paper']}; --ink: {c['ink']}; --rose: {c['rose']}; --line: {c['line']}; --link: {c['link']}; --desk: {desk}; --soft: {soft};"
    return {"light": say(DAY, "#d9cdb6", "#eadfc9"), "dark": say(NIGHT, "#14110f", "#322b26")}


DAY = dict(paper="#f6eedd", ink="#33291f", rose="#a03c3c", line="#c6b596", link="#7d2f2f")
NIGHT = dict(paper="#231e1a", ink="#eee4d2", rose="#cf6a62", line="#54483c", link="#eaa79c")


def turned(body: str, name: str, at: str, pages: dict[str, str]) -> str:
    """The links of a page: ours lead to the site's pages, pictures into the site, other files to GitHub."""
    def one(m: re.Match) -> str:
        to = html.unescape(m[2])
        if re.match(r"[a-z][a-z0-9+.-]*:|#", to):
            return m[0]
        path, _, head = to.partition("#")
        goal = os.path.normpath(PurePosixPath(name).parent / path) if path else name
        head = f"#{head}" if head else ""
        if goal in pages:
            new = os.path.relpath(pages[goal], PurePosixPath(at).parent) + head
        elif goal.startswith("pictures/") or goal.startswith("fonts/"):
            new = os.path.relpath(goal, PurePosixPath(at).parent)
        else:
            new = f"{HOME}/{'tree' if (ROOT / goal).is_dir() else 'blob'}/main/{goal}{head}"
        return f"{m[1]}=\"{html.escape(new)}\""
    return re.sub(r"\b(href|src|srcset)=\"([^\"]+)\"", one, body)


def size(file: Path) -> tuple[int, int]:
    """How wide and high a JPEG is."""
    data, at = file.read_bytes(), 2
    while data[at] == 0xff:
        if data[at + 1] in (0xc0, 0xc1, 0xc2):
            return int.from_bytes(data[at + 7:at + 9], "big"), int.from_bytes(data[at + 5:at + 7], "big")
        at += 2 + int.from_bytes(data[at + 2:at + 4], "big")
    raise ValueError(f"{file.name}: no size in it")


def bigger(body: str) -> str:
    """Screenshots come only when they are near, their room is kept free until then, and a tap makes them big."""
    def one(m: re.Match) -> str:
        wide, high = size(ROOT / "pictures/shots" / m["file"])
        shown = int((re.search(r'\bwidth="(\d+)"', m[0]) or [0, wide])[1])
        tag = re.sub(r'\s(?:width|height)="\d+"', "", m[0])[:-1].rstrip()
        return f"<a class=\"bigger\" href=\"{m['src']}\">{tag} width=\"{shown}\" height=\"{round(shown * high / wide)}\" loading=\"lazy\"></a>"
    return re.sub(r'<img\b[^>]*\bsrc="(?P<src>[^"]*pictures/shots/(?P<file>[^"/]+\.jpg))"[^>]*>', one, body)


def page(name: str, text: str, pages: dict[str, str], at: str = "", base: str = "") -> str:
    at = at or pages[name]
    up = "../" * at.count("/")
    head = re.search(r"^# (.+)$", text, re.M)
    title = re.sub(r"[*`]", "", head[1]) if head and name != "README.md" else "Rule of Rose 1.5"
    nav = "".join(f"<a href=\"{up}{to}\"{' aria-current=\"page\"' if to == at or (to.startswith('diary') and at.startswith('diary')) or (to == 'changelog.html' and at.startswith('new/')) else ''}>{words}</a>" for to, words in NAV)
    if name == "CHANGELOG.md":                                      # the house stands where GitHub has the first picture, and its windows are the categories
        none = "None yet." in text
        text = re.sub(r"^## Categories$.*?(?=^## )", "", re.sub(r"<picture>.*?</picture>", HOUSE, text, count=1, flags=re.S), flags=re.M | re.S)
    body = bigger(turned(markdown(text), name, at, pages))
    if name in ("docs/before-and-now.md", "README.md"):
        body = before.moving(body, up)
    if name == "CHANGELOG.md":
        body = body.replace(HOUSE, news.house(news.all_topics(), none), 1)
    script = f"\n<script src=\"{up}bigger.js\" defer></script>" if 'class="bigger"' in body else ""
    if '<video' in body:
        script += f"\n<script src=\"{up}films.js\" defer></script>"
    if 'class="countdown"' in body and out_.WHEN:
        script += f"\n<script src=\"{up}countdown.js\" type=\"module\"></script>"
    return PAGE.format(title=html.escape(title if title == "Rule of Rose 1.5" else f"{title} · Rule of Rose 1.5"), about=html.escape(ABOUT), up=up, nav=nav, home=HOME, body=body, script=script,
                       site=SITE, address=SITE + ("" if at == "index.html" else at),
                       base=f"\n<base href=\"{base}\">" if base else "")


def feed() -> str:
    """The news for a feed reader: one entry for each part and day, and one for each page of the diary. More lines under a day make it a new entry."""
    entries = [(day, 1, f"{t.step.head}, {in_words(day)}", f"new/{t.name}.html", f"{t.name}-{day}-{len(lines)}", "<ul>" + "".join(f"<li>{html.escape(line, quote=False)}</li>" for line in lines) + "</ul>")
               for t in news.all_topics() for day, lines in t.days]
    for day in days():
        text = (DIARY / f"{day}.md").read_text(encoding="utf-8")
        about = re.search(r"^> \*\*Abstract\.\*\* (.+)$", text, re.M)
        entries.append((day, 0, f"Diary: {title_of(text)}", f"diary/{day}.html", f"diary-{day}", f"<p>{html.escape(about[1], quote=False)}</p>" if about else ""))
    say = lambda words: html.escape(words, quote=False)
    shown = "\n".join(f"<item><title>{say(head)}</title><link>{SITE}{at}</link><guid isPermaLink=\"false\">{name}</guid>"
                      f"<pubDate>{format_datetime(datetime.fromisoformat(day).replace(hour=12, tzinfo=timezone.utc))}</pubDate><description>{say(body)}</description></item>"
                      for day, _, head, at, name, body in sorted(entries, key=lambda e: e[:2], reverse=True)[:40])
    return (f'<?xml version="1.0" encoding="UTF-8"?>\n<rss version="2.0" xmlns:atom="http://www.w3.org/2005/Atom"><channel>\n<title>Rule of Rose 1.5</title><link>{SITE}</link><description>{say(ABOUT)}</description>'
            f'<language>en</language><atom:link href="{SITE}feed.xml" rel="self" type="application/rss+xml"/>\n{shown}\n</channel></rss>\n')


def build(out: Path = OUT) -> int:
    if out.exists():
        if not (out / "style.css").is_file():
            sys.exit(f"{out} is there already and isn't ours")
        shutil.rmtree(out)
    pages = places(ROOT)
    shutil.copytree(ROOT / "pictures", out / "pictures")
    shutil.copytree(ROOT / "fonts", out / "fonts")
    (out / "style.css").write_text(STYLE % colours(), encoding="utf-8")
    (out / "bigger.js").write_text(SCRIPT, encoding="utf-8")
    (out / "films.js").write_text(before.SCRIPT, encoding="utf-8")
    (out / "countdown.js").write_text(COUNT, encoding="utf-8")
    (out / "feed.xml").write_text(feed(), encoding="utf-8")
    for name, at in pages.items():
        (out / at).parent.mkdir(parents=True, exist_ok=True)
        (out / at).write_text(page(name, (ROOT / name).read_text(encoding="utf-8"), pages), encoding="utf-8")
    # GitHub shows this one at the address that is missing, also in diary/: without the base its style and links would be looked for there
    (out / "404.html").write_text(page("README.md", "# This page isn't here\n\nMaybe a door has closed. [Back to the beginning](README.md)\n", pages, "404.html", BASE), encoding="utf-8")
    return broken(out)


def broken(out: Path) -> int:
    """Every link inside the site leads to something."""
    bad = 0
    for file in out.rglob("*.html"):
        text = re.sub(r"<base [^>]*>", "", file.read_text(encoding="utf-8"))
        for to in re.findall(r"\b(?:href|src|srcset)=\"([^\"]+)\"", text):
            if to.startswith("https://"):
                continue
            path, _, head = html.unescape(to).partition("#")
            goal = (file.parent / path) if path else file
            if not goal.is_file() or (head and f'id="{head}"' not in goal.read_text(encoding="utf-8")):
                print(f"{file.relative_to(out)}: there is no {to}")
                bad += 1
    print(f"{len(list(out.rglob('*.html')))} pages in {out.name}/, {bad} links that lead nowhere")
    return 1 if bad else 0


if __name__ == "__main__":
    wrong = build()
    if sys.argv[1:] == ["show"]:
        import functools
        import http.server
        print("http://127.0.0.1:8000 (Ctrl+C ends it)")
        http.server.ThreadingHTTPServer(("127.0.0.1", 8000), functools.partial(http.server.SimpleHTTPRequestHandler, directory=OUT)).serve_forever()
    sys.exit(wrong)
