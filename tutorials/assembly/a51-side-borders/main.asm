//==============================================================================
//  ASSEMBLY TUTORIAL  .  Part 9: Demo effects  .  Lesson 51
//  Opening the side borders
//==============================================================================
//
//  WHAT YOU WILL SEE
//    Big letters, "NO SIDE BORDERS", scroll along the bottom of the
//    picture, through the bottom border AND out through the left and right
//    borders, from one edge of the picture to the other. In that band
//    there is no border at all. RUN/STOP goes back to BASIC.
//
//  WHAT YOU WILL LEARN
//    . how the VIC-II decides where the left and right border start
//    . opening them by switching $d016 at one exact cycle, on every line
//    . sprites steal CPU cycles, and the loop must allow for it
//    . building sprites from the character ROM
//
//==============================================================================

//  [KICK ASSEMBLER] BasicUpstart2, .const, .fill, .for, .encoding/.text.
//  PLAIN 6502 VERSION: hand-written stub, NAME = value, "nop" written out
//  n times for .fill n, $ea, the tables typed out, the text as screen
//  codes (N = 14, O = 15 ...).
BasicUpstart2(start)


//------------------------------------------------------------------------------
//  HOW THE SIDE BORDERS WORK
//------------------------------------------------------------------------------
//  Lesson 38 opened the top and bottom borders by fooling the VIC-II's
//  check for "the line where the border starts". The left and right
//  borders have the same kind of check, but per PIXEL position:
//    40 columns ($d016 bit 3 = 1): right border starts at x = 344
//    38 columns ($d016 bit 3 = 0): right border starts at x = 335
//  So: in 40 column mode, wait until the beam is between 335 and 344,
//  and switch to 38 columns. 344 never comes for 38 columns, and 335 has
//  just gone by: the border isn't switched on. It also isn't switched on
//  at the left side then, so the whole line has no border.
//    https://commodorenavigator.com/memory-map.html#/addr/D016
//
//  The window is ONE CPU cycle (8 pixels) wide, and the trick must be done
//  again on every single line. That needs:
//    . a stable raster (Lessons 25-26): no jitter at all
//    . a loop that takes exactly one line per round
//    . no badlines (Lesson 24): they take 40 cycles away. In the opened
//      bottom border there are none, so that's where we work.
//    . the top and bottom border open too (Lesson 38). The side border
//      only opens where the top/bottom border is not shown.
//
//  DEC $d016 then INC $d016 does it: $c8 (40 cols) -> $c7 (38) -> $c8.
//  (Bit 3 is the 38/40 switch, the low 3 bits the fine scroll, 0 here:
//  $c8 - 1 = $c7 clears bit 3 and sets the scroll to 7 for a moment. In
//  the border nothing is scrolled, so it doesn't matter.)


//------------------------------------------------------------------------------
//  SPRITES STEAL CYCLES
//------------------------------------------------------------------------------
//  To show a sprite on a line, the VIC-II reads its 3 bytes, and it stops
//  the CPU to do so: 2 cycles per sprite, plus up to 3 to stop the CPU.
//  Sprites 3 to 7 are read at the very start of each line, one after the
//  other: about 12 cycles. So on lines with those 5 sprites, the CPU only
//  gets 63 - 12 = 51 cycles: our loop must take 51 cycles, not 63.
//  We use only sprites 3-7 because sprites 0-2 are read near the END of
//  the line, right where our DEC $d016 must happen.
//  The exact numbers here (51 per line, and the 45 cycle wait before the
//  loop) were found by trying, in VICE: a normal part of demo coding.
//  They are for PAL C64s (63 cycles a line).

.const VIC_CTRL1   = $d011
.const VIC_RASTER  = $d012
.const VIC_CTRL2   = $d016
.const VIC_IRQ     = $d019
.const VIC_IRQMASK = $d01a
.const SPR_X       = $d000
.const SPR_Y       = $d001
.const SPR_XHI     = $d010
.const SPR_ENABLE  = $d015
.const SPR_XEXPAND = $d01d
.const SPR_COL     = $d027
.const CIA1_ICR    = $dc0d
.const CIA2_ICR    = $dd0d
.const IRQ_VECTOR  = $fffe
.const NMI_VECTOR  = $fffa
.const GHOST       = $3fff  // Lesson 38
.const SPRITES     = $2000  // 5 sprites, blocks 128-132
.const BAND_Y      = 251    // the sprites' y: lines 252-272
.const SRC         = $fb
.const DST         = $fd


start:
        sei
        jsr makeSprites

        lda #%01111111          // no CIA interrupts (Lesson 22)
        sta CIA1_ICR
        sta CIA2_ICR
        lda CIA1_ICR
        lda CIA2_ICR
        lda #$35                // KERNAL out: no KERNAL time in the IRQ
        sta $01
        lda #<irq1
        sta IRQ_VECTOR
        lda #>irq1
        sta IRQ_VECTOR+1
        lda #<nmi
        sta NMI_VECTOR
        lda #>nmi
        sta NMI_VECTOR+1

        lda #0
        sta GHOST               // a clean open border
        ldx #4                  // sprites 3 to 7
spr:    txa
        clc
        adc #SPRITES / 64       // pointers 128-132
        sta $07fb, x
        lda colors, x
        sta SPR_COL + 3, x
        dex
        bpl spr
        ldx #8                  // their y: x = 8, 6, 4, 2, 0
sprY:   lda #BAND_Y
        sta SPR_Y + 6, x
        dex
        dex
        bpl sprY
        lda #%11111000
        sta SPR_ENABLE
        sta SPR_XEXPAND         // double width: 48 pixels each

        lda #1
        sta VIC_IRQMASK
        lda #249                // irq1: line 249 (Lesson 38's line)
        sta VIC_RASTER
        lda VIC_CTRL1
        and #%01111111
        sta VIC_CTRL1
        lda #$7f                // keyboard row with RUN/STOP (Lesson 15)
        sta $dc00
        cli

wait:   lda $dc01               // the main program just waits
        and #%10000000
        bne wait
        jmp quit


//------------------------------------------------------------------------------
//  irq1, line 249: open the top/bottom border, then the double IRQ
//------------------------------------------------------------------------------
irq1:
        pha
        txa
        pha
        tya
        pha
        lda VIC_CTRL1           // 24 rows now: the bottom border stays
        and #%11110111          // open (Lesson 38)
        sta VIC_CTRL1
        lda #<irq2              // the double IRQ of Lesson 25
        sta IRQ_VECTOR
        lda #>irq2
        sta IRQ_VECTOR+1
        inc VIC_RASTER
        asl VIC_IRQ
        tsx
        cli
        .fill 30, $ea

irq2:
        txs
        ldx #8
wait1:  dex
        bne wait1
        bit $00
        lda VIC_RASTER
        cmp VIC_RASTER
        beq stable
stable:                         // no jitter from here on

//  Wait until the first sprite line, at the right cycle: 45 cycles.
        .fill 21, $ea           // 42
        bit $ea                 //  3

//  The band: one round per line, 51 cycles (63 minus the sprites' 12).
        ldx #0
line:   dec VIC_CTRL2           //  6   38 columns, at the exact cycle
        inc VIC_CTRL2           //  6   40 columns again
        .fill 16, $ea           // 32   wait
        inx                     //  2
        cpx #21                 //  2   21 lines: the sprites' height
        bne line                //  3
//                                 --
//                                 51

//  After the band: 25 rows again, ready for the next frame. (AND #$7f:
//  bit 7 of $d011 is bit 8 of the IRQ line. Reading $d011 now, on line
//  273, gives a 1 there: without the AND, the next IRQ would be set for
//  line 249 + 256, which never comes.)
        lda VIC_CTRL1
        ora #%00001000
        and #%01111111
        sta VIC_CTRL1

        jsr moveSprites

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
//  moveSprites: every sprite 1 pixel to the left
//------------------------------------------------------------------------------
//  Sprite x positions are 9 bits (Lesson 35): 0-503 on a PAL C64, and a
//  sprite at 500 is half on the left edge, half on the right. Each sprite
//  has a 16-bit position here, counting down and wrapping to 503.
moveSprites:
        ldx #4
move:   lda xLo, x              // x = x - 1
        sec
        sbc #1
        sta xLo, x
        lda xHi, x
        sbc #0
        bpl noWrap
        lda #<503               // below 0: wrap to 503
        sta xLo, x
        lda #>503
noWrap: sta xHi, x
        dex
        bpl move

        lda #0                  // copy to the VIC-II
        sta hiBits
        ldx #4
copy:   txa
        asl                     // the x register of sprite 3 + X: $d006
        tay                     // + 2X
        lda xLo, x
        sta SPR_X + 6, y
        lda xHi, x              // the 9th bit, collected in hiBits
        lsr                     // bit 0 -> carry
        rol hiBits
        dex
        bpl copy
        lda hiBits              // carry order: sprite 7 first ... 3 last.
        asl                     // shift past sprites 0-2
        asl
        asl
        sta SPR_XHI
        rts

hiBits: .byte 0
//  Start positions 48 pixels apart: the 5 sprites side by side.
xLo:    .byte <100, <148, <196, <244, <292
xHi:    .byte >100, >148, >196, >244, >292
colors: .byte 1, 7, 13, 3, 15


//------------------------------------------------------------------------------
//  quit: everything back as it was, return to BASIC
//------------------------------------------------------------------------------
quit:   sei
        lda #0
        sta SPR_ENABLE
        sta VIC_IRQMASK
        asl VIC_IRQ
        lda #$1b                // 25 rows, normal
        sta VIC_CTRL1
        lda #$37                // ROMs back
        sta $01
        lda #%10000001          // CIA 1 timer IRQ on again (the KERNAL's)
        sta CIA1_ICR
        cli
        rts


//------------------------------------------------------------------------------
//  makeSprites: big letters from the character ROM
//------------------------------------------------------------------------------
//  5 sprites x 3 bytes = 15 letters, each 8 pixels wide (16 with the
//  sprites' double width) and drawn on 2 sprite rows each: 16 tall.
//  The character ROM is read with $01 = $33 (Lesson 22).
makeSprites:
        ldx #0                  // clear the 5 sprites
        txa
clr:    sta SPRITES, x
        sta SPRITES + $40, x
        sta SPRITES + $80, x
        sta SPRITES + $c0, x
        sta SPRITES + $100, x
        inx
        cpx #$40
        bne clr

        lda #$33                // character ROM in (IRQs are off)
        sta $01
        ldx #0                  // letter number 0-14
letter: lda text, x             // SRC = $d000 + screen code * 8
        sta SRC
        lda #0
        asl SRC
        rol
        asl SRC
        rol
        asl SRC
        rol
        ora #$d0
        sta SRC + 1
        lda dstLo, x            // DST = where it goes in the sprites
        sta DST
        lda dstHi, x
        sta DST + 1
        txa
        pha
        ldx #0                  // 8 rows of the letter
row:    txa                     // sprite rows 2X and 2X+1: bytes 6X, 6X+3
        tay
        lda (SRC), y
        pha
        lda rowOffset, x
        tay
        pla
        sta (DST), y
        iny
        iny
        iny
        sta (DST), y
        inx
        cpx #8
        bne row
        pla
        tax
        inx
        cpx #15
        bne letter
        lda #$37
        sta $01
        rts

.encoding "screencode_upper"
text:   .text "NO SIDE BORDERS"
//  Letter i goes to sprite i/3, byte i%3 of the row.
dstLo:  .fill 15, <(SPRITES + floor(i / 3) * 64 + mod(i, 3))
dstHi:  .fill 15, >(SPRITES + floor(i / 3) * 64 + mod(i, 3))
rowOffset: .fill 8, i * 6


//------------------------------------------------------------------------------
//  TRY THIS
//------------------------------------------------------------------------------
//  1. Remove the DEC/INC lines (put 6 NOPs in their place): the borders
//     close and the letters disappear at the sides.
//  2. Change the 16 NOPs to 15: the loop gets 2 cycles short, and only the
//     first line or two stay open.
//  3. Switch off sprite 7 ($d015 = %01111000): now fewer cycles are
//     stolen and the timing is wrong. Try to fix it.
//
//  NEXT LESSON: Lesson 52, "The ghost byte".
//==============================================================================
