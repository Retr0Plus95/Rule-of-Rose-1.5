# Game overrides: the 1.5 gameplay code

Each file replaces one system of the original game with new C++, through PS2Recomp's game override hooks (`PS2_REGISTER_GAME_OVERRIDE`, `ps2_game_overrides::bindAddressHandler`, declared upstream in `ps2xRuntime/include/game_overrides.h`).

| File (planned) | Replaces | Design doc |
|---|---|---|
| `register.cpp` | Registers all overrides for SLUS-21448 (matched by ELF name and CRC) | n/a |
| `options.cpp` | Reads the Original / 1.5 / Custom settings | [options](../../../design/options.md) |
| `movement.cpp` | Stick-to-movement and turning | [movement](../../../design/movement.md) |
| `combat.cpp` | Attack, hurt, dodge, combos | [combat](../../../design/combat.md) |
| `aiming.cpp` | Lock-on, target switching, swing auto-turn | [aiming](../../../design/aiming.md) |
| `brown.cpp` | Brown's commands and AI | [brown](../../../design/brown.md) |
| `weapons.cpp` | Movesets, quick switch | [weapons](../../../design/weapons.md) |
| `camera.cpp` | Direction lock through camera cuts | [movement](../../../design/movement.md) |

Rules:
1. Every override falls back to the original game function when its option is set to *Original*.
2. Use struct layouts from `re/notes/memory-map.md`. No unexplained offsets.
3. Never copy generated code here. Write new code against the documented behaviour.
