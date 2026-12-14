# Brown

Status: **draft**.

## In the original

- Jennifer can order Brown to **Stay**, **Come**, and **Go/Find**. For Find, he tracks the scent of an item she chose from her inventory.
- In fights he **barks** at enemies and can slow or distract some of them.
- He **can't die in combat**, but he can be **injured**, and items such as bones heal him.
- The Cutting Room Floor notes **unused voice clips** for Brown in the game data.

In 1.5, Brown stays the game's guide, and also becomes a partner in fights. He doesn't become a weapon. He's a brave dog protecting his friend.

## New and improved commands

| Command | Input (1.5 preset) | What Brown does | Limits |
|---|---|---|---|
| **Find** | D-pad ↑ (with the inventory find item, as before) | Unchanged | none |
| **Stay** | D-pad ↓ | Unchanged | none |
| **Come / Heel** | D-pad ← | Comes back and stays close; in combat he positions himself between Jennifer and the nearest enemy | none |
| **Guard** | D-pad → | Stays next to Jennifer. When an enemy starts an attack on her, he barks and **interrupts** it (staggers the enemy). | Cooldown ~6 s |
| **Bite / Hold** | L2 with an enemy locked on | Runs at the target and **holds it** (pins a small enemy, slows a big one) for ~3 s. Jennifer gets free hits. | Cooldown ~12 s. Doesn't work on most bosses, or only briefly. Brown takes damage if the enemy breaks free. |
| **Fetch** | Hold D-pad ↑ near a dropped item | Brings back a dropped weapon or item within ~8 m | Outside combat only |
| **Alert** | automatic | Growls toward hidden or approaching enemies, in the direction of the threat | Can be turned off |

## Injury and care

- Brown's health is kept, and healing items still work.
- When injured, Brown **limps**, his cooldowns are twice as long, and he won't Bite.
- New optional action: **Comfort**. Kneel next to Brown outside combat (hold ✕ near him) to restore a small amount of his health over time. This uses existing animations only, if suitable ones exist. Otherwise the idea is dropped.
- Brown can't die. When his health reaches zero he **retreats** to Jennifer's side and stops helping until he's healed. That matches how the original handles injury.

## AI improvements

- Smarter following: no getting stuck on doors or corners. Teleport behind Jennifer after a camera cut if he's more than ~10 m away and out of sight.
- Combat positioning: keep out of Jennifer's swing arc.
- Hold position correctly with **Stay**, even during fights.

## Feasibility

| Feature | Lite? | Native? |
|---|---|---|
| Longer or stronger bark distraction | yes, if it's a timer or flag | yes |
| Shorter cooldowns | yes, if they're values | yes |
| Guard / Bite / Fetch / Alert | no | yes (needs new AI states, and existing animations for running, barking and pulling) |
| Comfort | no | yes, if suitable animations exist |

## Phase 1 research needed

- Brown's AI state machine: list every state and what triggers it
- What exactly barking does to enemies (a flag, a timer, a slow-down?)
- Brown's animation list: we can only use animations that exist, or ones made by contributors' own original work later
