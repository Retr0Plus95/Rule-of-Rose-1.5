# A guide to the code

<picture>
  <source media="(max-width: 600px) and (prefers-color-scheme: dark)" srcset="../pictures/code-phone-dark.svg">
  <source media="(max-width: 600px)" srcset="../pictures/code-phone-light.svg">
  <source media="(prefers-color-scheme: dark)" srcset="../pictures/code-dark.svg">
  <img alt="A girl with a lantern stands before shelves full of books, her dog behind her. The boards say Combat, Movement, Enemies, Doors, Models and Tools." src="../pictures/code-light.svg" width="830">
</picture>

What lies where, for whoever wants to read along. It names the files to begin with, not every one. Most files say in their first lines what they are for and how it was in 2006.

**You can read our code here, but you can't build the game from it yet.** Our changes inside RosePan's own files are missing, because that code is wagrenier's. How the two come together is still open; [CONTRIBUTING.md](../CONTRIBUTING.md) says more.

| Folder | What is in it |
|---|---|
| [src/ror15](../src/ror15) | Our own code for the game: how she moves and fights, doors, saving, and the windows we build it with |
| [tools](../tools), [tests](../tests) | What builds, plays and checks the game by itself |
| [design](../design) | How 1.5 should feel, and how it was made |
| [page](../page), [pictures](../pictures) | What draws this page |

## Where to begin

1.5 lies beside RosePan's code, in one folder: [src/ror15](../src/ror15). These show how it is made:

| File | What it does |
|---|---|
| [feel.def](../src/ror15/feel.def) | Every number and switch of 1.5, one line each |
| [controls.def](../src/ror15/controls.def) | Every button and what it does |
| [ror15.h](../src/ror15/ror15.h), [ror15.cpp](../src/ror15/ror15.cpp) | Where RosePan's game calls ours, and the dodge |
| [ask.cpp](../src/ror15/ask.cpp) | The running game takes orders and answers questions. The tests of the game go through it |

Files that end in `.def` are tables: one thing on each line, and its numbers. Whoever wants another feel changes a number there.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../pictures/divider-dark.svg">
  <img alt="" src="../pictures/divider-light.svg" width="830">
</picture>

The rest is sorted like the [roadmap](../ROADMAP.md) and [What's new](../CHANGELOG.md).

## Chapters

| File | What it does |
|---|---|
| [scenes.cpp](../src/ror15/scenes.cpp) | Scenes that wait, and scenes that are skipped |
| [story.py](../tools/story.py) | The way of the story, read from the scripts on your own disc |

## Combat

| File | What it does |
|---|---|
| [blows.cpp](../src/ror15/blows.cpp), [swing.cpp](../src/ror15/swing.cpp) | What each blow grows out of, and how it answers the buttons |
| [hits.cpp](../src/ror15/hits.cpp) | A blow counts when it touches, as the picture shows it |
| [heavy.cpp](../src/ror15/heavy.cpp), [impact.cpp](../src/ror15/impact.cpp) | The weight of a blow, and what a hit feels like |
| [block.cpp](../src/ror15/block.cpp), [balance.cpp](../src/ror15/balance.cpp) | Blocking, and the hidden balance of everybody |
| [reacts.cpp](../src/ror15/reacts.cpp) | How somebody takes a blow of hers |
| [lockon.cpp](../src/ror15/lockon.cpp) | Locking on to an enemy |
| [hands.cpp](../src/ror15/hands.cpp), [brawl.cpp](../src/ror15/brawl.cpp), [fists.cpp](../src/ror15/fists.cpp) | Her bare hands, and the rows her blows go together in |
| [boss.cpp](../src/ror15/boss.cpp) | The first boss |

## Movement

| File | What it does |
|---|---|
| [moves.cpp](../src/ror15/moves.cpp), [acts.cpp](../src/ror15/acts.cpp) | How she moves, and the moves of her own |
| [soft.cpp](../src/ror15/soft.cpp), [chain.def](../src/ror15/chain.def) | One move flows into the next, and what may follow what |
| [about.cpp](../src/ror15/about.cpp) | Turning round with the weapon up |
| [classic.cpp](../src/ror15/classic.cpp) | The cameras of 2006, only calmer |
| [eyes.cpp](../src/ror15/eyes.cpp), [look.cpp](../src/ror15/look.cpp) | Through her own eyes, and the mouse |

## Enemies

| File | What it does |
|---|---|
| [fair.cpp](../src/ror15/fair.cpp), [crowd.def](../src/ror15/crowd.def) | They take turns |
| [stealth.cpp](../src/ror15/stealth.cpp), [signs.cpp](../src/ror15/signs.cpp) | They have to notice her first, and what they think is drawn over their heads |
| [after.cpp](../src/ror15/after.cpp), [roams.cpp](../src/ror15/roams.cpp) | They come after her through a door, or walk about between rooms |
| [dead.cpp](../src/ror15/dead.cpp) | Killed ones stay dead |

## Doors and rooms

| File | What it does |
|---|---|
| [doorway.cpp](../src/ror15/doorway.cpp) | She walks through a door without a black picture |
| [beyond.cpp](../src/ror15/beyond.cpp), [nextroom.cpp](../src/ror15/nextroom.cpp) | The room behind an open door, in its own light |
| [ahead.cpp](../src/ror15/ahead.cpp) | The rooms next door are made ready while she walks about |
| [outdoors.cpp](../src/ror15/outdoors.cpp) | The three yards of chapter 1 are one place |
| [build.cpp](../src/ror15/build.cpp), [furnish.cpp](../src/ror15/furnish.cpp), [reach.cpp](../src/ror15/reach.cpp) | Building in a room, and whether she can still get everywhere afterwards |

### Puzzles, and the child upstairs

| File | What it does |
|---|---|
| [yard.cpp](../src/ror15/yard.cpp), [places.txt](../mods/ror15/yard/places.txt) | The backyard, the washhouse and the shut wing: what stands where, and what it does |
| [hunt.cpp](../src/ror15/hunt.cpp), [papers.cpp](../src/ror15/papers.cpp), [lost.cpp](../src/ror15/lost.cpp) | The treasure hunt: what calls her, the poster and its map, and what the children have lost |
| [seize.cpp](../src/ror15/seize.cpp) | Something takes her hand |
| [hide.cpp](../src/ror15/hide.cpp), [hide.txt](../mods/ror15/hide.txt) | Hide and seek upstairs: the child's way, its eyes and its ears |
| [tricks.cpp](../src/ror15/tricks.cpp), [begs.cpp](../src/ror15/begs.cpp), [soothes.cpp](../src/ror15/soothes.cpp), [lastly.cpp](../src/ror15/lastly.cpp) | How they cheat, the hand that asks for a sweet, the girl who cries, and the end, when he hides |
| [sick.cpp](../src/ror15/sick.cpp) | The five bottles in the Sickroom |
| [sewing.cpp](../src/ror15/sewing.cpp), [dress.cpp](../src/ror15/dress.cpp) | The Sewing Room, and the dress she wears |
| [child.cpp](../src/ror15/child.cpp), [ajar.cpp](../src/ror15/ajar.cpp) | A child that walks by itself, and the door it looks out of |
| [dens.cpp](../src/ror15/dens.cpp), [kept.cpp](../src/ror15/kept.cpp) | Where she can hide, and how she gets out when she was caught |
| [yardart.py](../tools/yardart.py), [yard.py](../tools/yard.py) | Draw the papers and the things of the yard, and make models of them |

### Saving and dying

| File | What it does |
|---|---|
| [saves.cpp](../src/ror15/saves.cpp), [cost.cpp](../src/ror15/cost.cpp) | The game saves by itself, and what dying costs |
| [where.cpp](../src/ror15/where.cpp) | “Where was I?”: a page in her handwriting after loading |

## Models, light and sound

| File | What it does |
|---|---|
| [models.cpp](../src/ror15/models.cpp), [models.py](../tools/models.py) | Our own models in the place of the game's, made in Blender |
| [fingers.cpp](../src/ror15/fingers.cpp), [art/hands/make_hands.py](../art/hands/make_hands.py) | Her new hands |
| [crosslight.cpp](../src/ror15/crosslight.cpp) | From the light of one room into the light of the next |
| [ears.cpp](../src/ror15/ears.cpp), [cuts.cpp](../src/ror15/cuts.cpp) | Where a sound comes from |

## Bag, map and menus

| File | What it does |
|---|---|
| [left.cpp](../src/ror15/left.cpp) | A full bag: she swaps one thing for another |
| [notice.cpp](../src/ror15/notice.cpp) | No sign lies over the picture: things flicker, and she turns her head to what she can use |

## Tools

### ROR, the window we build it with

Its pages lie in [src/ror15/ui](../src/ror15/ui). Not all of ROR is here.

| File | What it does |
|---|---|
| [ui/crayon.h](../src/ror15/ui/crayon.h), [ui/slate.h](../src/ror15/ui/slate.h) | How it is drawn: crayon and slate |
| [ui/page_build.cpp](../src/ror15/ui/page_build.cpp), [ui/page_models.cpp](../src/ror15/ui/page_models.cpp) | The Build tab and the Workshop |
| [ui/page_debug.cpp](../src/ror15/ui/page_debug.cpp) | A fight at the press of a button, and why it went as it did |
| [ui/page_speed.cpp](../src/ror15/ui/page_speed.cpp), [watch.cpp](../src/ror15/watch.cpp) | How smoothly it runs |

### Scripts

All in Python; a few need Pillow for pictures. Most need the built game or your own disc, so for now they are there to read.

| Tool | What it does |
|---|---|
| [game.py](../tools/game.py), [playtest.py](../tools/playtest.py) | Open the game without a window, and run the tests in it |
| [moves.py](../tools/moves.py), [joints.py](../tools/joints.py), [hits.py](../tools/hits.py) | Her moves and her blows, in numbers |
| [doorway.py](../tools/doorway.py), [camera.py](../tools/camera.py) | Does anything jump at a door, and how calm is the camera |
| [hard.py](../tools/hard.py) | How hard a boss is, for somebody who makes mistakes |
| [touch.py](../tools/touch.py) | Which tests a change touches, so that only those have to run |
| [speed.py](../tools/speed.py), [crash.py](../tools/crash.py) | Where it is slow, and where it crashed |
| [looks.py](../tools/looks.py), [film.py](../tools/film.py), [sheet.py](../tools/sheet.py) | Pictures and films of a move, to look at |

### Tests

A test is a small text file that says what to do in the running game and what should come of it. This is how [dive.txt](../tests/play/dive.txt) begins:

```
# The dive goes far and costs two petals. She lies there for a moment, then she runs on.
room 1 168
set view = behind
her at -700 1500 facing 1600 1500
wait 0.5
hold L3+LSUP
wait 0.6
mark
press L3+LSUP+TRIANGLE 1
until her.move has dmgb_wait within 1
expect her.moved > 180
expect her.moved < 420
```

- [tests/play](../tests/play): the tests of the game
- [tests/album](../tests/album): the same idea, but these make pictures for a person to look at
- [tests/test_page.py](../tests/test_page.py): the tests of this page. They need neither the game nor a disc

## RosePan and the release

[page](../page) draws the pictures, the roadmap and the site from the text files, and checks that nothing is here that shouldn't be. `python3 page/check.py` runs all checks.
