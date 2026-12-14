// ScreenDemo: a title screen from the character screen editor (screen.charscreen) and a
// scrolling level from the map editor (level.mapproject).
//
// Saving screen.charscreen writes screen.asm, saving level.mapproject writes level.asm (the
// project sets those files as the elements' targets). Edit, Cmd+S, Cmd+R: VICE shows it.
//
// Memory: code at $0810, the charset copied to $3000, screen at $0400, data from $4000.

BasicUpstart2(start)

* = $4000 "Data"
#import "screen.asm"
#import "level.asm"

// the tile tables for character position k (0/1 top row, 2/3 bottom row of a tile)
.function tileChars(k) {
  .if (k == 0) .return level_tile_chars_0
  .if (k == 1) .return level_tile_chars_1
  .if (k == 2) .return level_tile_chars_2
  .return level_tile_chars_3
}
.function tileColors(k) {
  .if (k == 0) .return level_tile_colors_0
  .if (k == 1) .return level_tile_colors_1
  .if (k == 2) .return level_tile_colors_2
  .return level_tile_colors_3
}

.const SCREEN   = $0400
.const COLORS   = $d800
.const CHARSET  = $3000
.const MAP_TOP  = 13               // first screen row of the map
.const MAP_ROWS = 12               // 6 rows of 2x2 tiles
.const SPEED    = 6                // frames per step

// what this program expects from the exports (the editors can change everything else)
.errorif screen_width != 40, "screen.charscreen must be 40 characters wide"
.errorif screen_height > 12, "screen.charscreen may be at most 12 rows high"
.errorif level_tile_width != 2 || level_tile_height != 2, "level.mapproject must use 2x2 tiles"
.errorif level_height < 6, "level.mapproject needs at least 6 rows of tiles"
.errorif level_width < 20 || level_width > 127, "level.mapproject must be 20-127 tiles wide"

.const MAP_CHARS = level_width * 2  // map width in characters

* = $0810 "Code"
start:
        lda #0
        sta $d020
        lda #screen_background
        sta $d021
        lda #$93                    // clear the screen
        jsr $ffd2

        // the charset (from the screen's export) to $3000
        ldx #0
!copy:
        .for (var page = 0; page < 8; page++) {
          lda screen_charset + page * 256, x
          sta CHARSET + page * 256, x
        }
        inx
        bne !copy-
        lda #%00011100              // screen $0400, charset $3000
        sta $d018

        // the title screen into the top rows
        ldx #0
!copy:
        .for (var part = 0; part < 2; part++) {
          lda screen_screen + part * 240, x
          sta SCREEN + part * 240, x
          lda screen_colors + part * 240, x
          sta COLORS + part * 240, x
        }
        inx
        cpx #240
        bne !copy-

        lda #0
        sta offset
loop:
        jsr drawMap
        ldy #SPEED
!wait:
        lda $d012                   // wait for the bottom of the screen, SPEED times
        cmp #$fb
        bne !wait-
!leave:
        lda $d012
        cmp #$fb
        beq !leave-
        dey
        bne !wait-
        inc offset                  // one character further, around at the end
        lda offset
        cmp #MAP_CHARS
        bne loop
        lda #0
        sta offset
        jmp loop

// Draws MAP_ROWS rows of the map from column `offset` (in characters), wrapping around.
drawMap:
        .for (var row = 0; row < MAP_ROWS; row++) {
          .var tileRow = floor(row / 2)
          .var k = mod(row, 2) * 2   // character position in the tile: 0/1 top, 2/3 bottom
          ldx #0
!col:
          txa
          clc
          adc offset
          cmp #MAP_CHARS
          bcc !+
          sbc #MAP_CHARS
!:        lsr                       // tile column; carry = right half of the tile
          tay
          lda level_map + tileRow * level_width, y
          tay
          bcs !right+
          lda tileChars(k), y
          sta SCREEN + (MAP_TOP + row) * 40, x
          lda tileColors(k), y
          jmp !put+
!right:
          lda tileChars(k + 1), y
          sta SCREEN + (MAP_TOP + row) * 40, x
          lda tileColors(k + 1), y
!put:
          sta COLORS + (MAP_TOP + row) * 40, x
          inx
          cpx #40
          bne !col-
        }
        rts

offset: .byte 0
