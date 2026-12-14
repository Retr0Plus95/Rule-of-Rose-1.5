# Weapons

Status: **draft**.

## In the original

Combat is almost entirely melee, using improvised household weapons: knives, an ice pick, a hatchet, a pipe and similar. The Cutting Room Floor documents **unused weapons** in the game data that can be enabled with PCSX2 patches.

## Weapon classes

Each weapon gets a class. Each class gets its own moveset and stats in the 1.5 preset.

| Class | Examples | Feel | Combo | Charged | Stagger | Speed |
|---|---|---|---|---|---|---|
| **Short blade** | small knives, ice pick | Fast pokes and slashes | 3 hits | No | Low | Fast |
| **Long blade** | longer knives, blades | Wide slashes | 2 hits | Yes (lunge) | Medium | Medium |
| **Blunt** | pipes, pokers | Heavy swings that knock back | 2 hits | Yes (overhead) | High | Slow |
| **Chopping** | hatchet, similar | Big damage, slow | 1 hit | Yes | Medium | Slow |
| **Ranged** | story firearm, restored ranged items | Limited ammo, reload with L1 | n/a | n/a | High | Slow |

The exact assignment of each weapon to a class happens once the weapon table is mapped (Phase 1).

## Stats to measure (Phase 1)

For every weapon: damage, start-up / active / recovery frames, hitbox range, stagger power (if the game has it), and where and when it's obtained.

Put these in `re/notes/weapons.md`.

## Changes

| Change | Lite? | Native? |
|---|---|---|
| Rebalance damage, so each weapon has a reason to be used | yes | yes |
| **Restore the cut weapons**, placed at sensible points in the story (as trade rewards, or found with Brown) | yes, partly (an unlock patch) | yes, properly placed |
| Per-class movesets (combos, charged attacks) | no | yes, using existing animations where possible |
| **Quick switch**: L1 + D-pad ←/→ cycles weapons without opening the menu | no | yes |
| Optional durability | no | yes, **off** by default |
| New weapons | no | stretch goal: only with original models made by contributors, and only if they fit 1930s England |

## Rules

- No modern or fantasy weapons.
- New weapon placements must never block story progress.
- The Original preset uses the original weapon stats.
