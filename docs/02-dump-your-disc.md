# 02 · Dump your own disc

Everything in this project starts from a disc image you made yourself from a disc you own.

## Step 1: Make an ISO

You need a PC with a DVD drive (USB drives work fine).

- **Windows:** use a disc-imaging tool such as ImgBurn (*Create image file from disc*) and save as `.iso`.
- **Linux:** find the drive (usually `/dev/sr0`) and run
  ```bash
  dd if=/dev/sr0 of=RuleOfRose.iso bs=2048 status=progress
  ```
- **macOS:** use Disk Utility (*New Image → from disc*, format *DVD/CD master*), then rename `.cdr` to `.iso`.

Keep the ISO **outside** this repository folder. A good spot is something like `~/games/rule-of-rose/RuleOfRose.iso`.

## Step 2: Check the dump

Compare your ISO's hash with the entry for your region in the [Redump](http://redump.org) database. If it matches, your dump is perfect. If it doesn't, clean the disc and dump again.

## Step 3: Get the executable (ELF)

1. Open the ISO with 7-Zip, or mount it.
2. Open `SYSTEM.CNF`. The `BOOT2` line names the executable. For the North American release it follows the usual pattern, `SLUS_214.48`.
3. Copy that file out, again **outside** this repository.

## Step 4: Identify your version

```bash
python tools/pcsx2_crc.py ~/games/rule-of-rose/SLUS_214.48
```

The tool prints the PCSX2 CRC (the same number PCSX2 shows when the game boots) and a SHA-256 hash. The NTSC-U release should print `F3FD313E`, the PAL release `52585249` and the Japanese release `72588D1A`.

If you get a different value for a known serial, please open an issue with the serial, the CRC and the SHA-256. Never attach the file itself. It may be a different revision, and patches are tied to exact versions.

## Which version should you use?

Start with **NTSC-U `SLUS-21448`**. All addresses in this project refer to it unless a file says otherwise. Ports to PAL and NTSC-J come later, and need a converted address for every patch.

Next: [03 · PCSX2 baseline](03-pcsx2-baseline.md).
