#!/usr/bin/env python3
"""The page "Before and now": docs/before-and-now.md, drawn from page/before.txt and the films in pictures/before.

    python3 page/before.py                   draws it (page/build.py does that too)
    python3 page/before.py film NAME FILE    makes a film small and still, without sound, into pictures/before (at most 700 KB)
    python3 page/before.py ask               PUBLIC: opens an issue on GitHub for each film that has none, where people vote with a thumb
    python3 page/before.py votes             how many thumbs each one has, into votes.json: the site's workflow does that once a day
"""

from __future__ import annotations

import json
import re
import subprocess
import sys
from dataclasses import dataclass
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
LIST, PAGE, FILMS, VOTES = ROOT / "page/before.txt", ROOT / "docs/before-and-now.md", ROOT / "pictures/before", ROOT / "votes.json"
REPO, LABEL = "Retr0Plus95/Rule-of-Rose-1.5", "before and now"
MOST = 700_000
SAME = {"film": "film", "then-doors": "before/doors", "then-run": "before/run", "then-camera": "before/cameras", "then-fight": "before/lastmoment"}      # what moves on GitHub as an animated picture, and the better film of it for the site
TOP = """# Before and now

What 1.5 looks like, and the same moment in 2006 beside it. New ones come while we work. **Vote for what you like:** the button leads to GitHub, and a thumbs up there is your vote. You need a free account for that.

<div class="onlythere">

Here on GitHub the films stand still. They move [on the site](https://retr0plus95.github.io/Rule-of-Rose-1.5/before-and-now.html).

</div>
"""
END = """
*What you see in these films was made by Punchline. "2006" is the same game with everything of ours switched off, and the films are brighter than the game is. They have no sound, and a tap stops them.*

Something you miss here, or something that felt wrong? [Tell us](https://github.com/Retr0Plus95/Rule-of-Rose-1.5/issues/new/choose).
"""


@dataclass
class Film:
    day: str
    name: str
    title: str
    then: str
    now: str
    alt: str
    vote: int = 0
    part: str = ""

    @property
    def still(self) -> Path:
        return (FILMS if self.then else ROOT / "pictures/shots") / f"{self.name}.jpg"


def films() -> list[Film]:
    found, day, part = [], "", ""
    for line in LIST.read_text(encoding="utf-8").splitlines():
        if line.startswith("== "):
            day, _, part = (words.strip() for words in line[3:].partition("|"))
        elif line.strip() and not line.startswith("#"):
            parts = [part.strip() for part in line.split("|")]
            if len(parts) not in (5, 6):
                raise SystemExit(f"before.txt: five or six parts, not {len(parts)}: {line}")
            found.append(Film(day, *parts[:5], int(parts[5]) if len(parts) == 6 else 0, part))
    for film in found:
        for file in ([FILMS / f"{film.name}.mp4"] if film.then else []) + [film.still]:
            if not file.is_file():
                raise SystemExit(f"{file.relative_to(ROOT)} is missing")
    return found


def cell(film: Film) -> str:
    to = f"https://github.com/{REPO}/issues/{film.vote}" if film.vote else f"https://github.com/{REPO}/issues"
    return (f'<td align="center" valign="top" width="50%">\n<img alt="{film.alt}." src="../{film.still.relative_to(ROOT).as_posix()}" width="400">\n<br><b>{film.title}</b>'
            + (f'\n<br><i>2006:</i> {film.then}\n<br><i>1.5:</i> {film.now}' if film.then else f'\n<br>{film.now}') + f'\n<br><a class="vote" data-film="{film.name}" href="{to}">Vote for this one</a>\n</td>')


def main() -> None:
    text, all_ = TOP, films()
    for part in dict.fromkeys(film.part for film in all_):
        cells = [cell(film) for film in all_ if film.part == part]
        rows = "\n".join("<tr>\n" + "\n".join(cells[n:n + 2]) + "\n</tr>" for n in range(0, len(cells), 2))
        text += f'\n## {part}\n\n<table class="then">\n{rows}\n</table>\n'
    PAGE.write_text(text + END, encoding="utf-8")


SCRIPT = """// A film on "Before and now" plays while it can be seen; a tap, Enter or the space bar stops it and lets it go on. Without this script it has the browser's own buttons, and so it has for whoever wants less movement.
if (!matchMedia("(prefers-reduced-motion: reduce)").matches) {
  const stopped = new WeakSet();
  const seen = new IntersectionObserver(all => all.forEach(({ target, isIntersecting }) => {
    if (isIntersecting && !stopped.has(target)) target.play().catch(() => { target.controls = true; });
    else target.pause();
  }), { threshold: 0.6 });
  for (const film of document.querySelectorAll("video.film")) {
    const turn = () => { if (film.paused) { stopped.delete(film); film.play(); } else { stopped.add(film); film.pause(); } };
    film.controls = false;
    film.tabIndex = 0;
    film.addEventListener("click", turn);
    film.addEventListener("keydown", event => { if (event.key === "Enter" || event.key === " ") { event.preventDefault(); turn(); } });
    seen.observe(film);
  }
}
"""


def moving(body: str, up: str) -> str:
    """On the site the still pictures are films, and the votes stand beside their links."""
    votes = json.loads(VOTES.read_text(encoding="utf-8")) if VOTES.is_file() else {}
    for still, film in SAME.items():
        body = body.replace(f"pictures/{still}.webp", f"pictures/{film}.jpg")
    body = re.sub(r'<img alt="([^"]*)" src="([^"]*pictures/(?:film|before/[\w-]+))\.jpg"[^>]*>\s*(?:<br>)?',
                  r'<video class="film" controls muted loop playsinline preload="none" width="960" height="540" poster="\2.jpg" aria-label="\1"><source src="\2.mp4" type="video/mp4"></video>', body)
    return re.sub(r'(data-film="([\w-]+)"[^>]*>)Vote for this one', lambda m: f"{m[1]}Vote for this one" + (f" · {votes[m[2]]}" if votes.get(m[2]) else ""), body)


def film(name: str, file: str) -> None:
    FILMS.mkdir(parents=True, exist_ok=True)
    out, run = FILMS / f"{name}.mp4", lambda *words: subprocess.run(["ffmpeg", "-nostdin", "-v", "error", "-y", *words], check=True)
    for quality in (29, 32, 35, 38):
        run("-i", file, "-an", "-vf", "scale=960:-2:flags=lanczos,fps=30", "-c:v", "libx264", "-preset", "slow", "-crf", str(quality), "-pix_fmt", "yuv420p", "-movflags", "+faststart", "-map_metadata", "-1", str(out))
        if out.stat().st_size < MOST:
            break
    else:
        raise SystemExit(f"{name}: still {out.stat().st_size // 1024} KB, make it shorter")
    long = float(subprocess.run(["ffprobe", "-v", "error", "-show_entries", "format=duration", "-of", "csv=p=0", file], capture_output=True, text=True, check=True).stdout)
    run("-ss", str(long / 2), "-i", file, "-frames:v", "1", "-vf", "scale=960:-2", "-q:v", "4", "-map_metadata", "-1", str(out.with_suffix(".jpg")))
    print(f"{out.relative_to(ROOT)}: {out.stat().st_size // 1024} KB. Now its line in page/before.txt")


def ask() -> None:
    for one in films():
        if one.vote:
            continue
        words = ((f"**2006:** {one.then}\n**1.5:** {one.now}" if one.then else one.now) + "\n\n[See it on the page](https://retr0plus95.github.io/Rule-of-Rose-1.5/before-and-now.html)\n\n"
                 "Do you like it? Give this text a thumbs up with the smiley below it. That is your vote. If something feels wrong, write it here.")
        said = subprocess.run(["gh", "issue", "create", "-R", REPO, "--title", f"Before and now: {one.title}", "--label", LABEL, "--body", words], capture_output=True, text=True, check=True).stdout
        number = said.strip().rpartition("/")[2]
        lines = LIST.read_text(encoding="utf-8").splitlines()
        LIST.write_text("\n".join(f"{line} | {number}" if line.startswith(f"{one.name} |") else line for line in lines) + "\n", encoding="utf-8")
        print(number, one.title)


def votes() -> None:
    said = subprocess.run(["gh", "issue", "list", "-R", REPO, "--state", "all", "--label", LABEL, "--limit", "500", "--json", "number,reactionGroups"], capture_output=True, text=True, check=True).stdout
    thumbs = {one["number"]: next((group["users"]["totalCount"] for group in one["reactionGroups"] if group["content"] == "THUMBS_UP"), 0) for one in json.loads(said)}
    VOTES.write_text(json.dumps({one.name: thumbs.get(one.vote, 0) for one in films() if one.vote}), encoding="utf-8")


if __name__ == "__main__":
    match sys.argv[1:]:
        case []: main()
        case ["film", name, file]: film(name, file)
        case ["ask"]: ask()
        case ["votes"]: votes()
        case _: sys.exit(__doc__)
