# Roadmap

Rule of Rose 1.5 ships in stages, so you can play something real long before the full remaster is done.

| Phase | Name | What you get | Track |
|---|---|---|---|
| 0 | Foundation | Repo, docs, tools, a community | all |
| 1 | Map the game | A shared symbol map and memory map | B |
| 2 | **1.5 Lite** (v0.1) | A PCSX2 patch pack: combat and movement tuning, restored weapons | A |
| 3 | Graphics pack | Widescreen and HUD, 60 fps, z-fighting fix, local texture upscaling | A |
| 4 | Native boot | The game running as a native PC program through PS2Recomp | C |
| 5 | **1.5 gameplay** | New combat, movement, aiming, Brown and weapons, written in C++ | C |
| 6 | Native graphics | Renderer upgrades only a native build can do | C |
| 7 | **1.5 release** (v1.0) | Options menu with presets, controller remapping, a one-step build | C |

Phases overlap. Phase 1 never really ends, because every new discovery feeds Phases 2–7.

---

## Phase 0: Foundation

- [x] Public repository, license and legal policy
- [x] Step-by-step contributor docs
- [x] Design documents for combat, movement, aiming, Brown, weapons, graphics and options
- [x] `pcsx2_crc.py`: identify your game version
- [x] `build_pnach.py`: build modular patches into PCSX2 patch files
- [x] `check_repo.py` plus CI, so game files can never be committed
- [x] Record the PCSX2 CRCs for PAL and NTSC-J
- [ ] Discord or GitHub Discussions for coordination
- [ ] Find 3–5 regular contributors: at least one reverse engineer, one C++ developer and one tester

**Done when:** a newcomer can go from zero to a working Ghidra project and a PCSX2 debugging setup using only the docs.

## Phase 1: Map the game (reverse engineering)

Everything below goes into `re/notes/memory-map.md` and `re/symbols/SLUS-21448.txt`.

- [ ] Verify the leads from PCSX2's patch database (run speed, camera distance, draw distance, film grain), listed in [re/notes/memory-map.md](re/notes/memory-map.md)

- [ ] Rename functions using the assertion strings and source filenames the game was built with (see [docs/06-ghidra.md](docs/06-ghidra.md))
- [ ] Demangle the GCC class and method names in the segment table, then map the `DogActor` class hierarchy
- [ ] **Jennifer:** position, rotation, health, state machine (idle, walk, run, ready, attack, hurt, down), current weapon
- [ ] **Input:** where the pad is read and how buttons map to actions
- [ ] **Attack:** start-up, active and recovery timings for each weapon; hitbox position, size and damage
- [ ] **Hurt:** hit-stun length, knockdown, invulnerability (if any)
- [ ] **Enemies:** the common enemy struct, health, AI states, attack timings, and how many attack at once
- [ ] **Brown:** AI states (follow, stay, find, bark, injured), commands, pathfinding hooks
- [ ] **Weapons:** the weapon/item table, including the cut weapons documented on The Cutting Room Floor
- [ ] **Camera:** fixed-camera zones, camera cuts, how stick direction is mapped to movement
- [ ] **Frame timing:** where the game assumes a fixed frame rate (needed for 60 fps)

**Done when:** each item above has a verified address, a name and a short write-up.

## Phase 2: 1.5 Lite (v0.1): patch pack for PCSX2

Real hardware isn't supported at this stage (see the [FAQ](docs/faq.md)). Every change is a separate patch you can switch on or off in PCSX2.

- [ ] **Combat:** shorter attack recovery
- [ ] **Combat:** a cap on hit-stun, plus brief invulnerability after Jennifer is hit (ends the stunlock)
- [ ] **Combat:** more forgiving hit detection (a slightly bigger hitbox, or auto-turn toward the target when the swing starts)
- [ ] **Movement:** a faster run, a faster turn
- [ ] **Brown:** a longer and stronger distraction from barking
- [ ] **Weapons:** rebalanced damage and stagger for each weapon
- [ ] **Weapons:** restored cut weapons, available at sensible points in the story
- [ ] Test playthrough: every chapter, every boss, both endings
- [ ] Release `v0.1-lite`

## Phase 3: Graphics pack

- [ ] Fix widescreen on NTSC-U. PCSX2's patch for it is switched off because it turns the airship map pure black, so find out why, then fix the HUD and 2D elements so they aren't stretched
- [ ] Check 60 fps behaviour (animations, physics, timers, cutscene sync) and fix what breaks
- [ ] Find the cause of the z-fighting in PCSX2's hardware renderers, and patch or work around it
- [ ] A local texture upscale pipeline: each player upscales their *own* texture dump (see [docs/08-graphics.md](docs/08-graphics.md))
- [ ] An optional "Clean image" patch that removes or reduces film grain and blur (off by default; the original look stays the default)
- [ ] Release `v0.2-graphics`

## Phase 4: Native boot (PS2Recomp)

- [x] Add PS2Recomp as a submodule in `recomp/external/` (pinned to `a25c97a`)
- [x] Build PS2Recomp on Linux and pass its tests (544/544 on Ubuntu 24.04, GCC 13)
- [ ] Export the function list from Ghidra with PS2Recomp's `ExportPS2Functions.java`
- [ ] Write `recomp/config/rule-of-rose.toml`, with the first stubs and skips
- [ ] Boot to the title screen
- [ ] Menus, saving and loading
- [ ] First playable room
- [ ] Audio, FMV playback, every chapter loading
- [ ] A full playthrough in the native build with **no** gameplay changes. This is the baseline everything else is measured against.

## Phase 5: 1.5 gameplay (native)

Each item replaces a game function with new C++ through a PS2Recomp game override. See the design docs for details.

- [ ] Movement: 360° camera-relative control, direction lock through camera cuts, sprint, quick turn ([design/movement.md](design/movement.md))
- [ ] Combat: combo chains, cancel windows, dodge with invulnerability frames, get-up roll, enemy stagger, attack tokens ([design/combat.md](design/combat.md))
- [ ] Aiming: soft lock-on, target switching, swing auto-turn ([design/aiming.md](design/aiming.md))
- [ ] Brown: Bite-and-hold, Guard, Bark-interrupt, Fetch, smarter following ([design/brown.md](design/brown.md))
- [ ] Weapons: a moveset for each weapon class, quick switching, restored and new weapons ([design/weapons.md](design/weapons.md))
- [ ] Damage feedback: optional health vignette, controller rumble, clearer hurt animations
- [ ] Brown extras from the [2027 vision](design/2027-vision.md): petting, a warning growl before off-screen enemies, and an optional "find what we need" hint command

## Phase 6: Native graphics

- [ ] Native widescreen with HUD layout done properly
- [ ] Game logic decoupled from frame rate (60 fps or higher without speed-up bugs)
- [ ] Better shadows, using the shadow meshes every room already has
- [ ] High-resolution rendering and anti-aliasing
- [ ] An optional post-processing pass that keeps the 1930s mood

## Phase 7: 1.5 release (v1.0)

- [ ] An options menu with **Original / 1.5 / Custom** presets ([design/options.md](design/options.md))
- [ ] Controller remapping, keyboard and mouse support
- [ ] Difficulty options, including a **Story** difficulty with light combat, and accessibility options (subtitle size, colourblind-safe UI, toggles instead of holds)
- [ ] Quality of life: autosave on room and chapter changes, a map, an objective journal in the picture-book style, chapter select after finishing
- [ ] A **PS2 / CRT** look preset, photo mode, and a collection of the picture books, letters and drawings
- [ ] A one-step build: point it at your disc image, get the game
- [ ] Release `v1.0`

## Stretch goals (after v1.0)

- Restore unused content documented by The Cutting Room Floor, for example the unused attic room and the unscripted battle rooms. Only where it fits the story.
- New Game+ with all weapons
- A boss rush using the battle rooms
- A port of the patch pack to real PS2 hardware
