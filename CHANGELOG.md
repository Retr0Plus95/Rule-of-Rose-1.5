# Changelog

All notable changes to this project are listed here.

## Unreleased

### Added
- `design/2027-vision.md`: what to fix first to bring in new players, and which phase delivers what
- `tools/pcsx2_crc.py` also prints the file CRC32 and ELF entry point that PS2Recomp game overrides are matched on
- `.recomp.json`, so recompilation project lists can find this project
- PS2Recomp added as a submodule (`recomp/external/PS2Recomp`, commit `a25c97a`), with tested Linux build steps in `docs/07-recompilation.md`
- PCSX2 CRCs for the PAL (`52585249`) and NTSC-J (`72588D1A`) versions, in the README and `tools/pcsx2_crc.py`
- First memory-map leads, from PCSX2's patch database (run speed, camera distance, draw distance, film grain, widescreen)
- Graphics task: fix the NTSC-U widescreen patch that breaks the airship map
- Project foundation: README, roadmap, legal policy, contributing guide
- Step-by-step guides (`docs/00`–`docs/10`), glossary, FAQ
- Design documents: vision, combat, movement, aiming, Brown, weapons, graphics, options
- `tools/pcsx2_crc.py`: identify the game version from your own executable
- `tools/build_pnach.py`: build patch modules into PCSX2 patch files
- `tools/check_repo.py`: block game files, validate symbol maps
- CI workflow, issue forms, pull request template
