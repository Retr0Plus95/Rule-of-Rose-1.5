# Combat

Status: **draft**. Exact numbers wait for Phase 1 measurements (`re/notes/timings.md`).

## Goals

- End stunlocks.
- Make attacks feel responsive while still having weight.
- Give the player one reliable defensive move.
- Make it obvious when you hit something, and when you get hit.

## 1. Taking damage

| Change | Original (to measure) | 1.5 target | Lite (patch)? | Native? |
|---|---|---|---|---|
| Hit-stun length | ? frames | about 60% of the original | yes, if it's a timer value | yes |
| **Recovery i-frames** after hit-stun ends | none, as far as we know | ~20 frames (0.66 s) | maybe (needs an invulnerability flag) | yes |
| Hits in a row before a forced knockdown | unlimited | 3, then knockdown | no | yes |
| **Get-up roll** from a knockdown | none | press a direction to roll out | no | yes |
| Knockdown invulnerability | ? | whole knockdown and get-up | maybe | yes |

**Why:** these rules together make it impossible for a group of enemies to keep Jennifer locked forever. She still takes damage, so mistakes still hurt.

## 2. Attacking

| Change | 1.5 target |
|---|---|
| Recovery | Cut recovery frames by about 30%, tuned per weapon class |
| **Cancel window** | In the last part of recovery, a dodge can cancel the attack |
| **Combo chain** | Pressing attack during the follow-up window chains into a second (and for light weapons a third) swing. Each weapon class has its own chain length. See [weapons.md](weapons.md). |
| **Charged attack** | Hold attack: a slower swing that does more stagger, for blunt and long weapons |
| **Auto-turn** | When a swing starts, Jennifer turns up to 45° toward the locked or nearest enemy. See [aiming.md](aiming.md). |
| Hit-stop | 2–3 frames of freeze on a hit, so hits feel solid |

## 3. Defence: the dodge

- **Input:** dodge button plus a direction (no direction means a backstep).
- **Movement:** a short step of roughly 1–1.5 m. Jennifer stumbles rather than rolls; she isn't an acrobat.
- **I-frames:** about 8 of the first frames.
- **Recovery:** about 12 frames, so spamming dodge isn't safe.
- **Limits:** two dodges in a row, then a short cooldown. Optionally, the third dodge makes Jennifer trip.

## 4. Enemies

| Change | Purpose |
|---|---|
| **Attack tokens** | At most 2 enemies attack Jennifer at the same moment; the others circle or wait. This is the most effective way to stop group stunlocks. |
| **Clear wind-ups** | Lengthen each enemy attack's start-up slightly, or add a sound or flash cue in the 1.5 preset |
| **Stagger** | Every weapon hit has stagger power; every enemy has a stagger threshold. Blunt weapons stagger more, blades do more damage. |
| Boss fights | Keep each boss's identity; only apply the global rules (i-frames, dodge, tokens) unless a fight is broken |

## 5. Feedback

| Signal | Default in the 1.5 preset |
|---|---|
| Health vignette: the screen edges darken and desaturate as health drops | On, subtle |
| Rumble on hit and on taking damage | On |
| Hurt animation chosen by damage size (flinch, stagger, knockdown) | On, if the animations exist |
| Hit sound on a successful hit | Use existing game sounds only |
| A numeric health bar | **Off.** It goes against the mood. Available in Custom. |

## 6. Difficulty

The original game's difficulty stays as the reference. 1.5 adds:

- **Story:** more damage dealt, less taken
- **Standard:** the 1.5 rules
- **Hard:** the 1.5 rules, with enemies hitting harder and using 3 attack tokens

## 7. What's possible as patches (1.5 Lite)

Realistic for Phase 2, once the values and instructions are found:

- Hit-stun length, attack recovery length, weapon damage, run speed: **value patches**
- Recovery invulnerability: possible if the game already has an invulnerability flag (knockdowns may use one)
- Hitbox size: possible if it's data, not code

Native only (Phase 5): dodge, combos, cancel windows, attack tokens, auto-turn, get-up roll, rumble, vignette.
