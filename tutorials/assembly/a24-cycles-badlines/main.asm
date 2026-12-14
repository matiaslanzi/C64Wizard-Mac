//==============================================================================
//  ASSEMBLY TUTORIAL  .  Part 4: Interrupts and timing  .  Lesson 24
//  Cycle counting and badlines
//==============================================================================
//
//  WHAT YOU WILL SEE
//    Thin color stripes, two lines each, drawn by a loop that takes exactly
//    63 cycles per raster line. In the top border they are perfectly even.
//    As soon as they reach the text area they break up into a staircase:
//    something is stealing cycles every 8 lines.
//
//  WHAT YOU WILL LEARN
//    . how many cycles each instruction takes, and how to add them up
//    . 63 cycles per line on PAL (65 on NTSC) and writing a loop to match
//    . badlines: the VIC-II stops the CPU for 40 cycles to fetch text
//    . why raster code is always written with the badlines in mind
//
//==============================================================================

//  [KICK ASSEMBLER] BasicUpstart2, .const and .align.
//  PLAIN 6502 VERSION: hand-written stub, NAME = value, and instead of
//  .align $100, put the table at an address ending in $00 with "* = $xx00"
//  (ACME: !align 255, 0; ca65: .align 256).
BasicUpstart2(start)

.const VIC_CTRL1   = $d011  // https://commodorenavigator.com/memory-map.html#/addr/D011
.const VIC_RASTER  = $d012  // https://commodorenavigator.com/memory-map.html#/addr/D012
.const VIC_IRQ     = $d019
.const VIC_IRQMASK = $d01a
.const CIA1_ICR    = $dc0d
.const CIA2_ICR    = $dd0d
.const BORDER      = $d020
.const BGCOL       = $d021
.const IRQ_VECTOR  = $fffe
.const NMI_VECTOR  = $fffa
.const FIRST_LINE  = 20     // the stripes start in the top border ...
.const LINES       = 100    // ... and run 100 lines, into the text area


//------------------------------------------------------------------------------
//  CYCLES
//------------------------------------------------------------------------------
//  Every instruction takes a fixed number of CPU cycles (+1 when an indexed
//  address crosses a page boundary, +1 or +2 for a taken branch):
//
//    nop / inx / dey / tax ...   2       lda #n / ldy #n          2
//    lda zp / sta zp / bit zp    3       lda abs / sta abs        4
//    lda abs,x                   4 (+1)  inc abs / asl abs        6
//    jmp abs                     3       jsr 6, rts 6, rti 6
//    branch not taken            2       branch taken             3 (+1)
//
//  The VIC-II draws one raster line in 63 CPU cycles on PAL (65 on NTSC).
//  So a loop of exactly 63 cycles changes a color at the same point of
//  every line. Count ours below.
//    Per-instruction cycle counts for the whole 6510: see the
//    Commodore Navigator instruction pages from https://commodorenavigator.com
//
//  BADLINES
//  Every 8th line of the text area, the VIC-II needs to read the 40
//  characters (and colors) of the next text row. It stops the CPU for
//  about 40 cycles to do it. Those are "badlines": the CPU only gets about
//  23 cycles on them. With the default vertical scroll ($d011 = $1b) they
//  are the lines 51, 59, 67 ... 243 (line AND 7 = 3).
//  In the border there's no text, so no badlines.


start:
        sei
        lda #%01111111
        sta CIA1_ICR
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
        lda #1
        sta VIC_IRQMASK
        lda #FIRST_LINE
        sta VIC_RASTER
        lda VIC_CTRL1
        and #%01111111
        sta VIC_CTRL1
        cli
wait:   jmp wait


irq:
        pha
        txa
        pha
        tya
        pha
        lda #1
        sta VIC_IRQ

//------------------------------------------------------------------------------
//  The 63-cycle loop
//------------------------------------------------------------------------------
//                                       cycles
        ldx #0
lineLoop:
        lda stripes, x          //  4    (the table is page-aligned: no +1)
        sta BORDER              //  4
        sta BGCOL               //  4
        ldy #8                  //  2
delay:  dey                     //  2 x 8
        bne delay               //  3 x 7 + 2 = 23     -> delay loop: 39
        bit $ea                 //  3    (a 3-cycle "nop": reads $ea)
        inx                     //  2
        cpx #LINES              //  2
        bne lineLoop            //  3
//                                  -----
//                                  4+4+4+2+39+3+2+2+3 = 63

        lda #14                 // back to the normal colors
        sta BORDER
        lda #6
        sta BGCOL

        pla
        tay
        pla
        tax
        pla
nmi:    rti                     // (the NMI handler shares this RTI)


//------------------------------------------------------------------------------
//  The stripes: two lines of each color
//------------------------------------------------------------------------------
.align $100
stripes:
        .for (var i = 0; i < LINES; i++) .byte (floor(i / 2) & 1) == 0 ? 1 : 0
//  [KICK ASSEMBLER] .for and the ? : operator generate the table: white for
//  two lines, black for two lines, and so on.
//  PLAIN 6502 VERSION: .byte 1,1,0,0,1,1,0,0 ... 100 values.


//------------------------------------------------------------------------------
//  WHAT YOU SEE, EXPLAINED
//------------------------------------------------------------------------------
//  Lines 20-50: every color change lands at the same place on its line.
//  Line 51 is the first badline. Our loop loses 40 cycles there, so all
//  later changes come 40 cycles (320 pixels: most of a line) late. Every
//  8 lines it loses another 40. The stripes slip further and further.
//
//  Also notice the stripes' left edge may shift from one run to the next:
//  the IRQ starts our loop with a few cycles of jitter (Lesson 19). The
//  next lesson removes that.
//
//  The fix for badlines: give badlines a shorter loop round. Lesson 25's
//  stable raster makes that possible, because then we know exactly where
//  we are on every line.


//------------------------------------------------------------------------------
//  TRY THIS
//------------------------------------------------------------------------------
//  1. Remove "bit $ea": the loop is 60 cycles. The stripes lean even in
//     the border. Then try 64 cycles.
//  2. Blank the screen (clear bit 4 of $d011): no text, no badlines. The
//     stripes stay perfect all the way down.
//  3. Use a table of 100 delay values, one per line, with a smaller value
//     on badlines. Can you straighten the stripes?
//
//  NEXT LESSON: Lesson 25, "Stable raster: the double IRQ method".
//==============================================================================
