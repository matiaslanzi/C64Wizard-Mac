//==============================================================================
//  ASSEMBLY TUTORIAL  .  Part 1: First steps  .  Lesson 1
//  Your first program: inc $d020
//==============================================================================
//
//  WHAT YOU WILL SEE
//    The border of the screen fills with thin, fast-moving colored stripes.
//    Two instructions are enough to make the C64 do that.
//
//  HOW TO RUN IT
//    Press Cmd+R. C64Wizard assembles this file and starts it in VICE.
//    To stop it, close VICE (or press the RESTORE key, Page Up in VICE,
//    together with RUN/STOP, Esc in VICE).
//
//  WHAT YOU WILL LEARN
//    . what a memory address is, and that the hardware lives at addresses
//    . the INC (increment) and JMP (jump) instructions
//    . how the program is started from BASIC with RUN
//
//  ABOUT THESE COMMENTS
//    Everything after // on a line is a comment: the assembler ignores it.
//    [KICK ASSEMBLER] Most other 6502 assemblers (ACME, ca65, 64tass, DASM)
//    use a semicolon instead:   inc $d020   ; this is a comment
//    Kick Assembler does not accept ; comments, it uses // and /* ... */.
//
//    Throughout the course, anything that only works in Kick Assembler is
//    marked [KICK ASSEMBLER], and the plain 6502 way of doing the same thing
//    is shown next to it, so you can use any assembler you like.
//
//==============================================================================


//------------------------------------------------------------------------------
//  STEP 1: Make the program start with RUN
//------------------------------------------------------------------------------
//  When you LOAD a program on the C64 and type RUN, the BASIC interpreter
//  starts. BASIC knows nothing about machine code, so every assembly program
//  begins with a tiny BASIC program, one line long:
//
//      10 SYS 2061
//
//  SYS tells BASIC "jump into machine code at this address". 2061 decimal is
//  $080d in hex, which is where the machine code sits, right after that
//  BASIC line. This one-line BASIC program is called the "BASIC stub".
//
//  [KICK ASSEMBLER] BasicUpstart2(start) is a Kick Assembler macro that writes
//  the stub for you and fills in the address of the label "start".
//
//  PLAIN 6502 VERSION. In any assembler, you can write the stub by hand.
//  These are the bytes of "10 SYS 2061" (Lesson 2 explains every one):
//
//      * = $0801             // BASIC programs start at $0801
//      .byte $0b, $08        // address of the next BASIC line: $080b
//      .byte $0a, $00        // line number 10
//      .byte $9e             // the token for the keyword SYS
//      .byte $32,$30,$36,$31 // the digits "2061" as PETSCII text
//      .byte $00             // end of the line
//      .byte $00, $00        // a next-line address of 0 = end of program
//                            // ... and our code follows at $080d = 2061
//
//  (The macro's version is one byte longer: it says SYS 2062 and leaves a
//  spare zero byte before the code. Both work the same way.)
//
//  Directives differ between assemblers: Kick and ca65 write .byte,
//  ACME writes !byte, DASM writes dc.b. They all do the same thing.

BasicUpstart2(start)


//------------------------------------------------------------------------------
//  STEP 2: The program itself
//------------------------------------------------------------------------------
//  The C64 has 65536 memory addresses, $0000 to $ffff. Most of them are RAM,
//  but some of them are wired to chips instead. Writing to those addresses
//  talks to the hardware.
//
//  $d020 is one of them. It belongs to the VIC-II, the video chip, and it
//  holds the color of the border, a number from 0 to 15.
//    https://commodorenavigator.com/memory-map.html#/addr/D020
//
//  A "label" like start: gives a name to the address where the next
//  instruction ends up. BasicUpstart2 uses it, and so does JMP below.

start:
        inc $d020       // INC = increment: add 1 to the value at $d020.
                        // The border changes to the next color.
                        // After 15 (light grey) comes 0 (black) again,
                        // because the VIC-II only looks at the low 4 bits.

        jmp start       // JMP = jump: continue at the label "start".
                        // So we go back and increment again, forever.


//------------------------------------------------------------------------------
//  WHY STRIPES, AND NOT ONE COLOR AFTER ANOTHER?
//------------------------------------------------------------------------------
//  The two instructions above take 9 CPU cycles (INC absolute: 6, JMP: 3).
//  The C64's CPU runs at about 1 million cycles per second, so the border
//  color changes roughly 110,000 times per second.
//
//  The VIC-II draws the picture line by line, from top to bottom, 50 times a
//  second (PAL). Each line takes 63 cycles, so the color changes about seven
//  times while one line is being drawn. You are seeing the color register
//  change *while* the TV picture is being drawn. That is the first glimpse of
//  "raster" effects, which the course comes back to in Part 4.


//------------------------------------------------------------------------------
//  TRY THIS
//------------------------------------------------------------------------------
//  1. Change $d020 to $d021. That is the background color register.
//       https://commodorenavigator.com/memory-map.html#/addr/D021
//  2. Use both: add a second line "inc $d021" right after "inc $d020".
//     The stripes get wider. Why? (Hint: count the cycles again.)
//  3. Replace INC with DEC (decrement). Which way do the stripes move now?
//
//  NEXT LESSON: Lesson 2, "Starting from BASIC", where you write the BASIC
//  stub by hand and see why every byte is there.
//==============================================================================
