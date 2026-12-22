# Sprite editor

Sprite sets (`.spriteproject`) open in the sprite editor. A set holds up to 256 sprites of
24x21 pixels. Make one with **File > New File… > Sprite set**, or open the GraphicsDemo sample
(**Help > Open Sample Project > GraphicsDemo**).

## The layout

- **Left:** the list of sprites. Click one to edit it; drag to reorder. **Add**,
  **Duplicate** and **Delete** sit above it.
- **Middle:** the big drawing grid for the selected sprite.
- **Right:** the mode, the colors, previews at real size and expanded (as with `$d017` and
  `$d01d`), and the animation player.

## Drawing

- **Left mouse button** paints with the selected color slot; **right mouse button** paints
  the background (erases).
- **✎ Pencil** draws single pixels; **▨ Fill** flood-fills an area.
- **Grid** shows or hides the pixel grid.
- The tool row has **shift** up, down, left and right (the pixels wrap around), **mirror**
  left/right and top/bottom, **rotate** left and right, **Invert** and **Clear**.
- **Copy** and **Paste** (Cmd+C, Cmd+V) copy a whole sprite to another one.
- **Undo** and **Redo** (Cmd+Z, Shift+Cmd+Z) undo every change, one at a time.

## Colors and modes

Each sprite is **Hires** (24x21, one color plus transparent) or **Multicolor**
(12x21 double-wide pixels in up to three colors plus transparent).

The color slots are:

| Slot | Register | Shared by |
|---|---|---|
| Background | `$d021` | all sprites (shown as transparent) |
| Sprite color | `$d027`–`$d02e` | this sprite only |
| Multicolor 1 | `$d025` | all multicolor sprites |
| Multicolor 2 | `$d026` | all multicolor sprites |

Click a slot to select it, then click a color in the palette to change that slot's color.

## Animation

**Animation** plays a range of sprites one after another: set **From sprite**, **To sprite**
and the **Speed** in milliseconds per frame, then click **Play**.

## Layers

**Show Layers** opens the layers panel: arrangements of sprites over a background, to see how
they look together (a multi-sprite character, a sprite over a scene color). A set can have
several layers; they are saved in the sprite project.

- **Add** / **Delete** make and remove layers; **Name**, **Background** and **Frame time** belong
  to the layer.
- **Add Sprite** puts the selected sprite on the layer, beside the last one. Select one in the
  list to set its **X**, **Y**, **Color**, **Wide** and **Tall** (expanded, as `$d01d`/`$d017`).
- Drag a sprite in the picture to move it. The first one in the list is in front, like sprite 0.
- Export > **Animated GIF of the layers** makes each layer a frame, shown for its frame time
  (or the animation speed when that is 0).

## Export

**Export…** writes all sprites as:

- **Kick Assembler source (.asm)**: a `sprite_N:` label and 64 `.byte` values per sprite, plus
  labels for the colors (`sprite_background`, `sprite_0_color`, `sprite_0_multicolor`, …).
  `#import` it in your program.
- **Raw binary**: 64 bytes per sprite (63 bytes of pixels and one pad byte), ready for
  `.import binary`.
- **PNG sheet**: a picture of all sprites.
- **Animated GIF**: the animation (From sprite to To sprite, at its speed) at four times the
  size, on the background color; it loops.

For source and binary, the save window has two options:

- **Include the file in the project** adds it to the open project. It is on to start with.
- **Export to this file again on every save** makes Cmd+S keep the exported file up to date, so
  your program always builds with the newest sprites. **Export… > Stop exporting on save**
  turns it off again.

**Import…** reads raw sprite data (64 bytes per sprite) into the set, starting at the selected
sprite.

## Using sprites in your program

Sprite data must start at a 64-byte boundary. The sprite pointer (at screen + `$3f8`) is the
address divided by 64:

```
#import "sprites.asm"

        * = $2000 "Sprites"   // $2000 / 64 = 128
        // ... sprite data here ...

        lda #128
        sta $07f8             // sprite 0 uses the data at $2000
        lda #sprite_0_color
        sta $d027
        lda #%00000001
        sta $d015             // sprite 0 on
```

Sprite sets are saved in C64 Studio's file format, so they open in C64 Studio as well.
