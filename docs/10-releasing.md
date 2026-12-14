# 10 · Releasing

## Version numbers

| Release | Version | Contents |
|---|---|---|
| 1.5 Lite | `v0.1.x-lite` | `SLUS-21448_F3FD313E.pnach` with all `tested` modules |
| Graphics pack | `v0.2.x-graphics` | patches plus texture pipeline scripts |
| Native previews | `v0.5.x-native` | source and build scripts only, no binaries containing game code |
| Rule of Rose 1.5 | `v1.0.0` | full build pipeline, launcher, options menu |

## Release checklist

1. [ ] All CI checks pass on `main`
2. [ ] The release test ([09-testing.md](09-testing.md)) is done by two testers
3. [ ] `python tools/build_pnach.py` produces the release `.pnach`
4. [ ] `CHANGELOG.md` is updated: what changed, who did it, known issues
5. [ ] Tag the release: `git tag v0.1.0-lite && git push --tags`
6. [ ] Create a GitHub Release and attach **only** files built from this repository (the `.pnach`, scripts)
7. [ ] Release notes say clearly: *requires your own copy of the game*

## What can be attached to a release

| Allowed | Never allowed |
|---|---|
| `.pnach` patch files | Disc images, ELF files, any file from the disc |
| Our scripts and tools | BIOS files |
| Our source code | Native builds that contain recompiled game code |
| Documentation, original art | Upscaled or edited game textures, audio or video |

For the native build, players run the build pipeline themselves with their own disc image. A native release is therefore a *recipe*, not a finished game.
