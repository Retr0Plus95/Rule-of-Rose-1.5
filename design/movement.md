# Movement

Status: **draft**.

## Goals

Free, responsive movement that still feels like Jennifer: hesitant, not athletic.

## Changes

| Change | Description | Lite? | Native? |
|---|---|---|---|
| **360° analog movement** | Speed follows how far the stick is pushed (walk, jog, run) | no | yes |
| **Camera-relative control** | Pushing up moves *into* the screen, whatever the fixed camera angle | no | yes |
| **Direction lock through cuts** | When the camera cuts, Jennifer keeps going the way she was going until you let go of the stick or change direction significantly (about 45°) | no | yes |
| **Faster run** | Run speed up by about 15–20%. A lead for the address is in [memory-map.md](../re/notes/memory-map.md) | yes | yes |
| **Faster turning** | Turn rate up, so she can face a new direction quickly | yes | yes |
| **Quick turn** | Down plus the dodge button out of combat: a 180° turn in about 10 frames | no | yes |
| **Sprint** | Hold the sprint button: about 30% faster than running, only outside combat. After about 4 s Jennifer slows down, breathing hard. | no | yes |
| Interaction priority | When several things are in range, prefer the one Jennifer is facing | no | yes |
| Shorter door transitions | Optional, for doors you've already opened | maybe | yes |

## Controls (1.5 preset)

| Input | Action |
|---|---|
| Left stick | Move (camera-relative) |
| Right stick | Adjust camera where allowed, or switch target when locked on |
| L3 | Sprint (toggle or hold, see options) |
| ✕ | Interact / attack (while ready) |
| ○ | Dodge (in combat), quick turn with Down (outside combat) |
| R1 | Ready / lock on |
| L1 | Reload, or quick weapon switch with the D-pad |
| L2 | Brown: attack the locked target |
| D-pad | Brown commands (see [brown.md](brown.md)) |

The **Original** preset keeps the 2006 controls exactly: R1 ready, ✕+R1 attack, Square stay, Triangle go/find, L2/R2 camera.

## Open questions

- Are the original movement controls fully tank-style, or a hybrid? Measure this, and describe it in `re/notes/`.
- How do camera zones trigger, and can the "direction lock" reuse the game's own camera-switch event?
