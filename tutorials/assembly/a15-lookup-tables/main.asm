//==============================================================================
//  ASSEMBLY TUTORIAL  .  Part 3: Maths and data  .  Lesson 15
//  Lookup tables, and generating them with Kick Assembler
//==============================================================================
//
//  WHAT YOU WILL SEE
//    A rainbow wave of 40 balls rolling across the screen, smoothly, 50
//    times a second. The 6502 can't work out sines, so every position comes
//    out of a table that the assembler calculated in advance.
//
//  WHAT YOU WILL LEARN
//    . why tables beat calculating: one LDA instead of hundreds of cycles
//    . building tables at assembly time with Kick Assembler's .fill
//    . the same table without Kick Assembler: typed out, or made by BASIC
//    . 256-entry tables and the free "wrap around" of an 8-bit index
//
//==============================================================================

//  [KICK ASSEMBLER] BasicUpstart2, .const (Lesson 3).
//  PLAIN 6502 VERSION: hand-written stub (Lesson 2) and NAME = value.
BasicUpstart2(start)

.const SCREEN = $0400   // https://commodorenavigator.com/memory-map.html#/zone/screen
.const COLOR  = $d800   // https://commodorenavigator.com/memory-map.html#/zone/color
.const RASTER = $d012   // https://commodorenavigator.com/memory-map.html#/addr/D012
.const PTR    = $fb     // ($fb/$fc)
.const CPTR   = $fd     // ($fd/$fe)
.const BALL   = 81


start:
        lda #0
        sta $d020
        sta $d021

//------------------------------------------------------------------------------
//  STEP 1: clear the screen and color it in rainbow columns
//------------------------------------------------------------------------------
//  Row by row: the row table gives the start of each row (Lesson 9), then
//  40 cells get a space and a color from the small "rainbow" table.
//  Column AND 7 picks one of its 8 colors: a table index doesn't have to
//  be a plain counter.

        ldx #0                  // X = row
rows:
        lda rowLo, x
        sta PTR                 // PTR  -> the row in screen RAM
        sta CPTR                // CPTR -> the same row in color RAM
        lda rowHi, x
        sta PTR+1
        clc
        adc #>(COLOR - SCREEN)
        sta CPTR+1
        ldy #39                 // Y = column
cells:
        lda #32
        sta (PTR), y            // a space
        tya
        and #7                  // column AND 7: one of 8 colors
        tax
        lda rainbow, x
        sta (CPTR), y           // its color
        ldx rowNumber           // X was borrowed: get the row back
        dey
        bpl cells
        inx
        stx rowNumber
        cpx #25
        bne rows

//------------------------------------------------------------------------------
//  STEP 2: the wave, once per frame
//------------------------------------------------------------------------------
//  Column X's ball goes on row  sine[(X*6 + phase) AND 255].
//  X*6 spreads one sine wave over the 40 columns; phase moves it along.
//  AND 255 is free: an 8-bit register wraps by itself, so a 256-entry table
//  can be walked forever with no end check at all.

frame:
waitLeave:
        lda RASTER
        cmp #255
        beq waitLeave
waitLine:
        lda RASTER
        cmp #255
        bne waitLine

        ldx #39
column:
        ldy oldRow, x           // erase this column's ball where it was
        lda rowLo, y
        sta PTR
        lda rowHi, y
        sta PTR+1
        txa
        tay
        lda #32
        sta (PTR), y

        lda times6, x           // X*6 ... from a table too! (no multiply)
        clc
        adc phase               // + phase, wrapping at 256
        tay
        lda sine, y             // the row for this column: ONE instruction
        sta oldRow, x           // remember it for the next erase
        tay
        lda rowLo, y
        sta PTR
        lda rowHi, y
        sta PTR+1
        txa
        tay
        lda #BALL
        sta (PTR), y

        dex
        bpl column

        lda phase
        clc
        adc #4                  // speed of the wave
        sta phase
        jmp frame

phase:    .byte 0
rowNumber: .byte 0
oldRow:   .fill 40, 0           // 40 zero bytes (ACME: !fill 40, 0)


//------------------------------------------------------------------------------
//  THE TABLES
//------------------------------------------------------------------------------
//  [KICK ASSEMBLER] .fill count, expression writes "count" bytes, working
//  out the expression for i = 0, 1, 2 ... count-1. Kick has the maths
//  functions built in: sin(), cos(), toRadians(), round(), floor() ...
//
//  sine: 256 steps around a full circle, from row 0 to row 24:
//      12 + 12 * sin(i * 360 / 256 degrees)
//
//  PLAIN 6502 VERSION. Other assemblers mostly can't calculate sines, so
//  the table is typed out as .byte lines. Nobody types 256 numbers: let a
//  program print them. In BASIC on the C64 (or VICE):
//
//      10 FOR I=0 TO 255
//      20 PRINT INT(12.5+12*SIN(I*3.14159/128));
//      30 NEXT
//
//  and the table starts like this:
//      .byte 12,12,13,13,13,13,14,14,14,15,15,15,15,16,16,16  ...
//  (Any language works: Python, a spreadsheet. 64tass has .for loops and
//  sin(), ACME has !for and sin() too, ca65 has .repeat but no sin().)

sine:   .fill 256, round(12 + 12 * sin(toRadians(i * 360 / 256)))

//  times6: 0, 6, 12 ... for the 40 columns.
//  PLAIN 6502 VERSION: .byte 0,6,12,18,24,30,36,42,48,54 ... up to 234.
times6: .fill 40, i * 6

//  the row table, as in Lesson 9 (PLAIN 6502 VERSION: typed out there)
rowLo:  .fill 25, <(SCREEN + i*40)
rowHi:  .fill 25, >(SCREEN + i*40)

//  8 colors: red, orange, yellow, light green, green, cyan, blue, purple
rainbow: .byte 2, 8, 7, 13, 5, 3, 6, 4


//------------------------------------------------------------------------------
//  TRY THIS
//------------------------------------------------------------------------------
//  1. Change the 6 in times6 to 3 and to 12. What happens to the wave?
//  2. Make the wave smaller: 12 + 6 * sin(...). Then add a second sine
//     of a different speed for a wobbly wave.
//  3. Make a table of squares, .fill 256, i*i (two tables: low and high
//     bytes), and use it to print 1 to 20 squared without multiply8.
//  4. Count the cycles: how long would one sine take to calculate without
//     the table? (Thousands. The LDA takes 4 or 5.)
//
//  NEXT LESSON: Lesson 16, "Zero-page pointers and indirect indexed
//  addressing".
//==============================================================================
