# RelDemo

REL (relative) files from BASIC: a file of **records** of a fixed length that a program reads
and writes in any order, positioning with the drive's **P** command on channel 15.

1. **Help > Open Sample Project > RelDemo**. `main.bas` opens as a tab.
2. Press **Cmd+R**. petcat turns the listing into a program, which goes onto
   `build/reldemo.d64` (the project's build target is a D64), and VICE boots the disk.
   - **Part 1** makes the REL file `scores` with records of 32 bytes, writes 20 records from
     the last to the first (each write jumps to its record with `P`), reads them back in order
     and checks them: *SCORES: ALL 20 RECORDS OK*.
   - **Part 2** reads the REL file `planets`. The disk has none yet, so it says
     *NO PLANETS FILE ON THIS DISK*.
3. Close VICE and double-click **reldemo.d64** in the project tree (or open
   `build/reldemo.d64`). The media manager lists `SCORES` as a REL file written by the drive.
   Select it and click **Records…** to see the records.
4. Click **New REL File…**: name `PLANETS`, record length 20, 8 records. Select it, click
   **Records…**, and type the planets into the text column, one per record, each followed by
   a RETURN byte ($0D in the hex column): MERCURY, VENUS, EARTH, MARS, JUPITER, SATURN,
   URANUS, NEPTUNE. Click OK and save with **Cmd+S**.
5. Click **Run Disk**. Part 2 now reads the planets and checks them against its DATA lines:
   *PLANETS: ALL 8 RECORDS OK*. (Building again makes a fresh disk without them.)

At the end the program stores its result at 49153 (1 = scores ok, 2 = planets ok, 4 = no
planets file) and 1 at 49152. The tests run it in VICE with true drive emulation on a D64, a
G64 and a D81 (where the 1581 keeps a super side sector), and then read the `scores` file the
drive wrote with C64Wizard's own code.

BASIC V2 tokenises keywords inside names, so variable names here avoid them: `g` rather than
`good` (which holds GO).
