# BitmapDemo

A multicolor picture made in the **bitmap editor**, shown by a small Kick Assembler program.
The picture (a landscape with a sun, mountains and a caption) was generated for this sample;
it is free to use and change.

1. **Help > Open Sample Project > BitmapDemo**. The program and `picture.graphicscreen` open as tabs.
2. Press **Cmd+R** to see the picture in VICE. Close VICE.
3. In the **picture.graphicscreen** tab, pick a pen color on the left and draw with the left
   mouse button. A right click picks up the color under the mouse. **Line**, **Rect**, **Box**,
   **Fill** and **Select** (for Copy and Paste) are next to the pencil; undo with Cmd+Z.
4. A multicolor cell can hold the background (black here) and 3 other colors. Draw a fourth
   color into a cell and it is outlined in red and listed on the left. **Fix Clashes** keeps
   each cell's most used colors, or undo the stroke.
5. **Import… > Image** turns a PNG, JPG or GIF into C64 colors: choose hires or multicolor,
   how it is scaled to 320x200, and whether to dither; the preview shows the result.
6. Press **Cmd+S**. Saving writes `picture.asm` (the element's target file in the project), which
   `main.asm` imports. While cells clash, the picture is saved but `picture.asm` is not
   rewritten (the log says which cell to fix).
7. Press **Cmd+R** again: VICE shows your picture.

Switch **Mode** to **Hires** and the program shows a hires bitmap (2 colors per cell) instead:
`picture.asm` tells it which mode the picture is in.

**Export…** writes the picture as Kick Assembler source, raw bitmap / screen / color RAM data,
a Koala Painter file (multicolor), an Art Studio file (hires) or a PNG.
**Convert to Charset…** makes a character screen and a charset of the picture (identical cells
share a character), if every cell fits the rules of a character screen.

Memory: the program at $0810, the bitmap at $2000, screen RAM at $0400.
