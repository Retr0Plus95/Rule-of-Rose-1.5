# recomp/ (Track C: native build)

Status: **waiting for Phase 4**. The guide is [docs/07-recompilation.md](../docs/07-recompilation.md).

```
recomp/
├─ config/rule-of-rose.toml.example   recompiler config template (copy to rule-of-rose.toml, which is git-ignored)
├─ src/overrides/                     our C++ game overrides: the 1.5 gameplay code
├─ external/PS2Recomp/                submodule, added in Phase 4
└─ build/                             generated code and binaries (git-ignored, never committed)
```

Generated C++ is made from the game's code, so it stays on your machine.
