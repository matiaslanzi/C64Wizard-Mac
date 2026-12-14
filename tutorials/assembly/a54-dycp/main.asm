//==============================================================================
//  ASSEMBLY TUTORIAL  .  Part 9: Demo effects  .  Lesson 54
//  DYCP: a sine wave scroller
//==============================================================================
//
//  WHAT YOU WILL SEE
//    A message scrolls smoothly across the middle of the screen, every
//    letter riding up and down on a moving wave, in rainbow colors. Each
//    letter is at its own height, pixel by pixel, though the screen is
//    plain text mode. RUN/STOP + RESTORE stops it.
//
//  WHAT YOU WILL LEARN
//    . DYCP, "different Y character position": the classic demo scroller
//    . drawing into a character set as if it were a bitmap
//    . a band of the screen with its own charset and scroll ($d018, $d016)
//
//==============================================================================

//  [KICK ASSEMBLER] BasicUpstart2, .const, .fill with sin(), .encoding.
//  PLAIN 6502 VERSION: hand-written stub, NAME = value, the tables typed
//  out, the text as screen codes.
BasicUpstart2(start)


//------------------------------------------------------------------------------
//  THE IDEA
//------------------------------------------------------------------------------
//  In text mode a letter can only sit on a character row: 8 pixel steps.
//  DYCP cheats: the scroller band is 4 rows tall, and each of its 40
//  columns gets 4 characters of its OWN (160 different characters):
//        column 0: chars 0-3     column 1: chars 4-7  ...
//  Those 4 characters stacked are a little 8 x 32 pixel canvas. Every
//  frame, for each column, the program erases the letter it drew there
//  last time and copies the letter's 8 bytes in again at height
//  sine(column + time): 0 to 24 pixels down. The letter is drawn at any
//  height we like.
//
//  SPEED MATTERS: all 40 columns must be done within one frame, or the
//  IRQ that switches the charset comes too late and the band flickers.
//  Erasing only the old 8 bytes (not all 32) is what makes it fit: about
//  half a frame of CPU time.
//
//  The 4 characters of a column are 32 bytes in a row in the charset
//  (4 x 8): so column c's canvas is just bytes c*32 to c*32+31. Clearing
//  and drawing are simple loops.
//
//  Moving sideways: fine scroll $d016 (Lesson 31) 0-7, and every 8 pixels
//  every column takes the next letter of the text.
//
//  The band needs its own charset and scroll, but the rest of the screen
//  should stay normal: two raster IRQs switch $d018 and $d016 just before
//  and just after the band (Lesson 21).
//    https://commodorenavigator.com/memory-map.html#/addr/D018

.const VIC_CTRL1   = $d011
.const VIC_RASTER  = $d012
.const VIC_CTRL2   = $d016
.const VIC_MEMORY  = $d018
.const VIC_IRQ     = $d019
.const VIC_IRQMASK = $d01a
.const CIA1_ICR    = $dc0d
.const IRQ_VECTOR  = $0314
.const SCREEN      = $0400
.const CHARSET     = $3000  // the 160 canvas characters ($d018 = $1c)
.const FONT        = $3800  // a RAM copy of the ROM letters
.const ROW         = 10     // the band: text rows 10-13
.const BAND_TOP    = 51 + ROW * 8 - 3        // IRQ lines: just before ...
.const BAND_END    = 51 + (ROW + 4) * 8 + 1  // ... and just after
.const CANVAS      = $fb    // zero page pointers
.const LETTER      = $fd


start:
        sei
        jsr copyFont
        lda #147                // clear the screen, then put the canvas
        jsr $ffd2               // characters in the band
        ldx #0                  // X = column
cols:   txa                     // char = column * 4 + row
        asl
        asl
        sta SCREEN + ROW * 40, x
        clc
        adc #1
        sta SCREEN + (ROW + 1) * 40, x
        adc #1
        sta SCREEN + (ROW + 2) * 40, x
        adc #1
        sta SCREEN + (ROW + 3) * 40, x
        txa                     // a rainbow, one color per column
        and #7
        tay
        lda rainbow, y
        sta $d800 + ROW * 40, x
        sta $d800 + (ROW + 1) * 40, x
        sta $d800 + (ROW + 2) * 40, x
        sta $d800 + (ROW + 3) * 40, x
        inx
        cpx #40
        bne cols

        lda #%01111111          // raster IRQs (Lesson 19)
        sta CIA1_ICR
        lda CIA1_ICR
        lda #<irqTop
        sta IRQ_VECTOR
        lda #>irqTop
        sta IRQ_VECTOR+1
        lda #1
        sta VIC_IRQMASK
        lda #BAND_TOP
        sta VIC_RASTER
        lda VIC_CTRL1
        and #%01111111
        sta VIC_CTRL1
        cli
        rts


//------------------------------------------------------------------------------
//  irqTop: the band's charset and fine scroll on
//------------------------------------------------------------------------------
irqTop: asl VIC_IRQ
        lda #$1c                // screen $0400, charset $3000
        sta VIC_MEMORY
        lda fine                // 38 columns (Lesson 31) + fine scroll
        sta VIC_CTRL2
        lda #<irqEnd
        sta IRQ_VECTOR
        lda #>irqEnd
        sta IRQ_VECTOR+1
        lda #BAND_END
        sta VIC_RASTER
        jmp $febc               // the KERNAL's "just return" (Lesson 21)


//------------------------------------------------------------------------------
//  irqEnd: normal screen again, then draw the next frame
//------------------------------------------------------------------------------
irqEnd: asl VIC_IRQ
        lda #$15                // the ROM font again
        sta VIC_MEMORY
        lda #$c8                // 40 columns, no scroll
        sta VIC_CTRL2
        lda #<irqTop
        sta IRQ_VECTOR
        lda #>irqTop
        sta IRQ_VECTOR+1
        lda #BAND_TOP
        sta VIC_RASTER

        jsr scroll
        jsr draw
        jmp $ea31               // keyboard, cursor, once per frame


//------------------------------------------------------------------------------
//  scroll: 2 pixels a frame; every 8, the text moves one letter
//------------------------------------------------------------------------------
scroll: lda fine
        sec
        sbc #2
        and #7
        ora #%11000000          // (bits 6-7: unused, set like the ROM)
        sta fine
        and #7
        cmp #6                  // wrapped from 0 to 6: next letter
        bne scrolled
        inc textPos
scrolled:
        inc time
        rts


//------------------------------------------------------------------------------
//  draw: every column's canvas, cleared and drawn again
//------------------------------------------------------------------------------
draw:   ldx #0                  // X = column
column: lda canvasLo, x         // CANVAS = CHARSET + column * 32
        sta CANVAS
        lda canvasHi, x
        sta CANVAS + 1

        lda oldHeight, x        // clear the letter drawn last frame:
        tay                     // only its 8 bytes, not all 32 (the
        lda #0                  // whole job must fit in one frame)
        sta (CANVAS), y
        iny
        sta (CANVAS), y
        iny
        sta (CANVAS), y
        iny
        sta (CANVAS), y
        iny
        sta (CANVAS), y
        iny
        sta (CANVAS), y
        iny
        sta (CANVAS), y
        iny
        sta (CANVAS), y

        txa                     // the letter: text[textPos + column]
        clc                     // (8-bit: wraps round the 256-byte text)
        adc textPos
        tay
        lda text, y
        sta LETTER              // LETTER = FONT + code * 8
        lda #0
        asl LETTER
        rol
        asl LETTER
        rol
        asl LETTER
        rol
        ora #>FONT
        sta LETTER + 1

        txa                     // the height: wave[column * 3 + time]
        sta height
        asl
        adc height
        adc time
        and #63
        tay
        lda wave, y
        sta oldHeight, x        // remember it, to clear it next frame
        clc                     // CANVAS += height: draw from there
        adc CANVAS
        sta CANVAS
        bcc noCarry
        inc CANVAS + 1
noCarry:
        ldy #7                  // the letter's 8 bytes
copy:   lda (LETTER), y
        sta (CANVAS), y
        dey
        bpl copy

        inx
        cpx #40
        bne column
        rts


//------------------------------------------------------------------------------
//  copyFont: letters and signs (screen codes 0-63) from ROM to FONT
//------------------------------------------------------------------------------
copyFont:
        lda #$33                // character ROM in (Lesson 22)
        sta $01
        ldx #0
cf:     lda $d000, x
        sta FONT, x
        lda $d100, x
        sta FONT + $100, x
        inx
        bne cf
        lda #$37
        sta $01
        rts


fine:     .byte $c0
textPos:  .byte 0
time:     .byte 0
height:   .byte 0
oldHeight: .fill 40, 0
rainbow:  .byte 2, 8, 7, 5, 13, 3, 14, 4
canvasLo: .fill 40, <(CHARSET + i * 32)
canvasHi: .fill 40, >(CHARSET + i * 32)
//  0 to 24 pixels down: 32 rows of canvas minus the letter's 8.
wave:     .fill 64, round(12 + 12 * sin(i * 2 * PI / 64))

.encoding "screencode_upper"
text:   .text "HELLO FROM C64 WIZARD! THIS IS A DYCP SCROLLER: EVERY "
        .text "LETTER HAS ITS OWN HEIGHT, DRAWN INTO A CHARACTER SET.   "
        .fill 256 - (* - text), 32  // spaces up to 256 bytes
//  [KICK ASSEMBLER] "* - text" is how many bytes so far.
//  PLAIN 6502 VERSION: count them, and pad with that many .byte 32.


//------------------------------------------------------------------------------
//  TRY THIS
//------------------------------------------------------------------------------
//  1. Change "column * 3" to "column * 8": a tighter wave.
//  2. Scroll 1 pixel a frame: SBC #1, and CMP #7 for the wrap.
//  3. Make the band 6 rows tall (48 pixels of travel): 6 chars per column,
//     48 bytes per canvas. What else must change?
//
//  NEXT LESSON: Lesson 55, "A plasma".
//==============================================================================
