# C128Demo

A Commodore 128 program for the 80-column screen, built with Kick Assembler. Its project's
machine is **Commodore 128** with the **80 columns** model (Project > Project Settings…), so
Build and Run use VICE's x128 with `-80col`, and BASIC 7.0 starts at $1C01.

It prints a message with the KERNAL, then draws a line of balls across row 10 of the VDC
screen, each in the next of the VDC's 16 colors.

1. Open it: Help > Open Sample Project > C128Demo.
2. Press Cmd+R (Build > Build and Run): x128 starts on the 80-column screen and runs it.
3. Press F5 (Debug > Start Debugging): it stops at line 61 (`inc counter`) when `counter` is
   3. Step with F10/F11, watch `counter` in the Watches dock, and press Shift+F5 to stop.

Things that differ from the C64:

- the VDC has its own 16K of RAM: the CPU writes a register number to $D600, waits for bit 7
  of $D600, then reads or writes $D601. Registers 18/19 are the address of the next byte,
  register 31 writes it;
- the screen is at $0000 in VDC RAM and the attributes (colors) at $0800; an attribute's bits
  0-3 are the color (R, G, B, intensity);
- the memory view shows the CPU's memory; VDC RAM is in the VDC memory view of the debugger.
