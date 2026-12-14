//==============================================================================
//  ASSEMBLY TUTORIAL  .  Part 9: Demo effects  .  Lesson 52
//  The ghost byte
//==============================================================================
//
//  WHAT YOU WILL SEE
//    The bottom border is open, and in it: moving diagonal stripes over
//    color bars, then a row of black columns. All of it is drawn by ONE
//    byte of memory, $3fff, changed while the picture is being drawn.
//    The top border shows the ghost byte too. RUN/STOP goes back to BASIC.
//
//  WHAT YOU WILL LEARN
//    . what the VIC-II shows where there is no screen: the "idle state"
//    . why it's always the last byte of the VIC bank
//    . drawing with it: once per line, and several times in one line
//
//==============================================================================

//  [KICK ASSEMBLER] BasicUpstart2, .const, .fill, .for.
//  PLAIN 6502 VERSION: hand-written stub, NAME = value, the tables typed
//  out, and "nop" written n times for .fill n, $ea.
BasicUpstart2(start)


//------------------------------------------------------------------------------
//  THE IDLE STATE
//------------------------------------------------------------------------------
//  The VIC-II reads graphics data on every line it draws. On text lines it
//  reads the screen and character set. Outside the text area (where it is
//  normally covered by the border) it is in "idle state": it keeps on
//  reading, but always the same address, the last byte of its 16 KB bank:
//    bank 0: $3fff   bank 1: $7fff   bank 2: $bfff   bank 3: $ffff
//  ($39ff, $79ff ... in extended color mode, Lesson 28.)
//    https://commodorenavigator.com/memory-map.html#/addr/3FFF
//
//  That byte is drawn like one character row: each 1 bit a BLACK pixel,
//  each 0 bit the background color ($d021), repeated every 8 pixels
//  across the line. Normally the border hides it. Open the border (Lesson
//  38) and it appears: the "ghost byte". Most demos set it to 0. Many use
//  it on purpose, as here.
//
//  The VIC-II reads it fresh for every 8 pixels. So a program that writes
//  $3fff at the right moments can change it once per line (stripes), or
//  several times along a line (columns). The timing comes from a stable
//  raster (Lesson 25): no jitter, or the edges would shake.

.const VIC_CTRL1   = $d011
.const VIC_RASTER  = $d012
.const VIC_IRQ     = $d019
.const VIC_IRQMASK = $d01a
.const BACKGROUND  = $d021
.const CIA1_ICR    = $dc0d
.const CIA2_ICR    = $dd0d
.const IRQ_VECTOR  = $fffe
.const NMI_VECTOR  = $fffa
.const GHOST       = $3fff
.const FRAME       = $fb    // zero page variables
.const FULL        = $fc
.const EMPTY       = $fd


start:
        sei
        lda #%01111111          // the set-up of Lesson 51
        sta CIA1_ICR
        sta CIA2_ICR
        lda CIA1_ICR
        lda CIA2_ICR
        lda #$35
        sta $01
        lda #<irq1
        sta IRQ_VECTOR
        lda #>irq1
        sta IRQ_VECTOR+1
        lda #<nmi
        sta NMI_VECTOR
        lda #>nmi
        sta NMI_VECTOR+1
        lda #%01010101          // the top border's ghost: fine stripes
        sta GHOST
        lda #1
        sta VIC_IRQMASK
        lda #249
        sta VIC_RASTER
        lda VIC_CTRL1
        and #%01111111
        sta VIC_CTRL1
        lda #$7f
        sta $dc00
        cli

wait:   lda $dc01               // RUN/STOP quits
        and #%10000000
        bne wait

        sei                     // back to normal (as in Lesson 51)
        lda #0
        sta VIC_IRQMASK
        asl VIC_IRQ
        lda #$1b
        sta VIC_CTRL1
        lda #6
        sta BACKGROUND
        lda #$37
        sta $01
        lda #%10000001
        sta CIA1_ICR
        cli
        rts


irq1:   pha
        txa
        pha
        tya
        pha
        lda VIC_CTRL1           // open the bottom border (Lesson 38)
        and #%11110111
        sta VIC_CTRL1
        lda #<irq2              // the double IRQ (Lesson 25)
        sta IRQ_VECTOR
        lda #>irq2
        sta IRQ_VECTOR+1
        inc VIC_RASTER
        asl VIC_IRQ
        tsx
        cli
        .fill 30, $ea

irq2:   txs
        ldx #8
wait1:  dex
        bne wait1
        bit $00
        lda VIC_RASTER
        cmp VIC_RASTER
        beq stable
stable:

//------------------------------------------------------------------------------
//  Part 1: one ghost byte and one background color per line, 20 lines
//------------------------------------------------------------------------------
//  The stripe for line X is pattern[(X + FRAME) & 7]: a single 1 bit that
//  moves one place per line, so the stripes are diagonal. FRAME grows by
//  1 each frame: they move.
        ldx #0                  //                          cycles
stripes:
        txa                     //  2
        clc                     //  2
        adc FRAME               //  3
        and #7                  //  2
        tay                     //  2
        lda pattern, y          //  4
        sta GHOST               //  4
        lda bars, x             //  4
        sta BACKGROUND          //  4
        ldy #5                  //  2
delay:  dey                     //  5 x 5 - 1
        bne delay               //    = 24
        nop                     //  2
        inx                     //  2
        cpx #20                 //  2
        bne stripes             //  3
//                                 2+2+3+2+2+4+4+4+4+2+24+2+2+2+3 = 63

//------------------------------------------------------------------------------
//  Part 2: the ghost byte changed 8 times on each line, 16 lines
//------------------------------------------------------------------------------
//  $ff = 8 black pixels, $00 = 8 background pixels. Each LDA zp / STA abs
//  takes 7 cycles = 56 pixels: columns 56 pixels wide.
        lda #$ff
        sta FULL
        lda #0
        sta EMPTY
        lda #7                  // yellow background, black columns
        sta BACKGROUND
        jsr drawColumns

        lda #%01010101          // the top border's ghost byte again
        sta GHOST
        lda #6
        sta BACKGROUND
        inc FRAME

        lda VIC_CTRL1           // 25 rows again (Lesson 51 explains
        ora #%00001000          // the AND)
        and #%01111111
        sta VIC_CTRL1
        lda #<irq1
        sta IRQ_VECTOR
        lda #>irq1
        sta IRQ_VECTOR+1
        lda #249
        sta VIC_RASTER
        asl VIC_IRQ
        pla
        tay
        pla
        tax
        pla
nmi:    rti

//------------------------------------------------------------------------------
//  The column loop, on a page of its own
//------------------------------------------------------------------------------
//  A branch that jumps into another 256-byte page takes 1 cycle more (4
//  instead of 3). That would make this loop 64 cycles and the columns
//  would lean. .align $100 puts the loop at the start of a page, so the
//  BNE stays in the same page. (Lesson 24 has the cycle table.)
//  [KICK ASSEMBLER] .align. PLAIN 6502 VERSION: * = an address ending in
//  $00, after the rest of the program.
.align $100
drawColumns:
        ldy #16                 //                          cycles
columns:
        lda FULL                //  3
        sta GHOST               //  4
        lda EMPTY               //  3
        sta GHOST               //  4
        lda FULL                //  3
        sta GHOST               //  4
        lda EMPTY               //  3
        sta GHOST               //  4
        lda FULL                //  3
        sta GHOST               //  4
        lda EMPTY               //  3
        sta GHOST               //  4
        lda FULL                //  3
        sta GHOST               //  4
        lda EMPTY               //  3
        sta GHOST               //  4
        dey                     //  2
        nop                     //  2   7 x 8 + 2 + 2 + 3 = 63
        bne columns             //  3

        rts

pattern: .byte $80, $40, $20, $10, $08, $04, $02, $01
.var barColors = List().add(9, 2, 8, 10, 15, 7, 1, 7, 15, 10, 8, 2, 9, 6)
bars:    .fill 20, barColors.get(mod(i, 14))


//------------------------------------------------------------------------------
//  TRY THIS
//------------------------------------------------------------------------------
//  1. Change the pattern to $c0, $60, $30 ... (two bits): wider stripes.
//  2. Turn the pattern table around: the stripes lean the other way.
//  3. In part 2, replace one "lda FULL" by "lda #%10101010" (2 cycles
//     less!) and add a NOP to keep 63 cycles.
//  4. Set $3fff to 0 in the top lines: the top border goes clean.
//
//  NEXT LESSON: Lesson 53, "FLD: pushing the screen down".
//==============================================================================
