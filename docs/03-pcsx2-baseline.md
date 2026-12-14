# 03 · A clean PCSX2 baseline

Before changing anything, set up a known-good configuration. Without one, nobody can tell a bug in a patch from a bug in someone's settings.

## Recommended baseline settings

| Setting | Value | Why |
|---|---|---|
| Renderer | Vulkan or Direct3D 12 / OpenGL (hardware) | Needed for texture replacement and upscaling |
| Internal resolution | Native (1x) for research, anything for play | Research is easier at native |
| Widescreen patches | **Off** for research | Changes the camera maths |
| No-interlacing patches | Off for research | Same reason |
| Cheats | **On** | Needed to load this project's patches |
| Fast boot | On | Saves time |

> **Known issue:** in PCSX2's hardware renderers, many areas show **z-fighting** (textures flickering through each other). The usual workaround is the software renderer, but software mode can't load replacement textures. Fixing this properly is a Phase 3 task.

## Make a per-game profile

Right-click the game in PCSX2's game list → **Properties**. Settings made here only apply to *Rule of Rose*.

## Save states for research

Make save states at these moments and name them clearly. You'll reuse them for months.

| Slot | Situation |
|---|---|
| 1 | Jennifer alone in a room, no enemies |
| 2 | Jennifer and Brown, Brown following |
| 3 | First fight against a single common enemy |
| 4 | A fight against a group |
| 5 | A boss fight, right at the start |
| 6 | Just after picking up a new weapon |

Save states contain the game's memory, so **never commit or share them**. `check_repo.py` blocks the `.p2s` extension.

## Recording timings

To measure attack timings you need frame-by-frame control:

1. Assign hotkeys for **Pause** and **Frame Advance** in *Settings → Hotkeys*.
2. Pause just before an action, then advance one frame at a time and count frames until the hit lands, and until Jennifer can act again.
3. Write the numbers in `re/notes/timings.md`.

Next: [04 · Finding values in memory](04-finding-values.md).
