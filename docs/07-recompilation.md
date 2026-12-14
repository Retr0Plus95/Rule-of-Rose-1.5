# 07 · Native recompilation with PS2Recomp

> PS2Recomp is **experimental**. Its own README warns that VU and GS performance is still poor and that much of the hardware is only partly emulated. Expect black screens and crashes at first. That's normal, and fixing them is the job of Phase 4.

## What PS2Recomp does

1. **`ps2xAnalyzer`** (or Ghidra plus `ExportPS2Functions.java`) finds every function in the game's ELF.
2. **`ps2xRecomp`** reads a TOML config and the ELF, decodes the MIPS R5900 instructions, and writes C++.
3. **`ps2xRuntime`** provides memory, syscalls, hardware emulation and function registration. The generated C++ is linked against it.
4. **`ps2xIOP`** runs the game's IOP modules (sound, disc and pad drivers), with high-level fallbacks.

For retail games without symbols, like ours, the recommended route is the **Ghidra workflow**.

## Planned folder layout

```
recomp/
├─ external/PS2Recomp/          git submodule (added in Phase 4)
├─ config/
│  └─ rule-of-rose.toml         our recompiler config (an example is committed now)
├─ src/
│  └─ overrides/                our C++ that replaces game functions (the 1.5 code)
└─ build/                       generated C++ and binaries, git-ignored and never committed
```

## Step by step (Phase 4)

### 1. Add PS2Recomp

```bash
git submodule add https://github.com/ran-j/PS2Recomp recomp/external/PS2Recomp
git submodule update --init --recursive
```

### 2. Build the recompiler

```bash
cmake -S recomp/external/PS2Recomp -B recomp/build/ps2recomp
cmake --build recomp/build/ps2recomp --config Release
```

### 3. Export the function list from Ghidra

1. Open your Ghidra project (see [06-ghidra.md](06-ghidra.md)) and import `re/symbols/SLUS-21448.txt`.
2. In the Script Manager, add PS2Recomp's `ps2xRecomp/tools/ghidra/` folder as a script directory.
3. Run `ExportPS2Functions.java`. Save the output to `recomp/build/ghidra/` (git-ignored).

### 4. Configure

Copy `recomp/config/rule-of-rose.toml.example` to `recomp/config/rule-of-rose.toml`, then set the paths to **your** ELF and to the Ghidra export. Always check key names against the upstream README, since PS2Recomp changes quickly. The main keys are:

| Key | Purpose |
|---|---|
| `input` | path to your `SLUS_214.48` |
| `ghidra_output` | the function map exported from Ghidra |
| `output` | where the generated C++ goes (`recomp/build/generated`) |
| `single_file_output` | one big file, or one file per function |
| `patch_syscalls` | upstream recommends leaving this `false` |
| `stubs` | functions to replace with runtime stubs (supports `name@0xADDRESS`) |
| `skip` | functions not to recompile (they become explicit TODOs) |

### 5. Recompile and build

```bash
recomp/build/ps2recomp/<path-to>/ps2_recomp recomp/config/rule-of-rose.toml
```

Then build the generated output together with `ps2xRuntime`. The exact CMake steps will live in `tools/build/` once the first boot works.

### 6. Iterate to a boot

Run it, see where it crashes, and fix the cause: stub a function, skip one, or fix the runtime. Log every change in `recomp/NOTES.md`. When a runtime fix is general, send it upstream to PS2Recomp too.

## Writing 1.5 code: game overrides

Game overrides are how 1.5 replaces the original combat, movement, Brown and camera logic. In PS2Recomp they're runtime-side modules. They run while the ELF loads, and they rebind game functions by address for one specific build:

- `PS2_REGISTER_GAME_OVERRIDE(name, elfName, entry, crc32, applyFn)` registers an override module for one exact ELF.
- `ps2_game_overrides::bindAddressHandler(runtime, addr, "handler")` points a game function's address at our handler.
- Both are declared in `ps2xRuntime/include/game_overrides.h` upstream.

Overrides are tied to one build. Addresses don't carry over between regions, which is another reason to start with NTSC-U only.

### Override rules for this project

1. **Each override can be turned off.** It reads its option (see [design/options.md](../design/options.md)) and calls the original function when the option is set to *Original*.
2. **One system per file:** `src/overrides/movement.cpp`, `combat.cpp`, `aiming.cpp`, `brown.cpp`, `weapons.cpp`, `camera.cpp`.
3. **Read and write game structs through the layouts documented in `re/notes/`.** Don't use magic offsets inline.
4. **Never copy generated code into `src/`.** Write new code against the documented behaviour.

## Reference projects

Other PS2Recomp ports use the same layout and are worth studying, for example community recompilations of Gitaroo Man and Dragon Ball Z: Budokai Tenkaichi 3. Search GitHub for `PS2Recomp`.
