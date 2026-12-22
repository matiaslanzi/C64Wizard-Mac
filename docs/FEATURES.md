# C64Wizard features

A tour of what C64Wizard does, editor by editor. The in-app help (Help > C64Wizard Help, or
F1) has the full pages; [REVIEW.md](REVIEW.md) has a manual test checklist and the known gaps.

## First launch

A splash screen shows at launch until you click anywhere, even outside the app (or press Esc/Return/Space); turn it off in Preferences ("Show
splash screen at startup"), or start the app with `--no-splash`.

At the first launch, when Java, Kick Assembler or VICE is missing or does not work, the
**Setup Wizard** finds and checks each one (it runs `java -version`, assembles a test program
with KickAss.jar, and looks for x64sc with petcat and c1541 next to it) and says where to get
what is missing: Java 8 or newer from [adoptium.net](https://adoptium.net/) or
`brew install --cask temurin`, Kick Assembler from
[theweb.dk/KickAssembler](http://theweb.dk/KickAssembler/), VICE from
[vice-emu.sourceforge.io](https://vice-emu.sourceforge.io/) or `brew install vice`. It never
downloads or installs anything itself. Run it again from Help > Setup Wizard… or Preferences.

## Quick start

- File > New Project (Shift+Cmd+N) creates a folder with a `.c64proj` and a starter `main.asm`.
- File > New File (Cmd+N) adds a Kick Assembler `.asm` or a BASIC V2 `.bas` file to the project.
- The sources New Project and New File start from are templates you can edit, in the repository's
  `templates/` folder (copied into the app bundle for builds used elsewhere). Preferences > General >
  Show Templates Folder opens it; `{{title}}` is the name; Reset Templates puts the defaults back.
- Cmd+B builds, Cmd+R builds and runs in VICE. A `.bas` file in the front tab is converted with VICE's `petcat`.
- `samples/HelloTest` has a test project with `main.asm` and `hello.bas`.

## Source editors

Assembler and BASIC sources have a **minimap** on the right: the whole file in miniature in
its syntax colors, with the visible part boxed, errors (red), breakpoints (red dots) and the
debugger's current line (yellow) marked. Click or drag in it to scroll; the wheel scrolls the
source. Long files scroll along with the editor. Turn it off in View > Show Minimap or in
Preferences.

**BASIC in uppercase, as the C64 shows it:** a `.bas` file is petcat text, where lowercase
letters are unshifted keys (uppercase on the C64) and uppercase letters shifted ones (graphics
characters). The editor draws lowercase letters in uppercase and marks uppercase ones as
graphics (dotted underline; with the C64 font, the ROM's own graphics characters from its
power-on character set, `C64 ROM Graphics`). Only lowercase keywords are colored. The text is
never changed by the display, so builds are unchanged; typing with Caps Lock still enters
unshifted letters, and a listing pasted all in uppercase is pasted in lowercase. Preferences >
General: "Show BASIC in uppercase, as the C64 does" (on by default).

**Links:** Option-click a web address (`https://`, `http://`, `www.`) to open it in the
default browser, or a memory address (`$d020`, `0xd020`, `53280`, `POKE 53280,0`) to open
the [Commodore Navigator memory map](https://commodorenavigator.com/memory-map.html) at it
(`#/addr/D020`). The help's "The C64Wizard window" page (`interface.md`, under Start here)
explains it with the rest of the window; the source editor, shortcuts, first program and
memory map pages point to it. With Option held the mouse shows a pointing hand over them, and the
right-click menu has Open Link / Open $D020 in the Memory Map. Immediate values, binary
numbers, digits in labels and BASIC line numbers are not taken for addresses.

**Find and replace** (Edit > Find):

| Shortcut | |
|---|---|
| Cmd+F | Find in the current file (the selection is the query) |
| Cmd+G / Shift+Cmd+G, Return / Shift+Return | Next / previous match (wraps) |
| Cmd+E | Use the selection for Find |
| Option+Cmd+F | Replace (Replace, Replace All) |
| Shift+Cmd+F | Find in Project |
| Option+Shift+Cmd+F | Replace in Project |
| Esc | Close the find bar |

The find bar shows "3 of 12" and highlights every match in the text and in the minimap
(orange). Toggles: **Aa** match case, **W** whole word, **.\*** regular expression (a bad
pattern is shown in red). In regex mode `^`/`$` match at line ends, a pattern can span lines
with `\n`, and the replacement takes `\1` or `$1` groups (`$$` for a dollar sign). Replace All
is one undo step.

**Find in Project** searches the whole project, the open files or the current file's folder,
optionally only some files (`*.asm, *.inc`). It runs in the background (Stop cancels it) and
reads open files from the editor, unsaved changes included. Results are listed by file and
line with the match highlighted; double-click or Return opens the match. With the replace
field shown, an **After Replace** column previews every change; untick matches or files to
leave them alone, then **Replace Checked…**. Open files are changed in their editors (one undo
step per file, saved when you save), files that are not open are written on disk after you
confirm the count. Only text sources are touched: never graphics, disk images, programs,
the project file or anything that looks binary. Very large results show the first 10,000
lines (every match is counted).

**Source tools** (Edit menu and right-click menu; only those for the current file show, each
is one undo step, on the selected lines or the whole file):

| BASIC | |
|---|---|
| Option+Cmd+R | Renumber Lines… (start, step, optional range; GOTO, GO TO, GOSUB, THEN, ON…GOTO/GOSUB, RUN, LIST, RESTORE follow; strings, REM and DATA untouched; missing targets listed in Problems) |
| Cmd+/ | Toggle REM comment |
| Cmd+L | Go to a BASIC line number |
| | Insert Line Numbers…, Remove Spaces (crunch), Add Spaces Around Keywords, Lowercase (for listings typed in capitals) |

| Assembler | |
|---|---|
| Ctrl+I or Shift+Cmd+I | Re-indent: labels at column 0, code at 8, { } blocks indented, comments at 40 (columns, tabs, lowercase mnemonics and format on save in Preferences) |
| Cmd+/ | Toggle // comment |
| | Lowercase Mnemonics, Convert Number (to hex, decimal or binary: the number at the cursor or all in the selection) |
| Cmd+] / Cmd+[, Tab / Shift+Tab | Indent / outdent |
| Cmd+D | Duplicate line; Sort Lines for any text |

The tools live in the core library with unit tests: petcat tokenizes every sample and tutorial
listing the same after renumbering, crunching and spacing; renumbered programs give the same
results in VICE; Kick Assembler builds the same bytes from every sample, tutorial and Kick
Assembler example after re-indenting.

## Keyboard shortcuts

Preferences > Keybindings lists every menu command with its shortcut, by menu, with a search
field. Any of them can get another shortcut, or none; a shortcut taken from another command says
so, and Use Default / Reset All put the defaults back. Changes apply in every open window. Undo,
Redo, Cut, Copy, Paste, Preferences and Quit keep macOS's shortcuts.

## Appearance and color schemes

Preferences > Appearance (or View > Color Scheme) changes the look live, in every open editor:

- **Appearance**: follow macOS, Light, Dark, or as the color scheme is made for.
- **Color schemes**: Automatic (Light or Dark to match), Light, Dark, C64 (the real blue
  background and the C64 font), Solarized Light and Dark, and Monokai. Each sets every editor
  color: text, gutter, minimap, breakpoint, debugger line, errors, search hits, and the syntax
  colors for Kick Assembler and BASIC.
- **Your own schemes**: Duplicate, edit colors (with bold and italic) next to a live preview,
  Rename, Delete, Import and Export. They are JSON files in
  `~/Library/Application Support/C64Wizard/themes`.
- **Editor font**: any fixed-width font, or the C64 font made from the character ROM at whole
  C64 pixels.

A test checks that every built-in scheme is readable: a contrast of 4.5:1 for text and comments,
3:1 for syntax colors and markers. The C64's own colors in the graphics editors stay true in
every scheme.

## Datasette tapes (TAP)

TAP images open in the media manager with a **tape view**: the files, a timeline of every
block (headers, data, pauses, turbo blocks, checksum errors), a histogram of the pulse lengths
and the list of blocks with their checksums. Files can be added, deleted, renamed, reordered
and edited (Edit Bytes); saving records a clean standard tape the way the KERNAL's SAVE does,
and warns first if turbo or damaged blocks would be lost. A build target of `tap` records the
program (and its `diskFiles`) on a tape that Cmd+R autostarts; see the **TapeDemo** sample.
Disks and T64s convert to TAP (**Save as Tape…**) and TAPs to T64.

## G64 disks and REL files

**G64** images (the raw GCR tracks of a 1541 disk) open in the media manager like a D64: every
sector is read from the GCR (syncs, headers, data blocks, checksums), the sector map marks
sectors that can't be read, and a track list shows each track's speed zone, length and
sector count, in red where it differs from a standard disk (copy protection, half tracks).
Saving writes a clean standard G64 as VICE's c1541 does, and warns first when something would
be lost. **Save as D64…** / **Save as G64…** convert between the two; File > New File makes an
empty G64.

**REL** (relative) files can be written on D64, D71 and D81 disks, with side sectors laid out
as the drive's DOS does (and the 1581's super side sector). **New REL File…** makes one of
empty records; **Records…** lists the records and edits one in the byte editor's view, appends
records, and imports or exports a binary of fixed-size records. The **RelDemo** sample writes
and reads REL files from BASIC. Both were checked against VICE: its c1541 lists, extracts and
validates our images, and the emulated 1541 (true drive emulation) boots our G64s and reads
our REL files.

## Byte editor

Programs, binaries and any file without another editor open in the **byte editor**: offsets
(or C64 addresses for .prg files, from the load address), hex bytes and the same bytes in
PETSCII (the C64 font, upper or lower case) or ASCII. Type in either column; Insert switches
between overwrite and insert. Changed bytes are orange until saved. Copy as hex or as Kick
Assembler `.byte` lines, paste hex or raw bytes, fill, go to an address (Cmd+L), find hex
bytes with `??` wildcards or text (Cmd+F), and export the selection as `.byte` source, .bin
or .prg. **Open With > Byte Editor** (project tree) opens any file this way, and **Edit
Bytes…** in the media manager edits a file inside a disk or tape image and writes it back.

## Sprites and characters

**Help > Open Sample Project > GraphicsDemo** opens a sprite set, a charset and a program
that shows them. Draw with the left mouse button (the selected color slot) and erase with
the right one; click a palette color to change the selected slot's color. Cmd+S saves
and writes the export file the program imports (`sprites.asm`, `chars.bin`); Cmd+R shows
the result in VICE. File > New File makes new sprite sets and character sets. The
sample's `README.md` has the steps.

## Screens and maps

**Help > Open Sample Project > ScreenDemo** opens a title screen, a level map and a program
that shows the screen and scrolls the map. Pick a character on the left and a color under
it, then draw with the left mouse button; a right click picks up what is under the mouse.
**T Text** lets you click a cell and type. In the map, **Edit map** paints the selected tile
and **Edit tile** paints characters into the tile itself. Cmd+S saves and writes
`screen.asm` / `level.asm` (the elements' target files), Cmd+R shows the result in VICE.
File > New File makes new screens and maps.

## Bitmaps

**Help > Open Sample Project > BitmapDemo** opens a multicolor picture and a program that
shows it. Pick a pen color and draw; a right click picks up a color. A cell with too many
colors is outlined in red and listed; **Fix Clashes** repairs it. **Import… > Image** turns
a PNG/JPG/GIF into C64 colors. Cmd+S saves and writes `picture.asm`, Cmd+R shows it in
VICE. File > New File makes new bitmap screens.

## Disks

**Help > Open Sample Project > DiskDemo** builds a loader and a second program onto
`build/diskdemo.d64` (the project's build target is a D64) and Cmd+R boots the disk in VICE.
Double-click `diskdemo.d64` in the project tree to open it in the media manager: the
directory as the C64 lists it, the disk name and ID, and a map of every sector. Add files
with **Add Files…** or by dragging them in from Finder, drag files out to Finder (or
**Extract…**), and **Delete**, **Rename…**, **Move Up/Down**, **Type ▾** and **Validate…**
them; Cmd+Z undoes each change and Cmd+S writes the image. **Run Disk** starts VICE with it,
**Run File** loads just the selected file. File > New File makes empty D64, D71, D81 and T64
images. More files for a build's disk go in the main element's `target.diskFiles` in the
`.c64proj` (see `samples/DiskDemo/README.md`).

## Debugging

The quickest way in is **Help > Open Sample Project > DebugDemo**. It opens the sample with a
breakpoint already set: in place, from the C64Wizard folder's `samples/DebugDemo`, or, when
**Copy samples and tutorials to a separate folder** is on (Preferences > General; the first
sample or lesson you open asks), as a copy in `<folder>/C64Wizard Samples/DebugDemo` (Documents
by default; an existing copy is kept; when the bundled sample is newer, an unchanged copy is
updated, and an edited one is updated only if you agree, with your copy moved to
`DebugDemo-old-<date>`). Its `README.md` walks through every step. Recently opened projects
are under File > Open Recent.

1. Open a Kick Assembler project, for example the DebugDemo sample.
2. Click the shaded breakpoint margin left of the line numbers (or the line number itself,
   or press F9, or right-click > Toggle Breakpoint) to set a breakpoint: a red dot. Hovering
   the margin shows a faint dot where it will go. A breakpoint on a line without code (a
   label, a comment) binds to the next line with code; one with no code nearby is drawn
   hollow after the build. Breakpoints are saved in the `.c64proj`.
3. Debug > Start Debugging (F5) builds, starts VICE with its binary monitor, sets the
   breakpoints and autostarts the program.
4. When it stops, the yellow arrow marks the current line. The Registers and Memory docks
   show the CPU state; double-click a register to change it, type an address or a label
   in the Memory dock.
5. F10 steps over, F11 steps into, Shift+F11 steps out, F5 continues, Debug > Pause stops
   wherever the program is, Shift+F5 ends the session and quits VICE.

6. **Watches**: type a label (`counter`), a label with an offset (`counter+1`) or an
   address (`$d020`) in the Watches dock, or right-click a word in the editor > Add Watch.
   Values refresh at every stop; ones that changed since the last stop are red. Right-click
   a watch for Show As (hex, decimal, signed, binary, PETSCII, screen codes), Size (byte,
   word, 8/16/any number of bytes), Big Endian Word, Break on Write / Break on Read.
7. **Conditions and ignore counts**: right-click a breakpoint line > Breakpoint Condition…,
   or select it in the Breakpoints dock (next to Output) and click Edit… (double-clicking
   its Condition cell does the same; double-clicking its location opens the source). Write
   the condition in plain terms: `counter == 5`, `A >= $10 && X != 0`. Labels mean the
   byte in memory, numbers are decimal unless written `$hex` or `%binary`, registers are
   A X Y SP PC FL. The helper row builds one comparison for you. "Ignore first" lets that
   many hits of the session pass. The Hits column counts them.
8. **Watchpoints**: Breakpoints dock > Add Watchpoint…, a watch's Break on Write, or the
   Memory dock's Break on Write. The program stops just after the instruction that wrote
   (or read) the address. A watchpoint can have a condition too.
9. **Disassembly** (View > Disassembly): the code around the PC, with labels and source
   lines. Type an address or label in Go, click the left column for a breakpoint,
   double-click a line for its source, right-click > Run to Here. It opens by itself when
   the program stops where there is no source (the KERNAL, for instance).
10. **Run to Cursor**: put the cursor on a line and press Cmd+F10 (Debug > Run to Cursor,
    the toolbar, or right-click > Run to Cursor) while paused.

If VICE stops answering, the Output panel says so after 5 seconds; Shift+F5 and F5 start
a fresh session. `C64W_VICE_TRACE=1` (environment) prints the monitor traffic to stderr.

On a Mac keyboard the function keys may need the fn key, and macOS uses F11 for Show
Desktop by default (System Settings > Keyboard > Keyboard Shortcuts); the Debug menu and
toolbar work either way. Cmd+R (Build and Run) still starts VICE without the debugger.
The debug toolbar's icons are colored (green run, amber pause, red stop, blue steps) and
drawn in `ToolbarIcons.cpp`.

The VICE tests open an emulator window for a few seconds, so they run only on request:

```sh
C64W_VICE_TESTS=1 ctest --test-dir build -R "ViceIntegration|DebugSession|gui" --output-on-failure
```

`c64wizard_gui_tests` (run by plain `ctest`, offscreen) drives the real main window with
QtTest: mouse clicks in the breakpoint margin and on line numbers, F9, the context menu,
the Debug menu shortcuts, Open Sample Project, New Project and Open Recent. With
`C64W_VICE_TESTS=1` it also debugs DebugDemo in VICE: F5 stops at line 33, F10/F11/step
out move the arrow, Shift+F5 quits VICE.

`c64wizard_debug_gui_tests` covers phase 5 the same way: the three docks, the editor's
context menu, the condition dialog and its helper, the gutter markers and what is saved in
the project. With `C64W_VICE_TESTS=1` it checks in a real VICE that the conditional
breakpoint stops only when counter == 5, watches update and turn red, the disassembly
follows the PC (and opens by itself in the KERNAL), Run to Cursor lands on the line, the
$d020 store watchpoint stops the program, and an ignore count of 3 stops on the fourth hit.

## C64 65XE NES Debugger (optional)

[C64 65XE NES Debugger / Retro Debugger](https://github.com/slajerek/RetroDebugger) by Marcin
Skoczylas (Slajerek) can be chosen in Preferences for Start Debugging (F5) and for Run (Cmd+R),
instead of VICE. Both stay VICE by default.

- The Setup Wizard has an optional page for it. It is found in Applications,
  ~/Applications, Homebrew or by Spotlight.
- C64Wizard builds as usual, then starts it with the PRG (or D64/G64, TAP, CRT) and
  Kick Assembler's `.dbg` for source and labels (VICE labels when there is none).
- The project's breakpoints go in as a breakpoints file.
- Debugging happens in its own windows. Stop Debugging ends the copy C64Wizard started.


## Real hardware: the Ultimate (optional)

Programs can run on a real C64 through the web remote (REST API, firmware 3.11+) of an
Ultimate 64, a Commodore 64 Ultimate or a 1541 Ultimate-II+. See Help > Connecting to the
Commodore 64 Ultimate (step by step, with troubleshooting; also opened by How to Connect… in
Preferences > Ultimate) and Help > Running on a real C64.

- Preferences > Ultimate (and an optional Setup Wizard page): the IP address (`http://` and
  port 80 by default), the network password (kept in the macOS Keychain), Test Connection
  (shows the device and its firmware), Find (tries `ultimate.local` and the usual names, no
  scan), what disk builds do, the timeout, a rate limit for writes and the watch refresh.
- Build > Build & Run on Ultimate (Shift+Cmd+R, and a toolbar button): a PRG is run, a disk is
  mounted (unlinked) and its first program run, a CRT is started. Output shows the size, the
  time and the result. Tapes can't be played through the API. Only C64 projects; the action is
  off with a tooltip for other machines. Build > Reset Ultimate.
- Media Manager > Run on Ultimate; the Ultimate dock (run PRG/disk/CRT/SID, reset, reboot,
  pause, resume, type into the keyboard buffer).
- Memory dock and Watches can read the Ultimate's memory (with auto refresh, a batched,
  throttled poll and an optional CSV log); typing in the Memory dock writes to it.
- Live on Ultimate in the sprite, charset and bitmap editors: changed bytes only, debounced,
  at an address you set, with Upload All and Show on Screen.
- Hardware tests: `*.hwtest.json` files (run, wait, write, type, expect memory and screen
  text) run from View > Hardware Tests or `c64w-build --hwtest file --target ultimate|vice`,
  on the Ultimate or in VICE, with JUnit XML output. See the HardwareTests sample.
- Safety: the first memory write in a session asks; the Ultimate's settings, flash and storage
  are never written; the password is only what you typed in Preferences.

## Machines

A project can be for any machine VICE emulates: choose the machine and its model in File >
New Project… or Project > Project Settings… (stored in the `.c64proj` as `"machine"`, with
`"memory"` for the VIC-20's expansion and `"model"` for the others).

| Machine | Models | Load address | petcat | VICE |
|---|---|---|---|---|
| C64 | C64, C64 DTV (`dtv`), SuperCPU (`scpu`) | $0801 | `-w2` | x64sc, x64dtv, xscpu64 |
| VIC-20 | unexpanded, 3k, 8k, 16k, 24k | $1001 / $0401 / $1201 | `-w2` | `xvic -memory …` |
| C128 | 40 or 80 columns (`80`) | $1C01 | `-w70` | `x128 -40col / -80col` |
| Plus/4 | Plus/4, C16 (`c16`) | $1001 | `-w3` | `xplus4 -model plus4 / c16` |
| PET | 4032, 8032, 3032, 2001 | $0401 | `-w40`, `-w2`, `-w1p` | `xpet -model …` |
| CBM-II | 610, 620, 710, 720, 510 | $0003 | `-w40` | `xcbm2` / `xcbm5x0 -model … -autostartprgmode 1` |

- New Project writes a starter `main.asm` for the machine and model; BASIC files get a
  starter and are built with `petcat -l <load address>`.
- Run and Debug use the machine's VICE emulator, found next to x64sc (Preferences > Machines
  can point at another copy), with the full debugger. Each starter and each sample is
  debugged to a breakpoint in its real emulator by the tests.
- CBM-II: BASIC lives in bank 1 (bank 0 on the 510) but the KERNAL in bank 15. The program
  runs in bank 1, so it can be as large as the bank: the BASIC line copies only a short stub
  to bank 15, which switches the CPU to bank 1; KERNAL calls switch to bank 15 and back.
- SuperCPU: Kick Assembler has no 65816, so programs are 6502 code.
- Graphics: TED hires and multicolor with the 128-color palette (Plus/4, C16); the C128 VDC
  80x25 screen with its RGBI colors; PET and CBM-II 6x0/510 screens as C64 hires screens of
  40 or 80 columns; the CBM-II 710/720's 8x14 characters in a mode of C64Wizard's own. New
  charsets and screens use the machine's characters, read from the installed VICE's ROMs
  (none are bundled). C64 and TED ECM are editable.
- Samples: Vic20Demo, C128Demo, Plus4Demo, PetDemo, CbmDemo, DtvDemo, ScpuDemo.
- Imported MEGA65 and Commander X16 projects open with the offer to switch them to the
  C64 (Run and Debug are off until then); graphics in those machines' modes open read-only
  and are saved unchanged. The file formats keep all of their data.
- `.c64` export keeps the machine; the model and the VIC-20 memory expansion go in a block of
  C64Wizard's own that other loaders skip.

## Several projects at once

Every project opens in a window of its own, so several can be open side by side. File > New
Project, Open Project, Open Recent, the samples, the tutorials and a dropped `.c64proj` open
in a new window when the current one already has a project, and in the current window when it
is empty. A project that is already open brings its window to the front. File > New Window
opens an empty window; File > Close Tab (Cmd+W) closes the current tab and File > Close Project
(Shift+Cmd+W) closes the project with its window. The Window menu and Project > Open
Projects list the open projects and switch between them. Each window has its own tabs, build,
emulator and debugger (each debugger session uses a free monitor port, so two can debug at
once); preferences and the recent list are shared. An empty window shows "Create or load
project" in the editor area, and a project without files shows "Create or load files" in the
Project panel; the words are links to New Project / Open Project and New File / Add Files.

## Project files

`*.c64proj` is plain JSON so it diffs well in git. Its `format` is `c64wizard-project` and its
`version` the format version (1). Debugger breakpoints are stored in a `breakpoints` array
(file relative to the project, line). Editor state of an imported `.c64` project that C64Wizard
doesn't interpret (per-document view data, breakpoints) is kept base64-encoded under an
`imported` key, so exporting back to `*.c64` loses nothing.
