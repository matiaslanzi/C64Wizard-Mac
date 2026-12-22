//==============================================================================
//  ASSEMBLY TUTORIAL  .  Part 2: Screen and keyboard  .  Lesson 11
//  Reading the keyboard and joystick directly through the CIA
//==============================================================================
//
//  WHAT YOU WILL SEE
//    A ball in the middle of the screen. Move it with a joystick in port 2
//    (in VICE: Settings > Input devices > Joystick, or keyset/numpad).
//    Fire changes its color. Hold SPACE to make it leave a trail.
//
//  WHAT YOU WILL LEARN
//    . CIA 1, the chip that connects the keyboard and the joysticks
//    . reading the joystick: one bit per direction, 0 = pressed
//    . the keyboard matrix: select a row, read the columns
//    . why we switch off interrupts (SEI) to do this
//    . waiting for the raster beam, a first look (Part 4 explains it)
//
//==============================================================================

//  [KICK ASSEMBLER] BasicUpstart2, .const and .fill (Lessons 3 and 9).
//  PLAIN 6502 VERSION: hand-written stub, NAME = value, and the row table
//  typed out (Lesson 9 lists the 25 values).
BasicUpstart2(start)

.const SCREEN = $0400   // https://commodorenavigator.com/memory-map.html#/zone/screen
.const COLOR  = $d800   // https://commodorenavigator.com/memory-map.html#/zone/color
.const RASTER = $d012   // https://commodorenavigator.com/memory-map.html#/addr/D012
.const CIA1_PRA = $dc00 // CIA 1 port A: joystick 2, keyboard row select
                        // https://commodorenavigator.com/memory-map.html#/addr/DC00
.const CIA1_PRB = $dc01 // CIA 1 port B: joystick 1, keyboard column read
                        // https://commodorenavigator.com/memory-map.html#/addr/DC01
                        // the whole chip: https://commodorenavigator.com/memory-map.html#/zone/cia1
.const BALL   = 81      // screen code of a ball
.const PTR    = $fb     // pointer to the ball's cell ($fb/$fc)
.const CPTR   = $fd     // pointer to its color cell ($fd/$fe)


//------------------------------------------------------------------------------
//  THE JOYSTICK
//------------------------------------------------------------------------------
//  Reading $dc00 gives joystick 2 in the low 5 bits. A bit is 0 while that
//  direction is pressed (the switch pulls the line to ground):
//
//      bit 0  up      bit 1  down     bit 2  left
//      bit 3  right   bit 4  fire
//
//  So "nothing pressed" reads %xxx11111. Joystick 1 is the same on $dc01,
//  but it shares lines with the keyboard, which makes it awkward: that's
//  why most games use port 2.
//
//  THE KEYBOARD MATRIX
//  The 64 keys sit in an 8 x 8 grid. Write a 0 bit into $dc00 to pick a
//  row, then read $dc01: a 0 bit means that key in that row is down.
//  SPACE is row 7 ($dc00 = %01111111), column 4 (bit 4 of $dc01).
//  The full table: https://commodorenavigator.com/memory-map.html#/addr/DC01
//
//  The KERNAL scans the keyboard 60 times a second from its interrupt, and
//  it writes $dc00 while doing it. If it ran in the middle of our reads, we
//  would read the wrong row. SEI ("set interrupt disable") stops it.


start:
        sei                     // no more KERNAL interrupt (and no cursor)
        lda #0
        sta $d020               // black border
        lda #11
        sta $d021               // dark gray background
        lda #32
        ldx #0
clear:                          // our own clear screen, as in Lesson 9
        sta SCREEN, x
        sta SCREEN + 250, x
        sta SCREEN + 500, x
        sta SCREEN + 750, x
        inx
        cpx #250
        bne clear

        jsr drawBall

//------------------------------------------------------------------------------
//  THE MAIN LOOP: once per screen refresh
//------------------------------------------------------------------------------
//  Wait for the raster beam to reach line 250 (below the text area). This
//  happens 50 times a second, so the ball moves at a steady speed.
//  (Wait for it to LEAVE line 250 first, or a fast loop would see the same
//  line twice. Part 4 covers raster timing properly.)

mainLoop:
waitLeave:
        lda RASTER
        cmp #250
        beq waitLeave
waitLine:
        lda RASTER
        cmp #250
        bne waitLine

        lda #$ff
        sta CIA1_PRA            // no keyboard row selected: clean joystick
        lda CIA1_PRA            // read joystick 2
        sta joy

//  Keyboard: is SPACE down? If not, erase the ball before moving it.
        lda #%01111111          // select row 7
        sta CIA1_PRA
        lda CIA1_PRB
        and #%00010000          // column 4: SPACE
        beq keepTrail           // 0 = pressed: leave the old ball there
        lda #32
        ldy #0
        sta (PTR), y            // erase the ball
keepTrail:

//  Each direction: test its bit. LSR shifts bit 0 into the carry, so four
//  LSRs test up, down, left, right in turn. Carry clear = pressed.
        lda joy
        lsr
        bcs notUp
        ldx row
        beq notUp               // already at the top
        dec row
notUp:
        lsr
        bcs notDown
        ldx row
        cpx #24
        beq notDown             // already at the bottom
        inc row
notDown:
        lsr
        bcs notLeft
        ldx col
        beq notLeft
        dec col
notLeft:
        lsr
        bcs notRight
        ldx col
        cpx #39
        beq notRight
        inc col
notRight:
        lsr                     // fire
        bcs notFire
        inc ballColor          // next color (only the low 4 bits count)
notFire:
        jsr drawBall
        jmp mainLoop


//------------------------------------------------------------------------------
//  drawBall: put the ball at row/col, in ballColor, and set PTR/CPTR
//------------------------------------------------------------------------------

drawBall:
        ldy row
        lda rowLo, y
        clc
        adc col
        sta PTR
        sta CPTR
        lda rowHi, y
        adc #0
        sta PTR+1
        clc
        adc #>(COLOR - SCREEN)
        sta CPTR+1
        ldy #0
        lda #BALL
        sta (PTR), y
        lda ballColor
        sta (CPTR), y
        rts

row:        .byte 12
col:        .byte 20
joy:        .byte 0
ballColor: .byte 7             // yellow

rowLo:  .fill 25, <(SCREEN + i*40)
rowHi:  .fill 25, >(SCREEN + i*40)


//------------------------------------------------------------------------------
//  TRY THIS
//------------------------------------------------------------------------------
//  1. Make the ball move diagonally faster: two steps per frame.
//  2. Read the "Q" key and use it to quit: row 7, column 6. Restore the
//     interrupts with CLI, then RTS back to BASIC.
//  3. Remove the SEI and hold SPACE. Does the trail still work reliably?
//  4. Make fire leave a trail instead of SPACE. Why is that easier?
//
//  NEXT LESSON: Lesson 12, "Printing numbers in hex and decimal".
//==============================================================================
