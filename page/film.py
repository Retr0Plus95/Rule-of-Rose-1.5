#!/usr/bin/env python3
"""The moving pictures of the front page: python3 page/film.py FOLDER_WITH_THE_FILMS [then]

With "then": the four of 2006 beside 1.5. Without: the one at the top.

Five short pieces of our own films of the game, one after the other, without sound. It has to stay under 2 MB
(tools/check_repo.py), so the quality goes down until it does."""
import subprocess, sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "pictures/film.webp"
PIECES = [("Through the door", 0.0, 2.3), ("Out into the night", 0.3, 2.0), ("Somebody comes after her", 1.0, 2.2), ("Eight of them", 2.9, 2.2), ("Hoffman", 2.2, 2.2)]


THEN = {"then-doors": "Through the house", "then-run": "She runs for her life", "then-camera": "One walk", "then-fight": "The last moment"}


def then(films):
    for name, film in THEN.items():
        out = ROOT / f"pictures/{name}.webp"
        for quality in (55, 45, 35, 25):
            subprocess.run(["ffmpeg", "-v", "error", "-y", "-i", str(next(films.glob(film + "*.mp4"))), "-vf", "fps=10,scale=720:-2:flags=lanczos", "-c:v", "libwebp_anim",
                            "-quality", str(quality), "-compression_level", "4", "-loop", "0", "-an", str(out)], check=True)
            if out.stat().st_size < 1_000_000:
                break
        print(f"{out.relative_to(ROOT)}: quality {quality}, {out.stat().st_size // 1024} KB")


def main():
    films = Path(sys.argv[1])
    if "then" in sys.argv[2:]:
        return then(films)
    asks, parts = [], []
    for i, (name, start, long) in enumerate(PIECES):
        asks += ["-ss", str(start), "-t", str(long), "-i", str(next(films.glob(name + "*.mp4")))]
        parts.append(f"[{i}:v]fps=12,scale=720:405:flags=lanczos,eq=gamma=1.25,{'fade=in:0:2,' if i else ''}fade=out:st={long - 0.17}:d=0.17,setsar=1[p{i}]")
    graph = ";".join(parts) + ";" + "".join(f"[p{i}]" for i in range(len(PIECES))) + f"concat=n={len(PIECES)}[v]"
    for quality in (60, 50, 42, 35, 28, 20):
        subprocess.run(["ffmpeg", "-v", "error", "-y", *asks, "-filter_complex", graph, "-map", "[v]", "-c:v", "libwebp_anim", "-quality", str(quality),
                        "-compression_level", "4", "-loop", "0", "-an", str(OUT)], check=True)
        if OUT.stat().st_size < 1_950_000:
            break
    print(f"{OUT.relative_to(ROOT)}: quality {quality}, {OUT.stat().st_size // 1024} KB")


if __name__ == "__main__":
    main()
