//==============================================================================
//  ASSEMBLY TUTORIAL  .  Part 6: Sprites  .  Lesson 39
//  Sprite multiplexing: more than 8 sprites
//==============================================================================
//
//  WHAT YOU WILL SEE
//    32 balls on screen at once, in four rows of eight, each row swaying
//    on its own sine wave in its own color. The VIC-II only has 8
//    sprites: each one is used four times per frame.
//
//  WHAT YOU WILL LEARN
//    . the idea behind multiplexing: reuse a sprite after the beam has
//      finished drawing it
//    . a "zone" multiplexer: a raster IRQ per row moves all 8 sprites down
//    . how far apart the rows must be, and what happens if they're not
//
//==============================================================================

//  [KICK ASSEMBLER] BasicUpstart2, .const, .align, .fill.
//  PLAIN 6502 VERSION: hand-written stub, NAME = value, "* =" a multiple of
//  64 instead of .align 64, the sine table typed out.
BasicUpstart2(start)


//------------------------------------------------------------------------------
//  REUSING SPRITES
//------------------------------------------------------------------------------
//  The VIC-II reads a sprite's y position each line and starts drawing it
//  when the line matches. Once the 21 lines are drawn, it's done with that
//  sprite for the rest of the frame... unless we change its y to a line
//  further down. Then it draws the sprite again there.
//
//  So: show 8 sprites at y = 60. When the beam is past line 60 + 21, set
//  all 8 to y = 105 (and change colors, pointers, x...). Past 105 + 21,
//  move them to 150. And so on. Each raster IRQ moves the sprites to the
//  next row, just below the beam. This is a "zone" multiplexer: simple,
//  because the rows are fixed. Game multiplexers sort sprites by y every
//  frame and handle any positions: same idea, more bookkeeping.
//
//  Rule: the new y must be set BEFORE the beam reaches it, but AFTER the
//  old row is finished. Here each IRQ comes 2 lines after a row ends.
//    https://commodorenavigator.com/memory-map.html#/addr/D001

.const SPR_X       = $d000
.const SPR_Y       = $d001
.const SPR_ENABLE  = $d015
.const SPR_MCOL    = $d01c
.const SPR_MC0     = $d025
.const SPR_MC1     = $d026
.const SPR_COL     = $d027
.const SPR_PTRS    = $07f8
.const VIC_CTRL1   = $d011
.const VIC_RASTER  = $d012
.const VIC_IRQ     = $d019
.const VIC_IRQMASK = $d01a
.const CIA1_ICR    = $dc0d
.const IRQ_VECTOR  = $0314
.const ROWS        = 4


start:
        sei
        lda #147
        jsr $ffd2
        sei                     // CHROUT ended with CLI (Lesson 28)
        ldx #7
pointers:
        lda #ball / 64
        sta SPR_PTRS, x
        dex
        bpl pointers
        lda #$ff
        sta SPR_ENABLE
        sta SPR_MCOL            // all multicolor
        lda #1
        sta SPR_MC0
        lda #11
        sta SPR_MC1

        lda #%01111111
        sta CIA1_ICR
        lda CIA1_ICR
        lda #1
        sta VIC_IRQMASK
        lda VIC_CTRL1
        and #%01111111
        sta VIC_CTRL1
        lda #0
        sta row
        lda irqLines
        sta VIC_RASTER
        lda #<irq
        sta IRQ_VECTOR
        lda #>irq
        sta IRQ_VECTOR+1
        cli
        rts


//------------------------------------------------------------------------------
//  One handler for all rows: set up the 8 sprites for row "row"
//------------------------------------------------------------------------------
irq:
        lda #1
        sta VIC_IRQ
        ldx row
        lda rowY, x             // the row's y and color
        ldy rowColor, x
        ldx #14
setRow: sta SPR_Y, x            // all 8 y registers
        dex
        dex
        bpl setRow
        tya
        ldx #7
setCol: sta SPR_COL, x
        dex
        bpl setCol

//  x positions: each ball at its own place on the row's sine wave.
        ldx row
        lda phase, x            // the row's sine phase ...
        clc
        adc #3                  // ... moves on every frame
        sta phase, x
        tay
        ldx #0
setX:   lda sine, y
        clc
        adc baseX, x
        sta SPR_X, x            // $d000, $d002 ... (X = 0, 2, 4 ...)
        tya
        clc
        adc #12                 // the next ball sits a bit further on
        tay                     // the wave
        inx
        inx
        cpx #16
        bne setX

        ldx row                 // the next row, and when it is due
        inx
        cpx #ROWS
        bne notLast
        ldx #0
notLast:
        stx row
        lda irqLines, x
        sta VIC_RASTER
        cpx #1                  // once a frame: KERNAL keyboard + cursor
        bne quick
        jmp $ea31
quick:  jmp $ea81


row:       .byte 0
//  Row positions. Each IRQ comes 2 lines after the previous row's last
//  line (y + 21), and well before its own row starts.
rowY:      .byte  60, 105, 150, 195
irqLines:  .byte  20,  83, 128, 173   // row 0's IRQ: up in the top border
rowColor: .byte   2,   5,   4,   7
phase:     .byte   0,  64, 128, 192
baseX:     .byte  24, 0, 53, 0, 82, 0, 111, 0, 140, 0, 169, 0, 198, 0, 227, 0
//  (one entry per x register: the 0s are never used, they keep the
//  table in step with X = 0, 2, 4 ...). The largest x is 227 + 20: it
//  stays below 256, so no 9th bits are needed (Lesson 35).

sine:      .fill 256, round(10 + 10 * sin(toRadians(i * 360 / 256)))

.align 64
ball:
        .byte 0, 60, 0
        .byte 0, 255, 0
        .byte 1, 127, 192
        .byte 13, 106, 240
        .byte 5, 90, 176
        .byte 5, 90, 176
        .byte 53, 90, 188
        .byte 57, 106, 172
        .byte 57, 106, 172
        .byte 58, 170, 172
        .byte 58, 170, 172
        .byte 58, 170, 172
        .byte 58, 170, 172
        .byte 58, 170, 172
        .byte 62, 170, 188
        .byte 14, 170, 176
        .byte 14, 170, 176
        .byte 15, 170, 240
        .byte 3, 255, 192
        .byte 0, 255, 0
        .byte 0, 60, 0
        .byte 0


//------------------------------------------------------------------------------
//  TRY THIS
//------------------------------------------------------------------------------
//  1. Move row 1 up to y = 85: it overlaps row 0. What happens to the
//     lower half of row 0?
//  2. Add a fifth row at y = 240 (IRQ at 218).
//  3. Make a sixth and seventh row: how many sprites can you get on the
//     screen? Watch the CPU time: set the border color at the start and
//     end of the IRQ to see how much of each frame it takes.
//
//  NEXT LESSON: Part 7 begins. Lesson 40, "Playing a note on the SID".
//==============================================================================
