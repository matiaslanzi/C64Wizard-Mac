# Plus/4 and C16

Choose **Plus/4 and C16** in **File > New Project…** or **Project > Project Settings…**,
and the model: **Plus/4** (64K) or **C16** (16K; the C116 is the same machine). Projects run
and debug in VICE's **xplus4**, started with `-model plus4` or `-model c16`.

## Programs

- BASIC 3.5 starts at **$1001**: the starter `main.asm` puts `BasicUpstart` there and its
  code at $1010. A BASIC file is built with petcat `-w3 -l 1001`.
- The TED does video, sound and timers. The screen is at **$0C00** and its color bytes at
  **$0800**. Its registers are at $FF00-$FF3F: the border color is **$FF19**, the background
  **$FF15**, multicolor 1 and 2 are $FF16 and $FF17.
- A color byte is **luminance * 16 + color**: 16 colors in 8 luminances (black is black in
  all of them), 121 different colors in all. Bit 7 of a screen color byte makes the
  character flash.
- The C16 has 16K of RAM: programs must fit below $4000.

## Graphics

- **Character screen editor** and **charset editor**: modes *TED hires*, *TED
  multicolor* and *TED ECM* (extended color mode), with the TED's palette shown as 8 rows of 16 colors, one row per luminance.
- In TED multicolor mode, a character whose color has bit 3 set (colors 8-15 in each row) is
  multicolor. Its pixel pairs are 00 background, 01 multicolor 1, 10 multicolor 2 and 11 the
  character's color without bit 3 (the luminance stays).
- New charsets start with the Plus/4's own characters, read from the KERNAL ROM in VICE
  (they are at $D000 there). Export writes raw characters for a 1 KB boundary: point bits
  2-7 of $FF13 at them and clear bit 2 of $FF12 to use characters from RAM.
- In *TED ECM*, only characters 0-63 are used, each on one of four backgrounds; see the
  [character screen editor](screen-editor.md).

## Sample

**Plus4Demo** (Help > Open Sample Project) fills eight rows with the TED's colors, a row per
luminance, and steps the border through all 128 color bytes. F5 stops at `inc counter` when
`counter` is 3.
