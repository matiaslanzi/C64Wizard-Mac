# TapeDemo

A program in two files on one datasette tape: a small **loader** that loads the next program,
**PART2**, from the same tape through the KERNAL (`SETLFS` with device 1, `SETNAM`, `LOAD`) and
jumps to it. It shows building to a TAP image and the tape view of the **media manager**.

1. **Help > Open Sample Project > TapeDemo**. `main.asm` opens as a tab.
2. Press **Cmd+R**. Kick Assembler writes `build/main.prg` and, through the `.file` line,
   `build/part2.prg`. Because the project's build target is `tap`, both are recorded on
   `build/tapedemo.tap`, the way the C64's own SAVE records them: the program first, as
   `TAPEDEMO`, then `PART2` (listed under `target.diskFiles` in `TapeDemo.c64proj`). VICE starts
   with the tape, autostart loads and runs the loader, it prints *LOADING PART2 FROM TAPE…*,
   and PART2 turns the border yellow and says it is running.
3. Double-click **tapedemo.tap** in the project tree. The tape opens in the media manager: the
   files on the left, and on the right a timeline of the tape (yellow headers, blue data, grey
   pauses; orange for blocks the KERNAL can't read, such as turbo loaders; red for checksum
   errors), a histogram of the pulse lengths with the short, medium and long pulses marked, and
   every block with its time and checksum. Select a file to light up its blocks.
4. **Add Files…**, **Delete**, **Rename…**, **Move Up/Down** and **Edit Bytes…** work as on a
   disk; Cmd+S records the tape afresh. **Run Tape** autostarts it; **Run File** runs one file.
   **Save as T64…** writes the same files as a T64 image.

Every block is on the tape twice, the second copy for safety, and each has a checksum. A real
tape takes time to play: this one runs for about 35 seconds. VICE loads it in a moment with
its fast tape traps (or warp mode).

Memory: the loader at $0801, PART2 at $C000. PART2 stores $42 at $02 when it runs (the tests
check that through VICE's monitor).
