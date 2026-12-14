# Symbol maps

One file per game version: `<SERIAL>.txt`. The format is the one read by Ghidra's bundled **ImportSymbolsScript.py**:

```
Jennifer_ApplyDamage 0x0012ABCD f
g_Jennifer 0x003F0000 l
```

- `f` = function, `l` = label (data). One symbol per line, single spaces.
- **No comments and no blank lines**, because Ghidra's script would choke on them. Put explanations in `re/notes/`.
- Names follow the conventions in [docs/06-ghidra.md](../../docs/06-ghidra.md).
- Only add **verified** symbols. Guesses go in an issue first.
- `python tools/check_repo.py` checks the format, duplicate names, duplicate addresses and the address range.

Load it in Ghidra: **Window → Script Manager → ImportSymbolsScript.py**, then pick the file.
