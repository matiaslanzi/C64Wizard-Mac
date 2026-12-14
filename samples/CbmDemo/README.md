# CbmDemo

A CBM-II program built with Kick Assembler. Its project's machine is **CBM-II** with the
**610** model (Project > Project Settings…), so Build and Run use VICE's xcbm2 with
`-model 610`. It runs on the 620, 710 and 720 too.

BASIC programs live in bank 1, but the KERNAL and the screen are in bank 15. The program runs
in bank 1, where it is loaded, so it can be as large as the bank: its BASIC line copies only a
few bytes to bank 15 at $0400 and starts them there; they switch the 6509 to bank 1, where the
same bytes are. KERNAL calls switch to bank 15 and back, and the screen is written with
`STA (zp),Y` with $0001 set to bank 15. The program then moves a ball across the 80 columns.

1. Open it: Help > Open Sample Project > CbmDemo.
2. Press Cmd+R (Build > Build and Run): xcbm2 starts, puts the program in memory and runs it
   (BASIC copies the first bytes, then it starts).
3. Press F5 (Debug > Start Debugging): it stops at line 102 (`inc counter`) when `counter` is
   3. Step with F10/F11, watch `counter` in the Watches dock, and press Shift+F5 to stop.

Things that differ from the C64:

- the 6509 sees one 64K bank at a time: $0000 holds the bank code runs in, $0001 the bank
  `LDA (zp),Y` and `STA (zp),Y` use;
- the screen is 80 x 25 at $D000 in bank 15, with no colors;
- BASIC 4.0's `BANK` command chooses the bank for PEEK, POKE and SYS.
