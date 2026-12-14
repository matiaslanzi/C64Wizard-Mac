//==============================================================================
//  ASSEMBLY TUTORIAL  .  Part 1: First steps  .  Lesson 6
//  Subroutines and the stack
//==============================================================================
//
//  WHAT YOU WILL SEE
//    Three lines of text in different colors, all printed by the same
//    subroutine, and a small row of "stack" bytes at the bottom.
//
//  WHAT YOU WILL LEARN
//    . JSR and RTS: calling code and coming back
//    . the stack at $0100-$01ff, and the stack pointer S
//    . PHA/PLA (and PHP/PLP) to save and restore values
//    . passing values to a subroutine in registers and in the zero page
//
//==============================================================================

//  [KICK ASSEMBLER] BasicUpstart2 and .const, as in Lesson 3.
//  PLAIN 6502 VERSION: hand-written stub (Lesson 2) and NAME = value.
BasicUpstart2(start)

.const SCREEN = $0400           // https://commodorenavigator.com/memory-map.html#/zone/screen
.const COLOR  = $d800           // https://commodorenavigator.com/memory-map.html#/zone/color
.const CLEAR_SCREEN = $e544     // KERNAL: clear the screen (Lesson 10)
.const TEXT   = $fb             // pointer to the text to print ($fb/$fc)
.const DEST   = $fd             // pointer to where it goes on screen ($fd/$fe)
                                // https://commodorenavigator.com/memory-map.html#/addr/FB
.const colorPtr = $f7          // a third pointer, $f7/$f8. The KERNAL only
                                // uses these for RS-232 (serial) transfers,
                                // so they're free in programs like this one.
                                // https://commodorenavigator.com/memory-map.html#/addr/F7
                                // [KICK ASSEMBLER] Kick wants a .const defined
                                // before code that uses it as a zero-page
                                // address; most assemblers don't mind.


//------------------------------------------------------------------------------
//  THE STACK
//------------------------------------------------------------------------------
//  Page 1, $0100 to $01ff, is the stack: a pile of bytes the CPU uses to
//  remember things. The stack pointer register S says where the top is.
//  It starts near $01ff and grows DOWN.
//    https://commodorenavigator.com/memory-map.html#/zone/stack
//
//  JSR label   pushes the return address (2 bytes) and jumps to label.
//  RTS         pulls the return address back and continues after the JSR.
//  PHA         pushes A.            PLA   pulls the top byte into A.
//  PHP / PLP   the same for the status flags.
//
//  Golden rule: a subroutine must pull exactly what it pushed before RTS,
//  or RTS returns to a wrong address and the program crashes.


start:
        jsr CLEAR_SCREEN        // you've used JSR since Lesson 3

//------------------------------------------------------------------------------
//  CALLING A SUBROUTINE WITH PARAMETERS
//------------------------------------------------------------------------------
//  Our "print" subroutine needs three things: what to print (TEXT), where
//  (DEST) and the color (in A). We set them up, then JSR.

        lda #<line1             // TEXT = address of line1
        sta TEXT
        lda #>line1
        sta TEXT+1
        lda #<(SCREEN + 5*40 + 4) // DEST = line 5, column 4
        sta DEST
        lda #>(SCREEN + 5*40 + 4)
        sta DEST+1
        lda #1                  // color: white, passed in A
        jsr print

        lda #<line2
        sta TEXT
        lda #>line2
        sta TEXT+1
        lda #<(SCREEN + 7*40 + 4)
        sta DEST
        lda #>(SCREEN + 7*40 + 4)
        sta DEST+1
        lda #7                  // yellow
        jsr print

        lda #<line3
        sta TEXT
        lda #>line3
        sta TEXT+1
        lda #<(SCREEN + 9*40 + 4)
        sta DEST
        lda #>(SCREEN + 9*40 + 4)
        sta DEST+1
        lda #13                 // light green
        jsr print

//  That's a lot of repeated setup. Kick Assembler can hide it in a macro
//  (Lesson 59). Every macro is only a shortcut for code like the above.

//------------------------------------------------------------------------------
//  LOOKING AT THE STACK
//------------------------------------------------------------------------------
//  Push three values, then copy the top of the stack to the screen so you
//  can see them. TSX copies the stack pointer S into X.

        lda #1                  // screen codes: A
        pha
        lda #2                  // B
        pha
        lda #3                  // C
        pha                     // the stack now holds A, B, C; C is on top

        tsx                     // X = stack pointer (points to the free slot
                                //     BELOW the last byte pushed)
        lda $0101, x            // the top byte: C
        sta SCREEN + 20*40
        lda $0102, x            // the one below: B
        sta SCREEN + 20*40 + 1
        lda $0103, x            // A
        sta SCREEN + 20*40 + 2

        pla                     // clean up: pull all three again
        pla                     // (golden rule!)
        pla

wait:
        jmp wait


//------------------------------------------------------------------------------
//  print: copy a 0-terminated text to the screen, in one color
//    in:   TEXT = address of the text, DEST = screen address, A = color
//    uses: A, Y (X is kept, to show PHA/PLA saving a register)
//------------------------------------------------------------------------------
//  Color RAM sits at the same offset from $d800 as the screen from $0400:
//  color address = screen address + $d400. We work that out at the start.

print:
        sta color              // remember the color (self-made variable)
        txa                     // save X on the stack: the caller might
        pha                     // need it. (6502 has no PHX: go through A)

        lda DEST+1              // build a second pointer for color RAM:
        clc                     // high byte + $d4 ($04 + $d4 = $d8)
        adc #>(COLOR - SCREEN)
        sta colorPtr+1
        lda DEST
        sta colorPtr

        ldy #0
printLoop:
        lda (TEXT), y           // next character
        beq printDone           // 0 = end of text
        sta (DEST), y           // put it on the screen
        lda color
        sta (colorPtr), y      // and color it
        iny
        bne printLoop           // up to 255 characters
printDone:
        pla                     // restore X, in reverse order of saving
        tax
        rts                     // back to the line after the JSR

color:     .byte 0             // one byte of storage for the color



//------------------------------------------------------------------------------
//  TEXT
//------------------------------------------------------------------------------
//  [KICK ASSEMBLER] .encoding "screencode_upper" + .text "..." turns the
//  letters into screen codes for the C64's normal uppercase character set,
//  and .byte 0 ends each text.
//  PLAIN 6502 VERSION: write the screen codes as numbers. "HELLO" is
//      .byte 8, 5, 12, 12, 15, 0
//  ACME has !scr "HELLO", 64tass has .screen "HELLO" for the same job.

.encoding "screencode_upper"
line1:  .text "SUBROUTINES SAVE TYPING"
        .byte 0
line2:  .text "JSR GOES THERE, RTS COMES BACK"
        .byte 0
line3:  .text "THE STACK REMEMBERS THE WAY"
        .byte 0


//------------------------------------------------------------------------------
//  TRY THIS
//------------------------------------------------------------------------------
//  1. Add a fourth line, in red, with your own text.
//  2. Remove one of the three PLAs at the end. The program still "works".
//     Why? (Hint: does anything RTS after that point?)
//  3. Remove "pla / tax" from print, keep the RTS. Run it: it crashes.
//     RTS pulled your saved X as half of the return address.
//  4. Which other zero-page bytes are free to use? Browse page 0 and read
//     what each byte is for: https://commodorenavigator.com/memory-map.html#/page/00
//
//  NEXT LESSON: Lesson 7, "The C64 memory map".
//==============================================================================
