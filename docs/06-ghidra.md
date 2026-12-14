# 06 · Reverse engineering in Ghidra

## Step 1: Create the project

1. **File → New Project → Non-Shared Project.** Put it outside this repository, for example `~/re/rule-of-rose/`.
2. **File → Import File** → your `SLUS_214.48`. Ghidra should detect a MIPS R5900 / PS2 ELF once the Emotion Engine extension is installed.
3. Open it in the CodeBrowser and let auto-analysis run with the default options. This takes a while.

The Ghidra project contains the whole game. Never commit it.

## Step 2: Use the game's own hints

According to The Cutting Room Floor, the game was compiled with **assertions enabled**. The executable contains developer messages and **source filenames**, plus a GCC segment table with **mangled C++ class and method names**. The base 3D engine appears to be called `dog`, and moving objects are `DogActor`s.

That's a huge head start:

1. **Window → Defined Strings.** Filter for `.c`, `.cpp`, `.h` and `assert`.
2. For each source filename, look at the references (**References → Show References to**). The functions that use it belong to that source file. Rename them with a prefix, like `Player_` or `Enemy_`.
3. Look for mangled names (they start with `_Z` or use the older GCC 2.x mangling style). Ghidra's demangler can turn them back into `Class::Method` names. Use them to rebuild the class hierarchy, starting with `DogActor` and whatever derives from it.

## Step 3: Bring in what PCSX2 found

Every address you found in [04-finding-values.md](04-finding-values.md) can be named in Ghidra:

- **Data:** go to the address, press `L`, and give it a name like `g_Jennifer`.
- **Structs:** in the **Data Type Manager**, create a struct such as `JenniferActor` with the fields you know. Apply it to the address. Unknown parts can stay as `undefined` padding.

## Step 4: Share the map, not the code

We share **names and addresses**. Ghidra comes with a script for exactly this.

- `re/symbols/SLUS-21448.txt` uses the format read by Ghidra's bundled **ImportSymbolsScript.py**. Each line is `name address [f|l]`, where `f` is a function and `l` is a label:
  ```
  Jennifer_ApplyDamage 0x0012ABCD f
  g_Jennifer 0x003F0000 l
  ```
- To load the shared map: **Window → Script Manager**, run `ImportSymbolsScript.py`, and pick the file.
- To contribute: add your verified names to the file, run `python tools/check_repo.py` (it checks the format and looks for duplicate names), and open a pull request.

Never paste decompiled C or disassembly from the game into issues, docs or pull requests. Describe what a function does in your own words instead, as in `re/notes/memory-map.md`.

## Step 5: Name things consistently

| Kind | Style | Example |
|---|---|---|
| Functions | `Area_VerbNoun` | `Player_UpdateAttack`, `Brown_StartFind` |
| Globals | `g_` + name | `g_PadState` |
| Structs | `PascalCase` | `JenniferActor`, `WeaponDef` |
| Unknown but related | `Area_Unk_<addr>` | `Enemy_Unk_00145A20` |
| Original names from strings | keep them exactly | (whatever the game calls them) |

## Step 6: Priority targets

These are, in order, the functions Phase 2 and Phase 5 need:

1. Pad (controller) read, and the mapping from buttons to actions
2. Jennifer's per-frame update and her state machine
3. Attack start, hit detection and damage
4. Hurt, stagger and knockdown
5. Enemy per-frame update and attack decision
6. Brown's AI update and command handling
7. Camera zone switching, and how stick input becomes a movement direction
8. Weapon and item tables
9. The main loop and frame timing

Each of these becomes a game override in Track C. See [07-recompilation.md](07-recompilation.md).

## Exporting for PS2Recomp

PS2Recomp has a Ghidra script, `ExportPS2Functions.java` (found at `ps2xRecomp/tools/ghidra/` in the PS2Recomp repository). It exports the function list that the recompiler needs for retail games without symbols. Run it from the Script Manager after importing our symbol map, so the generated code uses our names.
