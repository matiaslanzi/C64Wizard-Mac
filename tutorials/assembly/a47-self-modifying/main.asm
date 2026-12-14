//==============================================================================
//  ASSEMBLY TUTORIAL  .  Part 8: Memory techniques  .  Lesson 47
//  Self-modifying code
//==============================================================================
//
//  WHAT YOU WILL SEE
//    Three messages printed at different places by one routine, and a
//    ball bouncing along a row. The routine and the ball both work by the
//    program rewriting its own instructions while it runs. RUN/STOP quits.
//
//  WHAT YOU WILL LEARN
//    . changing an instruction's operand: a faster pointer than (zp),Y
//    . an immediate operand as a variable
//    . changing the opcode itself: INX becomes DEX
//    . when self-modifying code is a good idea, and when it isn't
//
//==============================================================================

//  [KICK ASSEMBLER] BasicUpstart2, .const, .encoding/.text, and the
//  expression $e8 ^ $ca (exclusive or). PLAIN 6502 VERSION: hand-written
//  stub, NAME = value, the text as screen code .byte numbers, and #$22
//  for the expression. "label + 1" works in every assembler.
BasicUpstart2(start)


//------------------------------------------------------------------------------
//  CODE IS JUST BYTES
//------------------------------------------------------------------------------
//  An instruction in memory is an opcode byte followed by its operand:
//      lda $0400, x    ->   $bd $00 $04
//  The CPU reads those bytes fresh every time it runs the instruction. So
//  if the program writes $28 $05 over the last two bytes, the next time
//  round it's  lda $0528, x . That's self-modifying code ("SMC").
//
//  The 6502 has no cache, so a change works at once. (Modern CPUs need
//  special care for this; the 6502 doesn't.) The code must be in RAM, of
//  course: code in ROM can't change. Where RAM and ROM are:
//    https://commodorenavigator.com/memory-map.html

.const SCREEN = $0400
.const ROW    = SCREEN + 18 * 40     // the ball's row


start:
        lda #147
        jsr $ffd2

//  1. One print routine, three places. Each call first writes the
//     message's address and the screen address INTO the routine.
        lda #<msg1
        ldx #>msg1
        ldy #0                  // place 0 of placeLo/placeHi below
        jsr printAt
        lda #<msg2
        ldx #>msg2
        ldy #1
        jsr printAt
        lda #<msg3
        ldx #>msg3
        ldy #2
        jsr printAt

//  2. The bouncing ball.
frame:  lda #250
wait:   cmp $d012
        bne wait
        jsr ball
        lda $dc01
        and #%10000000          // RUN/STOP (Lesson 15)
        bne frame
        rts


//------------------------------------------------------------------------------
//  printAt: message at A (low) / X (high), to screen place Y
//------------------------------------------------------------------------------
//  The routine patches its own LDA and STA. Compare with Lesson 45's
//  (zp),Y copy: no zero page pointers needed, Y stays free, and
//  "lda abs,x" takes 4 cycles where "lda (zp),y" takes 5.
printAt:
        sta source + 1          // the low byte of "lda $ffff, x"
        stx source + 2          // the high byte
        lda placeLo, y
        sta target + 1          // the same for "sta $ffff, x"
        lda placeHi, y
        sta target + 2
        ldx #0
source: lda $ffff, x            // $ffff: a placeholder, always replaced
        beq printed             // (0 ends the message)
target: sta $ffff, x
        inx
        bne source
printed:
        rts

placeLo: .byte <(SCREEN + 2*40 + 2), <(SCREEN + 6*40 + 10), <(SCREEN + 10*40 + 4)
placeHi: .byte >(SCREEN + 2*40 + 2), >(SCREEN + 6*40 + 10), >(SCREEN + 10*40 + 4)


//------------------------------------------------------------------------------
//  ball: one step of the bouncing ball
//------------------------------------------------------------------------------
ball:
position:
        ldx #20                 // the "20" IS the ball's position: no
        lda #32                 // variable anywhere else. "stx position+1"
        sta ROW, x              // below changes it. Erase the old ball.
direction:
        inx                     // this byte flips between INX ($e8) and
        stx position + 1        // DEX ($ca): the direction is the opcode
        lda #81
        sta ROW, x              // draw the ball
        cpx #39
        beq turn
        cpx #0
        bne moved
turn:   lda direction           // flip INX <-> DEX: x eor (a eor b)
        eor #$e8 ^ $ca          // turns a into b and b into a
        sta direction
moved:  rts


//------------------------------------------------------------------------------
//  The messages, in screen codes (Lesson 9)
//------------------------------------------------------------------------------
.encoding "screencode_upper"
msg1:   .text "THIS ROUTINE..."
        .byte 0
msg2:   .text "...REWRITES ITSELF..."
        .byte 0
msg3:   .text "...TO PRINT ANYWHERE."
        .byte 0


//------------------------------------------------------------------------------
//  WHEN TO USE IT
//------------------------------------------------------------------------------
//  Good:  inner loops that need speed (copies, sprite multiplexers, the
//         speedcode of Lesson 46), and saving a register or zero page.
//         Nearly every C64 demo and game does it.
//  Bad:   code that's hard to read later. Always comment it, and give the
//         patched places labels (source, target, position), as here.
//  Watch: a routine that patches itself can't be used by an interrupt and
//         the main program at the same time: one call would overwrite the
//         other's patch.
//  In a monitor (or C64Wizard's debugger), look at "source" while the
//  program runs: you'll see the operand change.


//------------------------------------------------------------------------------
//  TRY THIS
//------------------------------------------------------------------------------
//  1. Add a fourth message at row 14.
//  2. Make the ball's character a patched operand too: change the "#81"
//     every bounce (lda #81 -> lda #87 ...).
//  3. Make the ball move up and down a column: patch the high byte of the
//     ROW address too. (Hint: rows are 40 apart, so it's a 16-bit add.)
//
//  NEXT LESSON: Lesson 48, "The RAM under the ROMs".
//==============================================================================
