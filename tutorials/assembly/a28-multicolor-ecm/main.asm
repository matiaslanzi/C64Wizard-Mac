//==============================================================================
//  ASSEMBLY TUTORIAL  .  Part 5: VIC-II graphics  .  Lesson 28
//  Multicolor and extended background color characters
//==============================================================================
//
//  WHAT YOU WILL SEE
//    The top half of the screen is in multicolor mode: a row of
//    four-color balls and trees next to ordinary text. The bottom half is
//    in extended color mode: the same word four times, each on its own
//    background color. A raster split (Lesson 19) switches between them.
//
//  WHAT YOU WILL LEARN
//    . multicolor characters: 4 x 8 double-wide pixels, 4 colors
//    . mixing hires and multicolor characters through color RAM
//    . extended background color mode (ECM): 64 characters, 4 backgrounds
//    . the mode bits in $d011 and $d016
//
//==============================================================================

//  [KICK ASSEMBLER] BasicUpstart2, .const, .encoding/.text.
//  PLAIN 6502 VERSION: hand-written stub, NAME = value, screen codes as
//  .byte numbers.
BasicUpstart2(start)


//------------------------------------------------------------------------------
//  MULTICOLOR CHARACTERS   ($d016 bit 4 = 1)
//------------------------------------------------------------------------------
//  Pixels are read in pairs: each character becomes 4 x 8 pixels, twice as
//  wide, and each pair of bits picks one of four colors:
//    %00  background        $d021
//    %01  shared color 1   $d022
//    %10  shared color 2   $d023
//    %11  the character's own color from color RAM (only colors 0-7)
//  A character is multicolor only if its color RAM value is 8 or more.
//  With 0-7 it stays a normal hires character. Both mix on one screen.
//    https://commodorenavigator.com/memory-map.html#/addr/D016
//    https://commodorenavigator.com/memory-map.html#/addr/D022
//
//  EXTENDED BACKGROUND COLOR MODE (ECM)   ($d011 bit 6 = 1)
//  The top 2 bits of each screen code choose the background color:
//    codes   0- 63  background $d021      codes 128-191  $d023
//    codes  64-127  background $d022      codes 192-255  $d024
//  The low 6 bits choose the shape, so only 64 shapes are available.
//    https://commodorenavigator.com/memory-map.html#/addr/D024
//
//  Never set both: ECM + multicolor is an "invalid" mode that shows black.

.const CHARSET     = $3000
.const SCREEN      = $0400
.const COLOR      = $d800
.const VIC_CTRL1   = $d011
.const VIC_RASTER  = $d012
.const VIC_CTRL2   = $d016
.const VIC_MEM     = $d018
.const VIC_IRQ     = $d019
.const VIC_IRQMASK = $d01a
.const BGCOL0      = $d021
.const BGCOL1      = $d022
.const BGCOL2      = $d023
.const BGCOL3      = $d024
.const CIA1_ICR    = $dc0d
.const IRQ_VECTOR  = $0314
.const SPLIT_LINE  = 50 + 8*12 - 2  // just above text row 12


start:
//  The first 64 characters from ROM (letters and digits), as in Lesson 27,
//  then our three multicolor shapes at screen codes 64, 65 and 66.
        sei
        lda #$33
        sta $01
        ldx #0
copy:   lda $d000, x
        sta CHARSET, x
        lda $d100, x
        sta CHARSET + $100, x
        inx
        bne copy
        lda #$37
        sta $01

        ldx #3*8-1
shapes: lda mcShapes, x
        sta CHARSET + 64*8, x
        dex
        bpl shapes

        lda VIC_MEM
        and #%11110001
        ora #%00001100          // charset at $3000
        sta VIC_MEM

        lda #6                  // the colors
        sta BGCOL0              // background: blue
        lda #1
        sta BGCOL1              // shared 1: white  (ECM: 2nd background)
        lda #9
        sta BGCOL2              // shared 2: brown  (ECM: 3rd background)
        lda #2
        sta BGCOL3              //                  (ECM: 4th background)

        jsr drawScreen

//  The raster split: multicolor above, ECM below.
//  SEI again! drawScreen called the KERNAL's CHROUT ($ffd2), and the
//  KERNAL's screen routines end with CLI: interrupts are back on. If the
//  VIC-II's raster IRQ were switched on before our vector is in place, the
//  KERNAL's handler would never acknowledge it, and the C64 would hang.
        sei
        lda #%01111111
        sta CIA1_ICR
        lda CIA1_ICR
        lda #1
        sta VIC_IRQMASK
        lda #0
        sta VIC_RASTER
        lda VIC_CTRL1
        and #%01111111
        sta VIC_CTRL1
        lda #<irqTop
        sta IRQ_VECTOR
        lda #>irqTop
        sta IRQ_VECTOR+1
        cli
        rts


irqTop:                         // line 0: multicolor on, ECM off
        lda #1
        sta VIC_IRQ
        lda VIC_CTRL1
        and #%10111111          // ECM off
        sta VIC_CTRL1
        lda VIC_CTRL2
        ora #%00010000          // multicolor on
        sta VIC_CTRL2
        lda #SPLIT_LINE
        sta VIC_RASTER
        lda #<irqBottom
        sta IRQ_VECTOR
        lda #>irqBottom
        sta IRQ_VECTOR+1
        jmp $ea31               // keyboard and cursor (Lesson 19)

irqBottom:                      // row 12 and below: ECM on, multicolor off
        lda #1
        sta VIC_IRQ
        lda VIC_CTRL2
        and #%11101111          // multicolor off first ...
        sta VIC_CTRL2
        lda VIC_CTRL1
        ora #%01000000          // ... then ECM on
        sta VIC_CTRL1
        lda #0
        sta VIC_RASTER
        lda #<irqTop
        sta IRQ_VECTOR
        lda #>irqTop
        sta IRQ_VECTOR+1
        jmp $ea81


//------------------------------------------------------------------------------
//  drawScreen
//------------------------------------------------------------------------------
drawScreen:
        lda #147
        jsr $ffd2               // clear the screen

        ldx #0                  // row 4: ball, tree, gradient, repeated
mcRow:  txa
        and #3
        cmp #3
        beq gap
        clc
        adc #64                 // screen codes 64, 65, 66
        sta SCREEN + 4*40 + 4, x
        lda #8 + 5              // color RAM 8-15: multicolor. The own
        sta COLOR + 4*40 + 4, x // color is the low 3 bits: 5 = green
gap:    inx
        cpx #32
        bne mcRow

        ldx #0                  // rows 2 and 7: ordinary text (color < 8)
text1:  lda topText, x
        sta SCREEN + 2*40 + 4, x
        lda #1
        sta COLOR + 2*40 + 4, x
        lda mcText, x
        sta SCREEN + 7*40 + 4, x
        lda #13                 // 13 = 8 + 5: these letters are drawn in
        sta COLOR + 7*40 + 4, x // multicolor too. Hard to read!
        inx
        cpx #20
        bne text1

//  ECM rows: the word four times, with 0, 64, 128 and 192 added.
        ldy #0                  // Y = which copy (0-3)
ecmCopy:
        ldx #0
ecmChar:
        lda ecmText, x
        clc
        adc ecmAdd, y
        pha
        lda ecmRowLo, y
        sta $fb
        lda ecmRowHi, y
        sta $fc
        pla
        sty $fd
        stx $fe
        ldy $fe
        sta ($fb), y
        ldy $fd
        inx
        cpx #20
        bne ecmChar
        iny
        cpy #4
        bne ecmCopy

        ldx #0                  // ECM color RAM: the text color, black
ecmCol: lda #0
        sta COLOR + 14*40, x
        sta COLOR + 16*40, x
        sta COLOR + 18*40, x
        sta COLOR + 20*40, x
        inx
        cpx #40
        bne ecmCol
        rts


//------------------------------------------------------------------------------
//  Data
//------------------------------------------------------------------------------
//  Multicolor shapes: each row is 4 double pixels. 00 = background,
//  01 = white, 10 = brown, 11 = the own color (green).
mcShapes:
        .byte %00010100         // 64: a ball, white shine on green
        .byte %01111111
        .byte %11111111
        .byte %11111111
        .byte %11111111
        .byte %11111111
        .byte %00111100
        .byte %00000000

        .byte %00111100         // 65: a tree, green top, brown trunk
        .byte %11111111
        .byte %11111111
        .byte %00111100
        .byte %00101000
        .byte %00101000
        .byte %10101010
        .byte %00000000

        .byte %01010101         // 66: four stripes, one per color
        .byte %01010101
        .byte %10101010
        .byte %10101010
        .byte %11111111
        .byte %11111111
        .byte %00000000
        .byte %00000000

.encoding "screencode_upper"
topText: .text "HIRES TEXT, COLOR 1"
mcText:  .text "MULTICOLOR LETTERS!"
ecmText: .text "  EXTENDED COLOR   "
ecmAdd:  .byte 0, 64, 128, 192
ecmRowLo: .byte <(SCREEN + 14*40), <(SCREEN + 16*40), <(SCREEN + 18*40), <(SCREEN + 20*40)
ecmRowHi: .byte >(SCREEN + 14*40), >(SCREEN + 16*40), >(SCREEN + 18*40), >(SCREEN + 20*40)


//------------------------------------------------------------------------------
//  TRY THIS
//------------------------------------------------------------------------------
//  1. Change $d022 and $d023 while the program runs (POKE 53282 / 53283
//     from BASIC). Every multicolor character changes at once: cheap
//     color cycling.
//  2. Give each ball a different own color: color RAM 8, 9 ... 15.
//  3. Type in the bottom half. What happens to letters past code 63, like
//     the shifted ones?
//
//  NEXT LESSON: Lesson 29, "VIC-II banks: $dd00 and $d018".
//==============================================================================
