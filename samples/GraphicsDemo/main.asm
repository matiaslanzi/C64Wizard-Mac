// GraphicsDemo: sprites and characters drawn in C64Wizard's own editors.
//
// sprites.spriteproject exports itself to sprites.asm every time you save it, and
// chars.charsetproject exports itself to chars.bin. So: edit a sprite or a character,
// press Cmd+S, then Cmd+R, and VICE shows your change.
//
//   sprite 0     the ship (hires), drawn in its sprite color
//   sprites 1-4  a spinning coin (multicolor), animated and moving across the screen
//   chars 64-71  the row of tiles under the text (screen codes $40-$47)

BasicUpstart2(start)

.const SCREEN  = $0400
.const COLORS  = $d800
.const CHARSET = $3000            // charset in RAM: $d018 bits 3-1 = %110
.const SPRITES = $2000            // sprite pointer = SPRITES / 64 = $80

// ---- data from the editors
* = SPRITES "Sprites"
#import "sprites.asm"             // sprite_0 ... sprite_7, plus color labels

* = $0810 "Main"
start:
        sei
        // copy the ROM charset to RAM so the letters still work
        lda #$33                    // character ROM visible at $d000
        sta $01
        ldx #0
copyRom:
        .for (var page = 0; page < 8; page++) {
            lda $d000 + page * 256, x
            sta CHARSET + page * 256, x
        }
        inx
        bne copyRom
        lda #$37
        sta $01
        cli

        // then our 8 tiles over screen codes $40-$47
        ldx #8 * 8 - 1
copyTiles:
        lda customChars, x
        sta CHARSET + $40 * 8, x
        dex
        bpl copyTiles

        lda #%00011100              // screen at $0400, charset at $3000
        sta $d018
        lda #sprite_background
        sta $d021
        lda #0
        sta $d020
        lda #1                      // white text
        sta $0286
        jsr $e544                   // clear the screen

        // the text
        ldx #textEnd - text - 1
printText:
        lda text, x
        sta SCREEN + 2 * 40 + 4, x
        dex
        bpl printText

        // the tiles, in the colors chosen in the charset editor
        ldx #7
drawTiles:
        txa
        clc
        adc #$40
        sta SCREEN + 5 * 40 + 16, x
        lda tileColors, x
        sta COLORS + 5 * 40 + 16, x
        dex
        bpl drawTiles

        // sprites: colors and multicolor flags come from the sprite editor
        lda #SPRITES / 64 + 0
        sta SCREEN + $3f8
        lda #SPRITES / 64 + 1
        sta SCREEN + $3f9
        lda #sprite_0_color
        sta $d027
        lda #sprite_1_color
        sta $d028
        lda #sprite_multicolor1
        sta $d025
        lda #sprite_multicolor2
        sta $d026
        lda #sprite_0_multicolor | sprite_1_multicolor << 1
        sta $d01c
        lda #172                    // ship in the middle, near the bottom
        sta $d000
        lda #200
        sta $d001
        lda #0
        sta $d002
        lda #120                    // coin
        sta $d003
        lda #%00000011
        sta $d015

mainLoop:
        lda #250                    // once per frame
waitLine:
        cmp $d012
        bne waitLine
waitNext:
        cmp $d012
        beq waitNext

        inc $d002                   // the coin moves right (and wraps at 255)
        inc tick
        lda tick
        and #7                      // a new frame every 8 screen frames
        bne mainLoop
        inc frame
        lda frame
        and #3
        clc
        adc #SPRITES / 64 + 1       // sprites 1-4
        sta SCREEN + $3f9
        jmp mainLoop

tick:   .byte 0
frame:  .byte 0
text:   .text "sprites and chars from c64wizard"
textEnd:
tileColors:
        .byte 10, 2, 7, 15, 14, 3, 5, 13
customChars:
        .import binary "chars.bin", $40 * 8, 8 * 8   // chars 64-71 of the charset
