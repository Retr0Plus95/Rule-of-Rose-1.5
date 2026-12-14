# Options menu

Status: **draft**. Native build only (Phase 7). In 1.5 Lite, PCSX2's per-patch toggles do this job.

## Presets

| Preset | Description |
|---|---|
| **Original** | 2006 behaviour. Every 1.5 override calls the original game function. |
| **1.5** | The recommended experience. Every default in the design docs. |
| **Custom** | Starts from 1.5; changing any option switches to Custom. |

## Options

### Gameplay
| Option | Values | 1.5 default |
|---|---|---|
| Difficulty | Story / Standard / Hard | Standard |
| Combat rules | Original / 1.5 | 1.5 |
| Dodge | On / Off | On |
| Combos and charged attacks | On / Off | On |
| Lock-on | Hold / Toggle / Off | Hold |
| Swing auto-turn | Off / Low / Normal | Normal |
| Attack tokens | Off / 2 / 3 | 2 |
| Weapon durability | Off / On | Off |
| Restored weapons | On / Off | On |

### Movement
| Option | Values | 1.5 default |
|---|---|---|
| Control style | Original / Camera-relative | Camera-relative |
| Direction lock through camera cuts | On / Off | On |
| Sprint | Hold / Toggle / Off | Hold |
| Quick turn | On / Off | On |

### Brown
| Option | Values | 1.5 default |
|---|---|---|
| Combat commands (Guard, Bite) | On / Off | On |
| Alert growl | On / Off | On |
| Fetch | On / Off | On |

### Display
| Option | Values | 1.5 default |
|---|---|---|
| Aspect ratio | 4:3 / 16:9 / Ultrawide | 16:9 |
| Frame rate | 30 / 60 | 60 |
| Film grain and blur | Original / Reduced / Off | Original |
| Health vignette | Off / Subtle / Strong | Subtle |
| Target marker | On / Off | On |
| Numeric health bar | On / Off | Off |

### Controls and accessibility
- Full button remapping, keyboard and mouse
- Hold-to-toggle for every hold action
- Rumble strength
- Subtitle size and background
- Colour-blind-safe UI colours

## Implementation note

Every override reads its option through one small API (`options::get("combat.dodge")`). Options are stored in a plain config file next to the build, never inside the game's save data. That way, saves stay compatible with the original game.
