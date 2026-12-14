# Glossary

| Term | Meaning |
|---|---|
| **Active frames** | The frames of an attack during which it can hit |
| **Attack token** | A design pattern where only a limited number of enemies may attack at the same moment |
| **Branch delay slot** | On MIPS, the instruction right after a branch or jump always runs. Watch out for it when patching. |
| **CRC (PCSX2)** | A checksum of the game executable. PCSX2 uses it to tell game versions apart and to name patch files. |
| **EE** | Emotion Engine, the PS2's main CPU (a MIPS R5900 core) |
| **ELF** | The executable format. On the disc it's the file named in `SYSTEM.CNF`, for example `SLUS_214.48`. |
| **FMV** | Pre-rendered video cutscenes |
| **Game override** | A PS2Recomp feature: our C++ replaces a game function at a given address |
| **Ghidra** | A free reverse-engineering suite (disassembler and decompiler) |
| **GS** | Graphics Synthesizer, the PS2's graphics chip |
| **Hit-stun** | Time a character can't act after being hit |
| **I-frames** | Invulnerability frames: a window where the character can't be hit |
| **IOP** | Input/Output Processor, the PS2's second CPU, which handles sound, pads, disc and memory cards |
| **pnach** | PCSX2's patch and cheat file format |
| **Recovery** | The frames after an attack before the character can act again |
| **Start-up** | The frames between pressing attack and the attack becoming active |
| **Static recompilation** | Translating a program's machine code to another language (C++ here) ahead of time, rather than while it runs |
| **Stunlock** | Repeated hit-stun that leaves the player no chance to act |
| **Symbol map** | A list of names for addresses (our `re/symbols/` files) |
| **VU0 / VU1** | The PS2's vector units, used for maths and geometry |
| **Z-fighting** | Flickering when two surfaces sit at almost the same depth |
