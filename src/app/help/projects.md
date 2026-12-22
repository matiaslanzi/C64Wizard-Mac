# Projects and files

A project is a folder with a `.c64proj` file in it. The project file lists the sources,
graphics and disk images that belong together, which file is built, and the debugger's
breakpoints and watches. It is plain JSON, so it works well with git.

## The project tree

The **Project** panel on the left (View > Project) lists the files of the project.

- **Double-click** a file (or select it and press Return) to open it in a tab.
- **Right-click** a file for:
  - **Open**, **Open With > Byte Editor** and **Set as Main Document**.
  - **Open in Finder**: shows the file in its folder.
  - **Rename…**: renames the file on disk and in the project. Its tab, unsaved changes and
    breakpoints are kept. The extension stays the same. Sources that import the file by name
    are not changed, so update their `#import` lines yourself. A name that is already taken
    in that folder is refused.
  - **Remove from Project**: only takes the file out of the project; it stays on disk.
  - **Delete…**: takes the file out of the project and moves it to the Trash, after asking.
    Its tab closes, and unsaved changes in it are lost. To get the file back, take it out of
    the Trash and add it to the project again.
- A file that isn't on disk can't be shown in Finder, renamed or deleted: those are gray.
- **Right-click** the empty space or the project name for **New File…** and **Add Files…**.

The main document is shown in **bold**.

## The main document

Cmd+B and Cmd+R build the project's main document, so you can press them from any tab. The
first Kick Assembler source you add becomes the main document. Change it with
**Project > Set Current File as Main Document** or the right-click menu in the tree.

The one exception is BASIC: when a `.bas` file is in the front tab, Cmd+B and Cmd+R build that
file on its own. See [Building](building.md).

## Several projects at once

Each project opens in a window of its own, so you can have as many projects open as you like,
side by side. Opening or creating a project never closes the one you have open:

- **File > New Project…**, **File > Open Project…**, **File > Open Recent**, **Help > Open
  Sample Project**, the tutorials and a `.c64proj` dropped on the window open in a **new
  window** when this window already has a project. In an empty window they open right there.
- Opening a project that is already open brings its window to the front instead of opening it
  twice.
- **File > New Window** opens an empty window.
- **File > Close Tab** (Cmd+W) closes the current tab; the project stays open, even after its last
  tab. **File > Close Project** (Shift+Cmd+W) closes the project and its window. Both ask about
  unsaved changes first. The other windows stay open.
- The **Window** menu and **Project > Open Projects** list every open project. The one you are
  in has a check mark; choose another to bring its window to the front.
- An empty window says **Create or load project** in the middle: click **Create** for a new
  project, **load** to open one. A project with no files says **Create or load files** in the
  Project panel: **Create** makes a new file, **load** adds files you already have.

Each window is complete on its own: its own tabs, Project panel, build, emulator and debugger.
Build, Run and Debug in a window work on that window's project, so two projects can even be
debugged in VICE at the same time.

## Making and adding files

- **File > New Project…** (Shift+Cmd+N): a folder with a `.c64proj` and a starter `main.asm`.
- **File > New File…** (Cmd+N): pick a type and a name. You can make a Kick Assembler source
  (`.asm`), a BASIC V2 program (`.bas`), a sprite set, a character set (from the C64's upper
  case or lower case characters, or empty), a character screen, a map, a bitmap screen, an
  empty D64, G64, D71, D81, T64 or TAP image, or a binary file. The file is added to the project.
- **Project > Add Files to Project…**: add files that already exist.
- **File > Open File…** (Cmd+O): open a source, graphics file or disk image, in the project or not.
- Drop files from Finder onto the window to open them; drop a `.c64proj` to open the project.

## Exported files

When an editor exports a file a program can use (source, raw data, a C64 picture format, a
`.prg`), the save window has **Include the file in the project**. It is on to start with; turn it
off to only write the file. This works in the sprite, charset, screen, map, bitmap and byte
editors, for the records of a REL file, and for files extracted from a disk or tape image
(**Include the files in the project**).

- The option is there only when a project is open.
- PNG and GIF pictures are only for viewing, so they don't have it.
- For sprites and charsets there is a second option, **Export to this file again on every save**,
  off to start with. It keeps the exported file up to date; see
  [Sprite editor](sprite-editor.md).

## Opening and saving

- **File > Open Project…** (Shift+Cmd+O) and **File > Open Recent**. A window that already has
  a project keeps it: the other project gets its own window.
- **File > Save** (Cmd+S) saves the front tab; **Save All** (Option+Cmd+S) saves every tab
  and the project. Building saves everything first.
- **File > Save Project As…** (Shift+Cmd+S) writes the project file under a new name.
- When you close the window with unsaved changes, C64Wizard asks before throwing them away.

Graphics files can export themselves every time you save them (for example a sprite set
writes `sprites.asm`, which your program imports). See "Exported files" above.

## C64 Studio projects

C64Wizard reads and writes the project format of C64 Studio, the Windows IDE it is based on.

- **File > Open Project…** opens a C64 Studio `.c64` project. It is imported into a new
  C64Wizard project; save it to get a `.c64proj`.
- **File > Export as C64 Studio Project…** writes a `.c64` file that C64 Studio can open.
  Nothing is lost in either direction. The machine's model (a CBM 720, the C128 in 80
  columns ...) and the VIC-20's RAM expansion have no place in C64 Studio's format: it goes in a small block of C64Wizard's
  own that C64 Studio skips, so it comes back when the file is opened here again.

C64 Studio projects are usually written for C64 Studio's own assembler (ACME-like syntax).
C64Wizard builds with Kick Assembler, so such sources will not build until they are
converted. The Output panel points this out when you open one. Graphics, screens, maps and
disk images work as they are.

## Sample projects

**Help > Open Sample Project** opens a sample. The first time you open a sample or a tutorial
lesson, C64Wizard asks how to open them; you can change it later in **Preferences > General**,
under **Samples and Tutorials**:

- **Copy samples and tutorials to a separate folder** off (the default): samples and lessons
  open straight from the C64Wizard folder (its `samples` and `tutorials` folders). You work on
  the originals, and your changes are saved there.
- On: a sample is copied to `<folder>/C64Wizard Samples/<name>` and opened, where `<folder>` is
  the one you choose (Documents unless you pick another). Your copy is kept if you open the
  sample again. When the app has a newer version of a sample, a copy you haven't changed is
  updated without a question; if you changed it, the app asks first and moves your copy to
  `<name>-old-<date>`.

| Sample | Shows |
|---|---|
| HelloTest | a message, color cycling and a raster bar; a BASIC program |
| DebugDemo | a program with a breakpoint already set, for trying the debugger |
| GraphicsDemo | a sprite set and a charset, used by a program |
| ScreenDemo | a title screen and a scrolling level map |
| BitmapDemo | a multicolor bitmap picture |
| DiskDemo | a loader that loads a second file from its D64 |
| TapeDemo | the same from a datasette tape (TAP) |
| HardwareTests | a program with [hardware tests](hardware-tests.md) for the Ultimate or VICE |
| Vic20Demo | a VIC-20 program with a custom character, debugged in xvic |
| C128Demo | a line of balls in 16 colors on the C128's 80-column VDC screen (x128) |
| Plus4Demo | the TED's 128 colors, a row per luminance (xplus4) |
| PetDemo | a ball bouncing in a PETSCII frame on a PET 4032 (xpet) |
| CbmDemo | a CBM 610 program that copies itself to bank 15 and runs there (xcbm2) |
| DtvDemo | the C64 DTV's palette and BRA instruction (x64dtv) |
| ScpuDemo | a SuperCPU's turbo against 1 MHz, measured with the raster (xscpu64) |

Each sample has a `README.md` with the steps.

## Tutorials

**Help > Assembly Tutorial** and **Help > BASIC Tutorial** list the lessons of two courses, by
part. Each lesson is a project: choosing it opens it as the samples open, in place from the
C64Wizard folder, or, when **Samples and Tutorials** in Preferences says to copy, as a copy in
`<folder>/C64Wizard Tutorials/<tutorial>/<lesson>` with the same rules as the samples (your
edits are kept; a newer version is offered as an update). The comments in the code
are the lesson: what you will see, a step-by-step walk through the code, and exercises to try.
Press Cmd+R to run it. Lessons you have opened show a tick in the menu.

The assembly lessons use Kick Assembler, and show the plain 6502 version next to anything only
Kick Assembler understands. Addresses link to the
[Commodore Navigator memory map](https://commodorenavigator.com/memory-map.html).
