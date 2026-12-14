# VIC-20

Choose **VIC-20** as the machine in **File > New Project…** or **Project > Project
Settings…**, and the memory expansion the program needs.

## Memory

| Memory | BASIC starts at | Screen | Color RAM | xvic option |
|---|---|---|---|---|
| Unexpanded (3.5K) | $1001 | $1E00 | $9600 | `-memory none` |
| +3K | $0401 | $1E00 | $9600 | `-memory 3k` |
| +8K | $1201 | $1000 | $9400 | `-memory 8k` |
| +16K | $1201 | $1000 | $9400 | `-memory 16k` |
| +24K | $1201 | $1000 | $9400 | `-memory 24k` |

The starter `main.asm` puts `BasicUpstart` at the right address for the expansion; a BASIC
file is built with petcat `-w2 -l <address>`, so it loads where the VIC-20 expects it.

## Running and debugging

Run and Debug use **xvic**, VICE's VIC-20 emulator, from the same folder as x64sc. It starts
with the project's `-memory` option. Everything in [the debugger](debugger.md) works as on
the C64: breakpoints (with conditions), stepping, registers, memory, watches and watchpoints.
Open **Vic20Demo** (Help > Open Sample Project) and press F5 to try it.

## Graphics

- **Charset editor**: mode *VIC-20 8x8* or *VIC-20 8x16*. As on the C64, a character with a
  color of 8-15 is multicolor. Its pixel pairs are: 00 background, 01 border, 10 the
  character's color (0-7) and 11 the auxiliary color. The border and character colors have
  3 bits (0-7); background and auxiliary have 16.
- **Character screen editor**: mode *VIC-20 8x8* (22x23 by default) or *VIC-20 8x16*.
- The VIC-20 palette is used throughout. Export writes raw characters (8 or 16 bytes each)
  for a 1 KB boundary the VIC can see, such as $1C00 (set the low nibble of $9005).

## Registers worth knowing

- `$900F`: background color (bits 4-7), normal/inverted (bit 3), border color (bits 0-2).
- `$9005`: where the VIC reads the screen (bits 4-7) and the characters (bits 0-3).
- `$900E`: auxiliary color (bits 4-7) and volume (bits 0-3).
