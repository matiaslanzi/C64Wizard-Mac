# Charset editor

Character sets (`.charsetproject`) open in the charset editor. A charset has 256 characters of
8x8 pixels: 2048 bytes, the size of the C64's character memory. Make one with
**File > New File…**, starting from the C64's upper case / graphics set, the lower case / upper
case set, or an empty set.

## The layout

- **Left:** all 256 characters. Click one to edit it. The status line shows its number in
  decimal and hex (`$41`), which is also its screen code.
- **Middle:** the drawing grid for the selected character.
- **Right:** the mode, the colors and the palette.

## Drawing

Drawing works as in the [sprite editor](sprite-editor.md): the left button paints the selected
color slot, the right button paints the background, and the tool row has **✎ Pencil**,
**▨ Fill**, shift, mirror, rotate, **Invert**, **Clear**, **Copy**, **Paste** and **Grid**.
Cmd+Z and Shift+Cmd+Z undo and redo.

## Hires and multicolor

**Mode** sets the text mode of the whole charset:

- **Hires**: every character has one color on the background.
- **Multicolor**: a character whose color is **8–15** is shown in multicolor (4x8
  double-wide pixels using the background, Multicolor 1 at `$d022`, Multicolor 2 at `$d023`
  and the character color minus 8). A character with color 0–7 stays hires. On a real C64
  this is bit 3 of color RAM.

The character color is kept per character, so the editor shows each one the way the C64
would.

**ECM** and **TED ECM** charsets are hires characters (only 0–63 are shown on a screen in ECM;
the screen code's top bits choose the background there, see the
[screen editor](screen-editor.md)).

**CBM-II 7x0 8x14** charsets have 8x14 hires characters in 16-byte cells, as on the CBM 710
and 720 (see [CBM-II](cbm2.md)). This mode is C64Wizard's own; other tools can't open it.

## The machine's own characters

**Load ROM Charset…** replaces every character with the character ROM of the project's
machine, either **Uppercase / graphics** or **Lowercase / uppercase**. C64Wizard comes
without ROMs (they are © Commodore Business Machines): every machine's character ROM is read
from the VICE you installed (its `share/vice` folder). For the C64 you can also choose a ROM
file in **Preferences > General > C64 character ROM**. Without VICE or that file, new charsets
start empty and Load ROM Charset says what is missing. Machines whose ROM holds 128
characters per set (Plus/4, PET, CBM-II) get the reversed ones as characters 128-255.

## Export

**Export…** writes all 256 characters as:

- **Kick Assembler source (.asm)** with `.byte` lines,
- **Raw binary** (2048 bytes), ready for `.import binary`,
- **PNG** of the whole set.

For source and binary, the save window has two options, as for [sprites](sprite-editor.md):
**Include the file in the project** (on to start with) and **Export to this file again on every
save**. **Export… > Stop exporting on save** turns the second one off again.

**Import…** reads a raw charset (8 bytes per character) starting at the selected character.

## Using a charset in your program

The VIC-II reads characters from a 2 KB block chosen by bits 1–3 of `$d018`. For a charset at
`$3000` with the screen at `$0400`:

```
        * = $3000 "Charset"
        .import binary "chars.bin"

        lda #%00011100        // screen $0400, charset $3000
        sta $d018
```

Charsets made here are also used by the [character screen](screen-editor.md) and
[map](map-editor.md) editors.
