//==============================================================================
//  ASSEMBLY TUTORIAL  .  Part 4: Interrupts and timing  .  Lesson 26
//  Stable raster: the timer method
//==============================================================================
//
//  WHAT YOU WILL SEE
//    The same rock-steady red block and stripes as Lesson 25. But this
//    time there is only ONE interrupt per frame, no row of NOPs, and the
//    main program can run any instructions it likes.
//
//  WHAT YOU WILL LEARN
//    . locking a CIA timer to the raster beam, exactly to the cycle
//    . reading the timer inside the IRQ to measure the jitter
//    . cancelling the jitter with a computed branch into a delay cascade
//    . self-modifying code: the program writes its own branch offset
//
//==============================================================================

//  [KICK ASSEMBLER] BasicUpstart2, .const, .align, .fill, .for.
//  PLAIN 6502 VERSION: hand-written stub, NAME = value, "* = $xx00"
//  instead of .align, and the tables typed out.
BasicUpstart2(start)

.const VIC_CTRL1   = $d011  // https://commodorenavigator.com/memory-map.html#/addr/D011
.const VIC_RASTER  = $d012  // https://commodorenavigator.com/memory-map.html#/addr/D012
.const VIC_IRQ     = $d019
.const VIC_IRQMASK = $d01a
.const CIA1_TA_LO  = $dc04  // https://commodorenavigator.com/memory-map.html#/addr/DC04
.const CIA1_TA_HI  = $dc05
.const CIA1_ICR    = $dc0d
.const CIA1_CRA    = $dc0e  // https://commodorenavigator.com/memory-map.html#/addr/DC0E
.const CIA2_ICR    = $dd0d
.const BORDER      = $d020
.const IRQ_VECTOR  = $fffe
.const NMI_VECTOR  = $fffa
.const IRQ_LINE    = 20
.const PREV        = $fb    // a zero-page byte for the sync loop
.const V0          = 15     // found by measuring: see "THE JITTER" below


//------------------------------------------------------------------------------
//  THE IDEA
//------------------------------------------------------------------------------
//  A PAL raster line is 63 cycles. If a CIA timer counts 62, 61 ... 0 and
//  reloads, it also repeats every 63 cycles: it becomes a clock that says
//  which cycle of the line the beam is at. Start it once, exactly in step
//  with the beam, and it stays in step for ever (both run from the same
//  crystal).
//
//  Then, in the raster IRQ, read the timer. It tells us how late we are:
//  that's the jitter. Waste (7 - jitter) cycles and every frame continues
//  at exactly the same cycle.


start:
        sei
        lda #%01111111
        sta CIA1_ICR            // no CIA interrupts: the timer only counts
        sta CIA2_ICR
        lda CIA1_ICR
        lda CIA2_ICR
        lda #$35                // KERNAL out, own vectors (Lesson 22)
        sta $01
        lda #<irq
        sta IRQ_VECTOR
        lda #>irq
        sta IRQ_VECTOR+1
        lda #<nmi
        sta NMI_VECTOR
        lda #>nmi
        sta NMI_VECTOR+1

        jsr syncTimer           // lock the timer to the beam

        lda #1
        sta VIC_IRQMASK
        lda #IRQ_LINE
        sta VIC_RASTER
        lda VIC_CTRL1
        and #%01111111
        sta VIC_CTRL1
        asl VIC_IRQ             // clear anything pending
        cli

mainLoop:                       // long instructions: the worst jitter
        inc $c000, x
        inc $c000, x
        dex
        jmp mainLoop


//------------------------------------------------------------------------------
//  syncTimer: start CIA 1 timer A on an exact cycle of a raster line
//------------------------------------------------------------------------------
//  The trick: read $d012 every 64 cycles, one more than a line. Each read
//  lands 1 cycle later in its line than the one before. Normally each read
//  sees the next line number (+1). The moment a read slips over a line
//  boundary, it sees +2: that read happened on the very FIRST cycle of a
//  line. Now we know where the beam is, to the cycle.
//
//  The screen is blanked while we do this: no badlines (Lesson 24) to
//  steal cycles from the loop.

        .align $100             // keep the loop's branches inside one page
                                // (a branch across a page costs 1 more cycle)
syncTimer:
        lda VIC_CTRL1
        and #%11101111          // bit 4 off: blank screen, no badlines
        sta VIC_CTRL1
waitFrame:
        lda VIC_RASTER          // wait for line 255 -> the blanking is in
        cmp #255                // force for the whole next frame
        bne waitFrame

        lda VIC_RASTER
        sta PREV
syncLoop:                       //                          cycles
        ldx #8                  //  2
delay:  dex                     //  2 x 8
        bne delay               //  3 x 7 + 2              -> 41 for both
        nop                     //  2
        nop                     //  2
        lda VIC_RASTER          //  4   (reads $d012 on its last cycle)
        tax                     //  2
        sec                     //  2
        sbc PREV                //  3   lines since the last read
        stx PREV                //  3
        cmp #2                  //  2
        bne syncLoop            //  3   +2 not seen yet: again
//                                  -----
//                                  41+2+2+4+2+2+3+3+2+3 = 64

//  We're 14 cycles after the read that saw the new line (TAX to BNE).
        lda #62                 // timer A latch: 62 -> counts 63 cycles
        sta CIA1_TA_LO
        lda #0
        sta CIA1_TA_HI
        lda #%00010001          // force load + start, continuous
        sta CIA1_CRA

        lda VIC_CTRL1
        ora #%00010000          // screen back on
        sta VIC_CTRL1
        rts


//------------------------------------------------------------------------------
//  THE IRQ
//------------------------------------------------------------------------------
//  1. Read the timer. The later we started (jitter 0..7), the lower it is.
//  2. jitter = V0 - timer.
//  3. Write the jitter into the BPL's offset byte (self-modifying code:
//     Lesson 47 has more), so the branch skips "jitter" bytes of the
//     cascade below.
//
//  THE CASCADE: $a9 $a9 $a9 ... $a9 $24 $ea. Started at the first byte it
//  runs as LDA #$a9, LDA #$a9 ... BIT $ea. Started one byte later it runs
//  as LDA #$a9 ... LDA #$24, NOP. Every byte skipped is exactly one cycle
//  less. Skip "jitter" bytes, and the total time is always the same.
//
//  THE JITTER: V0 depends on exactly when syncTimer started the timer.
//  To find it, store A after the SBC on the screen for a few frames and
//  pick V0 so that the results are 0 to 7.

        .align $100
irq:
        pha                     // 3
        sec                     // 2
        lda #V0                 // 2
        sbc CIA1_TA_LO          // 4   A = jitter, 0 to 7
        sta jump + 1            // 4   the branch offset
jump:   bpl jump + 2            // 3   always taken (A is positive)
        .fill 8, $a9            //     the cascade: 11 - jitter cycles
        .byte $24, $ea
                                // FROM HERE ON: NO JITTER
        txa
        pha
        tya
        pha

//  The red block, exactly as in Lesson 25. The 9 NOPs only move it to the
//  same place on the line as in Lesson 25.
        .fill 9, $ea            // 9 x NOP = 18 cycles = 144 pixels
        ldx #0
blockLine:
        lda #2                  //  2
        sta BORDER              //  4   red from here ...
        lda stripes, x          //  4
        nop                     //  2 x 7
        nop
        nop
        nop
        nop
        nop
        nop
        sta BORDER              //  4   ... to here
        ldy #4                  //  2
blockDelay:
        dey                     //  2 x 4
        bne blockDelay          //  3 x 3 + 2  -> 19
        bit $ea                 //  3
        nop                     //  2
        nop                     //  2
        inx                     //  2
        cpx #24                 //  2
        bne blockLine           //  3          -> 63 per line

        lda #14
        sta BORDER
        asl VIC_IRQ             // acknowledge
        pla
        tay
        pla
        tax
        pla
nmi:    rti

stripes:
        .for (var i = 0; i < 24; i++) .byte (floor(i / 2) & 1) == 0 ? 1 : 0


//------------------------------------------------------------------------------
//  DOUBLE IRQ OR TIMER?
//------------------------------------------------------------------------------
//  The double IRQ (Lesson 25) needs nothing set up, but costs a whole
//  raster line of NOPs every time. The timer method costs a few cycles and
//  one CIA timer, and the main program can do anything. Most modern demos
//  use the timer method. Both are worth knowing.


//------------------------------------------------------------------------------
//  TRY THIS
//------------------------------------------------------------------------------
//  1. Change V0 by 1. The block moves 8 pixels, still stable. By 9? The
//     branch jumps outside the cascade: crash. Why?
//  2. Add a second raster IRQ further down using the same timer.
//  3. NTSC machines have 65 cycles per line (latch 64). Make the program
//     work on both: PAL or NTSC can be detected by the highest raster line.
//
//  NEXT LESSON: Part 5 begins. Lesson 27, "Custom character sets".
//==============================================================================
