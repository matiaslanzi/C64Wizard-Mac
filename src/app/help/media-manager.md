# Media manager

Disk and tape images open in the media manager: **D64** (1541, 35 or 40 tracks), **G64**
(1541 GCR, see [G64 disks](g64-disks.md)), **D71** (1571), **D81** (1581), **T64** tapes and
**TAP** datasette recordings (see [Datasette tapes](tapes.md) for the tape view). Double-click one in the project tree, open it with
**File > Open File…**, or drop it on the window. Make an empty one with
**File > New File… > Disk image**, **Tape image** or **Datasette tape**.

## The layout

- **Left:** the directory as the C64 lists it, in the C64's own font: blocks, name and type of
  every file.
- **Right:** the disk name and ID, the format, the free blocks, and a **map of every sector**.

The sector map colors each block: free, BAM and directory, one color per file. Select a file to
light up its blocks, and hover a block to see what it holds. Problems are marked too: blocks that
are orphaned (allocated but used by no file), not in the BAM (used but marked free) or
cross-linked (used by more than one file).

## Working with files

| Button | What it does |
|---|---|
| **Add Files…** | copies files from your Mac onto the image (or drag them from Finder onto the list) |
| **Extract…** | copies the selected files to a folder (or drag them to Finder). **Include the files in the project** in the folder window adds them to the open project |
| **Delete** | scratches the selected files |
| **Rename…** | renames the selected file, up to 16 characters (or double-click it) |
| **Move Up / Move Down** | changes the order of the directory |
| **Type ▾** | the file type (PRG, SEQ, USR, DEL), **Locked (<)** and **Closed (no \*)**; an unclosed "splat" file shows a `*` |
| **Edit Bytes…** | opens the selected file in the [byte editor](byte-editor.md); saving there writes it back into the image |
| **New REL File…** | makes a [REL file](rel-files.md): records of a fixed length |
| **Records…** | shows and edits the records of the selected REL file |
| **Save as D64… / Save as G64…** | writes a 1541 disk as the other format ([G64 disks](g64-disks.md)) |
| **Save as Tape… / Save as T64…** | writes the files to a new TAP (from a disk or T64), or a TAP's files to a T64 |
| **Validate…** | checks every file against the BAM and repairs it, like the drive's VALIDATE command |

Type in the **Name** and **ID** fields on the right to change the disk name and ID.

Every change can be undone with **Cmd+Z**. Nothing is written to the image until you save
with **Cmd+S**.

## Running

- **Run Disk** starts VICE with the disk and autostarts its first file.
- **Run File** starts VICE and loads just the selected file.

## Building to a disk

A project can write its program straight onto a disk image as part of the build, together with
other files such as a second part or music. See
[Building to a disk image](building.md). The next build writes that disk afresh, so files
you add to it by hand are lost; list them in the project's `target.diskFiles` instead, or keep
your own disk next to the project.

## Compatibility

New images are byte for byte the same as VICE's `c1541 -format`. Images keep everything
C64Wizard does not change, so they still work in VICE, on real drives (with an SD2IEC or
similar), and in other tools.
