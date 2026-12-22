//==============================================================================
//  ASSEMBLY TUTORIAL  .  Part 2: Screen and keyboard  .  Lesson 9
//  Printing text and clearing the screen fast
//==============================================================================
//
//  WHAT YOU WILL SEE
//    The screen clears to black, a title appears centered on line 2 in yellow,
//    and a few more lines of text follow in other colors. Every write to
//    the screen is done by our own code: no KERNAL routines at all.
//
//  WHAT YOU WILL LEARN
//    . a fast clear-screen routine of your own
//    . a print routine that takes the row, column and color
//    . working out row addresses with a lookup table
//    . letting the assembler center the text for you
//
//==============================================================================

//  [KICK ASSEMBLER] BasicUpstart2 and .const (Lesson 3).
//  PLAIN 6502 VERSION: the hand-written stub from Lesson 2, and NAME = value.
BasicUpstart2(start)

.const SCREEN = $0400   // https://commodorenavigator.com/memory-map.html#/zone/screen
.const COLOR  = $d800   // https://commodorenavigator.com/memory-map.html#/zone/color
.const BORDER = $d020   // https://commodorenavigator.com/memory-map.html#/addr/D020
.const BGCOL  = $d021   // https://commodorenavigator.com/memory-map.html#/addr/D021

.const TEXT   = $fb     // pointer to the text           ($fb/$fc)
.const DEST   = $fd     // pointer into screen RAM       ($fd/$fe)
.const CDEST  = $f7     // pointer into color RAM       ($f7/$f8)
                        // https://commodorenavigator.com/memory-map.html#/page/00


start:
        lda #0
        sta BORDER
        sta BGCOL
        lda #32                 // fill with spaces (screen code 32) ...
        ldx #1                  // ... in white
        jsr clearScreen

//------------------------------------------------------------------------------
//  Printing: set TEXT, then call printAt with X = column, Y = row, A = color
//------------------------------------------------------------------------------

        lda #<title
        sta TEXT
        lda #>title
        sta TEXT+1
        ldx #(40 - (titleEnd - title)) / 2
                                    // centered: the assembler subtracts the
                                    // two labels to get the text's length
                                    // and works out the column. Labels can
                                    // be used before they're defined.
        ldy #2                      // row 2
        lda #7                      // yellow
        jsr printAt

        lda #<line1
        sta TEXT
        lda #>line1
        sta TEXT+1
        ldx #2
        ldy #6
        lda #14                 // light blue
        jsr printAt

        lda #<line2
        sta TEXT
        lda #>line2
        sta TEXT+1
        ldx #2
        ldy #8
        lda #13                 // light green
        jsr printAt

        lda #<line3
        sta TEXT
        lda #>line3
        sta TEXT+1
        ldx #2
        ldy #10
        lda #15                 // light gray
        jsr printAt

wait:   jmp wait


//------------------------------------------------------------------------------
//  clearScreen: fill all 1000 cells with A, and their colors with X
//------------------------------------------------------------------------------
//  The same 4 x 250 trick as Lesson 8, unrolled into one loop. It takes
//  about 250 x 20 = 5000 cycles: a quarter of one screen refresh. The
//  KERNAL's clear-screen ($e544) is about five times slower, because it
//  works line by line and also sets up the screen editor's tables.

clearScreen:
        stx clearColor         // keep the color while A is in use
        ldx #0
clearLoop:
        sta SCREEN, x
        sta SCREEN + 250, x
        sta SCREEN + 500, x
        sta SCREEN + 750, x
        inx
        cpx #250
        bne clearLoop

        lda clearColor
        ldx #0
colorLoop:
        sta COLOR, x
        sta COLOR + 250, x
        sta COLOR + 500, x
        sta COLOR + 750, x
        inx
        cpx #250
        bne colorLoop
        rts

clearColor: .byte 0


//------------------------------------------------------------------------------
//  printAt: print the 0-terminated text at TEXT
//    in: X = column (0-39), Y = row (0-24), A = color
//------------------------------------------------------------------------------
//  Row Y starts at SCREEN + Y*40. The 6502 can't multiply, so we look the
//  start address of each row up in two tables: rowLo (low bytes) and rowHi
//  (high bytes). Then we add the column.

printAt:
        sta printColor
        txa                     // A = column
        clc
        adc rowLo, y            // low byte of the row start + column
        sta DEST
        sta CDEST               // color RAM has the same low byte
        lda rowHi, y
        adc #0                  // + carry from the low byte
        sta DEST+1
        clc
        adc #>(COLOR - SCREEN)  // color RAM: high byte + $d4
        sta CDEST+1

        ldy #0
printLoop:
        lda (TEXT), y
        beq printDone
        sta (DEST), y
        lda printColor
        sta (CDEST), y
        iny
        bne printLoop
printDone:
        rts

printColor: .byte 0


//------------------------------------------------------------------------------
//  The row table: 25 start addresses, split into low and high bytes
//------------------------------------------------------------------------------
//  [KICK ASSEMBLER] .fill 25, <(SCREEN + i*40) writes 25 bytes, working out
//  each one with i = 0, 1, 2 ... This is Kick Assembler's scripting.
//  PLAIN 6502 VERSION: type the 25 values out. The low bytes are
//      .byte $00,$28,$50,$78,$a0,$c8,$f0,$18,$40,$68,$90,$b8,$e0
//      .byte $08,$30,$58,$80,$a8,$d0,$f8,$20,$48,$70,$98,$c0
//  and the high bytes
//      .byte $04,$04,$04,$04,$04,$04,$04,$05,$05,$05,$05,$05,$05
//      .byte $06,$06,$06,$06,$06,$06,$06,$07,$07,$07,$07,$07
//  (Other assemblers have their own loops: ACME !for, ca65 .repeat.)

rowLo:  .fill 25, <(SCREEN + i*40)
rowHi:  .fill 25, >(SCREEN + i*40)


//------------------------------------------------------------------------------
//  Texts
//------------------------------------------------------------------------------
//  [KICK ASSEMBLER] .encoding "screencode_upper" + .text, as in Lesson 6.
//  PLAIN 6502 VERSION: the screen codes as numbers (.byte 13,25,...).
//
//  titleEnd - title (used at the top to center the title) is plain label
//  arithmetic and works in every assembler.

.encoding "screencode_upper"
title:  .text "MY OWN PRINT ROUTINE"
titleEnd:
        .byte 0

line1:  .text "NO KERNAL, NO BASIC: JUST STA"
        .byte 0
line2:  .text "ROWS COME FROM A LOOKUP TABLE"
        .byte 0
line3:  .text "THE CLEAR TAKES 1/4 OF A FRAME"
        .byte 0


//------------------------------------------------------------------------------
//  TRY THIS
//------------------------------------------------------------------------------
//  1. Print your name centered on the bottom row (row 24).
//  2. Clear the screen with screen code 160 (a solid block) in blue, then
//     print on top of it. What color is the background behind the text?
//  3. Add a "printCentered" that works out X itself: count the text's length
//     with a loop first, then (40 - length) / 2. (LSR divides by 2.)
//
//  NEXT LESSON: Lesson 10, "Using the KERNAL".
//==============================================================================
