# Memory map: SLUS-21448 (NTSC-U)

Confidence: `guess` → `likely` → `verified` (verified means a second person reproduced it).

## Leads from PCSX2's patch database

PCSX2's [patch database](https://github.com/PCSX2/pcsx2_patches/tree/main/patches) has commented-out community codes for this game. They are a head start, **not verified by this project**. Confirm each one in the debugger before building on it, then move it into the right table below.

Addresses are absolute EE addresses. "What the code does" describes the existing patch, in our own words.

| Address | Type | Meaning | What the code does | Confidence |
|---|---|---|---|---|
| `0x002EA740` | f32 | Jennifer's run speed | writes 4/3 (`0x3FAAAAAA`); its note mentions attack stance, so check how ready-stance movement behaves | guess |
| `0x002EA744` | f32 | Jennifer's run speed when tired | writes 4/3 | guess |
| `0x003035B0` | ? | Camera distance | none, only noted | guess |
| `0x00302418` | ? | Draw distance | writes 0 | guess |
| `0x0073D6A0` | ? | Film grain ("noise") | writes 0 to turn the grain off | guess |
| `0x007B297C` | f32 | Music (BGM) pitch | writes 0.9 or 1.1 | guess |
| `0x001C9CEC` | code | Film grain, alternative | changes one instruction | guess |
| `0x0013BD54`, `0x0013BD7C` | code | Widescreen hack | changes two instructions; switched off because the airship map turns pure black | guess |

The original values at these addresses are **not recorded yet**. Recording them is a good first task (see [docs/04-finding-values.md](../../docs/04-finding-values.md)).

Leads for the other versions, to help when porting patches later:

| Version | Address | Meaning |
|---|---|---|
| `SLES-54218` (PAL) | `0x003004A0`, `0x003004A4` | Run speed, run speed when tired (f32) |
| `SLES-54218` (PAL) | `0x0032A5C0` | Camera distance |
| `SCPS-15093` (NTSC-J) | `0x001C8DC0` | Film grain, alternative (code) |
| `SCPS-15093` (NTSC-J) | `0x001909B4` | Cutscene black bars (code) |

## Jennifer (player actor)

Base address: **not found yet**. It may be a pointer; note the pointer's own address too.

| Offset | Type | Meaning | Confidence | Found by | How |
|---|---|---|---|---|---|
| ? | f32 ×3 | Position X/Y/Z | | | |
| ? | f32 | Rotation (yaw) | | | |
| ? | ? | Health | | | |
| ? | u32 | State (idle/walk/run/ready/attack/hurt/down) | | | |
| ? | ? | State timer | | | |
| ? | u32 | Equipped weapon ID | | | |

## Brown

| Offset | Type | Meaning | Confidence | Found by | How |
|---|---|---|---|---|---|
| ? | f32 ×3 | Position | | | |
| ? | ? | Health | | | |
| ? | u32 | AI state (follow/stay/find/bark/injured) | | | |
| ? | ? | Current find target / scent item | | | |

## Enemy (common struct)

| Offset | Type | Meaning | Confidence | Found by | How |
|---|---|---|---|---|---|
| ? | ? | Health | | | |
| ? | u32 | AI state | | | |
| ? | ? | Attack timer | | | |

## Globals

| Address | Type | Meaning | Confidence | Found by | How |
|---|---|---|---|---|---|
| ? | ? | Pad / controller state | | | |
| ? | ? | Active camera / camera zone | | | |
| ? | ? | Frame counter | | | |
| ? | ? | Weapon/item table | | | |
