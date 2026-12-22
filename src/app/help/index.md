# Welcome to C64Wizard

C64Wizard is an IDE for writing Commodore 64 programs on a Mac. You write 6502 assembly
(Kick Assembler) or BASIC V2, draw sprites, characters, screens, maps and bitmaps, put it all
on a disk image, and run and debug it in the VICE emulator, all in one window.

Press **F1** (or **Cmd+?**) anywhere in the app to open the help page for the editor or panel
you are working in. Type in the search field on the left to search every page.

## New here?

1. [Setting up C64Wizard](getting-started.md): Java, Kick Assembler and VICE.
2. [Your first program](first-program.md): a new project, build it, run it.
3. [The C64Wizard window](interface.md): the panels, one window per project, and
   **Option-click** on a link or a memory address (`$d020`) to open it.
4. [Preferences](preferences.md): the tools, the look, and your own **keyboard shortcuts**.
5. **Help > Open Sample Project** has ready-made projects to explore: HelloTest,
   DebugDemo, GraphicsDemo, ScreenDemo, BitmapDemo, DiskDemo, TapeDemo and HardwareTests, plus one for each
   other machine: Vic20Demo, C128Demo, Plus4Demo, PetDemo, CbmDemo, DtvDemo and ScpuDemo.

## Machines

A project can be for any machine VICE emulates: the C64 (and the [C64 DTV](c64dtv.md) or a
[C64 with a SuperCPU](supercpu.md)), the [VIC-20](vic20.md), the [C128](c128.md), the [Plus/4 and C16](plus4.md), the
[PET](pet.md) and the [CBM-II](cbm2.md). Choose it in New Project or in Project > Project
Settings…. See [Machines](machines.md).

## Writing and running code

- [Projects and files](projects.md): the project tree, the main document, adding, renaming and
  deleting files, including exported files,
  several projects at once (one window each), importing `.c64` projects.
- [The source editor](source-editor.md): editing Kick Assembler and BASIC; Option-click links
  and memory addresses.
- [Find and replace](find-replace.md): in one file or across the whole project.
- [Source tools](editing-tools.md): renumber BASIC lines, re-indent assembler, comments, number bases.
- [C64 65XE NES Debugger](c64-debugger.md): debug in Slajerek's external debugger, with your source, labels and breakpoints.
- [Appearance](appearance.md): light or dark, editor color schemes (C64 blue included), your own schemes and the C64 font.
- [Building with Kick Assembler](building.md): what a build does, errors, defines, disk targets.
- [Running in VICE](running.md): Build and Run, autostarting disks.
- [Connecting to the Commodore 64 Ultimate](ultimate-connect.md): step by step, from the network to Test Connection, with troubleshooting.
- [Running on a real C64](ultimate.md): Build & Run on an Ultimate 64, C64 Ultimate or 1541 Ultimate-II+, live editing, memory and watches.
- [Hardware tests](hardware-tests.md): check memory and screen on the Ultimate or in VICE, JUnit output, the command line.
- [The debugger](debugger.md): breakpoints, stepping, registers, memory, watches,
  watchpoints and the disassembly.

## Graphics

- [Sprite editor](sprite-editor.md): hires and multicolor sprites, animation.
- [Charset editor](charset-editor.md): 256 characters, hires or multicolor.
- [Character screen editor](screen-editor.md): title screens and text screens.
- [Map editor](map-editor.md): tiles made of characters, maps made of tiles.
- [Bitmap editor](bitmap-editor.md): 320x200 pictures, image import, color clashes.

## Disks and tapes

- [Media manager](media-manager.md): D64, G64, D71, D81, T64 and TAP images.
- [Datasette tapes (TAP)](tapes.md): the tape view, turbo blocks and checksums, building to a tape.
- [G64 disks (GCR)](g64-disks.md): the raw GCR tracks, read errors and copy protection, converting to and from D64.
- [REL files](rel-files.md): relative files, the record editor, side sectors, using them from BASIC.
- [Byte editor](byte-editor.md): any file as hex and PETSCII; programs with their C64 addresses.

## Reference

- [Keyboard shortcuts](shortcuts.md): the defaults, and how to change them
- [Kick Assembler quick reference](kick-assembler.md)
- [6510 instruction set](cpu-6510.md)
- [C64 memory map](c64-memory-map.md)
- [Troubleshooting](troubleshooting.md)
- [Credits](credits.md)
