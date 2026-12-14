# C64 DTV

The C64 DTV (the "C64 Direct-to-TV" joystick) is a C64 on one chip with extras. Choose
**Commodore 64** as the machine and **C64 DTV** as the model in **File > New Project…** or
**Project > Project Settings…**. Projects run and debug in VICE's **x64dtv**.

## Programs

- They are C64 programs: BASIC starts at $0801 and everything on the C64 works.
- The starter `main.asm` says `.cpu dtv`, so Kick Assembler knows the DTV's extra
  instructions: **BRA** (branch always), **SAC** and **SIR** (choose the accumulator and the
  index register among the DTV's 16 registers).
- The extras are off until you write 1 to **$D03F**. Then, among others, the palette at
  **$D200-$D20F** sets each of the 16 C64 colors to any of 256 (bits 0-3 luminance, bits 4-7
  hue), and the DTV's 2 MB of RAM and its DMA and blitter become reachable.

## Debugging

As on the C64. When x64dtv starts, the DTV's built-in menu runs first; a breakpoint hit in
that code before your program is loaded is passed over.

## Graphics

The C64's modes and palette. The DTV's own graphics modes (8 bits per pixel and so on) aren't
in the graphics file formats.

## Sample

**DtvDemo** (Help > Open Sample Project) turns on the extras and steps the background's
palette entry through the DTV's 256 colors, with BRA for its loops. F5 stops at
`inc counter` when `counter` is 3.
