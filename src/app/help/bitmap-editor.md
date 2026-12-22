# Bitmap editor

Bitmap screens (`.graphicscreen`) open in the bitmap editor: full-screen 320x200 pictures for
title screens and loading pictures. Make one with **File > New File… > Bitmap screen**, or open
**Help > Open Sample Project > BitmapDemo**.

## Hires and multicolor

The C64 splits a bitmap into 40x25 cells of 8x8 pixels, and each cell can only use a few
colors. **Mode** picks one of:

- **Hires**: 320x200 pixels, **2 colors per 8x8 cell**.
- **Multicolor**: 160x200 double-wide pixels, the **background plus 3 colors per cell**.

## Drawing

- Pick a pen color in the palette and draw with the left mouse button. A right click picks up
  the color under the mouse.
- Tools: **✎ Pencil** (pixels), **Line**, **Rect** (outline), **Box** (filled), **Fill** and
  **Select** (for Copy and Paste with Cmd+C and Cmd+V). A paste floats at first: drag it (or move it with the arrow keys) to where you want it.
  Return, or a click outside it, keeps it as one undo step; Esc or Undo takes it away. Choosing
  another tool or saving keeps it too.
- **Clear** fills everything, or the selection, with the background color.
- Zoom in and out, and turn on the 8x8 **Grid** to see the cells. Cmd+Z and Shift+Cmd+Z undo
  and redo.

## Color clashes

When a cell has more colors than the mode allows, that is a *color clash*: the C64 cannot
show it. The editor outlines such cells in red and lists them under **Clashes**; click one to
select it. **Fix Clashes** keeps the most used colors of each problem cell and repaints the
rest with the nearest of them.

Exports refuse a picture that still has clashes and name the first bad cell.

## Importing a picture

**Import… > Image (PNG, JPG, GIF…)** turns any picture into C64 colors:

- **Fit** (black borders), **Fill** (crops the edges) or stretch it to 320x200,
- **Hires** or **Multicolor**,
- **Dither (ordered)** for smoother shading,
- the **Background** color, or **Automatic (most used)**.

A live preview shows the result as the C64 shows it. The best colors are chosen for every cell.

**Import… > Koala Painter or Art Studio file…** opens pictures from those classic C64 paint
programs (Koala is multicolor, Art Studio is hires).

## Export

**Export…** writes:

- **Kick Assembler source**,
- raw **bitmap**, **screen** (the colors of each cell) and **color RAM** data, each in its own
  file or all in one with the background color,
- **Koala Painter (.kla)** for multicolor pictures, **Art Studio (.art)** for hires ones,
- **PNG image**.

The save window has **Include the file in the project**, on to start with, for everything but
the PNG image; see [Projects and files](projects.md).

The project element's target file is written again on every save.

## Convert to Charset

**Convert to Charset…** turns the picture into a character set and a character screen.
Identical cells share a character, so a picture with lots of repeated parts can be shown in
text mode, which uses less memory and is easier to change at run time. A picture needs no
more than 256 different cells to fit; C64Wizard names the cells that do not.

Bitmap screens are saved in C64 Studio's file format.
