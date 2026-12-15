# Rule of Rose 1.5

**An unofficial, fan-made remaster project for *Rule of Rose* (PlayStation 2, 2006).**

Keep the story, the music and the atmosphere exactly as they are. Fix how the game *plays*.

> **Status:** the foundation is done and the native build (Phase 4) has started: PS2Recomp is in the repo and builds. Nothing is playable yet.
> Read the [Roadmap](ROADMAP.md) to see where things stand, then jump in.

> **No game files are in this repository, and none ever will be.**
> You need your own original disc. See [LEGAL.md](LEGAL.md).

---

## What 1.5 changes

| Area | Goal |
|---|---|
| **Combat** | No more stunlocks. Responsive attacks with cancel windows, a dodge, recovery after you get hit, and clear feedback when you take damage. Jennifer stays vulnerable, but fights fairly. |
| **Movement** | Full 360° analog movement, a faster run, a quick turn, and directions that stay steady through camera cuts. |
| **Aiming** | Soft lock-on, target switching, and attacks that turn toward the enemy you are fighting. |
| **Brown** | More than finding things: a bite-and-hold command, guarding, barking to interrupt attacks, and fetching dropped items. |
| **Weapons** | Restore cut weapons, give each weapon type its own moveset, and add quick weapon switching. |
| **Graphics** | Widescreen with a correct HUD, 60 fps, high internal resolution, a fix for the z-fighting, and texture upscaling that runs on your own machine. |

Every change can be switched off. The options menu will have **Original**, **1.5** and **Custom** presets, so the 2006 game is always one setting away. See [design/vision.md](design/vision.md).

## What 1.5 will *not* change

- The story, the script, the cutscenes, the voice acting or the music.
- The tone. This is not becoming an action game. Jennifer is still a frightened young woman with improvised weapons.
- Anything that needs content from other games.

---

## How it works: three tracks

```mermaid
flowchart LR
    D[Your own disc] --> A
    D --> B
    subgraph A[Track A: Patches]
      A1[PCSX2 .pnach patches] --> A2["'1.5 Lite' release"]
    end
    subgraph B[Track B: Reverse engineering]
      B1[Ghidra + EE plugin] --> B2[Symbol map + memory map]
    end
    subgraph C[Track C: Native recompilation]
      C1[PS2Recomp] --> C2[Native PC build] --> C3[Rule of Rose 1.5]
    end
    B2 --> A1
    B2 --> C1
```

1. **Track A: Patches.** Small changes delivered as PCSX2 patch files (values, timings, unlocks). This is the fastest way to something you can play: **1.5 Lite**.
2. **Track B: Reverse engineering.** Map the game's code in Ghidra and share *names and addresses* (never the code itself). Both other tracks are built on this.
3. **Track C: Native recompilation.** Use [PS2Recomp](https://github.com/ran-j/PS2Recomp) to turn your copy of the game into a native PC program. Then replace the combat, movement, Brown and camera functions with new C++. This is the full **1.5**.

The full picture is in [docs/00-overview.md](docs/00-overview.md).

---

## Supported versions

| Region | Serial | PCSX2 CRC | Status |
|---|---|---|---|
| NTSC-U (Atlus) | `SLUS-21448` | `F3FD313E` | **Primary target.** All work starts here. |
| PAL (505 Games) | `SLES-54218` | `52585249` | Planned, once NTSC-U patches are stable |
| NTSC-J (SCEI) | `SCPS-15093` | `72588D1A` | Planned |

The CRCs match the file names in PCSX2's own [patch database](https://github.com/PCSX2/pcsx2_patches/tree/main/patches).

Run `python tools/pcsx2_crc.py <your ELF>` to check which version you have. See [docs/02-dump-your-disc.md](docs/02-dump-your-disc.md).

---

## Start here

**Players:** there's nothing to install yet. Watch or star the repo, and read the [Roadmap](ROADMAP.md).

**Contributors**, step by step:

1. [Overview](docs/00-overview.md): how the project fits together
2. [Set up your tools](docs/01-setup.md)
3. [Dump your own disc](docs/02-dump-your-disc.md)
4. [Get a clean PCSX2 baseline](docs/03-pcsx2-baseline.md)
5. [Find values in memory](docs/04-finding-values.md)
6. [Write a patch module](docs/05-writing-patches.md)
7. [Reverse engineer in Ghidra](docs/06-ghidra.md)
8. [Native recompilation with PS2Recomp](docs/07-recompilation.md)
9. [Graphics work](docs/08-graphics.md)
10. [Testing](docs/09-testing.md)
11. [Releasing](docs/10-releasing.md)

You can also read the [Glossary](docs/glossary.md), the [FAQ](docs/faq.md) and [CONTRIBUTING.md](CONTRIBUTING.md).

**Design documents:** [2027 vision: what to fix first](design/2027-vision.md) · [vision](design/vision.md) · [combat](design/combat.md) · [movement](design/movement.md) · [aiming](design/aiming.md) · [Brown](design/brown.md) · [weapons](design/weapons.md) · [graphics](design/graphics.md) · [options menu](design/options.md)

---

## Repository layout

```
.github/        CI, issue forms, PR template
design/         What 1.5 should feel like (design documents)
docs/           Step-by-step guides
patches/        PCSX2 patch modules, one folder per game serial
re/             Reverse-engineering output: symbol maps and memory maps (no game code)
recomp/         PS2Recomp config and C++ overrides for the native build
tools/          Python tools: CRC check, patch builder, repository guard
tests/          Tests for the tools
```

Quick commands (Python 3.10+, standard library only):

```bash
python tools/pcsx2_crc.py path/to/SLUS_214.48      # identify your version
python tools/build_pnach.py                        # build patch files into dist/
python tools/check_repo.py                         # make sure no game files slipped in
python -m unittest discover -s tests               # run the tests
```

---

## Credits

- **Punchline** and everyone who made *Rule of Rose*. This project exists because we love their game.
- [PS2Recomp](https://github.com/ran-j/PS2Recomp) by ran-j: the PS2 static recompiler that makes Track C possible.
- [ghidra-emotionengine-reloaded](https://github.com/chaoticgd/ghidra-emotionengine-reloaded) by chaoticgd: PS2 support for Ghidra.
- [PCSX2](https://pcsx2.net): the emulator, its debugger and its patch system.
- [The Cutting Room Floor](https://tcrf.net/Rule_of_Rose): years of research into the game's unused content.
- Contributors to PCSX2's [patch database](https://github.com/PCSX2/pcsx2_patches/tree/main/patches), including Arapapa: the widescreen patches and the first addresses listed in [re/notes/memory-map.md](re/notes/memory-map.md).

Started by [Retr0Plus95](https://github.com/Retr0Plus95). Everyone is welcome.

## License

The code, tools and documentation in this repository are released under the [GPL-3.0](LICENSE), the same license as PS2Recomp.
*Rule of Rose* itself, including its code, art, audio, video and text, belongs to its rights holders and is **not** covered by this license. See [LEGAL.md](LEGAL.md).
