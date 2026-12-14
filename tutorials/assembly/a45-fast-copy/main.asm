//==============================================================================
//  ASSEMBLY TUTORIAL  .  Part 8: Memory techniques  .  Lesson 45
//  Fast copying and filling
//==============================================================================
//
//  WHAT YOU WILL SEE
//    The screen is copied and filled four different ways. Then a table
//    shows how many CPU cycles each method took, measured with a CIA
//    timer. The fastest is about three times faster than the
//    simplest.
//
//  WHAT YOU WILL LEARN
//    . a general copy routine with 16-bit pointers, and what it costs
//    . copying whole pages with (zp),Y
//    . copying with absolute,X and several stores per loop
//    . measuring code exactly with a CIA timer
//
//==============================================================================

//  [KICK ASSEMBLER] BasicUpstart2, .const, .encoding/.text, .fill.
//  PLAIN 6502 VERSION: hand-written stub, NAME = value, screen codes as
//  .byte numbers, the row tables typed out.
BasicUpstart2(start)


//------------------------------------------------------------------------------
//  MEASURING
//------------------------------------------------------------------------------
//  CIA 2's timer A counts down once per cycle. Start it at $ffff, run the
//  code, stop it: $ffff minus the timer = cycles (plus a few for the
//  start/stop instructions themselves). CIA 2's timer A isn't used by the
//  KERNAL (only for RS-232), so it's free.
//    https://commodorenavigator.com/memory-map.html#/addr/DD04
//  Interrupts are off while measuring, or the IRQ's cycles would count too.
//  The VIC still steals cycles on badlines (Lesson 24), so the numbers
//  change a little from run to run.
//
//  Each test copies 1000 bytes from a buffer to the screen. The cycle
//  counts are per copy of 1000 bytes; at 985248 cycles a second (PAL),
//  19656 cycles = one frame.

.const SCREEN   = $0400
.const BUFFER   = $3000
.const CIA2_TA  = $dd04
.const CIA2_CRA = $dd0e
.const SRC      = $fb
.const DST      = $fd
.const COUNT    = $02       // and $03: a 16-bit byte count


start:
        sei                     // no IRQs during the whole test

//  Prepare a buffer with a pattern: each row a different letter.
        ldx #0
pattern:
        txa
        and #%00011111
        ora #%00000001          // screen codes 1-31: letters and signs
        sta BUFFER, x
        sta BUFFER + $100, x
        sta BUFFER + $200, x
        sta BUFFER + $300, x
        inx
        bne pattern

        jsr timerStart          // TEST 1: byte by byte, 16-bit pointers
        jsr copyGeneral
        jsr timerStop
        ldx #0
        jsr keep

        jsr clear
        jsr timerStart          // TEST 2: whole pages, (zp),Y
        jsr copyPages
        jsr timerStop
        ldx #1
        jsr keep

        jsr clear
        jsr timerStart          // TEST 3: absolute,X, four per loop
        jsr copyAbsX
        jsr timerStop
        ldx #2
        jsr keep

        jsr timerStart          // TEST 4: FILL with absolute,X
        jsr fillAbsX
        jsr timerStop
        ldx #3
        jsr keep

        jsr clear               // all four results, at the end (the
        ldx #3                  // tests themselves overwrite the screen)
show:   jsr report
        dex
        bpl show
        ldx #14                 // put BASIC's cursor below the table:
        ldy #0                  // KERNAL PLOT, carry clear = set the
        clc                     // position (row X, column Y)
        jsr $fff0
        cli
        rts


//------------------------------------------------------------------------------
//  TEST 1: the general copy. Any source, any destination, any length.
//------------------------------------------------------------------------------
//  Per byte: lda (),y 5 + sta (),y 6 + the pointer and counter updates.
//  About 50 cycles a byte. Flexible, but slow.
copyGeneral:
        lda #<BUFFER
        sta SRC
        lda #>BUFFER
        sta SRC+1
        lda #<SCREEN
        sta DST
        lda #>SCREEN
        sta DST+1
        lda #<1000
        sta COUNT
        lda #>1000
        sta COUNT+1
        ldy #0
cgLoop: lda (SRC), y
        sta (DST), y
        inc SRC                 // pointer + 1 (16 bits)
        bne cg1
        inc SRC+1
cg1:    inc DST
        bne cg2
        inc DST+1
cg2:    lda COUNT               // count - 1 (16 bits)
        bne cg3
        dec COUNT+1
cg3:    dec COUNT
        lda COUNT
        ora COUNT+1
        bne cgLoop
        rts


//------------------------------------------------------------------------------
//  TEST 2: pages. Y counts 0-255 inside a page; only the high bytes move.
//------------------------------------------------------------------------------
//  Per byte: lda 5 + sta 6 + iny 2 + bne 3 = 16 cycles. (It copies 1024
//  bytes: 4 whole pages. The extra 24 land on the sprite pointers: fine
//  here, but watch out in real programs.)
copyPages:
        lda #<BUFFER
        sta SRC
        lda #>BUFFER
        sta SRC+1
        lda #<SCREEN
        sta DST
        lda #>SCREEN
        sta DST+1
        ldx #4                  // 4 pages
        ldy #0
cpLoop: lda (SRC), y
        sta (DST), y
        iny
        bne cpLoop
        inc SRC+1
        inc DST+1
        dex
        bne cpLoop
        rts


//------------------------------------------------------------------------------
//  TEST 3: absolute,X with 4 copies per loop: 250 rounds of 4 bytes.
//------------------------------------------------------------------------------
//  Per byte: lda abs,x 4 + sta abs,x 5 = 9 cycles, and the loop overhead
//  (inx, cpx, bne: 7 cycles) is shared by 4 bytes. About 12 a byte.
//  The addresses are fixed in the code: fast but not flexible. Lesson 47
//  shows how to change them anyway.
copyAbsX:
        ldx #0
caLoop: lda BUFFER, x
        sta SCREEN, x
        lda BUFFER + 250, x
        sta SCREEN + 250, x
        lda BUFFER + 500, x
        sta SCREEN + 500, x
        lda BUFFER + 750, x
        sta SCREEN + 750, x
        inx
        cpx #250
        bne caLoop
        rts


//------------------------------------------------------------------------------
//  TEST 4: filling is even cheaper: no loads, only stores (5 cycles each).
//------------------------------------------------------------------------------
fillAbsX:
        lda #81                 // a ball
        ldx #0
faLoop: sta SCREEN, x
        sta SCREEN + 250, x
        sta SCREEN + 500, x
        sta SCREEN + 750, x
        inx
        cpx #250
        bne faLoop
        rts


//------------------------------------------------------------------------------
//  The timer
//------------------------------------------------------------------------------
timerStart:
        lda #$ff
        sta CIA2_TA
        sta CIA2_TA + 1
        lda #%00011001          // force load, one-shot, start
        sta CIA2_CRA
        rts
timerStop:
        lda #0
        sta CIA2_CRA            // stop
        lda #$ff                // cycles = $ffff - timer
        sec
        sbc CIA2_TA
        sta result
        lda #$ff
        sbc CIA2_TA + 1
        sta result + 1
        rts
result: .word 0


//------------------------------------------------------------------------------
//  keep: store the result of test X.  report: print test X on row 2 + 3X.
//------------------------------------------------------------------------------
keep:   lda result
        sta resLo, x
        lda result + 1
        sta resHi, x
        rts

report: txa
        pha
        lda rowLo, x
        sta DST
        lda rowHi, x
        sta DST+1
        txa                     // X * 16: the label's offset
        asl
        asl
        asl
        asl
        tay
        sty labelOfs
        lda resLo, x
        sta number
        lda resHi, x
        sta number + 1
        ldy #0
label:  sty saveY               // the 16 character label
        ldy labelOfs
        lda labels, y
        inc labelOfs
        ldy saveY
        sta (DST), y
        iny
        cpy #16
        bne label
        ldy #17
        jsr decimal             // the cycle count, in decimal
        pla
        tax
        rts

//  decimal: print the 16-bit "number" as 5 digits at (DST),Y. For each
//  power of ten, count how many times it can be subtracted.
decimal:
        ldx #0
digit:  lda #0
        sta count
sub:    lda number              // number - power, if it fits
        sec
        sbc powLo, x
        sta tmp
        lda number + 1
        sbc powHi, x
        bcc tooBig              // borrow: it didn't fit
        sta number + 1
        lda tmp
        sta number
        inc count
        bne sub
tooBig: lda count
        ora #48                 // the digit's screen code
        sta (DST), y
        iny
        inx
        cpx #5
        bne digit
        rts

powLo:  .byte <10000, <1000, <100, <10, <1
powHi:  .byte >10000, >1000, >100, >10, >1
resLo:  .fill 4, 0
resHi:  .fill 4, 0
number: .word 0
count:  .byte 0
tmp:    .byte 0
saveY:  .byte 0
labelOfs: .byte 0

clear:  lda #32
        ldx #0
clr:    sta SCREEN, x
        sta SCREEN + 250, x
        sta SCREEN + 500, x
        sta SCREEN + 750, x
        inx
        cpx #250
        bne clr
        rts

rowLo:  .fill 4, <(SCREEN + (2 + i * 3) * 40)
rowHi:  .fill 4, >(SCREEN + (2 + i * 3) * 40)
.encoding "screencode_upper"
labels: .text "1 COPY GENERAL  "       // 16 characters each
        .text "2 COPY PAGES    "
        .text "3 COPY ABS,X    "
        .text "4 FILL ABS,X    "


//------------------------------------------------------------------------------
//  TRY THIS
//------------------------------------------------------------------------------
//  1. Divide each result by 1000: cycles per byte. Compare with the counts in the comments.
//  2. Make copyAbsX do 8 bytes per loop (125 rounds). How much faster?
//  3. Copy color RAM too ($d800): it's only 4 bits wide, the high 4 bits
//     read as random values. Does that matter?
//
//  NEXT LESSON: Lesson 46, "Unrolled loops and speedcode".
//==============================================================================
