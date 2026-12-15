# 07 · Native recompilation with PS2Recomp

> PS2Recomp is **experimental**. Its own README warns that VU and GS performance is still poor and that much of the hardware is only partly emulated. Expect black screens and crashes at first. That's normal, and fixing them is the job of Phase 4.

## What PS2Recomp does

1. **`ps2xAnalyzer`** (or Ghidra plus `ExportPS2Functions.java`) finds every function in the game's ELF.
2. **`ps2xRecomp`** reads a TOML config and the ELF, decodes the MIPS R5900 instructions, and writes C++.
3. **`ps2xRuntime`** provides memory, syscalls, hardware emulation and function registration. The generated C++ is linked against it.
4. **`ps2xIOP`** runs the game's IOP modules (sound, disc and pad drivers), with high-level fallbacks.

For retail games without symbols, like ours, the recommended route is the **Ghidra workflow**.

## Folder layout

```
recomp/
├─ external/PS2Recomp/          git submodule, pinned to a tested commit
├─ config/
│  └─ rule-of-rose.toml         our recompiler config (an example is committed)
├─ src/
│  └─ overrides/                our C++ that replaces game functions (the 1.5 code)
└─ build/                       generated C++ and binaries, git-ignored and never committed
```

## Step by step (Phase 4)

### 1. Get PS2Recomp

PS2Recomp is already a submodule of this repository, pinned to a commit we've built and tested. After cloning this repo, run:

```bash
git submodule update --init --depth 1 recomp/external/PS2Recomp
```

When we move to a newer PS2Recomp, we rebuild, rerun its tests, and only then update the pin.

### 2. Build the recompiler and the runtime

**Tested:** Ubuntu 24.04, GCC 13, CMake 3.28, PS2Recomp commit `a25c97a` (December 2026). Everything builds in about 2 minutes on 4 cores, and all 544 of PS2Recomp's own tests pass. Upstream tests mainly with Visual Studio on Windows, so Windows works too.

On Ubuntu or Debian, install the build dependencies first:

```bash
sudo apt install build-essential cmake ninja-build pkg-config libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev libgl1-mesa-dev libxkbcommon-dev libwayland-dev libavcodec-dev libavformat-dev libavutil-dev libswresample-dev libswscale-dev
```

Then build. `PS2X_BUILD_STUDIO=OFF` skips PS2Recomp's GUI editor, which we don't need:

```bash
cmake -S recomp/external/PS2Recomp -B recomp/build/ps2recomp -G Ninja -DCMAKE_BUILD_TYPE=Release -DPS2X_BUILD_STUDIO=OFF
```

```bash
cmake --build recomp/build/ps2recomp -j
```

Check that it works by running PS2Recomp's tests:

```bash
recomp/build/ps2recomp/ps2xTest/ps2x_tests
```

You now have these programs in `recomp/build/ps2recomp/`:

| Program | What it does |
|---|---|
| `ps2xRecomp/ps2_recomp` | The recompiler: config plus ELF in, C++ out |
| `ps2xAnalyzer/ps2_analyzer` | Quick function finder, a fallback when you have no Ghidra export |
| `ps2xRuntime/ps2EntryRunner` | The runtime that runs the recompiled game |
| `ps2xTest/ps2x_tests` | PS2Recomp's own tests |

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

Run the recompiler on your config:

```bash
recomp/build/ps2recomp/ps2xRecomp/ps2_recomp recomp/config/rule-of-rose.toml
```

This writes C++ to `recomp/build/generated/`. PS2Recomp's runtime compiles every `.cpp` file in its `ps2xRuntime/src/runner/` folder into `ps2EntryRunner`, so copy the generated files there and rebuild:

```bash
cp recomp/build/generated/*.cpp recomp/external/PS2Recomp/ps2xRuntime/src/runner/
```

```bash
cmake --build recomp/build/ps2recomp -j --target ps2EntryRunner
```

Then start it with **your** executable:

```bash
recomp/build/ps2recomp/ps2xRuntime/ps2EntryRunner /path/to/your/SLUS_214.48
```

> **The generated C++ is made from the game's code.** It must never be committed, neither here nor inside the submodule. `recomp/build/` is git-ignored; files you copy into the submodule only live on your machine. A script that does this step for you will come once the first boot works.

### 6. Iterate to a boot

Run it, see where it crashes, and fix the cause: stub a function, skip one, or fix the runtime. Log every change in `recomp/NOTES.md`. When a runtime fix is general, send it upstream to PS2Recomp too.

## Writing 1.5 code: game overrides

Game overrides are how 1.5 replaces the original combat, movement, Brown and camera logic. In PS2Recomp they're runtime-side modules. They run while the ELF loads, and they rebind game functions by address for one specific build:

- `PS2_REGISTER_GAME_OVERRIDE(name, elfName, entry, crc32, applyFn)` registers an override module for one exact ELF. `entry` is the ELF entry point and `crc32` is the CRC32 of the whole ELF file. `python tools/pcsx2_crc.py SLUS_214.48` prints both, as `elf_entry` and `file_crc32`.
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
