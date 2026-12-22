//==============================================================================
//  ASSEMBLY TUTORIAL  .  Part 1: First steps  .  Lesson 2
//  Starting from BASIC: the BASIC stub, byte by byte
//==============================================================================
//
//  WHAT YOU WILL SEE
//    The border turns black and the background dark gray, and then the C64
//    says READY. again. Type LIST and press Return: you'll see the line
//    "10 SYS 2061" that this file builds by hand.
//
//  HOW TO RUN IT
//    Press Cmd+R. When READY. appears, click into VICE and type LIST.
//
//  WHAT YOU WILL LEARN
//    . how a BASIC program is stored in memory
//    . how to write the BASIC stub with plain .byte directives, in any
//      assembler, without the BasicUpstart2 macro
//    . that RTS returns from your program to BASIC
//
//  This lesson uses no Kick Assembler macros at all. Everything here works
//  in other assemblers too, once you swap the directive names (see the end).
//
//==============================================================================


//------------------------------------------------------------------------------
//  STEP 1: Where BASIC programs live
//------------------------------------------------------------------------------
//  BASIC programs are stored from address $0801 (2049) upwards.
//    https://commodorenavigator.com/memory-map.html#/zone/prg
//
//  "* = $0801" tells the assembler: put the next bytes at address $0801.
//  The * is the assembler's "current address" (the program counter).
//  ACME and 64tass write it the same way; ca65 uses .org, DASM uses org.

* = $0801


//------------------------------------------------------------------------------
//  STEP 2: One BASIC line, as the C64 stores it
//------------------------------------------------------------------------------
//  Every BASIC line in memory looks like this:
//
//    2 bytes  address of the NEXT line (low byte first)
//    2 bytes  the line number (low byte first)
//    n bytes  the line's text, with keywords replaced by one-byte "tokens"
//    1 byte   $00, the end of the line
//
//  After the last line come two zero bytes: a "next line" address of 0
//  means the program ends here.
//
//  LOW BYTE FIRST: the 6502 stores 16-bit numbers "little-endian", the low
//  byte first. The address $080b is stored as $0b, $08.

line10:
        .byte $0b, $08          // next line starts at $080b (see "end" below)
        .byte $0a, $00          // line number: $000a = 10
        .byte $9e               // $9e is the token for SYS. BASIC never stores
                                // the letters S, Y, S, just this one byte.
        .byte $32, $30, $36, $31// "2061" as PETSCII: $30 is "0", $31 is "1"...
                                // SYS reads the number as text, like you
                                // typed it, so it is stored as digits.
        .byte $00               // end of line 10
end:
        .byte $00, $00          // next line address = 0: end of program

//  Count the bytes: $0801 + 2 + 2 + 1 + 4 + 1 = $080b for "end", and
//  $080b + 2 = $080d for the first byte after the stub. $080d is 2061 in
//  decimal: exactly the address after SYS.
//
//  [KICK ASSEMBLER] Instead of counting by hand you could write
//      .word end               // "end" is a label, the assembler fills it in
//  and generate the digits with .text toIntString(start). Both are Kick
//  Assembler features. Counting once by hand, as above, works everywhere.
//
//  A NOTE ON .text: Kick Assembler's .text turns letters into *screen codes*
//  by default, not PETSCII. For digits both are the same, but for letters
//  they differ. That's why this file writes plain .byte values instead.
//  (Screen codes are explained in Lesson 8.)


//------------------------------------------------------------------------------
//  STEP 3: The machine code, at $080d = 2061
//------------------------------------------------------------------------------
//  The assembler simply continues at the next address, $080d. Writing
//  "* = $080d" here would say the same thing, and makes a mistake in the
//  count above show up as an error instead of a crash.

* = $080d

start:
        lda #0          // LDA #0: load the number 0 into the A register.
                        // The # means "this number itself", not an address.
                        // (Registers are the topic of Lesson 3.)
        sta $d020       // STA: store A at $d020, the border color. 0 = black
                        //   https://commodorenavigator.com/memory-map.html#/addr/D020
        lda #11
        sta $d021       // background color: 11 = dark gray
                        //   https://commodorenavigator.com/memory-map.html#/addr/D021

        rts             // RTS = return from subroutine. SYS called us like a
                        // subroutine, so RTS goes back into BASIC, which
                        // finishes the RUN and prints READY.


//------------------------------------------------------------------------------
//  THE SAME STUB IN OTHER ASSEMBLERS
//------------------------------------------------------------------------------
//  ACME:   * = $0801
//          !byte $0b,$08,$0a,$00,$9e,$32,$30,$36,$31,$00,$00,$00
//  ca65:   .org $0801
//          .byte $0b,$08,$0a,$00,$9e,"2061",$00,$00,$00
//  64tass: * = $0801
//          .byte $0b,$08,$0a,$00,$9e,$32,$30,$36,$31,$00,$00,$00
//
//  The bytes are the same everywhere: only the spelling of the directive
//  changes. That's the point of knowing what the stub really is.


//------------------------------------------------------------------------------
//  TRY THIS
//------------------------------------------------------------------------------
//  1. Change the line number bytes to $e4, $07 and run it. LIST now shows
//     line 2020. ($07e4 = 2020.)
//  2. Make a mistake on purpose: change "* = $080d" to "* = $0810". The
//     assembler fills the gap with zeros and SYS 2061 lands on them. What
//     happens? (A $00 byte is the BRK instruction.) Then change the digits
//     to "2064" ($32,$30,$36,$34) to fix it.
//  3. In VICE, after the program ran, type PRINT PEEK(2049), PEEK(2050).
//     You'll see 11 and 8, the first two bytes of the stub.
//
//  NEXT LESSON: Lesson 3, "The CPU", meets the A, X and Y registers.
//==============================================================================
