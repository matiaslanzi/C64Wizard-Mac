# C64 memory map

The C64 has 64 KB of RAM. ROMs and I/O chips are switched in over parts of it, controlled by the
6510's port at address `$01`.

For every address in detail, see the interactive
[Commodore Navigator memory map](https://commodorenavigator.com/memory-map.html), for example
[$D020, the border color](https://commodorenavigator.com/memory-map.html#/addr/D020).

In the source editor, **Option-click** an address (`$d020`, `53280`, `POKE 53280,0`) to open
that page of the memory map straight from your code. See [The C64Wizard window](interface.md).

## Overview

| Range | Normally holds |
|---|---|
| `$0000`–`$0001` | the 6510's I/O port: memory configuration (`$01`) |
| `$0002`–`$00ff` | zero page: fast variables, many used by BASIC and the KERNAL |
| `$0100`–`$01ff` | the CPU stack |
| `$0200`–`$03ff` | KERNAL and BASIC work area, vectors |
| `$0400`–`$07e7` | screen memory (40x25 characters) |
| `$07f8`–`$07ff` | sprite pointers |
| `$0801`–`$9fff` | BASIC program area: your program loads at `$0801` |
| `$a000`–`$bfff` | BASIC ROM (RAM underneath) |
| `$c000`–`$cfff` | free RAM, a popular place for code and data |
| `$d000`–`$d3ff` | VIC-II, the video chip |
| `$d400`–`$d7ff` | SID, the sound chip |
| `$d800`–`$dbff` | color RAM (a color for each screen cell, low 4 bits) |
| `$dc00`–`$dcff` | CIA 1: keyboard, joysticks, timers, IRQ |
| `$dd00`–`$ddff` | CIA 2: serial bus, VIC bank, timers, NMI |
| `$de00`–`$dfff` | I/O 1 and 2, for cartridges |
| `$e000`–`$ffff` | KERNAL ROM (RAM underneath) |
| `$fffa`–`$ffff` | NMI, RESET and IRQ vectors |

## Memory configuration ($01)

| Value | `$a000` | `$d000` | `$e000` |
|---|---|---|---|
| `$37` (default) | BASIC | I/O | KERNAL |
| `$36` | RAM | I/O | KERNAL |
| `$35` | RAM | I/O | RAM |
| `$34` | RAM | RAM | RAM |
| `$33` | BASIC | character ROM | KERNAL |

Writes always go to the RAM underneath a ROM. Turn interrupts off (`sei`) before switching the
KERNAL out.

## Most used VIC-II registers

| Address | What it does |
|---|---|
| `$d000`–`$d00f` | sprite 0–7 X and Y positions |
| `$d010` | bit 8 of each sprite's X position |
| `$d011` | control: bit 7 is bit 8 of the raster line, bit 5 bitmap mode, bit 4 screen on, bits 0–2 vertical scroll |
| `$d012` | raster line (read), raster IRQ line (write) |
| `$d015` | sprites on |
| `$d016` | control: bit 4 multicolor mode, bits 0–2 horizontal scroll |
| `$d017` | sprites expanded vertically |
| `$d018` | screen address (bits 4–7, ×$400) and charset or bitmap address (bits 1–3, ×$800) within the VIC bank |
| `$d019` / `$d01a` | interrupt status / interrupt enable |
| `$d01b` | sprites behind the background |
| `$d01c` | multicolor sprites |
| `$d01d` | sprites expanded horizontally |
| `$d01e` / `$d01f` | sprite-sprite / sprite-background collisions |
| `$d020` | border color |
| `$d021` | background color |
| `$d022` / `$d023` | multicolor 1 / 2 for characters |
| `$d025` / `$d026` | sprite multicolor 1 / 2 |
| `$d027`–`$d02e` | sprite 0–7 colors |

The VIC-II sees one 16 KB bank at a time, chosen by bits 0–1 of `$dd00` (`%11` is bank 0,
`$0000`–`$3fff`, the default). In banks 0 and 2 it sees the character ROM at `$1000`–`$1fff`
instead of RAM.

## Colors

| # | Color | # | Color |
|---|---|---|---|
| 0 | black | 8 | orange |
| 1 | white | 9 | brown |
| 2 | red | 10 | light red |
| 3 | cyan | 11 | dark grey |
| 4 | purple | 12 | grey |
| 5 | green | 13 | light green |
| 6 | blue | 14 | light blue |
| 7 | yellow | 15 | light grey |

## Useful KERNAL routines

| Address | Name | What it does |
|---|---|---|
| `$ffd2` | CHROUT | prints the PETSCII character in A |
| `$ffe4` | GETIN | reads a key into A (0 if none) |
| `$ffba` | SETLFS | sets file number (A), device (X) and secondary address (Y) |
| `$ffbd` | SETNAM | sets the file name: length in A, address in X (low) and Y (high) |
| `$ffd5` | LOAD | loads a file (A = 0), the start address in X/Y |
| `$ffd8` | SAVE | saves memory to a file |
| `$e544` | | clears the screen |
