# What these pages still need

What's new has its nine categories. Three things are planned next, in this order.

1. **A page for the app.** The part [The app, and how we test](../README.md#the-app-and-how-we-test) moves from the front page to a page of its own, `docs/app.md`, and gets a place in the site's menu.
2. **A shorter front page.** The title, the thanks to RosePan, the newest news, and six pictures that each open a page: What's new, Roadmap, Diary, The app, Questions, How to help. The comparisons with 2006 are on the pages in [docs/new](../docs/new) already; the table of buttons needs a new place.
3. **A diary with pictures.** The [list of days](../docs/diary/README.md) shows each day with its drawing and its categories.

After that: a feed for those who have no account on GitHub, a list of what is left until the first download, and a few small tasks for whoever wants to help.

## How the pages are made

| To change | Edit | Then |
|---|---|---|
| What is new | a page in [docs/new](../docs/new), or `python3 page/news.py add combat "One sentence."` | `python3 page/build.py` |
| How far it is | [ROADMAP.md](../ROADMAP.md) | `python3 page/build.py` |
| A day in the diary | a page in [docs/diary](../docs/diary) | `python3 page/build.py` |
| A drawing | [page/topics.py](../page/topics.py), [page/heads.py](../page/heads.py), [page/draw.py](../page/draw.py) | `python3 page/build.py` |
| How the site looks | [page/site.py](../page/site.py) | `python3 page/site.py show` |

Before every push: `python3 page/check.py` and `python3 -m unittest discover tests`. What stands between two marks such as `<!-- cards: begin -->` and `<!-- cards: end -->` is written by the scripts, so a change made there by hand is gone with the next build.
