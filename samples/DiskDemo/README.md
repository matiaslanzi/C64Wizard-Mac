# DiskDemo

A program in two files on one disk: a small **loader** that loads a second program, **PART2**,
from the same disk through the KERNAL (`SETLFS`, `SETNAM`, `LOAD`) and jumps to it. It shows
building to a disk image and the **media manager**.

1. **Help > Open Sample Project > DiskDemo**. `main.asm` opens as a tab.
2. Press **Cmd+R**. Kick Assembler writes `build/main.prg` and, through the `.file` line,
   `build/part2.prg`. Because the project's build target is a D64, both go onto
   `build/diskdemo.d64`: the program first, as `DISKDEMO`, then `PART2` (listed under
   `target.diskFiles` in `DiskDemo.c64proj`). VICE starts with the disk, the loader prints
   *LOADING PART2 FROM DISK…*, and PART2 turns the border green and says it is running.
3. Double-click **diskdemo.d64** in the project tree. The disk opens in the media manager:
   the directory as the C64 lists it, in the C64 font, and on the right the disk name, ID and a
   map of every sector (yellow: BAM and directory; one color per file; select a file to light
   up its blocks; hover a block to see what it holds).
4. Try the buttons: **Add Files…** (or drag files from Finder onto the list), **Extract…** (or
   drag files out to Finder), **Delete**, **Rename…** (or double-click a file), **Move Up/Down**,
   **Type ▾** (PRG/SEQ/USR/DEL, locked, closed), **Validate…**. Each change can be undone with
   Cmd+Z; Cmd+S writes the disk.
5. **Run Disk** starts VICE with the disk; **Run File** loads only the selected file.

The next build writes the disk afresh (the tab reloads it). To keep files you added, put them in
`target.diskFiles`, or keep your own disk next to the project with **File > New File > Disk image**.

## True drive emulation

The loader uses only the KERNAL, so it works with VICE's **true drive emulation** on (the
default: a real 1541 is emulated) and off. With true drive emulation off, VICE reaches disks
through its **virtual device** traps: turn on *Settings > Peripheral devices > Drive >
Virtual device* (command line: `+drive8truedrive -trapdevice8`). Without it, autostart still
loads the loader, but its own LOAD stops with error 5 (*device not present*): the border turns green (color 5)
and *LOAD ERROR* is printed. The border color is the KERNAL error number.

Memory: the loader at $0801, PART2 at $C000. PART2 stores $42 at $02 when it runs (the tests
check that through VICE's monitor).
