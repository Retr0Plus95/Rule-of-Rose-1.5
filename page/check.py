#!/usr/bin/env python3
"""All checks of this repository in one go. Nothing is changed, nothing is sent anywhere.

    python3 page/check.py              all of them
    python3 page/check.py links alt    only these: game, private, links, alt, pictures, drawn, forms

game      no files of the game (tools/check_repo.py)
private   no addresses, folders of somebody's PC, keys or talk that isn't meant for here (page/private.py)
links     every link inside the repository leads somewhere, headings too. Addresses on the web are only looked at for how they are written
alt       every picture says in words what it shows
pictures  every drawing is whole, and holds no script, no text in a font that may be missing, and nothing from another address
drawn     the pictures and links are up to date with ROADMAP.md, the diary and docs/new (page/build.py check)
forms     the forms, labels and workflows can be read, and every label a form uses is there
"""

from __future__ import annotations

import re
import subprocess
import sys
import xml.etree.ElementTree as ET
from pathlib import Path

sys.path[:0] = [str(Path(__file__).resolve().parent), str(Path(__file__).resolve().parent.parent / "tools")]
import check_repo
import private
from blocks import anchor

ROOT = Path(__file__).resolve().parent.parent
CODE = re.compile(r"^(```|~~~).*?^\1[^\n]*$|`[^`\n]+`", re.S | re.M)
LINK = re.compile(r"!?\[(?:[^\[\]]|\[[^\]]*\])*\]\(\s*<?([^)\s>]+)>?(?:\s+\"[^\"]*\")?\s*\)")
IN_HTML = re.compile(r"\b(?:href|src|srcset)=\"([^\"]+)\"")


def blank(m: re.Match) -> str:
    return re.sub(r"[^\n]", " ", m[0])                          # the lines keep their numbers


def pages(root: Path) -> list[Path]:
    return [p for p in check_repo.tracked_files(root) if p.suffix == ".md"]


def headings(text: str) -> set[str]:
    found: dict[str, int] = {}
    names = set(re.findall(r"\b(?:id|name)=\"([^\"]+)\"", text))
    for head in re.findall(r"^#{1,6} (.+?)\s*#*$", CODE.sub(lambda m: blank(m) if m[1] else m[0], text), re.M):
        words = anchor(re.sub(r"<[^>]+>", "", re.sub(r"\[([^\]]*)\]\([^)]*\)", r"\1", head)).replace("*", "").replace("`", ""))
        names.add(words if words not in found else f"{words}-{found[words]}")
        found[words] = found.get(words, 0) + 1
    return names


def links(root: Path) -> list[str]:
    wrong = []
    for page in pages(root):
        text = CODE.sub(blank, page.read_text(encoding="utf-8"))
        name = page.relative_to(root)
        for m in [*LINK.finditer(text), *IN_HTML.finditer(text)]:
            place = f"{name}:{text.count(chr(10), 0, m.start()) + 1}"
            to = m[1].split()[0]
            if re.match(r"https://[\w.-]+\.[a-z]{2,}(/\S*)?$", to):
                continue
            if re.match(r"[a-z][a-z0-9+.-]*:", to, re.I):
                wrong.append(f"{place}: only https:// may be linked: {to}")
                continue
            path, _, head = to.partition("#")
            goal = (page.parent / path).resolve() if path else page
            if not goal.is_relative_to(root.resolve()) or not goal.exists():
                wrong.append(f"{place}: there is no {to}")
            elif head and goal.suffix == ".md" and head not in headings(goal.read_text(encoding="utf-8")):
                wrong.append(f"{place}: {path or name} has no heading #{head}")
    return wrong


def alt(root: Path) -> list[str]:
    wrong = []
    for page in pages(root):
        text = CODE.sub(blank, page.read_text(encoding="utf-8"))
        for m in re.finditer(r"!\[([^\]]*)\]\(|<img\b([^>]*)>", text):
            words = m[1] if m[1] is not None else (re.search(r"\balt=\"([^\"]*)\"", m[2] or "") or ["", ""])[1]
            if words == "" and 'alt=""' in m[0] and "pictures/divider" in m[0]:
                continue                                            # only for the eye: a program that reads aloud passes over it
            if len(words.strip()) < 5:
                wrong.append(f"{page.relative_to(root)}:{text.count(chr(10), 0, m.start()) + 1}: a picture without words for those who can't see it")
    return wrong


def pictures(root: Path) -> list[str]:
    wrong = []
    for file in check_repo.tracked_files(root):
        if file.suffix != ".svg":
            continue
        name = file.relative_to(root)
        try:
            tree = ET.parse(file)
        except ET.ParseError as error:
            wrong.append(f"{name}: is broken: {error}")
            continue
        for node in tree.iter():
            kind = node.tag.rpartition("}")[2]
            if kind in ("script", "foreignObject", "image", "text", "style", "a"):
                wrong.append(f"{name}: <{kind}> may not be in a drawing")
            for key, value in node.attrib.items():
                key = key.rpartition("}")[2]
                if key.startswith("on") or (key == "href" and not value.startswith("#")) or re.search(r"url\(\s*['\"]?(?!#)", value):
                    wrong.append(f"{name}: {key}=\"{value[:60]}\" leads out of the drawing")
        if tree.getroot().find("{http://www.w3.org/2000/svg}title") is None:
            wrong.append(f"{name}: has no <title> that says what it shows")
    return wrong


def drawn(root: Path) -> list[str]:
    run = subprocess.run([sys.executable, str(root / "page/build.py"), "check"], capture_output=True, text=True)
    return [] if run.returncode == 0 else (run.stdout + run.stderr).strip().splitlines()[-8:]


def forms(root: Path) -> list[str]:
    """Enough of YAML to find a tab, a line that belongs to nothing, a label that isn't there, a job that may do more than it says."""
    wrong, git = [], root / ".github"
    labels = set(re.findall(r"^- name: \"?([^\"\n]+?)\"?$", (git / "labels.yml").read_text(encoding="utf-8"), re.M)) if (git / "labels.yml").exists() else set()
    for file in sorted([*git.rglob("*.yml"), *git.rglob("*.yaml")]):
        name, text = file.relative_to(root), file.read_text(encoding="utf-8")
        for number, line in enumerate(text.splitlines(), 1):
            if "\t" in line[:len(line) - len(line.lstrip())]:
                wrong.append(f"{name}:{number}: a tab at the beginning, YAML takes only spaces")
            if m := re.match(r"\s*(?:- )?uses:\s*(\S+)", line):
                if not re.fullmatch(r"(actions|github)/[\w./-]+@v\d+", m[1]):
                    wrong.append(f"{name}:{number}: only GitHub's own actions, with a version: {m[1]}")
            if re.search(r"\bsecrets\.(?!GITHUB_TOKEN\b)\w+", line):
                wrong.append(f"{name}:{number}: no check may need a secret")
        if file.parent.name == "ISSUE_TEMPLATE" and file.stem != "config":
            for label in re.findall(r"\"([^\"]+)\"|'([^']+)'", (re.search(r"^labels: \[(.*)\]$", text, re.M) or ["", ""])[1]):
                if "".join(label) not in labels:
                    wrong.append(f"{name}: the label \"{''.join(label)}\" isn't in .github/labels.yml")
            for key in ("name", "description", "body"):
                if not re.search(rf"^{key}:", text, re.M):
                    wrong.append(f"{name}: a form needs \"{key}:\"")
        if file.parent.name == "workflows" and not re.search(r"^permissions:", text, re.M):
            wrong.append(f"{name}: say what it may do (permissions:)")
    return wrong


CHECKS = {
    "game": lambda root: check_repo.check_game_files(root, check_repo.tracked_files(root)),
    "private": lambda root: [w for p in check_repo.tracked_files(root) if (n := str(p.relative_to(root))) not in ("page/private.py", "tests/test_page.py") for w in private.look(n, p.read_bytes())],
    "links": links, "alt": alt, "pictures": pictures, "drawn": drawn, "forms": forms,
}


def main() -> int:
    names = sys.argv[1:] or list(CHECKS)
    if unknown := [n for n in names if n not in CHECKS]:
        sys.exit(f"There is no check {', '.join(unknown)}. There are: {', '.join(CHECKS)}")
    bad = 0
    for name in names:
        wrong = CHECKS[name](ROOT)
        bad += bool(wrong)
        print(f"{name:9} {'good' if not wrong else f'{len(wrong)} wrong'}")
        for line in wrong[:40]:
            print("   ", line)
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
