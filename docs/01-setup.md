# 01 · Set up your tools

You don't need everything on day one. The table shows which tools each track needs.

| Tool | Needed for | Where to get it |
|---|---|---|
| Git | everything | <https://git-scm.com> |
| Python 3.10+ | the project's tools | <https://www.python.org> |
| PCSX2 (latest 2.x) | Tracks A and B | <https://pcsx2.net> |
| Your own PS2 BIOS dump | PCSX2 | dumped from **your own** console (see the PCSX2 docs) |
| Ghidra 12.x + a JDK | Track B | <https://ghidra-sre.org> |
| ghidra-emotionengine-reloaded | Track B | <https://github.com/chaoticgd/ghidra-emotionengine-reloaded/releases> |
| CMake 3.20+ and a C++20 compiler | Track C | PS2Recomp is mainly tested with MSVC (Visual Studio 2022) |
| 7-Zip (or any ISO reader) | getting the ELF off the disc image | <https://www.7-zip.org> |

## Step 1: Get the repository

```bash
git clone https://github.com/Retr0Plus95/Rule-of-Rose-1.5.git
cd Rule-of-Rose-1.5
python -m unittest discover -s tests      # should print OK
```

## Step 2: PCSX2

1. Install the latest stable PCSX2.
2. Dump the BIOS from your own PS2, following PCSX2's official guide, and point PCSX2 at it.
3. In **Settings → Interface**, turn on **Show Advanced Settings**. Some debugging options only appear with this on.
4. Find your PCSX2 user folder (on Windows it's usually `Documents\PCSX2`, or the `portable` folder for portable builds). You'll put patch files in its `cheats` folder later.

## Step 3: Ghidra with PS2 support

1. Install a JDK version that your Ghidra release supports (check Ghidra's release notes; Ghidra 12 needs a recent JDK such as 21).
2. Unzip Ghidra and run `ghidraRun` (`ghidraRun.bat` on Windows).
3. Download the **ghidra-emotionengine-reloaded** release zip that matches your exact Ghidra version. Don't unzip it.
4. In Ghidra: **File → Install Extensions → +**, pick the zip, then restart Ghidra.

## Step 4: C++ toolchain (Track C only)

- **Windows:** Visual Studio 2022 with the *Desktop development with C++* workload, plus CMake.
- **Linux:** a recent GCC or Clang with C++20 support, plus CMake and Ninja.
- Your CPU needs SSE4 (AVX is better). PS2Recomp uses these for vector maths.

## Step 5: Check it all works

```bash
python tools/check_repo.py     # "Repository check passed"
python tools/build_pnach.py    # builds dist/ (empty until patches exist)
```

Next: [02 · Dump your disc](02-dump-your-disc.md).
