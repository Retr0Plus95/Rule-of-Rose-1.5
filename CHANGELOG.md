# Changelog

All notable changes to this project are listed here.

## Unreleased

### Added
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
