# DtvDemo

A program for the C64 DTV built with Kick Assembler, with the DTV's CPU (`.cpu dtv`). Its
project's machine is **Commodore 64** with the **C64 DTV** model (Project > Project
Settings…), so Build and Run use VICE's x64dtv.

It turns on the DTV's extra registers and steps the background's palette entry through the
DTV's 256 colors; its loops use the DTV's BRA (branch always) instruction.

1. Open it: Help > Open Sample Project > DtvDemo.
2. Press Cmd+R (Build > Build and Run): x64dtv starts and runs it.
3. Press F5 (Debug > Start Debugging): it stops at line 36 (`inc counter`) when `counter` is
   3. Step with F10/F11, watch `counter` in the Watches dock, and press Shift+F5 to stop.

Things that differ from the C64:

- writing 1 to $D03F turns on the DTV's extras;
- $D200-$D20F is the palette: each of the 16 C64 colors can be any of 256 (bits 0-3
  luminance, bits 4-7 hue).
