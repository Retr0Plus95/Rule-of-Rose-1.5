# 04 · Find values in memory

This is the quickest way into reverse engineering. You find a number while the game runs, then find the code that changes it.

## How PS2 memory works (just enough)

- The PS2's main CPU (the *Emotion Engine*, or EE) has **32 MB of RAM**, at addresses `0x00000000`–`0x01FFFFFF`.
- Game code and data usually start around `0x00100000`.
- Numbers are **little-endian**. They're often 32-bit integers or 32-bit floats.
- Objects like Jennifer, Brown and enemies live in **structs**: one base address plus fixed offsets (health at `+0x40`, for example). Once you find the struct, you find everything.

## Warm-up: confirm a known address

Before searching blind, try one address someone has already found. PCSX2's patch database notes that on `SLUS-21448` the 32-bit float at `0x002EA740` is Jennifer's run speed (and `0x002EA744` her run speed when tired).

1. Load save state 1 and open the debugger's memory view at `0x002EA740`.
2. Write down the value you see there. **That's the original run speed, which nobody has recorded yet.** Show it as a float.
3. Change it to a slightly bigger float and run around. Jennifer should be faster.
4. Set a **memory read breakpoint** on it and start running. The instruction that stops is part of the movement code: note its address.
5. Add what you learned to [re/notes/memory-map.md](../re/notes/memory-map.md) and set the confidence to `likely`.

## Example: finding Jennifer's health

Health is shown in the game only as Jennifer's condition, not as a number, so you search by *change*.

1. Load save state 3 (one enemy).
2. Open PCSX2's debugger (**Debug → Open Debugger**) and go to its memory search.
3. Search for an **unknown initial value** of type 32-bit (try integer first, then float).
4. Let the enemy hit Jennifer once. Search for **decreased value**.
5. Don't get hit, and search for **unchanged value**.
6. Repeat steps 4–5 until only a few addresses remain.
7. Test each one: change it in the memory view and watch whether Jennifer's condition changes, or whether she dies at once when it's set to 0.

If integer searches lead nowhere, repeat with **float**. Many PS2 games store health as a float.

## From a value to the code

1. In the debugger, set a **memory write breakpoint** on the health address.
2. Get hit. The game pauses on the instruction that writes the new health.
3. Note the **function address** around that instruction. This is the damage function, or close to it.
4. Open that address in Ghidra ([06-ghidra.md](06-ghidra.md)) and give it a name, like `Jennifer_ApplyDamage`.

From there you can work outward. The function that calls the damage function decides when a hit lands. Hit-stun is usually set nearby.

## What to look for first

These are listed in the order that unlocks the most 1.5 Lite patches.

| Value | Search tip | Unlocks |
|---|---|---|
| Jennifer health | decreases when hit | damage feedback, difficulty |
| Jennifer state | a small integer that changes when you run, attack or get hurt | stunlock fix, recovery tuning |
| A state timer | counts down or up during an attack or a stagger | attack speed, hit-stun cap |
| Position X/Y/Z | three floats that change when you move | movement speed, collision |
| Rotation | a float that changes when you turn | turn speed |
| Enemy health | decreases when you hit an enemy | weapon damage |
| Equipped weapon ID | changes when you switch weapons | weapon table, restoring cut weapons |
| Brown's state | changes between follow, stay and find | Brown commands |

## Write it down

Every verified finding goes in `re/notes/memory-map.md`, using the template there. Always include:

- the game version (`SLUS-21448`)
- the address, or base plus offset for structs
- the type (`u32`, `f32`…)
- how you verified it

Then open a pull request, or file the **Reverse-engineering finding** issue form.

Next: [05 · Writing patches](05-writing-patches.md).
