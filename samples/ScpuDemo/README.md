# ScpuDemo

A program for a C64 with a SuperCPU, built with Kick Assembler. Its project's machine is
**Commodore 64** with the **SuperCPU** model (Project > Project Settings…), so Build and Run
use VICE's xscpu64.

It counts how many times a short loop runs while the raster draws 100 lines, in turbo and at
1 MHz in turn, and shows the count in hex (T: turbo, 1: 1 MHz).

1. Open it: Help > Open Sample Project > ScpuDemo.
2. Press Cmd+R (Build > Build and Run): xscpu64 starts and runs it.
3. Press F5 (Debug > Start Debugging): it stops at line 31 (`inc counter`) when `counter` is
   3. Step with F10/F11, watch `counter` in the Watches dock, and press Shift+F5 to stop.

Things that differ from the C64:

- Kick Assembler has no 65816 instructions: this is 6502 code, which the SuperCPU runs up to
  20 times faster;
- writing to $D07B turns the turbo on, to $D07A back to 1 MHz.
