# Reviewing C64Wizard

This document is a guide for a full review of the app. It has three parts:

1. a map of the code;
2. a manual test checklist, in the order a user meets things;
3. the known gaps and limitations.

Coverage notes used in the checklist:

- **Auto**: an automated test covers this. The suite is named in brackets.
- **Clicked**: someone checked this by hand in the real app during development.
- **Never clicked**: only tests check this, or nothing does. It needs your hands most.

---

## 1. Map of the code

```
src/core/    c64::core: no Qt. File formats, machines, tools, debug protocols
src/core/data/       the original source templates and the built-in color schemes, compiled in
src/app/     the Qt 6 Widgets app (C64Wizard.app)
src/app/help/        in-app help pages (Markdown, bundled as resources)
src/app/resources/   icon and splash artwork
src/cli/     c64w-build: a headless build with the same logic as the IDE
tests/       GoogleTest suites for the core (+ debugsession_tests)
tests/gui/   QtTest GUI suites (run offscreen)
tests/data/  fixtures
samples/     16 sample projects (Help > Open Sample Project)
tutorials/   Assembly (61 lessons) and BASIC (35 lessons) tutorial projects
docs/        DISTRIBUTION.md, this file
scripts/     package-macos.sh (release DMG)
cmake/       helper scripts
```

### Core (`src/core/include/c64core/`)

| Header | What it holds |
|---|---|
| `Project.hpp`, `ProjectFile.hpp` | the project model; `.c64proj` JSON (breakpoints, watches, disk targets, model, memory) |
| `ForeignProject.hpp` | C64 Studio `.c64` import/export (chunks; C64Wizard's own `0x7C00` block for the model and VIC-20 memory) |
| `Graphics.hpp` | charset, sprite, char screen and map projects (C64 Studio formats), palettes, text modes |
| `PixelOps.hpp`, `ScreenOps.hpp` | pixel and cell operations; Kick Assembler and raw exports |
| `Bitmap.hpp` | `.graphicscreen`, VIC-II conversion, clashes, Koala and Art Studio, image import |
| `Gif.hpp`, `C64Font.hpp` | GIF89a encoder; a TrueType font made from the character ROM |
| `Media.hpp`, `Gcr.hpp`, `Tape.hpp` | D64/D71/D81, T64, G64 (GCR), REL, TAP read and write |
| `Machine.hpp` | machines and models, VICE arguments, character ROMs from VICE |
| `Toolchain.hpp` | Kick Assembler and petcat builds, error parsing |
| `SourceLinks.hpp` | web and memory addresses in source lines, for Option-click |
| `SourceTools.hpp` | BASIC renumber and tidy tools, assembler re-indent and other source tools |
| `DebugInfo.hpp`, `DebugTools.hpp`, `Disassembler.hpp` | `.dbg`/`.vs` labels and lines, conditions, watch formats, 6502 disassembly |
| `ViceMonitor.hpp` | the VICE binary monitor protocol |
| `RetroDebugger.hpp` | C64 65XE NES Debugger (Retro Debugger) launch and settings files |
| `Theme.hpp` | color schemes (the built-in ones: `src/core/data/schemes/`) |
| `Templates.hpp` | the sources New Project and New File start from |
| `HardwareTest.hpp` | hardware test files (`*.hwtest.json`): steps, byte masks, screen text, JUnit XML |

### App (`src/app/`)

| Area | Main classes |
|---|---|
| Window, projects, menus | `MainWindow`, one file per area: `MainWindowMenus`, `Project`, `Tabs`, `Build`, `Run`, `Debug`, `Breakpoints`, `Samples`, `Ultimate`; `NewFile` (New File's types), `ProjectWindows.cpp` (one window per project, the Window menu), `ProjectFiles.cpp` (Open in Finder, Rename and Delete in the Project panel), `EmptyStateLabel` (the empty-window hints), `ToolbarIcons` (the colored debug icons), `Preferences`, `ToolPaths` (where the tools are), `SetupWizard`, `Branding` |
| Shared by all | `FileTypes` (extensions, dialog filters), `AppSettings` (setting keys and defaults), `UiStyle` (fonts, status colors), `QtConversions` |
| Source editing | `CodeEditor` (with the minimap), `FindBar`, `FindInProject`, `TextSearch`, `EditTools` |
| Keyboard shortcuts | `Keybindings` (the menu commands' defaults, the user's changes, `KeybindingsPage` in `Preferences`) |
| Debugging (VICE) | `ViceConnection`, `DebugSession` (`DebugSession.cpp`), `DebugDocks`, `DebugViews` |
| Debugging (Retro Debugger) | `RetroDebuggerLink` (its own WebSocket framing), `DebugSessionRetro.cpp` |
| Graphics | `DocumentEditor` → `GraphicsEditor` → `SpriteEditor` (+ `SpriteLayers.cpp`), `CharsetEditor`; `CellEditor` → `CharScreenEditor`, `MapEditor`; `BitmapEditor` (+ `BitmapCanvas`, `ImportImageDialog`); `GraphicsWidgets` (canvases, drawing) |
| Media | `MediaEditor` (disks, T64; + `DirectoryList`, `SectorMap`, `PetsciiFont`), `TapeView` (TAP), `RelEditor` |
| Bytes | `ByteEditor`, `HexView`, `ByteOps` |
| Look and help | `ThemeManager`, `ThemesPage`, `HelpWindow`, `Tutorials`, `SampleLibrary` (where samples and lessons open), `BundledCopy` (the user's copy of a sample or lesson) |
| Ultimate (REST API) | `UltimateClient` (queue, timeouts, errors, the API's doc notes at the top), `UltimateSettings` (QSettings + Keychain), `MainWindowUltimate.cpp` (menu, toolbar, docks, Build & Run), `UltimatePanel` (dock), `UltimateWatch` (watch polling, CSV), `UltimateLive` (live editing bar and diffs); `UltimatePage` (the page in `Preferences` and the Setup Wizard) |
| Hardware tests | `HardwareTestRunner` (Ultimate and VICE targets, runner), `HardwareTestsPanel` (dock); `src/cli/HwTestMain.cpp` (`c64w-build --hwtest`). These and `ViceConnection` form the `c64_ultimate` library the CLI links too |

### Tests

`ctest` runs 245 tests. GoogleTest registers each core test separately, and each QtTest GUI
suite counts as one test.

- Core (`c64core_tests`, `debugsession_tests`): PixelOps, Bitmap, ViceMonitor, Machine,
  ScreenOps, DebugInfo, Theme, Project, Disk/D64, DebugTools, Tape, BASIC tools, Retro
  Debugger, KickAss, Rel, Gcr, Gif, Disassembler and others.
- GUI (`tests/gui`): gui, setup, find, edittools, minimap, debug, graphics, screen, bitmap,
  media, tape, g64_rel, hexedit, byteops, search, machines, theme, help, tutorials, windows, templates, keybindings, ultimate,
  ultimate_gui (against a fake Ultimate HTTP server; its hardware tests also run in VICE).

```bash
cmake --build build
```

```bash
ctest --test-dir build --output-on-failure
```

```bash
C64W_VICE_TESTS=1 ctest --test-dir build --output-on-failure
```

- **`C64W_VICE_TESTS=1`** runs the tests that start real VICE emulators:
  - each machine's starter and sample, debugged to a breakpoint;
  - BASIC stepping, raster and memory tests;
  - the CBM-II program over 6K.

  It needs VICE 3.x (found next to x64sc) and Kick Assembler.
- **`C64W_RETRODEBUGGER_TESTS=1`** with `C64W_RETRODEBUGGER_APP=/path/Retro Debugger.app`
  drives a real Retro Debugger. The test backs up `~/Library/RetroDebugger` and restores it
  afterwards. `C64W_RETRODEBUGGER_PORT` runs the live-attach test against a debugger that is
  already running.
- **`C64W_SCREENSHOT_DIR`** makes the theme suite save screenshots.

The last full run (2026-12-22) had VICE tests on: 244 passed, with no build warnings. One test
was skipped because no Retro Debugger was running.

---

## 2. Manual test checklist

Prerequisites: Kick Assembler, Java and VICE 3.10 installed. Retro Debugger is optional. Start
from `build/bin/C64Wizard.app`.

### Setup and first launch

- [ ] **Splash.** Launch the app. Expected: the splash stays until you click it, the window,
  its title bar, another app or the desktop, or press Esc/Return/Space. Turning it off in
  Preferences, or `--no-splash`, skips it. *Auto [setup_gui] for clicks in the app; clicks
  outside it by hand.*
- [ ] **Setup Wizard.** Open Help > Setup Wizard…. Expected: Java, Kick Assembler, VICE (with
  petcat and c1541) and the C64 65XE NES Debugger are each checked. Missing tools show where
  to get them, and nothing is downloaded. *Auto [setup_gui]; clicked.*
- [ ] **Preferences.** Change a tool path, then click Re-check. Expected: the path is kept
  after a restart. *Auto [setup_gui].*
- [ ] **Keybindings.** In Preferences > Keybindings, give a command another shortcut, one that
  another command has, and click OK. Expected: the new keys work in every window, the menus show
  them, the other command has none, and it is the same after a restart. *Auto [keybindings_gui].*

### Projects

- [ ] **New Project.** File > New Project…, choose a machine and model. Expected: a folder with
  a `.c64proj` and a starter `main.asm` for that machine. *Auto [gui, machines_gui].*
- [ ] **Open and recent.** Open Project…, then Open Recent. Expected: the tabs you had open
  come back, including byte, media and graphics tabs. *Auto [gui].*
- [ ] **Project tree.** Use Add Files…, Remove from Project, Set as Main Document, and Open
  With > Byte Editor. *Auto [gui]; clicked.*
- [ ] **Files in the project tree.** Right-click a file: Open in Finder selects it in Finder;
  Rename… keeps its tab, unsaved changes and breakpoints; Delete… asks, then moves it to the
  Trash and closes its tab. *Auto [windows_gui].*
- [ ] **Several projects.**
  1. With a project open, use File > Open Project… on another one. Expected: it opens in a new
     window; the first window keeps its project and tabs.
  2. File > New Project… and Help > Open Sample Project. Expected: each in a new window.
  3. Open a project that is already open. Expected: its window comes to the front, no copy.
  4. Window menu and Project > Open Projects. Expected: every open project, the current one
     checked; choosing one brings its window forward.
  5. Build and Run in two windows (a C64 and a VIC-20 project). Expected: each runs in its own
     emulator. Debug both at once. Expected: each window's debugger stops at its breakpoints.
  6. File > Close Tab (Cmd+W). Expected: the current tab closes; with no tabs left the project
     stays open. File > Close Project (Shift+Cmd+W). Expected: only that window closes.
  7. File > New Window. Expected: "Create or load project" in the middle; each link works.
     Open a project with no files. Expected: "Create or load files" in the Project panel.

  *Auto [windows]; 5 and the hint links by hand.*
- [ ] **C64 Studio projects.**
  1. Open a C64 Studio `.c64` project. Expected: it is imported, and the Output panel warns
     that its sources use C64 Studio's own assembler.
  2. Use File > Export as C64 Studio Project…. Expected: the file reopens identically, the
     model included.

  *Auto [Project]. Never checked in C64 Studio on Windows.*
- [ ] **Samples.** Help > Open Sample Project > each one. Expected: it opens. An outdated
  copy offers an update, and your copy is moved aside, not lost. *Auto [gui].*

### Source editor

- [ ] **Links.** In a source, Option-click a `https://` address in a comment, then `$d020` in
  `sta $d020`, then 53280 in a BASIC `POKE 53280,0`. Expected: the browser opens the page, then
  the Commodore Navigator memory map at $D020 (twice). Option-click on `#$10` or a BASIC line
  number does nothing. Holding Option over a link shows a pointing hand.
  *Auto [SourceLinks, edittools_gui]; the hand cursor by hand.*

- [ ] **Syntax and errors.** Type an error in `main.asm` and press Cmd+B. Expected: the error
  is underlined and listed in the Output panel; clicking it jumps to the line.
  *Auto [gui]; clicked.*
- [ ] **Find and replace.** Use Cmd+F, Replace…, Go to Line / Address…, Find in Project…
  and Replace in Project…. *Auto [find_gui, search].*
- [ ] **Edit tools.** In the Edit menu, try Renumber Lines…, Insert Line Numbers…, Crunch,
  the keyword case tools (BASIC), and Re-indent, Lowercase Mnemonics, Convert Number,
  Duplicate Line (assembler). Expected: each is one undo step. *Auto [edittools_gui].*
- [ ] **Minimap.** View > Show Minimap; click and drag in it. *Auto [minimap_gui].*
- [ ] **Appearance.** View > Color Scheme, then View > Appearance and Fonts…; try the C64
  font, light/dark and a custom scheme. *Auto [theme_gui]. The appearance switch was only
  checked in the real app, because the offscreen tests can't switch it.*

### Build and run

- [ ] **Build.** Cmd+B on each sample. Expected: "Build succeeded", and `build/main.prg`
  with `.vs`/`.dbg` files next to it. *Auto.*
- [ ] **Run.** Cmd+R. Expected: VICE starts the program, using the project machine's emulator
  and model options (x64sc, xvic, x128, xplus4, xpet, xcbm2/xcbm5x0, x64dtv, xscpu64).
  *Auto [machines_gui with VICE].*
- [ ] **BASIC.** New File > `.bas`, then Cmd+R. Expected: petcat builds it, it runs, and
  errors point at the line. *Auto.*
- [ ] **BASIC in uppercase.** Open `hello.bas` of HelloTest. Expected: it shows in uppercase;
  Shift+A shows as a graphic (dotted underline, or ♠ with the C64 font); typing with Caps Lock
  on still enters lowercase in the file; pasting `10 PRINT "HI"` pastes lowercase; Cmd+R runs
  it in VICE and the screen matches the editor. Turning the Preferences setting off shows the
  file as written. *Auto [edittools_gui, C64Font]; checked in VICE by hand (2026-12-15).*
- [ ] **Disk and tape targets.** Use a D64/D81 or TAP target in Project Settings. Expected:
  Cmd+R autostarts the disk or tape. *Auto [media_gui, tape_gui]; DiskDemo clicked.*

### Debugger (VICE)

- [ ] **Breakpoint.** In DebugDemo, press F5. Expected: it stops at the breakpoint, and the
  current line is highlighted. *Auto [debug_gui]; clicked.*
- [ ] **Stepping.** Step Into, Step Over, Step Out, Continue, Run to Cursor (Cmd+F10), Stop.
  *Auto; clicked.*
- [ ] **Docks.** Watches (formats, changed values in red), Breakpoints (condition, ignore
  count, hits), Watchpoints, Disassembly, Registers. *Auto; clicked.*
- [ ] **Memory dock.** Double-click a byte, type a value, and press Return. Expected: VICE's
  memory changes. Choose another bank, for example `vdc` on the C128 or `ram0f` on the
  CBM-II. *Auto [debug_gui, machines_gui with VICE]. Never clicked by hand since it was added.*
- [ ] **Raster breakpoint.** Add a raster-line breakpoint in the Breakpoints dock. Expected:
  it stops on that line. *Auto. Never clicked.*
- [ ] **BASIC debugging.** Put a breakpoint on a BASIC line and press F5, then Debug > Step
  BASIC Line. *Auto. Never clicked.*

### Debugger (C64 65XE NES Debugger / Retro Debugger)

- [ ] **Starting it.** In Preferences, set "Debug (F5) with" to the C64 65XE NES Debugger,
  then press F5 in DebugDemo. Expected: Retro Debugger starts the program; with remote control
  on, C64Wizard's docks show its state and its breakpoints stop there. Closing it ends the
  session. *Auto against the real local build, 3 runs; never clicked by hand.*
- [ ] **Limits.** Expected: Step Out and register edits say they aren't available, and
  watchpoints become memory breakpoints.

### Graphics editors

- [ ] **Sprites.**
  1. Draw, fill, shift/mirror/rotate, and animate.
  2. Export Kick Assembler, raw and PNG.
  3. Export GIF of an animation.
  4. In the **Layers** panel, add a layer, add sprites to it and drag them in the preview,
     then export the layer GIF.

  *Auto [graphics_gui]; layers and GIF never clicked.*
- [ ] **Charset.**
  1. Edit characters in each mode: hires, multicolor, ECM, VIC-20 8x8/8x16, TED, C128 VDC,
     and CBM-II 7x0 8x14 in a 710/720 project.
  2. Use Load ROM Charset… > uppercase/lowercase. Expected: the project machine's characters.

  *Auto [graphics_gui, machines_gui]; 7x0 never clicked.*
- [ ] **Character screen.**
  1. Use draw, rectangle, fill, select and text.
  2. Paste: the paste floats. Move it with drag or the arrows, commit with Return or a click
     outside, cancel with Esc.
  3. ECM: the screen code's top bits choose background 1–4.
  4. Export GIF (one screen, or all screens animated).

  *Auto [screen_gui]; floating paste, ECM and GIF never clicked.*
- [ ] **Map.** Edit tiles and maps, name a tile, export (labels `prefix_tile_<name>`), and try
  the modes of other machines. *Auto [screen_gui]; tile names never clicked.*
- [ ] **Bitmap.**
  1. Draw in hires and multicolor; check that clashes are outlined; use Fix Clashes.
  2. Use **Import Image…** with a PNG/JPG and change the options. Expected: the live preview
     follows the options.
  3. Export Koala/Art Studio/raw/PNG; use Convert to Charset; check that paste floats.

  *Auto [bitmap_gui]; the real Import Image dialog with a real photo was **never clicked**.*

### Real C64: the Ultimate

None of these has been tried on a real Ultimate. The tests use a fake Ultimate (a small HTTP
server in `tests/gui/FakeUltimate.hpp`) that answers the documented requests.

- [ ] **Preferences > Ultimate.** Type the IP, Test Connection. Expected: the device name and
  firmware. A wrong password: "refused (403)". A wrong IP: "can't reach". Find: finds
  `ultimate.local` if the Ultimate answers there. *Auto [ultimate_gui]; never on a real device.*
- [ ] **Password in the Keychain.** Type one and press OK; Keychain Access shows "C64Wizard
  Ultimate". *Never clicked (the tests use the QSettings store).*
- [ ] **Build & Run on Ultimate.** Shift+Cmd+R on HelloTest (PRG), DiskDemo (D64) and a CRT.
  Expected: the program runs on the C64; Output shows the size, time and result. TapeDemo:
  "can't play tapes". A VIC-20 project: the action is off, with the reason in its tooltip.
  *Auto [ultimate, ultimate_gui]; never on a real device.* **Check first**: that `run_prg`,
  `run_crt` and `mount` accept the file as the raw request body (the docs don't say how the
  file is attached).
- [ ] **Ultimate dock.** Reset, Reboot, Pause, Resume, Run File…, and Type "LIST". *Auto
  [ultimate_gui]; never on a real device.*
- [ ] **Memory and Watches.** Memory dock target Ultimate, Refresh, Auto, type a byte at
  $D020 (asks once). Watches: Poll Ultimate, with a CSV log set. *Auto [ultimate_gui]; never on
  a real device.*
- [ ] **Live editing.** GraphicsDemo's sprites: Live on Ultimate at $3000, Show on Screen, draw,
  undo. The charset at $3800 and BitmapDemo at $6000 with the screen at $5C00. *Auto
  [ultimate_gui]; never on a real device.*
- [ ] **Hardware tests.** Open HardwareTests, View > Hardware Tests, Run in VICE (3 pass) and
  on the Ultimate. Then `build/bin/c64w-build --hwtest samples/HardwareTests/HardwareTests.hwtest.json --target vice`.
  *Auto [ultimate_gui, with VICE; HardwareTest core tests]; never on a real device.*

### Media manager

- [ ] **D64/D71/D81.**
  1. Create one, add files, extract, rename, change types and flags, reorder.
  2. Check the sector map, use Validate, and Undo.
  3. Use Run File / Run Disk.

  *Auto [media_gui]; clicked.*
- [ ] **Finder drag and drop.** Drag a `.prg` from Finder onto an open disk; drag a file from
  the disk out to the Desktop; drop a `.d64` on the window. *Auto with simulated drag events
  [media_gui]. A real Finder drag was **never clicked**.*
- [ ] **T64, TAP.** Open TapeDemo's `.tap`: the files decode. Build a tape and use Run Tape.
  *Auto [tape_gui].*
- [ ] **G64, REL.** Open a `.g64` and RelDemo; write a REL file and read it back in VICE BASIC.
  *Auto [g64_rel_gui, Rel with VICE].*

### Byte editor

- [ ] **Bytes.** Open File in Byte Editor…; edit hex and ASCII, fill, paste hex, go to an
  address (Cmd+L), find; save; edit a file inside a disk image. *Auto [hexedit_gui,
  byteops].*

### Machines

- [ ] **Each machine.** For each machine and model (VIC-20 with RAM expansions, C128 40/80,
  Plus/4, C16, PET 4032/8032/3032/2001, CBM-II 610/620/710/720/510, C64 DTV, SuperCPU):
  1. New Project, then Cmd+R, then F5. Expected: it stops in the loop.
  2. The sample for that machine runs.

  *Auto [machines_gui with VICE] for every starter and sample.*
- [ ] **CBM-II over 1K.** In a CBM-II project, grow `main.asm` past 1K (for example a
  `.fill 6000`). Expected: it still runs and debugs. *Auto (6K, xcbm2 and xcbm5x0). Never
  clicked.*
- [ ] **MEGA65/X16 files.** Open an imported MEGA65/X16 project or graphics file. Expected:
  read-only, saved unchanged, and an offer to switch the project to the C64. *Auto.*

### Help, tutorials, links

- [ ] **Help.** F1 opens help for the current editor; Help > C64Wizard Help. Expected:
  every page and link opens. *Auto [help_gui].*
- [ ] **Tutorials.** Help > Assembly Tutorial / BASIC Tutorial; open a lesson, build and run
  it. *Auto [tutorials_gui]; some lessons clicked.*
- [ ] **Samples and Tutorials folder.** With fresh preferences, open a sample: a dialog explains
  opening in place versus copying, once. Off opens from the C64Wizard folder; on copies to the
  chosen folder (Preferences > General). *Auto [tutorials_gui]; the dialog itself **never
  clicked**.*
- [ ] **Commodore Navigator.** Help > Commodore Navigator, and the links in assembly lesson
  32 and the memory map page. Expected: they open in your browser. *Both URLs answered HTTP
  200 on 2026-12-11; a click in the app was **never checked**.*
- [ ] **About.** About C64Wizard: credits, version, artwork.

### Distribution (when you get to it)

- [ ] **Package.** Run `scripts/package-macos.sh`, then open `dist/C64Wizard-<version>.dmg`.
  Expected: it mounts and the app runs. *Ad-hoc path checked on this Mac. The Developer ID
  and notarization path has never been run.*
- [ ] **Another Mac.** Try the DMG on a Mac that has never seen the app, with and without VICE
  installed. *Never done.*

---

## 3. Known gaps and limitations

- **Assemblers.** Only Kick Assembler for assembly, and petcat for BASIC. C64 Studio's own
  assembler syntax (ACME-like) doesn't build. ACME, 64tass, ca65 and DASM aren't supported.
- **Machines.** Only those VICE emulates.
  - MEGA65 and Commander X16 files open read-only. Their launch code is still in the core, as
    asked, but the app doesn't offer it.
  - The C64 DTV has no text modes of its own.
  - On the SuperCPU, Kick Assembler has no 65816, so programs are 6502 code.
- **CBM-II.** The 7x0 8x14 character mode is C64Wizard's own, and C64 Studio can't open files
  that use it. The 6x0's characters are read as 8 rows.
- **Sprites and charsets.** No charset categories and no palette editing.
- **Screens and maps.** No map extra data, no multi-screen raw export (GIF only), and no
  linked external charsets. Charset paste replaces whole characters; it doesn't float.
- **Bitmaps.** Other machines' bitmap modes, a forced color mapping editor, FLI and other
  formats, GIF export, and custom sizes are all missing.
- **Debugger.**
  - No trace and no memory compare.
  - In Retro Debugger: no Step Out, register edits can only change the PC, watchpoints are
    approximated as memory breakpoints, and conditions are left out (it stops at addresses
    only).
- **Media.** No NIB images and no GEOS.
- **Distribution.**
  - The app is not signed with a Developer ID and not notarized.
  - No Commodore ROM is in the repository or the app: the ROM tests and the C64 font need an
    installed VICE (they skip without one).
- **Ultimate.**
  - Nothing was tried on a real device; everything was checked against a fake HTTP server
    built from the API documentation, and the hardware tests also in VICE.
  - The docs say the file for `run_prg`, `run_crt`, `sidplay` and `mount` is "attached"
    without saying how; C64Wizard sends it as the raw request body (application/octet-stream).
  - The API can't autostart a disk, so C64Wizard mounts it and runs its first program by DMA
    (programs that read the drive number from $BA may need it set); tapes can't be played.
  - Typing uses the KERNAL keyboard buffer, so it only works while the KERNAL reads the
    keyboard. The U64-only `machine:input` isn't used.
  - In VICE, a hardware test's `mount` autostarts the image without running it.
  - An ad hoc signed app may ask for Keychain access again after each rebuild.
- **Hand checks never done.** The real Import Image dialog, a real Finder drag, the Navigator
  links clicked in the app, and the DMG on another Mac.
