# Patches (Track A: 1.5 Lite)

```
patches/
├─ _template/example.pnach      copy this to start a new module (never built)
└─ SLUS-21448/                  one folder per game serial
   ├─ game.txt                  serial, PCSX2 CRC, title
   ├─ combat/  movement/  aiming/  brown/  weapons/  graphics/  fixes/
   │    └─ <short-name>.pnach   one module per file
```

- How to write a module: [docs/05-writing-patches.md](../docs/05-writing-patches.md)
- Build everything: `python tools/build_pnach.py` (writes `dist/SLUS-21448_F3FD313E.pnach`)

**No modules exist yet.** The first ones depend on Phase 1 findings. Check the issues labelled `phase-1` to help.
