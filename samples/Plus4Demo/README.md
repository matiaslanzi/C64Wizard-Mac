# Plus4Demo

A Commodore Plus/4 program built with Kick Assembler. Its project's machine is **Plus/4 and
C16** (Project > Project Settings…), so Build and Run use VICE's xplus4, and BASIC 3.5 starts
at $1001. Choose the **C16** model to run it on a C16: it fits in 16K.

It fills eight rows with the TED's colors, a row per luminance, then steps the border
through all 128 color bytes.

1. Open it: Help > Open Sample Project > Plus4Demo.
2. Press Cmd+R (Build > Build and Run): xplus4 starts and runs it.
3. Press F5 (Debug > Start Debugging): it stops at line 45 (`inc counter`) when `counter` is
   3. Step with F10/F11, watch `counter` in the Watches dock, and press Shift+F5 to stop.

Things that differ from the C64:

- a TED color byte is luminance * 16 + color: 16 colors in 8 luminances;
- the screen is at $0C00 and its color bytes at $0800;
- the TED's registers are at $FF00-$FF3F: border $FF19, background $FF15.
