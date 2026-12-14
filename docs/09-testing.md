# 09 · Testing

A gameplay change is only finished when it has been tested. Test it on its own, together with the other modules, and through the whole game.

## Levels of testing

| Level | When | Who |
|---|---|---|
| **Smoke test** | Every change | The author |
| **Module test** | Before changing `@status` to `tested` | Author plus one other person |
| **Release test** | Before every release | At least two testers, a full playthrough |

## Smoke test (5 minutes)

- [ ] The game boots with the module on
- [ ] Load save states 1–4 (see [03-pcsx2-baseline.md](03-pcsx2-baseline.md))
- [ ] The change does what its description says
- [ ] Nothing obviously breaks: movement, attacking, Brown following, opening the menu, saving

## Module test

- [ ] Everything in the smoke test
- [ ] The module works with every other `tested` module enabled
- [ ] It works with every weapon type it can affect
- [ ] It works in a boss fight
- [ ] It works after loading a memory card save, not only a save state
- [ ] Before and after, measured in frames where it applies, written in the pull request

## Release test (full playthrough)

Use the issue template **Release test**, one per tester.

- [ ] Every chapter from start to end
- [ ] Every boss
- [ ] Both endings reached (use memory card saves from before the final choice)
- [ ] Optional content: trades, extra weapons, extra items found with Brown
- [ ] No soft-locks: doors, scripted fights and Brown's find targets all work
- [ ] Settings combinations: all modules on; only combat modules; only movement modules

## Writing down timings

Use `re/notes/timings.md`. Measure in frames at 30 fps unless stated otherwise, and count from the first frame of input.

| Weapon | Action | Start-up | Active | Recovery | Notes |
|---|---|---|---|---|---|
| (name) | attack 1 | ? | ? | ? | |
