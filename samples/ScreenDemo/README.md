# ScreenDemo

A title screen made in the **character screen editor** and a level made in the **map editor**,
shown by a small Kick Assembler program: the screen at the top, the map scrolling below it.

1. **Help > Open Sample Project > ScreenDemo**. The program and both graphics files open as tabs.
2. Press **Cmd+R** to see it in VICE. Close VICE.
3. In the **screen.charscreen** tab, pick a character on the left and a color under it, then
   draw on the screen with the left mouse button. A right click picks up the character under the
   mouse. **T Text** lets you click and type.
4. In the **level.mapproject** tab, **Edit map** paints the selected tile into the map;
   **Edit tile** paints characters into the selected tile (every place the tile is used changes).
5. Press **Cmd+S** in each tab. Saving writes `screen.asm` and `level.asm` (the elements' target
   files in the project), which `main.asm` imports.
6. Press **Cmd+R** again: VICE shows your changes.

The font and the tile characters are this sample's own (not the C64 character ROM). The
program expects a 40-character-wide screen of at most 12 rows and a map of 2x2 tiles, at
least 6 rows high and 20-127 tiles wide; it stops with a clear message otherwise.
