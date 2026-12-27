# What these pages still need

What's new has ten categories. On the site it is a house, and light stands in the windows where something is new (`house()` in [page/news.py](../page/news.py)); on GitHub, where no styles are allowed, it is a table of pictures with the newest one wide above the others. Chapters stands only in the roadmap, the app has [a page of its own](../docs/app.md), the front page is short, and the [diary's list](../docs/diary/README.md) shows each day with its drawing.

What is new also comes as a feed, made by [page/site.py](../page/site.py). What could come next: a list of what is left until the first download, and a few small tasks for whoever wants to help.

## How the pages are made

| To change | Edit | Then |
|---|---|---|
| What is new | a page in [docs/new](../docs/new), or `python3 page/news.py add combat "One sentence."` | `python3 page/build.py` |
| How far it is | [ROADMAP.md](../ROADMAP.md) | `python3 page/build.py` |
| A day in the diary | a page in [docs/diary](../docs/diary) | `python3 page/build.py` |
| The puzzles and their answers | [docs/new/puzzles.md](../docs/new/puzzles.md). An answer always stands in a folded part, its pictures too | `python3 page/build.py` |
| A drawing | [page/topics.py](../page/topics.py), [page/heads.py](../page/heads.py), [page/draw.py](../page/draw.py) | `python3 page/build.py` |
| The newest news on the front page | the newest day in [docs/new](../docs/new). A line under that day gives it a headline and a picture, as [page/front.py](../page/front.py) says | `python3 page/build.py` |
| How the site looks | [page/site.py](../page/site.py) | `python3 page/site.py show` |

Before every push: `python3 page/check.py` and `python3 -m unittest discover tests`. What stands between two marks such as `<!-- cards: begin -->` and `<!-- cards: end -->` is written by the scripts, so a change made there by hand is gone with the next build.
