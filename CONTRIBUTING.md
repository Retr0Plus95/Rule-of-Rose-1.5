# Contributing

Thank you for wanting to help. You don't need to be an expert. This project is a place to learn PS2 reverse engineering on a game we love.

## Ground rules

1. **Never commit game files.** Read [LEGAL.md](LEGAL.md). CI will block the obvious cases, but it can't catch everything.
2. **Always name the version.** Every address belongs to one game version. Write `SLUS-21448 @ 0x0012ABCD`, never just `0x0012ABCD`.
3. **Show your evidence.** Say how you found something (memory search, breakpoint, Ghidra string reference) so someone else can check it.
4. **Respect the original.** Read [design/vision.md](design/vision.md) before proposing gameplay changes.
5. Be kind. See [CODE_OF_CONDUCT.md](CODE_OF_CONDUCT.md).

## Ways to help

| You are… | Start with | Good first tasks |
|---|---|---|
| **A player or tester** | [docs/03-pcsx2-baseline.md](docs/03-pcsx2-baseline.md), [docs/09-testing.md](docs/09-testing.md) | Record attack timings frame by frame, make save states at key fights, test patches |
| **A reverse engineer** (or want to become one) | [docs/04-finding-values.md](docs/04-finding-values.md), [docs/06-ghidra.md](docs/06-ghidra.md) | Find Jennifer's health and position, rename functions from assertion strings |
| **A C++ developer** | [docs/07-recompilation.md](docs/07-recompilation.md) | Help get the native build booting, write function overrides |
| **An artist** | [docs/08-graphics.md](docs/08-graphics.md) | Tune the local upscale pipeline, make original UI and HUD art |
| **A designer** | [design/](design/) | Turn design docs into exact numbers once timings are measured |
| **A writer** | [docs/](docs/) | Improve guides, add screenshots of *tools* (not of the game) |

## Reporting a finding

Use the **Reverse-engineering finding** issue form. Include:

- Game version (serial and CRC)
- Address(es) and data type
- What it does, and how sure you are (`guess`, `likely`, `verified`)
- How you found it

When a finding is verified, add it to `re/notes/memory-map.md` and, if it's a function, to `re/symbols/<SERIAL>.txt` in a pull request.

## Submitting a patch module

1. Follow [docs/05-writing-patches.md](docs/05-writing-patches.md).
2. Put the module in `patches/<SERIAL>/<category>/<name>.pnach`.
3. Run `python tools/build_pnach.py` and `python tools/check_repo.py`.
4. Open a pull request using the template, and say what you tested.

## Pull requests

- Keep each pull request to one topic.
- Commit messages start with an area: `re:`, `patch:`, `recomp:`, `docs:`, `design:`, `tools:`, `ci:`.
- CI must pass.
- Gameplay changes need a short before/after description, and ideally a frame count.

## Licensing of contributions

By contributing, you agree that your contribution is released under the project's [GPL-3.0 license](LICENSE), and that it contains no material you don't have the right to share.
