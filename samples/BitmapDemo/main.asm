// BitmapDemo: a picture from the bitmap editor (picture.graphicscreen) shown in VICE.
//
// Saving picture.graphicscreen writes picture.asm (the project sets it as the element's
// target file), which this program imports. Draw, Cmd+S, Cmd+R: VICE shows your changes.
// Switch the editor to Hires and the program shows a hires bitmap instead.
//
// Memory: code at $0810, the bitmap at $2000, screen RAM at $0400 (VIC bank 0).

BasicUpstart2(start)

* = $2000 "Bitmap"
#import "picture.asm"

.const SCREEN = $0400
.const COLORS = $d800

* = $0810 "Code"
start:
        sei
        lda #picture_background
        sta $d020               // border and background: the picture's background color
        sta $d021

        // screen RAM holds two colors per cell, color RAM the third (multicolor only)
        ldx #0
copy:
        .for (var page = 0; page < 4; page++) {
          lda picture_screen + page * 250, x
          sta SCREEN + page * 250, x
          .if (picture_multicolor == 1) {
            lda picture_colorram + page * 250, x
            sta COLORS + page * 250, x
          }
        }
        inx
        cpx #250
        bne copy

        lda #$3b                // bitmap mode, screen on, 25 rows
        sta $d011
        lda #(picture_multicolor == 1 ? $18 : $08)   // multicolor on/off, 40 columns
        sta $d016
        lda #$18                // screen RAM at $0400, bitmap at $2000
        sta $d018
        cli
forever:
        jmp forever

.if (picture_cells_wide != 40 || picture_cells_high != 25) {
  .error "This program shows a 320x200 picture (40x25 cells)"
}
