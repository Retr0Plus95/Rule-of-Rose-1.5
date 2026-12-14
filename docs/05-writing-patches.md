# 05 · Write a patch module

1.5 Lite is a set of small, independent **patch modules**. `tools/build_pnach.py` combines them into one PCSX2 patch file. Each module then shows up as its own toggle in PCSX2's interface.

## The pnach format (PCSX2 2.x)

PCSX2 patch files are plain text. A patch line looks like this:

```
patch=1,EE,0012ABCD,word,3F800000
```

| Field | Meaning |
|---|---|
| `1` | Apply continuously (every frame). `0` applies once at boot. |
| `EE` | The CPU whose memory is patched (the main CPU) |
| `0012ABCD` | The address, in 8 hex digits |
| `word` | The size: `byte`, `short`, `word` (32-bit), `double` (64-bit), or `extended` for cheat-device style codes |
| `3F800000` | The value to write. Here it's `1.0` as a 32-bit float. |

PCSX2 2.x reads files named `SERIAL_CRC.pnach` from its `cheats` folder, so for us that's `SLUS-21448_F3FD313E.pnach`. Sections like `[Group\Name]` become toggles in the game's **Properties → Cheats** tab, with optional `description=` and `author=` lines.

## The module format

A module is one `.pnach` file in `patches/<SERIAL>/<category>/`, with a metadata header in comments:

```
// @id: combat.hitstun-cap
// @name: Hit-stun cap
// @category: Combat
// @author: your-github-name
// @status: experimental
// @description: Limits how long Jennifer stays staggered after a hit, so enemies can't chain hits forever.
// @conflicts: combat.no-hitstun

patch=1,EE,0012ABCD,word,0000000C   // stagger frames: 30 -> 12
```

| Key | Required | Notes |
|---|---|---|
| `@id` | yes | Unique, `area.short-name`, lowercase |
| `@name` | yes | Shown in PCSX2 |
| `@category` | yes | One of `Combat`, `Movement`, `Aiming`, `Brown`, `Weapons`, `Graphics`, `Fixes`, `Debug` |
| `@author` | yes | Your GitHub name |
| `@status` | yes | `experimental`, `tested` or `broken` |
| `@description` | yes | One sentence for players |
| `@conflicts` | no | Comma-separated IDs that must not be enabled at the same time |
| `@requires` | no | Comma-separated IDs this module depends on |

Comment every patch line with what it changes and the original value, as in the example above.

A copyable template is in `patches/_template/example.pnach`.

## Build and install

```bash
python tools/build_pnach.py                       # tested modules only
python tools/build_pnach.py --include-experimental
```

The builder:

- checks every header and every patch line
- warns when two modules write the **same address**
- writes `dist/SLUS-21448_F3FD313E.pnach`, with each module as `[Rule of Rose 1.5\<Category>\<Name>]`

Copy that file to PCSX2's `cheats` folder, enable cheats for the game, and switch modules on or off under **Properties → Cheats**.

## Patching code instead of data

Many fixes change an **instruction**, not a number. For example, you might replace a branch so a check is skipped, or change the immediate value in `addiu v0, zero, 30`. That's still a `word` patch: you write the new 32-bit instruction encoding.

1. Find the instruction in Ghidra.
2. Use Ghidra's **Patch Instruction** to assemble the new instruction, and read the new bytes.
3. Write them as a `word` patch, with the original instruction in the comment.

Be careful with branch delay slots. On MIPS, the instruction *after* a branch always runs.

## Rules for modules

- One idea per module. "Faster recovery" and "longer i-frames" are two modules.
- Never ship a module as `tested` until it has been through the checklist in [09-testing.md](09-testing.md).
- Keep the original value in a comment, so anyone can revert.

Next: [06 · Ghidra](06-ghidra.md).
