# 00 · Overview: how the project fits together

## The problem

*Rule of Rose* has a story, an art direction and a soundtrack that people still talk about twenty years later. Its combat is the part everyone agrees is broken. Common complaints:

- Jennifer gets **stunlocked**: hit, stagger, hit again, with no way out.
- Attacks are slow to start and slow to recover, and they often **miss** enemies that look like they're in range.
- There's **no evasion**: no dodge, no step, no roll.
- You **can't tell how hurt you are** during a fight.
- **Brown** is the heart of the game, but in a fight he can only bark.

## The approach

We can't fix these by editing a text file. The game's behaviour lives in its compiled MIPS code. So the project works in three tracks that feed each other.

### Track B: Reverse engineering (the foundation)

We load the game executable from **our own disc** into Ghidra (with PS2 support), and we use PCSX2's debugger to watch the game run. The goal is a **map**: which function handles Jennifer's attack, where her health is stored, how Brown decides what to do.

The map is shared as **addresses and names** in `re/`. It never contains code from the game, so it's safe to publish. Anyone with the same disc gets the same results by applying the map to their own copy.

There's an unusual head start. The game was built with assertions turned on, so the executable contains developer messages and source filenames, plus a table of C++ class and method names. That makes naming functions much faster than usual. See [06-ghidra.md](06-ghidra.md).

### Track A: Patches (fast results)

Once we know *where* a value or an instruction is, we can change it with a PCSX2 **pnach** patch. For example:

- Change a number: run speed, hit-stun length, weapon damage
- Change an instruction: skip a check, shorten a timer, enable a cut weapon

Patches are limited. They're good for **tuning** and bad for **new systems** like a dodge or lock-on. Still, a well-tuned patch pack (**1.5 Lite**) can fix most of the stunlock and recovery problems, and people can play it in PCSX2 within months, not years.

### Track C: Native recompilation (the real 1.5)

[PS2Recomp](https://github.com/ran-j/PS2Recomp) is a static recompiler. It translates the game's MIPS code into C++, compiles it for PC, and emulates the rest of the PS2 hardware. The result is a native program.

The important part for us: **PS2Recomp lets you replace any game function with your own C++** (a *game override*). Once Track B has found the movement, attack, camera and Brown functions, we can rewrite them properly: new controls, a dodge, lock-on, new Brown commands, an options menu.

The generated C++ comes from the game, so it's never committed. Each player generates it locally from their own disc. The repository holds only the config, our overrides and the build scripts.

## How the tracks connect

```
Your disc ──► ELF ──► Ghidra (Track B) ──► re/symbols + re/notes
                │                                 │
                │                     ┌───────────┴────────────┐
                │                     ▼                        ▼
                └──► PCSX2 ◄── patches/ (Track A)     recomp/ (Track C) ◄── PS2Recomp
                         │                                     │
                     1.5 Lite                            Rule of Rose 1.5
```

## Where to go next

- New to all of this? Read [01-setup.md](01-setup.md), then [02-dump-your-disc.md](02-dump-your-disc.md), then [03-pcsx2-baseline.md](03-pcsx2-baseline.md).
- Want results today? [04-finding-values.md](04-finding-values.md) shows how to find Jennifer's health in about 20 minutes.
- Know C++ and CMake? Jump to [07-recompilation.md](07-recompilation.md).
