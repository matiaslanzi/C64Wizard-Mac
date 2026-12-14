# CBM-II

Choose **CBM-II** in **File > New Project…** or **Project > Project Settings…**, and the
model: the **610** (the default), **620**, **710** and **720** run in VICE's **xcbm2** (80
columns); the **510** (the P500, 40 columns with a VIC-II) runs in **xcbm5x0**.

## Banks: where programs go

The CBM-II's 6509 CPU sees one 64K bank at a time: **$0000** holds the bank code runs in,
**$0001** the bank the indirect `LDA (zp),Y` / `STA (zp),Y` instructions use. BASIC programs
live in **bank 1** (bank 0 on the 510), starting at **$0003**. The KERNAL, the screen and the
I/O chips are in **bank 15**, the system bank. The starter `main.asm` runs the program in bank
1, where it was loaded, so it can be as large as the bank:

1. Its BASIC line copies only a few bytes (`start` to `stubEnd`) to bank 15 at the same
   address, **$0400**:
   `10 BANK1:FORI=0TO<stub size-1>:BANK1:A=PEEK(1024+I):BANK15:POKE1024+I,A:NEXT:SYS1024`
2. `SYS 1024` runs them in bank 15. They store 1 in $0000, and the 6509 carries on in bank 1,
   where the same bytes are, with the rest of the program.
3. KERNAL calls go through `chrout` (in those copied bytes): it switches to bank 15 for the
   call and back. Interrupts are allowed only while in bank 15, where their vectors are.
4. To write to the screen, set $0001 to 15 and use `STA (zp),Y` (CbmDemo does this).

Run and Debug put the program straight into memory (`-autostartprgmode 1`): loading it from
the emulated disk isn't reliable on these machines.

## Programs

- BASIC 4.0: a BASIC file is built with petcat `-w40 -l 0003`.
- The 6x0/7x0 screen is 80x25 at $D000 in bank 15 (a 6845 CRTC, no colors). The 510's is
  40x25 at $D000 with colors at $D400 and a VIC-II at $D800.

## Debugging

Breakpoints, conditions and stepping work in the program in bank 1. The Memory dock's **CPU**
bank is the bank the code runs in (bank 1); choose **ram0f** or **io** there to see bank 15
(the screen at $D000). A condition can read another bank with `@ram0f:$d000 == $51`.

## Graphics

On the 610, 620 and 510 a CBM-II screen is a *C64 hires* screen, 80 columns wide (40 on the
510), with the machine's characters from VICE's ROM. The 6x0's ROM keeps 8x8 characters in
16-byte cells; C64Wizard reads their 8 rows.

The 710 and 720 have taller characters: 8 pixels wide and 14 rows high, in 16-byte cells. New
charsets, screens and maps in a 710/720 project use the **CBM-II 7x0 8x14** mode (screens:
**CBM-II 7x0 80x25**), with VICE's 7x0 characters; the editors draw and edit the 14 rows, and
exports keep 16 bytes per character, as the CRTC reads them. The mode is C64Wizard's own:
other tools can't open files that use it.

## Sample

**CbmDemo** (Help > Open Sample Project) runs in bank 1 and moves a ball across the 80
columns. F5 stops at `inc counter` when `counter` is 3.
