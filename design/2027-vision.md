# 2027 vision: a fresh game for new players

Status: **draft**. This document sets priorities. The detailed rules live in the other design docs.

> Players already love *Rule of Rose* for its story, music and atmosphere. What keeps new players away is the combat, not knowing where to go next, and how hard the game is to get. 1.5 fixes the first two and leaves everything that makes the game what it is.

Who it's for: people who came to horror through games like the Silent Hill 2 remake, Signalis or Fear & Hunger, through cryptic-lore videos, or through the current love of the PS2 look. Most of them have never played a fixed-camera game from 2006.

## 1. Combat: losing should feel fair

Jennifer stays a frightened 19-year-old. The problem isn't that she's weak, it's that the game takes control away from the player. Details in [combat.md](combat.md) and [aiming.md](aiming.md).

| Change | Why |
|---|---|
| **No stunlocks:** brief invulnerability after a hit, and a cap on hit-stun | Getting stuck in a hit loop by a group of imps is the main reason people quit |
| **Attack tokens:** only one or two enemies attack at once, the others circle and wait | The swarm stays scary without being unfair. Most modern action games work this way |
| **Swings connect:** turn toward the nearest enemy when the swing starts, slightly bigger hitboxes, cancel a swing into a dodge | Missing an enemy that is right in front of you feels like the controls' fault |
| **Hit feedback:** a tiny freeze on impact, sound, flash, optional rumble | You always know whether you hit or got hit |
| **Running away works:** short sprint, quick turn | Escaping is a real choice, and it suits Jennifer better than fighting |

## 2. Brown is the selling point

The bond between Jennifer and Brown is the heart of the game. In 1.5 it shows up in play. Details in [brown.md](brown.md).

| Change | Why |
|---|---|
| **Pet Brown** | Small, and exactly the kind of moment people share. It strengthens the bond the story is built on |
| **Brown helps in fights:** bite and hold, guard Jennifer, bark to interrupt an attack | Brown becomes a partner, not only an item finder |
| **Brown growls before an enemy comes on screen** | Fixed cameras hide enemies. A warning fixes that and adds tension |
| **Brown as the hint system:** an optional "find what we need" command leads you toward your next goal | Players no longer need a walkthrough, and the hint lives in the world, not in a menu |

## 3. Movement and camera

- Movement follows the stick in every direction, relative to the camera, and keeps going the same way when the camera cuts. Details in [movement.md](movement.md).
- **The fixed cameras stay.** Each shot is framed like a picture in a storybook. An over-the-shoulder camera would make a different game.

## 4. Quality of life

This is where most players from 2027 would give up on the original.

- **Autosave** on room and chapter changes
- **A map** that marks visited rooms and locked doors
- **An objective journal** in the picture-book style, so you can pick the game up after a week away. It records what you've found and been told; it never explains the story
- **Shorter transitions** for doors you've already opened, faster loading, and **chapter select** after finishing
- **Story difficulty:** light combat, for players who are there for the story

## 5. Two looks, both first-class

- **1.5 look:** widescreen with a correct HUD, 60 fps, high resolution, no flickering surfaces. Details in [graphics.md](graphics.md).
- **PS2 / CRT preset:** the original grain and softness with an optional scanline filter. The PS2 look is popular with younger players, so it's a feature, not something to hide.
- As always: **Original**, **1.5** and **Custom** presets. See [options.md](options.md).

## 6. Things people share

- **Photo mode.** The fixed shots already look like paintings.
- **A collection** of the picture books, letters and drawings you've found. Lore communities love cryptic stories, and this game is one.
- **RetroAchievements** support (check whether a set already exists first), **restored cut weapons** documented by The Cutting Room Floor, and **New Game+**.

## Never touched

The story, script, voice acting, music, cutscenes, art direction, camera framing in cutscenes, and the feeling that Jennifer is vulnerable. See [vision.md](vision.md).

## Which phase delivers what

| Feature | 1.5 Lite (PCSX2 patches) | Native build (PS2Recomp) |
|---|---|---|
| Stunlock fix, faster run, quick turn | yes | yes |
| Widescreen, 60 fps, z-fighting fix | yes | yes |
| Brown's warning growl | maybe | yes |
| Weapon tuning, restored weapons | yes | yes |
| Attack tokens, dodge, swing auto-turn | no | yes |
| Pet Brown, Brown in fights, Brown hints | no | yes |
| Autosave, map, journal, chapter select | no | yes |
| Story difficulty, photo mode, collection, CRT preset | no | yes |

## Honest limits

1. **Getting the game is the biggest barrier, and this project can't remove it.** Players need their own copy. Originals are rare and expensive, partly because of the 2006 controversy. 1.5 can make the game wonderful for people who own it, and show that there's demand for an official re-release. It will never distribute the game.
2. **The native build is a long road.** PS2Recomp is experimental. Every new system in the right-hand column above needs the native build to boot and run the whole game first (Phase 4).

## First release priorities

New players decide in the first 30 minutes. The first public build, **1.5 Lite**, should contain:

1. The stunlock fix
2. The faster run
3. Working widescreen and 60 fps
4. Brown's warning growl, if it can be done as a patch

Then record a short before-and-after clip of the same fight. That clip will do more for the project than any document.
