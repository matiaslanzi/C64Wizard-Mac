# PetDemo

A PET program built with Kick Assembler. Its project's machine is **PET** with the **4032**
model (Project > Project Settings…), so Build and Run use VICE's xpet with `-model 4032`, and
BASIC starts at $0401. It runs on the 8032, 3032 and 2001 models too.

It draws a frame with the PETSCII line characters and bounces a ball inside it.

1. Open it: Help > Open Sample Project > PetDemo.
2. Press Cmd+R (Build > Build and Run): xpet starts and runs it.
3. Press F5 (Debug > Start Debugging): it stops at line 53 (`inc counter`) when `counter` is
   3. Step with F10/F11, watch `counter` in the Watches dock, and press Shift+F5 to stop.

Things that differ from the C64:

- the screen is at $8000, one byte per character, with no colors and no sprites;
- graphics are drawn with PETSCII characters.
