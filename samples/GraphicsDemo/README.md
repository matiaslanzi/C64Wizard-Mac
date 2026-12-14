# GraphicsDemo

A ship, a spinning coin and a row of tiles, all drawn in C64Wizard's sprite and charset
editors and shown by a short Kick Assembler program.

1. Open this project (Help > Open Sample Project > GraphicsDemo). `main.asm`,
   `sprites.spriteproject` and `chars.charsetproject` open as tabs.
2. Press Cmd+R. VICE shows the white ship, the coin moving across the screen and eight
   colored tiles under the text.
3. Go to the `sprites.spriteproject` tab. Sprite 0 is the ship. Left click on the big grid
   to draw in the sprite color, right click to erase. Pick another color for the
   "Sprite color" slot by clicking a color in the palette.
4. Click sprite 1 in the list on the left: the coin is multicolor (12x21 double-wide
   pixels). Choose a color slot (Multicolor 1, Sprite color, Multicolor 2) and draw.
   Play in the Animation box shows sprites 1-4 in a loop.
5. Go to the `chars.charsetproject` tab and click one of characters 64-71 (the fifth row
   of the grid). Draw on it.
6. Press Cmd+S in each graphics tab. The sprite set writes `sprites.asm` and the charset
   writes `chars.bin` as it saves (you can change that under Export…).
7. Press Cmd+R again: VICE shows your changes.

Cmd+Z and Shift+Cmd+Z undo and redo in the graphics editors. The tools above the grid
shift, mirror, rotate, invert and clear the current sprite or character; Copy and Paste
(Cmd+C, Cmd+V) copy a whole one.

The letters come from the C64's character ROM, copied to RAM by `main.asm`; only
characters 64-71 come from `chars.charsetproject`.
