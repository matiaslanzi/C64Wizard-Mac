# Vic20Demo

A VIC-20 program (unexpanded, 3.5K of RAM) built with Kick Assembler. Its project's machine is
**VIC-20** (Project > Project Settings…), so Build and Run use VICE's VIC-20 emulator, xvic,
and BASIC starts at $1001.

It copies the ROM characters to RAM at $1C00, redefines character 0 as a smiley, prints a
message and moves the smiley along the screen while the border changes color.

1. Open it: Help > Open Sample Project > Vic20Demo.
2. Press Cmd+R (Build > Build and Run): VICE's xvic starts with `-memory none` and runs it.
3. Press F5 (Debug > Start Debugging): it stops at line 56 (`inc counter`) when `counter`
   is 3, just as on the C64. Step with F10/F11, watch `counter` and the VIC's color
   register `$900f` in the Watches dock, and press Shift+F5 to stop.

Things that differ from the C64:

- the screen is 22 x 23 characters at $1E00, with color RAM at $9600 (they move to $1000
  and $9400 with 8K or more of expansion);
- color RAM holds colors 0-7; 8-15 make a character multicolor;
- `$900F` holds the background (bits 4-7), normal/inverted video (bit 3) and the border
  (bits 0-2);
- `$9005` chooses where the VIC reads the screen and the characters.
