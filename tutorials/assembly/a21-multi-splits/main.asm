//==============================================================================
//  ASSEMBLY TUTORIAL  .  Part 4: Interrupts and timing  .  Lesson 21
//  Several raster splits on one screen, driven by a table
//==============================================================================
//
//  WHAT YOU WILL SEE
//    Eight horizontal bands, each with its own border and background color.
//    One band has upper case letters and the next lower case, from the same
//    screen: the character set changes halfway down. BASIC still works.
//
//  WHAT YOU WILL LEARN
//    . one interrupt handler for any number of splits, using tables
//    . changing more than colors at a split: here, the character set
//    . keeping the handler short, so splits can be close together
//
//==============================================================================

//  [KICK ASSEMBLER] BasicUpstart2, .const (Lesson 3).
//  PLAIN 6502 VERSION: hand-written stub (Lesson 2) and NAME = value.
BasicUpstart2(start)

.const VIC_CTRL1   = $d011  // https://commodorenavigator.com/memory-map.html#/addr/D011
.const VIC_RASTER  = $d012  // https://commodorenavigator.com/memory-map.html#/addr/D012
.const VIC_MEM     = $d018  // https://commodorenavigator.com/memory-map.html#/addr/D018
.const VIC_IRQ     = $d019  // https://commodorenavigator.com/memory-map.html#/addr/D019
.const VIC_IRQMASK = $d01a  // https://commodorenavigator.com/memory-map.html#/addr/D01A
.const CIA1_ICR    = $dc0d  // https://commodorenavigator.com/memory-map.html#/addr/DC0D
.const BORDER      = $d020
.const BGCOL       = $d021
.const IRQ_VECTOR  = $0314
.const SPLITS      = 8      // entries in the tables at the end


start:
        sei
        lda #%01111111
        sta CIA1_ICR
        lda CIA1_ICR
        lda #1
        sta VIC_IRQMASK
        lda VIC_CTRL1
        and #%01111111
        sta VIC_CTRL1
        lda lines               // the first split's line
        sta VIC_RASTER
        lda #0
        sta split               // start with split 0
        lda #<irq
        sta IRQ_VECTOR
        lda #>irq
        sta IRQ_VECTOR+1
        cli
        rts


//------------------------------------------------------------------------------
//  One handler for every split
//------------------------------------------------------------------------------
//  "split" says which entry of the tables is due. The handler applies that
//  entry's border, background and $d018, sets $d012 to the NEXT entry's
//  line, and moves "split" on. After the last entry it wraps to 0.
//  Adding a split = adding a column to the tables. No new code.

irq:
        lda #1
        sta VIC_IRQ             // acknowledge
        ldx split
        lda borders, x
        sta BORDER
        lda backgrounds, x
        sta BGCOL
        lda charsets, x
        sta VIC_MEM

        inx                     // next split
        cpx #SPLITS
        bne notLast
        ldx #0                  // after the last: back to the first
notLast:
        stx split
        lda lines, x
        sta VIC_RASTER          // when the next one is due

        cpx #1                  // once per frame (after split 0) let the
        bne quickExit           // KERNAL read the keyboard
        jmp $ea31
quickExit:
        jmp $ea81

split:  .byte 0


//------------------------------------------------------------------------------
//  The tables: one column per split, in screen order
//------------------------------------------------------------------------------
//  $d018 = $15: upper case + graphics.  $17: lower + upper case.
//  (Lesson 8 switched between them with EOR. Lesson 29 explains $d018.)

lines:       .byte  10,  70,  95, 120, 145, 170, 195, 225
borders:     .byte  14,   6,  11,   9,   2,   8,  12,   0
backgrounds: .byte   6,   0,  12,   8,  10,   7,  15,  11
charsets:    .byte $15, $15, $15, $15, $17, $17, $17, $17


//------------------------------------------------------------------------------
//  TRY THIS
//------------------------------------------------------------------------------
//  1. Add two more splits (SPLITS = 10) and pick your own colors.
//  2. Put two splits only 2 lines apart. Does it still work? How close can
//     they get before the handler is too slow?
//  3. Add a fourth table for $d016 (horizontal scroll, Lesson 31) with
//     values $c8 to $cf. Each band of text shifts sideways by a few pixels.
//
//  NEXT LESSON: Lesson 22, "Turning off the ROMs".
//==============================================================================
