//==============================================================================
//  ASSEMBLY TUTORIAL  .  Part 9: Demo effects  .  Lesson 55
//  A plasma
//==============================================================================
//
//  WHAT YOU WILL SEE
//    The whole screen filled with soft, flowing waves of color, like
//    oil on water, changing all the time. RUN/STOP goes back to BASIC.
//
//  WHAT YOU WILL LEARN
//    . the plasma: adding sine waves together
//    . sharing work: one table per row and one per column, per frame
//    . color palettes as a lookup table
//    . patching an operand to make the inner loop faster (Lesson 47)
//
//==============================================================================

//  [KICK ASSEMBLER] BasicUpstart2, .const, .fill with sin(), List().
//  PLAIN 6502 VERSION: hand-written stub, NAME = value, the tables typed
//  out (a BASIC program can print them for you).
BasicUpstart2(start)


//------------------------------------------------------------------------------
//  THE IDEA
//------------------------------------------------------------------------------
//  For each screen cell (x, y), add up some sine waves:
//      value = sinX(x + time1) + sinY(y + time2)
//  and use the value to pick a color from a palette. As time1 and time2
//  move, the waves slide over each other and the colors flow.
//
//  1000 cells is a lot of work for a 1 MHz CPU, so split it:
//    . once per frame, 40 column values:  xs[x] = sinX(3x + time1)
//    . once per row, 1 row value:         rv    = sinY(4y + time2)
//    . per cell, just:  color = palette[xs[x] + rv]
//  The screen is all character 160 (a solid block), so only color RAM
//  ($d800, Lesson 8) changes:
//    https://commodorenavigator.com/memory-map.html#/addr/D800

.const SCREEN    = $0400
.const COLORRAM = $d800


start:
        lda #0
        sta $d020
        ldx #0                  // fill the screen with solid blocks
fill:   lda #160
        sta SCREEN, x
        sta SCREEN + $100, x
        sta SCREEN + $200, x
        sta SCREEN + $2e8, x
        inx
        bne fill

frame:
//  The 40 column values for this frame.
        ldx #0
        lda time1
        sta pos
cols:   ldy pos
        lda sinX, y
        sta xs, x
        lda pos                 // + 3 per column
        clc
        adc #3
        sta pos
        inx
        cpx #40
        bne cols

//  Every row: its value, then 40 cells.
        lda #<COLORRAM         // the row address, patched into the STA
        sta target + 1
        lda #>COLORRAM
        sta target + 2
        lda time2
        sta pos
        lda #25
        sta rows
row:    ldy pos
        lda sinY, y
        sta rowValue + 1        // patched into the ADC: an immediate is
        ldx #0                  // faster than reading a variable
        clc
cell:   lda xs, x               //  4
rowValue:
        adc #0                  //  2   (this 0 is replaced every row)
        tay                     //  2
        lda palette, y          //  4
target: sta $ffff, x            //  5   (and this address too)
        inx                     //  2
        cpx #40                 //  2   (leaves carry clear: x < 40)
        bne cell                //  3 = 24 cycles a cell
        lda target + 1          // next row: + 40
        clc
        adc #40
        sta target + 1
        bcc noCarry
        inc target + 2
noCarry:
        lda pos                 // + 4 per row
        clc
        adc #4
        sta pos
        dec rows
        bne row

        inc time1               // the waves move, at different speeds
        inc time2
        inc time2

        lda $dc01               // RUN/STOP? (The KERNAL leaves $dc00 on
        and #%10000000          // the row with RUN/STOP; Lesson 15)
        beq quit
        jmp frame

quit:   lda #14                 // normal colors and a clean screen
        sta $d020
        lda #147
        jsr $ffd2
        rts


time1:  .byte 0
time2:  .byte 0
pos:    .byte 0
rows:   .byte 0
xs:     .fill 40, 0

//  Two sines (0-127 each, so the sum fits in a byte: 0-254).
//  [KICK ASSEMBLER] .fill with sin().
sinX:   .fill 256, round(63.5 + 63.5 * sin(i * 2 * PI / 256))
sinY:   .fill 256, round(63.5 + 63.5 * sin(i * 4 * PI / 256))

//  The palette: 256 entries, smooth runs of colors, repeating. Colors
//  that look alike sit next to each other, so the flow looks soft.
.var colors = List().add(0, 11, 12, 15, 1, 15, 12, 11, 0, 6, 14, 3, 1, 3, 14, 6)
palette: .fill 256, colors.get(mod(floor(i / 8), 16))


//------------------------------------------------------------------------------
//  TRY THIS
//------------------------------------------------------------------------------
//  1. Use your own palette: reds and yellows (2, 8, 7, 1 ...) for fire.
//  2. Change the + 3 and + 4 steps: bigger numbers, smaller waves.
//  3. Add a third wave that depends on x + y: the cell value becomes
//     xs[x] + rv + diag[x + y]. Watch the speed drop.
//  4. Measure: put INC $d020 at "frame" and see how many frames one
//     picture takes.
//
//  NEXT LESSON: Lesson 56, "FLI: two new colors on every line".
//==============================================================================
