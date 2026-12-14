# Graphics

Status: **draft**. The how-to is in [docs/08-graphics.md](../docs/08-graphics.md).

## Principle

Keep the look: muted colour, film grain, soft focus, a storybook feel. Remove the technical limits around it: low resolution, 4:3, 30 fps, flickering surfaces.

## Targets

| Target | PCSX2 (Lite) | Native (1.5) | Default in 1.5 preset |
|---|---|---|---|
| High internal resolution | PCSX2 setting | yes | On |
| Widescreen 16:9 | PAL/NTSC-J: existing patch. NTSC-U: PCSX2's patch breaks the airship map, needs a fix. HUD fix needed on all | proper HUD layout | On |
| Ultrawide | maybe | yes | Off |
| 60 fps | check the existing patch | logic decoupled from frame rate | On |
| Z-fighting fix | find the cause (see the docs) | fixed in the renderer | On |
| Upscaled textures | local pipeline only | local pipeline only | Player's choice |
| Better shadows | no | uses the existing shadow meshes | On |
| Anti-aliasing | PCSX2 setting | yes | On |
| Film grain / blur | keep | adjustable: Original / Reduced / Off | **Original** |
| FMV upscaling | local only | local only | Player's choice |

## Must not change

- Colour grading
- Lighting moods of the rooms
- Camera framing in cutscenes
- Any art, beyond the player's own local upscales
