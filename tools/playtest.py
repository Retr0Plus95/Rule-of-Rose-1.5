#!/usr/bin/env python3
"""Start the native game, or test it without a window. tools/ror.py uses this; to play, use that.

Needs a built RosePan and the files from your own disc (US, SLUS-21448), copied to a folder.
The first time, say where both are; they are remembered.

Usage:
    python tools/playtest.py --rosepan ~/RosePan --data ~/rule-of-rose-disc
    python tools/playtest.py --chapter 1 --room 168 --on-top      # a small silent window in the corner
    python tools/playtest.py --chapter 1 --room 168 --hidden 40   # no window: 40 seconds, then a report

In the window: WASD walks, Space is Cross, Esc is Start, F1 opens the settings, F2 is RosePan's own event test, and
F3 the station with everything for the mod.
Settings and saves are kept apart from your normal game, in ~/.local/share/rule-of-rose-1.5/playtest.
"""

from __future__ import annotations

import argparse
import json
import os
import re
import shutil
import signal
import subprocess
import sys
import tempfile
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import crash

HOME = Path(os.environ.get("XDG_DATA_HOME") or Path.home() / ".local/share") / "rule-of-rose-1.5/playtest"
PATHS = HOME / "paths.json"
TESTING = HOME / "testing"          # the process number and the name of a test: tools/tester.py makes way for it
QUEUE = HOME / "queue"              # tools/turns.py: who runs a heavy test right now, over all folders
WATCH = HOME / "watch-tests"        # this file there: tools/testwindow.py shows the tests. ROR's Test menu makes and removes it
MAP = HOME.parent / "map"           # the rooms seen from above, written down by every game that loads one
FEED = Path(f"/dev/shm/ror15-feed-{os.getuid()}") if hasattr(os, "getuid") else HOME / "feed"      # the pictures of hidden games


def feed_of(game: str) -> Path:
    """The pictures of one of tools/game.py's games."""
    return FEED.with_name(f"{FEED.name}-{game}")


PLACE = HOME / "test-place.txt"     # where the test window was last: x y on the whole desktop, and "max" if it filled the screen

# KDE only. A window is always whole on one screen: where it was last, or else in the corner of the screen nobody works on.
# A window for tests also stays behind the other apps, until you click it.
KWIN_SCRIPT = """
const pid = %(pid)d, before = %(before)s, onTop = %(on_top)s;      // before: x, y, max
let used = workspace.activeWindow;          // the app somebody works in: it keeps the keyboard when the test window opens
function within(s, p) {
    const g = s.geometry;
    return p.x >= g.x && p.x < g.x + g.width && p.y >= g.y && p.y < g.y + g.height;
}
function place(w) {
    if (!w || w.pid !== pid) return;
    const other = workspace.screens.filter(s => s !== workspace.activeScreen);
    const known = before && workspace.screens.find(s => within(s, before));
    const screen = known || (other.length ? other[0] : workspace.activeScreen);
    const area = workspace.clientArea(KWin.PlacementArea, screen, workspace.currentDesktop);
    const g = w.frameGeometry, bar = Math.max(0, g.height - w.clientGeometry.height);
    const smaller = Math.min(1, area.width / g.width, (area.height - bar) / (g.height - bar));
    const width = Math.round(g.width * smaller), height = Math.round((g.height - bar) * smaller) + bar;
    const right = area.x + area.width - width, low = area.y + area.height - height;
    w.frameGeometry = { x: known ? Math.max(area.x, Math.min(before.x, right)) : Math.max(area.x, right - 16),
                        y: known ? Math.max(area.y, Math.min(before.y, low)) : Math.max(area.y, low - 16), width: width, height: height };
    if (known && before.max) w.setMaximize(true, true);
    if (onTop) {
        w.keepAbove = true;
        return;
    }
    if (w.active && used && workspace.windowList().includes(used)) workspace.activeWindow = used;
    w.keepBelow = !w.active;
    w.activeChanged.connect(() => { w.keepBelow = !w.active; });
}
workspace.windowList().forEach(place);
workspace.windowAdded.connect(place);
workspace.windowActivated.connect(w => { if (w && w.pid !== pid) used = w; });
"""


def built(program: Path, patience: float = 60) -> bool:
    """Is the game there to be started? While it is being built, its file is gone for a moment, then there but not finished."""
    end = time.monotonic() + patience
    while not (program.is_file() and os.access(program, os.X_OK)):
        if time.monotonic() > end or not (program.is_file() or (program.parent.parent / ".ninja_log").is_file()):
            return False
        time.sleep(0.2)
    return True


def suffix() -> str:
    """What this folder's name has more than the main one: "-NAME" in Rule-of-Rose-1.5-NAME."""
    name = Path(__file__).resolve().parent.parent.name
    return name.removeprefix("Rule-of-Rose-1.5") if name.startswith("Rule-of-Rose-1.5") else ""


def main_folder() -> Path:
    return Path(json.loads(PATHS.read_text(encoding="utf-8"))["rosepan"])


def game_folder() -> Path:
    """The game's code this folder works on: Rule-of-Rose-1.5-NAME has RosePan-NAME beside it. Never quietly another one's build."""
    main = main_folder()
    own = main.with_name("RosePan" + suffix())
    return own if own.is_dir() else main


def folders() -> list[Path]:
    """This folder and the game's code. Only this one where nobody has said yet where RosePan is, as on GitHub."""
    return [Path(__file__).resolve().parent.parent, *([game_folder()] if PATHS.is_file() else [])]


def find_paths(args: argparse.Namespace) -> tuple[Path, Path]:
    """The game program and the disc folder, from the command line or from last time."""
    known = json.loads(PATHS.read_text(encoding="utf-8")) if PATHS.is_file() else {}
    rosepan = args.rosepan or (known.get("rosepan") and str(game_folder()))
    data = args.data or known.get("data")
    if not rosepan or not data:
        sys.exit("First time: say where RosePan and your disc's files are, with --rosepan FOLDER --data FOLDER")
    folder, disc = Path(rosepan).expanduser().resolve(), Path(data).expanduser().resolve()
    program = folder / "build/RosePan" / os.environ.get("ROR15_PROGRAM", "RosePan")         # tools/touch.py has one of its own
    if not built(program):
        sys.exit(f"RosePan isn't built yet: {program} is missing or not finished")
    if not (disc / "DATA/CMNTEX").is_dir():
        sys.exit(f"The disc's files aren't there (no DATA/CMNTEX in {disc}). Is the drive they are on open?")
    quick = HOME.parent / "disc"                # a copy on the quicker disk, when there is one: delete it at any time (the copy, not the original)
    if not args.data and (quick / "complete").is_file() and (quick / "DATA/CMNTEX").is_dir():
        return program, quick
    # only the first time, or when asked to: a test of another build must not change what ROR and the tester start
    fresh = {"rosepan": str(folder), "data": str(disc)}
    remember(fresh if getattr(args, "remember", False) else {**fresh, **{k: v for k, v in known.items() if k in fresh and v}}, known)
    return program, disc


def remember(paths: dict[str, str], known: dict[str, str]) -> None:
    """Only when they changed, and in one go: ROR, the tester and tests read them at the same time."""
    if paths == known:
        return
    HOME.mkdir(parents=True, exist_ok=True)
    fresh = PATHS.with_suffix(f".{os.getpid()}")
    fresh.write_text(json.dumps(paths, indent=2) + "\n", encoding="utf-8")
    fresh.replace(PATHS)


def kwin(path: str, method: str, *values: str) -> str:
    """Call KDE's window manager; an empty answer when this isn't KDE."""
    if not shutil.which("gdbus"):
        return ""
    call = ["gdbus", "call", "--session", "--dest", "org.kde.KWin", "--object-path", path, "--method", method, *values]
    done = subprocess.run(call, capture_output=True, text=True, timeout=10, check=False)
    return done.stdout.strip() if done.returncode == 0 else ""


def last_place() -> dict[str, int | bool] | None:
    try:
        x, y, *more = PLACE.read_text(encoding="utf-8").split()
        return {"x": int(x), "y": int(y), "max": more == ["max"]}
    except (OSError, ValueError):
        return None


def put_in_place(pid: int, on_top: bool) -> str:
    """Load the placing script for this one program. Returns its name, to unload it later."""
    name = f"ror15-playtest-{pid}"
    script = HOME / "window-place.js"
    script.write_text(KWIN_SCRIPT % {"pid": pid, "before": "null" if on_top else json.dumps(last_place()), "on_top": json.dumps(on_top)},
                      encoding="utf-8")
    if not re.search(r"\d", kwin("/Scripting", "org.kde.kwin.Scripting.loadScript", str(script), name)):
        return ""
    # Not by its number: KWin gives the same number again when an older script was unloaded, and then runs the wrong one.
    kwin("/Scripting", "org.kde.kwin.Scripting.start")
    return name


def remember_place(pid: int, title: str) -> None:
    """Write down where the test window is, for the next one."""
    for window in re.findall(r"\{[0-9a-f-]{36}\}", kwin("/WindowsRunner", "org.kde.krunner1.Match", title)):
        told = kwin("/KWin", "org.kde.KWin.getWindowInfo", window)
        x, y, own = (re.search(rf"'{word}': <(?:\w+ )?(-?\d+)", told) for word in ("x", "y", "pid"))
        if x and y and own and int(own[1]) == pid and "'minimized': <true>" not in told:
            full = all(re.search(rf"'maximize{way}': <[1-9]", told) for way in ("Horizontal", "Vertical"))
            PLACE.write_text(f"{x[1]} {y[1]}{' max' if full else ''}\n", encoding="utf-8")


def report(log: Path, shots: Path) -> int:
    """Say in a few lines how a hidden run went. 0 = the game was running and drawing."""
    text = log.read_text(encoding="utf-8", errors="replace") if log.is_file() else ""
    places = re.findall(r"evt: frame (\d+) W(\d+) room (\d+)", text)
    problems = sorted({line.split("] ", 3)[-1] for line in text.splitlines() if "] [E] " in line})
    pictures = sorted(shots.glob("shot_*.png"))
    if places:
        frame, chapter, room = places[-1]
        print(f"Reached chapter {int(chapter)}, room {room} (frame {frame})")
    print(f"Pictures: {len(pictures)} in {shots}")
    print(f"Log: {log}")
    for line in problems[:10]:
        print(f"  error: {line[:160]}")
    if why := crash.explain(text):
        print(why)
        return 1
    return 0 if pictures else 1


def yard_things() -> None:
    """The models of our own backyard (tools/yard.py), when a picture they are made of is newer. Without them the game only shows less."""
    try:
        import yard
        yard.fresh()
    except (ImportError, OSError, ValueError) as why:
        print(f"The things of the backyard aren't made: {why}", file=sys.stderr)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--rosepan", metavar="FOLDER", help="where RosePan's source and build are")
    parser.add_argument("--remember", action="store_true", help="from now on always start this --rosepan and --data")
    parser.add_argument("--data", metavar="FOLDER", help="the files copied from your own disc")
    parser.add_argument("--chapter", type=int, help="start in this chapter (1-13)")
    parser.add_argument("--room", type=int, help="start in this room (needs --chapter)")
    parser.add_argument("--continue", dest="go_on", action="store_true", help="go on from the newest autosave")
    parser.add_argument("--size", metavar="WxH", help="window size (default 1060x720, then as you left it)")
    parser.add_argument("--name", default="a test", help="what is tested, for the test window")
    parser.add_argument("--on-top", action="store_true", help="KDE: keep the window on top, in a corner of the other screen")
    parser.add_argument("--sound", action="store_true", help="play the sound (silent by default)")
    parser.add_argument("--pad", metavar="SCRIPT", help="button presses played for you, such as 900:CROSS,1200:UP*60")
    parser.add_argument("--hidden", type=int, metavar="SECONDS",
                        help="a test: run this long without a window of its own, then report. The test window shows it")
    args = parser.parse_args()
    if args.room is not None and args.chapter is None:
        parser.error("--room needs --chapter")
    size = re.fullmatch(r"(\d{3,4})x(\d{3,4})", args.size or ("640x480" if args.hidden else "1060x720"))
    if not size:
        parser.error("--size looks like 640x480")
    program, disc = find_paths(args)

    # A hidden run gets a fresh folder, so it never touches the window's settings and saves.
    home = Path(tempfile.mkdtemp(prefix="ror15-playtest-")) if args.hidden else HOME
    settings = home / "Mikompilation/RosePan/rosepan.ini"
    settings.parent.mkdir(parents=True, exist_ok=True)
    if args.hidden:
        import gently                       # it needs this file too
        (home / gently.MARK).touch()
        gently.tidy()
    if not settings.exists():
        more = os.environ.get("ROR15_PICTURE")          # a file with more settings for this one game: to compare two kinds of picture
        settings.write_text(f"[window]\nmode = windowed\nwidth = {size[1]}\nheight = {size[2]}\n" + (Path(more).read_text(encoding="utf-8") if more else ""), encoding="utf-8")
    elif args.size:
        text = settings.read_text(encoding="utf-8")
        for name, value in (("width", size[1]), ("height", size[2])):
            text = re.sub(rf"(?m)^{name} = \d+$", f"{name} = {value}", text, count=1)
        settings.write_text(text, encoding="utf-8")

    disc = Path(os.environ.get("ROR15_DISC") or disc)       # an image (.iso) instead of the folder, to test that
    env = {**os.environ, "XDG_DATA_HOME": str(home), "ROSEPAN_DATA_DIR": str(disc), "ROSEPAN_SKIP_INTRO": "1"}
    if not args.sound or args.hidden:
        env["SDL_AUDIODRIVER"] = "dummy"
    if args.chapter is not None:
        env["ROSEPAN_EVENT_TEST"] = f"{args.chapter}" + (f":{args.room}" if args.room is not None else "")
    if args.go_on:
        env["ROR15_CONTINUE"] = "1"
    root = Path(__file__).resolve().parent.parent
    env.setdefault("ROR15_FEEL", str(root / "mods/ror15/feel.txt"))
    env.setdefault("ROR15_MAP", str(MAP))
    env.setdefault("ROR15_PROJECT", str(root))              # the station (F3) finds the rooms, the roadmap and the tools here
    env.setdefault("ROR15_THINGS", str(HOME.parent / "things"))     # what tools/things.py makes from the disc for the Build tab
    env.setdefault("ROR15_ROOMS", str(home / "rooms" if args.hidden else root / "mods/ror15/rooms"))      # a test begins with the rooms of 2006
    yard_things()
    env["ROR15_OUTSIDE"] = json.dumps(dict(os.environ))     # what programs it starts get back: this one's own settings
    if not args.hidden:
        env.setdefault("ROR15_STATION", "1")
        env.setdefault("ROR15_LAUNCHER", "1")            # one program: the start page first, the Workshop behind F3
        env.setdefault("ROR15_SCARE", str(HOME / "scare"))       # viewers of the stream may scare her, when that is switched on (tools/onair.py)
        env.setdefault("ROR15_FEED", str(feed_of("mine")))      # the stream page's channel 6, while it is switched on; else nothing is copied
        env["ROR15_LAST"] = str(HOME / "last-room.txt")     # where you are, for the next time
        env["SDL_APP_ID"] = "ror"                           # the taskbar shows ROR's icon
    if args.pad is not None:
        env["ROSEPAN_AUTOPAD"] = args.pad
    log, shots = home / "game.log", home / "shots"
    asked = []                          # to end, before the game was there

    def end(*_):
        asked.append(True)
        if game is not None:
            raise KeyboardInterrupt

    # also when it was started in the background, where Ctrl+C is ignored, or is asked to end in another way: its game must
    # never stay behind. A forgotten one drew into the test window too, which then jumped between two rooms. It listens
    # before anybody can know that it is there: who asked too early wasn't heard, and then ended it without its game.
    game = None
    signal.signal(signal.SIGINT, end)
    signal.signal(signal.SIGTERM, end)

    if args.hidden:
        if "ROR15_TESTER" not in env and "ROR15_ASK" not in env:       # tools/game.py says itself when it is at work
            HOME.mkdir(parents=True, exist_ok=True)
            TESTING.write_text(f"{os.getpid()}\n{args.name}\n", encoding="utf-8")
            if (HOME / "tester.lock").exists():
                time.sleep(4)               # its game closes first
        print(f"Folder: {home}", flush=True)
        shots.mkdir()
        env.setdefault("ROSEPAN_SHOT_EVERY", "150")
        env.setdefault("ROR15_FEED", str(FEED))         # the test window shows it
        env.update(ROSEPAN_SHOT_DIR=str(shots), ROSEPAN_EVENT_TEST_LOG="1", SDL_VIDEODRIVER="wayland")
    if args.hidden:
        env["KDESYCOCA"] = str(home / "ksycoca")        # KDE's list of programs, 0.6 MB for each test: 12,500 of them had stayed in ~/.cache
        env.pop("DISPLAY", None)
        env.pop("WAYLAND_DISPLAY", None)
        # it gives way to whatever the player does at the same time: kwin would take a realtime place on the processor, before the
        # game somebody plays. Without new privileges it can't.
        command = ["setpriv", "--no-new-privs", "nice", "-n", "10", "dbus-run-session", "--", "kwin_wayland", "--virtual", "--width", str(max(1280, int(size[1]))), "--height", str(max(960, int(size[2]) + 40)),
                   "--socket", f"ror15-{os.getpid()}", "--no-lockscreen", "--no-global-shortcuts",
                   "--exit-with-session", str(program)]
    else:
        command = [str(program)]

    with log.open("w", encoding="utf-8") as out:
        game = subprocess.Popen(command, env=env, stdout=out, stderr=subprocess.STDOUT, start_new_session=True)
        script = ""
        try:                                            # from the first moment on: whoever is asked to end here closes the game too
            if args.hidden:
                import gently                           # here, because it needs this file
                gently.behind(game.pid)
            script = put_in_place(game.pid, True) if args.on_top and not args.hidden else ""
            code = 0 if asked else gently.wait_for(game, args.hidden, env.get("ROR15_ASK", "")) if args.hidden else game.wait()
        except (subprocess.TimeoutExpired, KeyboardInterrupt):
            code = 0
        finally:
            signal.signal(signal.SIGINT, signal.SIG_IGN)            # asked twice: it still closes its game first
            signal.signal(signal.SIGTERM, signal.SIG_IGN)
            try:
                os.killpg(game.pid, signal.SIGTERM)
                time.sleep(1)
                os.killpg(game.pid, signal.SIGKILL)
            except ProcessLookupError:
                pass
            if script:
                kwin("/Scripting", "org.kde.kwin.Scripting.unloadScript", script)
    if args.hidden:
        return report(log, shots)
    if code:
        print(f"The game stopped with an error ({code}). Log: {log}")
    return 1 if code else 0


if __name__ == "__main__":
    sys.exit(main())
