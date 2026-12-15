# recomp/ (Track C: native build)

Status: **Phase 4 started.** PS2Recomp is added and builds; next is the Ghidra export of the game's functions. The guide is [docs/07-recompilation.md](../docs/07-recompilation.md).

```
recomp/
├─ config/rule-of-rose.toml.example   recompiler config template (copy to rule-of-rose.toml, which is git-ignored)
├─ src/overrides/                     our C++ game overrides: the 1.5 gameplay code
├─ external/PS2Recomp/                PS2Recomp submodule, pinned to a tested commit
└─ build/                             generated code and binaries (git-ignored, never committed)
```

Generated C++ is made from the game's code, so it stays on your machine.
