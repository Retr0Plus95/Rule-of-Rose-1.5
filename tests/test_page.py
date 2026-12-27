"""Every check is handed something wrong once and has to find it. No files of the game, no web, a few seconds."""

import contextlib
import importlib.util
import io
import re
import shutil
import subprocess
import sys
import tempfile
import unittest
import xml.etree.ElementTree as ET
from email.utils import parsedate_to_datetime
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path[:0] = [str(ROOT / "page"), str(ROOT / "tools")]
import board
import check
import check_repo
import front
import news
import notes
import private
import takeover


class Folder(unittest.TestCase):
    """A small folder of its own for each test."""

    def setUp(self):
        self.root = Path(tempfile.mkdtemp())
        self.addCleanup(shutil.rmtree, self.root)

    def put(self, name: str, words: str | bytes) -> None:
        file = self.root / name
        file.parent.mkdir(parents=True, exist_ok=True)
        file.write_bytes(words if isinstance(words, bytes) else words.encode())

    def one(self, wrong: list[str], words: str) -> None:
        self.assertEqual(len(wrong), 1, wrong)
        self.assertIn(words, wrong[0])


class Game(Folder):
    def test_files_of_the_game(self):
        for name, data in (("disc.iso", b"x"), ("SLUS_214.48", b"x"), ("a.dat", b"\x7fELF..."), ("b.dat", b"TIM2..."), ("big.dat", b"x" * (3 << 20))):
            with self.subTest(name):
                self.put(name, data)
                self.one(check_repo.check_game_files(self.root, [self.root / name]), name)

    def test_our_own(self):
        self.put("README.md", "words")
        self.assertEqual(check_repo.check_game_files(self.root, [self.root / "README.md"]), [])


class Private(unittest.TestCase):
    def test_finds(self):
        for line, what in (("write to somebody@some-where.net", "mail"), ("in /home/somebody/x", "folder"), ("see ~/Projects/Thing", "folder"),
                           ("# the user said it", "the user"), ('/* a blow (the user: "harder") */', "the user"), ("agreed with the user", "the user"),
                           ("tell Claude about it", "agent"), ("2026-12-25, 13:33", "time"), ("25 December 2026, 18:14", "time"),
                           ("ghp_" + "a1B2" * 9, "key"), ("http://192.168.1.20/", "network")):
            with self.subTest(line):
                found = private.look("a.txt", line.encode())
                self.assertTrue(found and "a.txt:1:" in found[0] and what in found[0].lower(), found)

    def test_leaves_alone(self):
        for line in ("room 1:178, at 2.9 metres", "24 December 2026: he talks", "the user folder's autosave", "~/.local/share/rule-of-rose-1.5", "Co-Authored-By: x <noreply@github.com>",
                     "somebody asked for it", "a line that is right: /home/x  private: fine, an example"):
            with self.subTest(line):
                self.assertEqual(private.look("a.txt", line.encode()), [])

    def test_words_from_outside_and_binary(self):
        self.assertEqual(len(private.look("a.txt", b"about Rosalind", ["rosalind"])), 1)
        self.assertEqual(len(private.look("rosalind.txt", b"x", ["rosalind"])), 1)
        self.assertEqual(len(private.look("a.glb", b"\xff\xfe\0\0/home/somebody/art.blend\0\xff", [])), 1)
        self.assertEqual(len(private.look("a.jpg", b"\xff\xd8\xff\xe1\0\x10Exif\0\0", [])), 1)

    def test_png(self):
        def part(kind, data):
            return len(data).to_bytes(4, "big") + kind + data + b"\0\0\0\0"
        start, end = b"\x89PNG\r\n\x1a\n", part(b"IEND", b"")
        self.assertEqual(private.look("a.png", start + part(b"IDAT", b"\xffQxxx@tt.PWW\xff") + end), [])                        # chance, in the packed picture
        self.assertEqual(len(private.look("a.png", start + part(b"tEXt", b"Comment\0/home/somebody/x.png\xff") + end)), 1)      # a note
        self.assertEqual(len(private.look("a.png", start + end + b"\xff/home/somebody/x.png")), 1)                              # hung on behind it


class Site(unittest.TestCase):
    def test_every_link_leads_somewhere(self):
        spec = importlib.util.spec_from_file_location("our_site", ROOT / "page/site.py")          # Python has a module "site" of its own
        site = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(site)
        with tempfile.TemporaryDirectory() as room, contextlib.redirect_stdout(io.StringIO()):
            out = Path(room) / "_site"
            self.assertEqual(site.build(out), 0)
            lost = (out / "404.html").read_text(encoding="utf-8")                                 # GitHub shows it at any address, also in diary/
            self.assertIn('<base href="/Rule-of-Rose-1.5/">', lost)
            self.assertLess(lost.index("<base "), lost.index("<link "))                           # it only counts for what comes after it
            self.assertNotIn("<base ", (out / "index.html").read_text(encoding="utf-8"))
            first = out / "index.html"
            self.assertIn("Built on", first.read_text(encoding="utf-8"))
            for file, address in ((first, ""), (out / "diary/2026-12-25.html", "diary/2026-12-25.html")):     # what a link to us shows elsewhere
                text = file.read_text(encoding="utf-8")
                self.assertIn(f'<meta property="og:url" content="{site.SITE}{address}">', text)
                self.assertIn(f'<meta property="og:image" content="{site.SITE}pictures/social-preview.png">', text)
            self.assertTrue((out / "pictures/social-preview.png").is_file())
            shown = set()
            for file in out.rglob("*.html"):
                text = file.read_text(encoding="utf-8")
                shots = re.findall(r'<a class="bigger" href="(?:\.\./)*pictures/shots/([^"]+)"><img [^>]*></a>', text)      # each can be made bigger
                self.assertEqual(text.count("pictures/shots/"), 2 * len(shots), file)
                self.assertEqual(text.count(' loading="lazy"'), len(shots), file)                              # and comes only when it is near
                shown |= set(shots)
            self.assertEqual(shown, {file.name for file in (ROOT / "pictures/shots").glob("*.jpg")})           # none has been forgotten on the way to another page
            self.assertIn('src="bigger.js"', first.read_text(encoding="utf-8"))
            self.assertNotIn("bigger.js", (out / "credits.html").read_text(encoding="utf-8"))
            self.assertTrue((out / "diary/2026-12-25.html").is_file())
            first.write_text(first.read_text(encoding="utf-8") + '<a href="nowhere.html">x</a>', encoding="utf-8")
            self.assertEqual(site.broken(out), 1)


    def test_the_feed_leads_to_pages_that_are_there(self):
        spec = importlib.util.spec_from_file_location("our_site", ROOT / "page/site.py")
        site = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(site)
        entries, pages = ET.fromstring(site.feed()).findall("channel/item"), set(site.places(ROOT).values())
        self.assertGreater(len(entries), 9)
        self.assertEqual(len({e.findtext("guid") for e in entries}), len(entries))
        for entry in entries:
            self.assertIn(entry.findtext("link").removeprefix(site.SITE), pages)
        when = [parsedate_to_datetime(e.findtext("pubDate")) for e in entries]
        self.assertEqual(when, sorted(when, reverse=True))

    def test_a_bare_address_is_a_link(self):
        spec = importlib.util.spec_from_file_location("our_site", ROOT / "page/site.py")
        site = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(site)
        self.assertEqual(site.inline("**<https://example.org/a>**"), '<strong><a href="https://example.org/a">https://example.org/a</a></strong>')
        self.assertEqual(site.inline("a <br> b<!-- c -->"), "a <br> b")

    def test_the_room_for_a_picture_is_kept(self):
        spec = importlib.util.spec_from_file_location("our_site", ROOT / "page/site.py")
        site = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(site)
        self.assertEqual(site.size(ROOT / "pictures/shots/app.jpg"), (1600, 900))
        body = site.bigger('<img alt="The app" src="../pictures/shots/app.jpg" width="800"> <img alt="A rose" src="pictures/rose-light.svg">')
        self.assertIn('width="800" height="450" loading="lazy"', body)                              # so nothing jumps when it comes
        self.assertIn('<img alt="A rose" src="pictures/rose-light.svg">', body)


class Pages(Folder):
    def test_links(self):
        self.put("b.md", "# One head\n")
        self.put("a.md", "[good](b.md#one-head) [web](https://example.org/x) `[code](none.md)`\n\n[gone](c.md)\n[head](b.md#two)\n<a href=\"../x\">out</a>\n[old](http://example.org)\n")
        wrong = check.links(self.root)
        self.assertEqual([w.split(":")[1] for w in wrong], ["3", "4", "6", "5"], wrong)

    def test_alt(self):
        self.put("a.md", "![A girl and a dog](x.svg)\n![](y.svg)\n<img src=\"z.svg\">\n<img alt=\"\" src=\"pictures/divider-light.svg\">\n")
        self.assertEqual([w.split(":")[1] for w in check.alt(self.root)], ["2", "3"])

    def test_pictures(self):
        head = '<svg xmlns="http://www.w3.org/2000/svg"><title>x</title>'
        self.put("good.svg", head + '<path id="a" d="M0 0" filter="url(#f)"/><use href="#a"/></svg>')
        self.assertEqual(check.pictures(self.root), [])
        for body in ("<script/>", "<text>a</text>", '<use href="https://example.org/a.svg#b"/>', '<path onclick="x"/>', '<path fill="url(https://example.org/x)"/>'):
            with self.subTest(body):
                self.put("bad.svg", head + body + "</svg>")
                self.one(check.pictures(self.root), "bad.svg")
        self.put("bad.svg", head)
        self.one(check.pictures(self.root), "broken")

    def test_forms(self):
        self.put(".github/labels.yml", "- name: idea\n")
        self.put(".github/ISSUE_TEMPLATE/a.yml", "name: a\ndescription: b\nlabels: [\"idea\"]\nbody:\n")
        self.put(".github/workflows/a.yml", "permissions:\n  contents: read\njobs:\n  a:\n    steps:\n      - uses: actions/checkout@v4\n        env: ${{ secrets.GITHUB_TOKEN }}\n")
        self.assertEqual(check.forms(self.root), [])
        self.put(".github/ISSUE_TEMPLATE/a.yml", "name: a\ndescription: b\nlabels: [\"nothing\"]\nbody:\n")
        self.one(check.forms(self.root), "nothing")
        self.put(".github/ISSUE_TEMPLATE/a.yml", "name: a\ndescription: b\nbody:\n\t- type: input\n")
        self.one(check.forms(self.root), "tab")
        (self.root / ".github/ISSUE_TEMPLATE/a.yml").unlink()
        self.put(".github/workflows/a.yml", "jobs:\n  a:\n    steps:\n      - uses: somebody/thing@main\n        env: ${{ secrets.KEY }}\n")
        self.assertEqual(len(check.forms(self.root)), 3)


class Board(unittest.TestCase):
    ROADMAP = "## 1. A step\n\n- [x] One thing · [25 December](docs/diary/2026-12-25.md)\n- [ ] **Now:** Another\n"

    def test_reads_what_stands_there(self):
        step, = board.read(self.ROADMAP)
        self.assertEqual([(i.words, i.done, i.now) for i in step.items], [("One thing", True, False), ("Another", False, True)])

    def test_the_parts_fit_the_tools(self):
        """Ten at most: Chapters stands only in the roadmap, and What's new has room for ten: one wide, and three rows of three below it."""
        parts = board.read((ROOT / "ROADMAP.md").read_text(encoding="utf-8"))
        self.assertEqual([p.number for p in parts], list(range(1, len(parts) + 1)))
        self.assertLessEqual(len(parts), 11)
        self.assertEqual(sum(i.now for p in parts for i in p.items), 1)
        self.assertNotRegex(board.in_words(parts), r"\b1\. ")

    def test_a_tick_changes_the_picture(self):
        """In a copy of the page: one more tick, and the board is another one. Drawn again without a change, it stays the same to the last byte."""
        folder = Path(tempfile.mkdtemp())
        self.addCleanup(shutil.rmtree, folder)
        for name in ("page", "pictures", "docs", "fonts"):
            shutil.copytree(ROOT / name, folder / name, ignore=shutil.ignore_patterns("__pycache__"))
        for name in ("README.md", "ROADMAP.md", "CHANGELOG.md"):
            shutil.copy(ROOT / name, folder / name)
        draw = lambda *more: subprocess.run([sys.executable, str(folder / "page/build.py"), *more], capture_output=True, text=True)
        read = lambda: {p.name: p.read_bytes() for p in folder.rglob("*.svg")} | {"README.md": (folder / "README.md").read_bytes()}
        before = read()
        self.assertEqual(draw().returncode, 0)
        self.assertEqual(read(), before, "drawn again without a change it must stay the same")
        roadmap = folder / "ROADMAP.md"
        lines = roadmap.read_text().splitlines(True)
        k = next(i for i, line in enumerate(lines) if line.startswith("- [ ] ") and "**Now:**" not in line)
        lines[k] = lines[k].replace("- [ ] ", "- [x] ", 1)
        roadmap.write_text("".join(lines))
        self.assertEqual(draw("check").returncode, 1, "the check must say that the board is out of date")
        self.assertEqual(draw().returncode, 0)
        changed = sorted(name for name, data in read().items() if before.get(name) != data)
        self.assertEqual(changed, ["README.md", "board-dark.svg", "board-light.svg", "board-phone-dark.svg", "board-phone-light.svg", "board-small-dark.svg", "board-small-light.svg"])


class News(unittest.TestCase):
    STEP, = board.read("## 2. Combat\n\n- [x] One thing\n- [ ] Another\n- [ ] **Now:** A third\n")
    PAGE = ("# Combat\n\n<!-- picture: begin -->\nold\n<!-- picture: end -->\n\nHow she fights.\n\n## 26 December 2026\n\n- She ducks,\n  and gets up.\n- She kicks.\n\n"
            "## 24 December 2026\n\n- She hits.\n\n## 2006 and now\n\n- no news\n\n## Still to come\n")

    def read(self, text: str) -> news.Topic:
        return news.read(self.STEP, "combat", text)

    def test_reads_what_stands_there(self):
        topic = self.read(self.PAGE)
        self.assertEqual(topic.about, "How she fights.")
        self.assertEqual(topic.days, [("2026-12-26", ["She ducks, and gets up.", "She kicks."]), ("2026-12-24", ["She hits."])])
        self.assertEqual(news.to_come(topic).splitlines()[:2], ["- **Now:** A third", "- Another"])

    def test_says_what_is_wrong(self):
        for wrong, words in ((self.PAGE.replace("26 Dec", "20 Dec"), "newest first"), (self.PAGE.replace("24 Dec", "26 Dec"), "every day once"), (self.PAGE.replace("- She hits.", ""), "nothing stands"),
                             (self.PAGE.replace("How she fights.", ""), "sentence"), (self.PAGE.replace("She hits.", "See [this](x.md)."), "no links")):
            with self.subTest(words), self.assertRaisesRegex(ValueError, words):
                self.read(wrong)

    def test_a_new_line_finds_its_place(self):
        for day, days in (("2026-12-26", ["2026-12-26", "2026-12-24"]), ("2026-12-27", ["2026-12-27", "2026-12-26", "2026-12-24"]),
                          ("2026-12-25", ["2026-12-26", "2026-12-25", "2026-12-24"]), ("2026-12-01", ["2026-12-26", "2026-12-24", "2026-12-01"])):
            with self.subTest(day):
                topic = self.read(news.with_line(self.PAGE, "She waits.", day))
                self.assertEqual([d for d, _ in topic.days], days)
                self.assertEqual(dict(topic.days)[day][0], "She waits.")
                self.assertEqual(topic.lines, 4)

    def test_every_part_of_the_roadmap_has_its_page(self):
        found = news.all_topics()
        self.assertEqual([t.step.head for t in found], [s.head for s in board.read(board.SOURCE.read_text(encoding="utf-8")) if s.head != "Chapters"])      # it stands only in the roadmap
        for t in found:
            self.assertEqual(re.search(r"^# (.+)$", t.text, re.M)[1], t.step.head)
            self.assertIn(f"docs/new/{t.name}.md", news.cards(found))
        self.assertLessEqual(news.latest(found).count("\n- "), news.FIRST)

    def test_light_stands_where_something_is_new(self):
        found = news.all_topics()
        day = max(d for t in found for d, _ in t.days)
        house = news.house(found, True)
        self.assertEqual(house.count('<a class="window'), len(found))
        for t in found:
            window = re.search(rf'<a class="window([^"]*)" href="new/{t.name}\.html">', house)
            self.assertEqual("lit" in window[1], bool(t.days) and t.days[0][0] == day, t.name)
        self.assertIn("first download", house)
        self.assertNotIn("first download", news.house(found, False))

    def test_the_notes_of_a_release(self):
        topics, text = [self.read(self.PAGE)], "# x\n\n## Versions\n\n- **1.5.1**, 26 December 2026\n- **1.5.0**, 25 December 2026\n"
        first, second = notes.notes(text, topics, "v1.5.0"), notes.notes(text, topics, "v1.5.1")
        self.assertTrue(first.startswith("### Combat\n\n- She hits.\n"), first)
        self.assertNotIn("kicks", first)
        self.assertIn("- She ducks, and gets up.\n- She kicks.\n", second)
        self.assertNotIn("hits", second)
        self.assertIn("your own original disc", second)
        for wrong, tag, words in ((text, "v2.0.0", "doesn't name 2.0.0"), (text.replace("25 December", "25.12."), "v1.5.0", "should look like"), (text.replace("25 December", "1 December"), "v1.5.0", "Nothing in docs/new")):
            with self.subTest(words), self.assertRaisesRegex(ValueError, words):
                notes.notes(wrong, topics, tag)


class Front(unittest.TestCase):
    def topic(self, name: str, text: str) -> news.Topic:
        return news.read(News.STEP, name, text)

    def test_the_newest_day_comes_first(self):
        old = self.topic("movement", "# x\n\nWords.\n\n## 25 December 2026\n\n<!-- front: Old | run -->\n\n- One.\n- Two.\n- Three.\n")
        many = self.topic("combat", News.PAGE)
        asked = self.topic("enemies", "# x\n\nWords.\n\n## 26 December 2026\n\n<!-- front: A headline | yard -->\n\n- They wait.\n")
        plain, told = front.newest([old, many]), front.newest([old, many, asked])
        self.assertIn("**26 December 2026**\n\n## Combat\n\nShe ducks, and gets up.\n\nShe kicks.", plain)
        self.assertIn("pictures/new/combat-light.svg", plain)
        self.assertNotIn("One.", plain)
        self.assertIn("## A headline\n\nThey wait.", told)
        self.assertIn("pictures/yard-light.svg", told)
        self.assertIn("docs/new/combat.md", told)
        with self.assertRaisesRegex(ValueError, "no picture is called"):
            front.newest([self.topic("enemies", asked.text.replace("yard", "moon"))])

    def test_every_picture_leads_to_a_page(self):
        table = front.ways(board.read(board.SOURCE.read_text(encoding="utf-8")))
        self.assertEqual(table.count("<td "), 6)
        for to in re.findall(r'<a href="([^"]+)"', table):
            self.assertTrue((ROOT / to).is_file(), to)
        for name in [*(f"{n}-light.svg" for n in front.PLATES)]:
            self.assertTrue((ROOT / "pictures" / name).is_file(), name)


class Takeover(Folder):
    def test_marks(self):
        self.assertEqual(takeover.cut("a", "one\n/* public: leave out */\ntwo\n/* public: go on */\nthree\n"), ("one\nthree\n", 1))
        for wrong in ("/* public: leave out */\ntwo\n", "/* public: go on */\n", "# public: leave out\n# public: leave out\n"):
            with self.assertRaises(ValueError):
                takeover.cut("a", wrong)

    def test_ticks_are_carried_never_made(self):
        ours = "- [ ] One thing\n- [ ] **Now:** Another\n- [ ] A third\n"
        keys = "One thing\tThe first\nAnother\tThe second\n"
        text, said = takeover.carry(ours, "- [x] The first, with details\n- [ ] The second\n- [x] A third\n", keys)
        self.assertEqual(text, "- [x] One thing\n- [ ] Another\n- [ ] A third\n")
        self.assertEqual(len(said), 2)
        with self.assertRaises(ValueError):
            takeover.carry(ours, "- [x] Something else\n", keys)

    def test_lines_with_new_words_are_still_found_by_their_old_ones(self):
        text = (ROOT / "ROADMAP.md").read_text(encoding="utf-8")
        for old, new in takeover.SAID_ANEW.items():
            self.assertIn(new, text)
            for key in (old, old[:22]):
                self.assertIn(f"- [x] {new}", takeover.carry(text, "- [x] The same there\n", f"{key}\tThe same\n")[0])

    def test_one_line_that_became_two(self):
        theirs = "- [x] The treasure hunt, all of it\n- [ ] **Now:** Hide and seek, all of it\n- [ ] The hunt and hide and seek know each other\n"
        text = "- [ ] **Now:** A treasure hunt in chapter 1\n- [ ] Hide and seek upstairs\n"
        for keys in ("A treasure hunt in chapter 1, and hide and seek upstairs\tThe treasure hunt, three\n", "A treasure hunt\tHide and seek\n", "A treasure hunt in chapter 1\tThe treasure hunt\nHide and seek upstairs\tHide and seek\n"):
            with self.subTest(keys):
                self.assertEqual(takeover.carry(text, theirs, keys)[0], "- [x] A treasure hunt in chapter 1\n- [ ] **Now:** Hide and seek upstairs\n")

    def test_stops_at_a_private_word_and_changes_nothing(self):
        """The whole script, on a copy of this folder's scripts and a small game folder with one bad line."""
        for name in ("page/takeover.py", "page/private.py"):
            self.put(name, (ROOT / name).read_bytes())
        self.put("page/allowed.txt", "game src/ror15/*.cpp\n")
        self.put("ROADMAP.md", "")
        self.put("work/game/src/ror15/a.cpp", "/* it is harder now */\nint a;\n")
        self.put("work/game/src/ror15/secret.txt", "never named, so it never comes")
        self.put("work/tools/x", "")
        self.put("work/words", "# words\nrosalind\n")
        run = lambda: subprocess.run([sys.executable, str(self.root / "page/takeover.py"), "--game", str(self.root / "work/game"), "--tools", str(self.root / "work/tools"),
                                      "--words", str(self.root / "work/words")], capture_output=True, text=True)
        self.assertEqual(run().returncode, 0)
        self.assertTrue((self.root / "src/ror15/a.cpp").is_file())
        self.assertFalse((self.root / "src/ror15/secret.txt").exists())
        self.put("work/game/src/ror15/a.cpp", "/* Rosalind wanted it */\nint a;\n")
        again = run()
        self.assertEqual(again.returncode, 1)
        self.assertIn("src/ror15/a.cpp:1: a private word", again.stdout)
        self.assertIn("harder", (self.root / "src/ror15/a.cpp").read_text())


if __name__ == "__main__":
    unittest.main()
