# Datasette tapes (TAP)

A **TAP** image is a recording of a datasette tape: the length of every pulse the tape plays,
the way the C64 hears it. C64Wizard reads and writes TAP images (versions 0, 1 and 2) and
opens them in the [media manager](media-manager.md), next to D64 disks and T64 tapes.

Make a blank tape with **File > New File… > Datasette tape (.tap)**, or open one from the
project tree, **File > Open File…** or by dropping it on the window.

## How the C64 records a file

The KERNAL's SAVE records each file as two blocks: a **header** (the file name and where it
loads) and the **data**. Each block is recorded twice, the second copy for safety, and ends
with a checksum. A block starts with a pilot tone of short pulses (about 10 seconds before a
header, 2.5 before the data). The bits are pairs of **short**, **medium** and **long** pulses.
LOAD reads the first copy and uses the second to mend errors.

## The tape view

- **Left:** the files on the tape, as in a T64. A damaged file is red; hover it to see why.
- **Right:** the tape's version, length in minutes and seconds, and whether every checksum is
  right. Below that:
  - a **timeline** of the whole tape, every block in proportion to how long it plays:
    yellow headers, blue data, gray pauses, orange **unknown** blocks (pulses the KERNAL can't
    read, usually a **turbo loader**), red blocks with **checksum errors**. Hover a block to
    see what it is; click it to select it in the list.
  - a **histogram of the pulse lengths**. A standard tape has three bars, under **S**, **M**
    and **L**. Turbo loaders show up as other bars (orange); a worn tape spreads the bars.
  - **every block** with the time it starts and its checksum.

Select a file on the left to light up its blocks in the timeline.

## Changing a tape

**Add Files…**, **Extract…**, **Delete**, **Rename…**, **Move Up / Move Down**, **Type ▾**
(PRG or SEQ) and **Edit Bytes…** work as on a disk; each change can be undone. Until you save,
the tape view shows the tape as it will be recorded.

**Cmd+S** records a clean standard tape with the files listed, the way the C64's own SAVE
does (PAL timing). Programs that load at $0801 are recorded as BASIC programs, others to
their own address. If the tape had **turbo blocks** or **checksum errors**, saving says so
first: those blocks are not kept. Keep the original if you need them.

## Running

- **Run Tape** starts VICE with the tape and autostarts its first file.
- **Run File** runs the selected file (from a temporary tape that holds only that file, as a
  real tape always plays from where it is).

VICE loads tapes quickly with its fast tape traps. With them off
(`+trapdevice1`) the emulated C64 reads every pulse, like a real one: that takes as long as
the tape plays, unless warp mode is on.

## Converting

- **Save as Tape…** on a disk or T64 records its PRG and SEQ files on a new TAP.
- **Save as T64…** on a TAP writes its files to a T64.

## Building to a tape

Set the project's build target to `tap` (or `t64`) in the `.c64proj`, as for a
[disk image](building.md):

```
"target": {
  "type": "tap",
  "file": "build/mygame.tap",
  "diskFiles": [ "build/part2.prg" ]
}
```

After assembling, C64Wizard records the program first, named after the tape, followed by the
files in `diskFiles`. **Cmd+R** autostarts the tape in VICE. The **TapeDemo** sample is set
up this way: its loader LOADs the next file from the tape (device 1) and runs it.
