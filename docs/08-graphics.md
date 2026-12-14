# 08 · Graphics work

The graphics goals are in [design/graphics.md](../design/graphics.md). This guide covers the practical steps.

## Already available in PCSX2

| Improvement | How |
|---|---|
| Higher resolution | Settings → Graphics → Internal Resolution (hardware renderer) |
| Widescreen | **PAL and NTSC-J:** PCSX2 ships a working widescreen patch. Turn on **Enable Widescreen Patches**. **NTSC-U:** PCSX2's patch is switched off, because it turns the airship map pure black (see the task below). On every version the HUD and 2D elements may stretch; fixing that is our job. |
| 60 fps | The libretro LRPS2 core includes a built-in 60 fps patch for *Rule of Rose*. Check how it behaves, then decide whether 1.5 Lite needs its own (see below). |

## Task: widescreen on NTSC-U

PCSX2's patch file for `SLUS-21448` contains a widescreen hack, but it's commented out: it changes two instructions (at `0x0013BD54` and `0x0013BD7C`) and makes the airship map render pure black. Find out why:

- [ ] Load your own copy with the hack turned on locally and confirm the black airship map
- [ ] Compare with the PAL or NTSC-J version, whose widescreen patches are on by default, in the same area
- [ ] Find what those two instructions load (probably the aspect ratio or field-of-view used for the projection) and why the airship map draws nothing with the new value
- [ ] Write a fixed patch module in `patches/SLUS-21448/graphics/`

Read the original file in [PCSX2's patch database](https://github.com/PCSX2/pcsx2_patches/tree/main/patches) (`SLUS-21448_F3FD313E.pnach`). Don't copy it here, write our own module.

## Task: check 60 fps

Doubling the frame rate in a game built for 30 can break things: double-speed animations, timers that run out twice as fast, cutscenes falling out of sync with audio.

Checklist for any 60 fps patch:

- [ ] Walk and run speed are the same as at 30 fps (time how long it takes to cross a known room)
- [ ] Attack animations play at the correct speed
- [ ] Enemy attack timings are unchanged
- [ ] Cutscenes stay in sync with voice and music
- [ ] FMVs play correctly
- [ ] Timed events (chases, scripted sequences) still work
- [ ] Brown's movement and find speed are unchanged

Record the results in an issue labelled `graphics`.

## Task: the z-fighting

In hardware renderers, many surfaces flicker through each other. Possible causes, from most to least likely:

1. Depth precision in how PCSX2 emulates the PS2's depth buffer for this game. Try the GS hardware fixes in the per-game settings, and compare renderers.
2. The game drawing coplanar geometry (decals) with a depth bias that hardware renderers handle differently.
3. Room meshes overlapping with the shadow meshes (each room has a separate shadow mesh).

Document every experiment, including failed ones. If it turns out to be an emulator issue, report it upstream to PCSX2 with your findings.

## Task: local texture upscaling

We **don't distribute** upscaled textures (see [LEGAL.md](../LEGAL.md)). Instead each player builds their own pack locally:

1. Turn on **Dump Textures** in the game's Properties → Graphics → Texture Replacement. This only works with a hardware renderer.
2. Play through the areas you want. Textures are written to `PCSX2/textures/SLUS-21448/dumps/`.
3. Run an AI upscaler of your choice over the dump folder.
4. Put the results in `PCSX2/textures/SLUS-21448/replacements/`, keeping the original file names. Turn on **Load Textures**.

Project tasks:

- [ ] `tools/textures/` scripts that automate steps 3–4 with an upscaler the player installs themselves
- [ ] An upscaler model and settings that suit the game's painterly, grainy look (compare several models and post the comparisons using your own dumps)
- [ ] A list of textures that must **not** be upscaled (fonts, UI, effects that look wrong when sharpened)

## The native build (Phase 6)

In the native build we control the renderer directly, so we can:

- lay out the HUD for widescreen properly, instead of stretching it
- decouple game logic from frame rate
- use each room's shadow mesh for better shadows
- add optional post-processing, with the original look as the default
