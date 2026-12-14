//==============================================================================
//  ASSEMBLY TUTORIAL  .  Part 2: Screen and keyboard  .  Lesson 10
//  Using the KERNAL: CHROUT, GETIN, PLOT and friends
//==============================================================================
//
//  WHAT YOU WILL SEE
//    The screen clears, a colored heading is printed, and then everything
//    you type appears on the screen like a little typewriter. Press F1 to
//    clear the screen, RETURN for a new line. The row and column of the
//    cursor are shown at the bottom.
//
//  WHAT YOU WILL LEARN
//    . what the KERNAL is, and its jump table at $ff81-$fff3
//    . CHROUT ($ffd2): print one PETSCII character, control codes included
//    . GETIN ($ffe4): read a key without waiting
//    . PLOT ($fff0): read or set the cursor position
//
//==============================================================================

//  [KICK ASSEMBLER] BasicUpstart2 and .const (Lesson 3).
//  PLAIN 6502 VERSION: the hand-written stub from Lesson 2, and NAME = value.
BasicUpstart2(start)


//------------------------------------------------------------------------------
//  THE KERNAL
//------------------------------------------------------------------------------
//  The KERNAL is the C64's operating system, 8 KB of ROM at $e000-$ffff.
//  It handles the screen, keyboard, disk drive, tape and serial port.
//    https://commodorenavigator.com/memory-map.html#/zone/kernal
//
//  Its routines live at different places in different ROM versions, so
//  Commodore put a JUMP TABLE at the very top: a row of JMP instructions
//  at fixed addresses. Always call the jump table, never the routine's
//  real address. (Lessons 3 to 7 called $e544, a real address, to clear the
//  screen. That works on every C64, but it's the exception.)
//
//  The ones used here:
.const CHROUT = $ffd2   // print the PETSCII character in A at the cursor
                        // https://commodorenavigator.com/memory-map.html#/addr/FFD2
.const GETIN  = $ffe4   // A = next key from the keyboard buffer, 0 if none
                        // https://commodorenavigator.com/memory-map.html#/addr/FFE4
.const PLOT   = $fff0   // carry set: read cursor into X (row), Y (column)
                        // carry clear: move cursor to row X, column Y
                        // https://commodorenavigator.com/memory-map.html#/addr/FFF0
.const SCREEN = $0400

//  Other useful ones: CHRIN $ffcf (read a line with the screen editor),
//  SCNKEY $ff9f (scan the keyboard), LOAD $ffd5, SAVE $ffd8 (Lesson 49).


//------------------------------------------------------------------------------
//  PETSCII CONTROL CODES
//------------------------------------------------------------------------------
//  CHROUT takes PETSCII, the same codes PRINT uses, so control codes work:
.const CLR    = 147     // clear the screen, cursor to the top left
.const RETURN = 13      // new line
.const WHITE  = 5       // text colors: 5 white, 28 red, 30 green,
.const YELLOW = 158     //   31 blue, 144 black, 158 yellow, 159 cyan ...
.const CYAN   = 159
.const RVSON  = 18      // reverse on
.const RVSOFF = 146     // reverse off
.const F1     = 133     // what GETIN returns for the F1 key


start:
        lda #CLR
        jsr CHROUT              // clear the screen, the KERNAL way

//------------------------------------------------------------------------------
//  STEP 1: print a 0-terminated PETSCII string with CHROUT
//------------------------------------------------------------------------------
//  CHROUT keeps X and Y, so X can count through the text.

        ldx #0
heading:
        lda headingText, x
        beq headingDone
        jsr CHROUT
        inx
        bne heading
headingDone:

//------------------------------------------------------------------------------
//  STEP 2: the typewriter loop, GETIN + CHROUT
//------------------------------------------------------------------------------
//  The KERNAL scans the keyboard 60 times a second in its interrupt and puts
//  keys in a buffer. GETIN takes one out. 0 means the buffer was empty.

typeLoop:
        jsr showCursorPos
        jsr GETIN
        beq typeLoop            // no key: keep waiting
        cmp #F1
        beq clearAll
        jsr CHROUT              // print it. RETURN, DEL and the cursor keys
        jmp typeLoop            // work too: CHROUT handles them all

clearAll:
        jmp start               // start over: clear and print the heading


//------------------------------------------------------------------------------
//  showCursorPos: show the cursor's row and column on the bottom line
//------------------------------------------------------------------------------
//  PLOT with the carry set READS the position: X = row, Y = column. We write
//  the numbers straight into screen RAM, so the cursor itself doesn't move.

showCursorPos:
        sec
        jsr PLOT                // X = row, Y = column
        txa
        jsr toDigits            // two screen-code digits in A (tens), X (ones)
        sta SCREEN + 24*40 + 34
        stx SCREEN + 24*40 + 35
        tya
        jsr toDigits
        sta SCREEN + 24*40 + 37
        stx SCREEN + 24*40 + 38
        rts

//  toDigits: A (0-99) -> A = tens digit, X = ones digit, as screen codes.
//  Divide by 10 the simple way: subtract 10 until it doesn't fit.
//  (Lesson 12 does this properly, for bigger numbers.)
toDigits:
        ldx #0                  // X counts the tens
tens:
        cmp #10
        bcc tensDone            // A < 10: done
        sec
        sbc #10
        inx
        bne tens
tensDone:
        ora #48                 // ones: 0-9 -> screen code 48-57 ("0"-"9")
        sta ones                // park it in memory: X still holds the tens
        txa
        ora #48                 // tens as a screen code
        ldx ones                // X = ones digit, A = tens digit
        rts                     // (Y is never touched: the caller needs it)

ones:   .byte 0


//------------------------------------------------------------------------------
//  The heading, in PETSCII
//------------------------------------------------------------------------------
//  [KICK ASSEMBLER] .encoding "petscii_upper" makes .text produce PETSCII
//  (for CHROUT) instead of screen codes (for writing to screen RAM).
//  PLAIN 6502 VERSION: PETSCII numbers. Upper case letters are 65-90,
//  so "KERNAL" is .byte 75, 69, 82, 78, 65, 76.
//  (ACME: !pet "...", 64tass: .text with its own encoding setting.)

.encoding "petscii_upper"
headingText:
        .byte YELLOW, RVSON
        .text " KERNAL TYPEWRITER "
        .byte RVSOFF, RETURN, RETURN, CYAN
        .text "TYPE AWAY. F1 CLEARS THE SCREEN."
        .byte RETURN, RETURN, WHITE, 0


//------------------------------------------------------------------------------
//  TRY THIS
//------------------------------------------------------------------------------
//  1. Make F3 (GETIN returns 134) change the text color to red (28).
//  2. Move the cursor to the middle of the screen with PLOT (carry clear,
//     X = 12, Y = 15) before printing the heading.
//  3. Print every PETSCII code from 32 to 255 with a loop around CHROUT.
//     Which ones do something instead of printing?
//
//  NEXT LESSON: Lesson 11, "Reading the keyboard and joystick directly".
//==============================================================================
