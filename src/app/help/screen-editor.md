# Character screen editor

Character screens (`.charscreen`) open in the screen editor: title screens, menus, status bars
and anything else made of characters. A file can hold several screens of any size, each a grid
of characters with a color per cell. Make one with **File > New File… > Character screen**, or
open **Help > Open Sample Project > ScreenDemo**.

## The layout

- **Left:** the characters of the charset and the color under them. Pick a character, then a
  color.
- **Middle:** the screen.
- **Right:** the screen list (**Add**, **Delete**), the size (**Apply size**), the mode and the
  screen colors.

## Tools

| Tool | What it does |
|---|---|
| **✎ Draw** | paints the selected character and color |
| **▭ Rect** | drag a rectangle outline |
| **■ Box** | drag a filled rectangle |
| **▨ Fill** | fills an area of equal cells |
| **⬚ Select** | drag to select an area for Copy and Paste |
| **T Text** | click a cell and type; letters become screen codes |

- A **right click** on the screen picks up the character and color under the mouse.
- **Shift** moves everything (or the selection) up, down, left or right; it wraps around.
- **Clear** clears everything, or the selection.
- **Copy** and **Paste** (Cmd+C, Cmd+V) work on the selection. A paste floats at first: drag it (or move it with the arrow keys) to where you want it.
  Return, or a click outside it, keeps it as one undo step; Esc or Undo takes it away. Choosing
  another tool or saving keeps it too.
- **Grid** shows the cell grid. Cmd+Z and Shift+Cmd+Z undo and redo.

## Colors and modes

**Mode** is **Hires** or **Multicolor**. In multicolor, a cell colored 8–15 is a multicolor
character, as in the [charset editor](charset-editor.md). The screen colors (background,
Multicolor 1 and 2) are set on the right: pick one, then a color.

**ECM** (extended color mode, C64 or TED) uses characters 0–63 only. The top two bits of a
screen code choose its background: 0–63 the background (`$d021`), 64–127 **Background 2**
(`$d022`), 128–191 **Background 3** (`$d023`) and 192–255 **Background 4** (`$d024`); on the TED
these are `$ff15`–`$ff18`. So the character list shows characters 0–63 four times, once on each
background: pick the copy with the background you want.

The modes offered are those of the machines VICE emulates: C64 (hires, multicolor, ECM),
VIC-20 (8x8 and 8x16), Plus/4 and C16 (TED hires, multicolor, ECM) and the C128's VDC. The PET
and CBM-II 6x0/510 use hires with their own character ROM; the CBM-II 710/720 have their own
8x14 mode (CBM-II 7x0 80x25, which other tools can't open). The C64 DTV adds no text modes of its own (its
extra modes are bitmap ones), and the file formats have none, so it uses the C64 modes. Modes
of other machines (MEGA65, Commander X16) open read-only.

## Characters

A screen uses the C64's upper case set until you give it one:

- **Import… > Charset from a charset project or raw file…** uses your own characters.
- **Load ROM Charset…** switches between the **Uppercase / graphics** and **Lowercase /
  uppercase** sets of the project machine's character ROM (see the charset editor).

## Export

**Export…** writes the current screen as:

- **Kick Assembler source (screen only)** or **with charset**,
- **Raw screen and color data**: the screen codes, then the colors,
- **Raw charset** (2048 bytes),
- **PNG image**,
- **GIF image**: the screen at twice its size,
- **Animated GIF of all screens** (when the file has more than one): each screen is a frame,
  shown for the time you choose; it loops.

The save window has **Include the file in the project**, on to start with, for everything but
PNG and GIF pictures; see [Projects and files](projects.md).

The project element's target file is written again every time you save (Cmd+S), so a program
that imports it always builds with the newest screen. **Import… > Raw screen
data (screen, then colors)…** reads raw screen data back in.
