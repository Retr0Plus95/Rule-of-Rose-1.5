# Helping with 1.5

<picture>
  <source media="(max-width: 600px) and (prefers-color-scheme: dark)" srcset="pictures/helpers-phone-dark.svg">
  <source media="(max-width: 600px)" srcset="pictures/helpers-phone-light.svg">
  <source media="(prefers-color-scheme: dark)" srcset="pictures/helpers-dark.svg">
  <img alt="Children come up a hill to a girl with a lantern and her dog. One brings a big pencil, one a book, one a magnifying glass. Behind them stands a house with light in its windows." src="pictures/helpers-light.svg" width="830">
</picture>

You don't have to be an expert, and you don't have to write code. Telling us what felt wrong is already a real help.

## What you can and can't do here yet

- You can read all of our own code in [src/ror15](src/ror15), and our tools in [tools](tools). The [guide to the code](docs/code.md) says what lies where.
- **You can't build the game from this repository yet.** 1.5 also changes some of RosePan's own files, and that code is wagrenier's, so it isn't here. Three small tables taken from the game's data are missing as well.
- The download comes on 2 January 2027, at midnight in Sweden. It will stand on the [front page](README.md).

## If something feels wrong

Open an issue with **Something felt wrong**. Say where in the game it was, what you did, and what you expected instead. One thing in each issue is best.

Please don't attach files of the game, pictures of its art or its music. A drawing or your own words are fine.

## If you have an idea

Open an issue with **An idea**. Three questions decide about every change:

1. Does it make the game fairer or clearer, without making Jennifer powerful?
2. Does it fit the mood: quiet, cruel, sad, 1930?
3. Can it be switched off?

What we are aiming for is in [design/vision.md](design/vision.md), and what comes next is in the [roadmap](ROADMAP.md).

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="pictures/divider-dark.svg">
  <img alt="" src="pictures/divider-light.svg" width="830">
</picture>

## If you write code

- Keep to one topic in each pull request, and say what is different before and after.
- Run the checks first. They need only Python:

  ```
  python3 page/check.py
  python3 -m unittest discover tests
  ```

- Comments give the reason, in plain words. The code already says what it does.
- `ROADMAP.md`, `docs/new` and `docs/diary` are the only sources. The pictures, the list in `CHANGELOG.md` and the site are made from them by `python3 page/build.py`, so please don't edit those by hand.
- Something a player notices gets a line in `docs/new`, on the page of what it is about: `python3 page/news.py add combat "What is new, in one sentence."`
- `src/ror15`, `tools`, `tests/play`, `tests/album`, `art` and `mods` are brought over from the folder we work in. A change you make there is carried back by hand, so it can take a little.
- Does it help RosePan itself? Then it belongs to [RosePan](https://github.com/wagrenier/RosePan), so that everybody has it.

## Never

- Files of the game, or anything made from them: discs, programs, textures, models, sound, films, texts, decompiled code. [LEGAL.md](LEGAL.md) has the whole list.
- Links to places where these can be downloaded.

## The licence of what you give

What you contribute is under the [GPL-3.0](LICENSE), like the rest of our own code, and it must be yours to give.

Be kind: [CODE_OF_CONDUCT.md](CODE_OF_CONDUCT.md).
