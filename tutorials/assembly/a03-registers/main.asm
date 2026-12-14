//==============================================================================
//  ASSEMBLY TUTORIAL  .  Part 1: First steps  .  Lesson 3
//  The CPU: registers A, X and Y
//==============================================================================
//
//  WHAT YOU WILL SEE
//    The screen clears and the word HI appears in the top left corner in
//    white and yellow, with a red heart next to it. The program then waits.
//
//  WHAT YOU WILL LEARN
//    . the three registers A, X and Y, and what they're for
//    . loading (LDA, LDX, LDY) and storing (STA, STX, STY)
//    . moving values between registers (TAX, TAY, TXA, TYA)
//    . INX/INY/DEX/DEY: counting up and down by one
//    . screen RAM and color RAM, briefly (Lesson 8 goes deeper)
//
//==============================================================================


//------------------------------------------------------------------------------
//  THE 6510 CPU IN ONE PARAGRAPH
//------------------------------------------------------------------------------
//  The C64's CPU (the 6510, a 6502 with an extra port) can only work on
//  numbers it holds in its registers. It has three you will use all the time,
//  each holding one byte (0 to 255):
//
//    A   the Accumulator. Arithmetic and logic happen here (Lesson 13).
//    X   an index register. Great as a counter or an offset into a table.
//    Y   another index register, the same idea as X.
//
//  Almost every program is: load a value into a register, do something with
//  it, store it somewhere. The rest of the course builds on this.


//------------------------------------------------------------------------------
//  STARTUP
//------------------------------------------------------------------------------
//  [KICK ASSEMBLER] BasicUpstart2(start) writes the "10 SYS ..." BASIC stub.
//  PLAIN 6502 VERSION: the hand-written stub from Lesson 2:
//      * = $0801
//      .byte $0b,$08,$0a,$00,$9e,$32,$30,$36,$31,$00,$00,$00
//      * = $080d  // start:
BasicUpstart2(start)


//------------------------------------------------------------------------------
//  NAMES FOR ADDRESSES
//------------------------------------------------------------------------------
//  Instead of writing $0400 everywhere, give it a name. The assembler
//  replaces the name by the number. This makes code much easier to read.
//
//  [KICK ASSEMBLER] .const NAME = value
//  PLAIN 6502 VERSION: almost every other assembler writes just
//      SCREEN = $0400
//  (ACME, ca65, 64tass, DASM with "SCREEN equ $0400").

.const SCREEN = $0400   // screen RAM: one byte per character cell, 40 x 25
                        //   https://commodorenavigator.com/memory-map.html#/zone/screen
.const COLOR  = $d800   // color RAM: the color of each cell, same layout
                        //   https://commodorenavigator.com/memory-map.html#/zone/color
.const CLEAR_SCREEN = $e544 // a routine in the KERNAL ROM that clears the
                        // screen. We call it here and explain it in Lesson 10.
                        //   https://commodorenavigator.com/memory-map.html#/addr/E544


start:
        jsr CLEAR_SCREEN // JSR = jump to subroutine; it comes back by itself.

//------------------------------------------------------------------------------
//  STEP 1: LDA and STA, the A register
//------------------------------------------------------------------------------
//  Screen RAM holds "screen codes", not letters: 1 is A, 2 is B ... 8 is H,
//  9 is I. Store 8 at the first byte of screen RAM and an H appears in the
//  top left corner.

        lda #8          // A = 8    (the # means: the number 8 itself)
        sta SCREEN      // write A to $0400, the top left cell: an "H"

        lda #1          // A = 1, the color white
        sta COLOR       // write A to $d800: the top left cell turns white

//------------------------------------------------------------------------------
//  STEP 2: The same with X and Y
//------------------------------------------------------------------------------
//  X and Y have their own load and store instructions. They do the same job.

        ldx #9          // X = 9, the screen code for "I"
        stx SCREEN+1    // the cell right of the H. The assembler works out
                        // SCREEN+1 = $0401 for you.
        ldy #7          // Y = 7, the color yellow
        sty COLOR+1     // the I turns yellow

//------------------------------------------------------------------------------
//  STEP 3: Moving values between registers
//------------------------------------------------------------------------------
//  TAX = Transfer A to X. Also TAY, TXA, TYA. The source keeps its value.
//  (There is no TXY: copy through A, or use the stack, Lesson 6.)

        lda #83         // 83 is the screen code of a heart
        tax             // X = A = 83
        stx SCREEN+3    // a heart, one cell further right

        lda #2          // 2 = red
        tay             // Y = 2
        sty COLOR+3     // the heart is red

//------------------------------------------------------------------------------
//  STEP 4: Counting with INX / DEX (and INY / DEY)
//------------------------------------------------------------------------------
//  INX adds 1 to X, DEX subtracts 1. There's no "INA" on the 6502: to add to
//  A you use ADC (Lesson 13). Here we put the letters J, K, L on line 2.

        ldx #10         // X = 10, "J"
        stx SCREEN+40   // line 2 starts 40 bytes after line 1
        inx             // X = 11, "K"
        stx SCREEN+41
        inx             // X = 12, "L"
        stx SCREEN+42

        lda #14         // light blue, the C64's default text color
        sta COLOR+40
        sta COLOR+41    // A doesn't change when you store it,
        sta COLOR+42    // so one load is enough for three stores

//------------------------------------------------------------------------------
//  STEP 5: Stop here
//------------------------------------------------------------------------------
//  If we returned to BASIC now (RTS), READY. would print over our letters.
//  So we loop on the spot instead, forever.

wait:
        jmp wait


//------------------------------------------------------------------------------
//  TRY THIS
//------------------------------------------------------------------------------
//  1. Put your initials in the middle of the screen. Line 12 starts at
//     SCREEN + 12*40, and the assembler can work that out for you.
//  2. Write the same letter in all three registers, A, X and Y, and store
//     each one to a different cell.
//  3. Replace "jmp wait" with "rts". What happens to your letters?
//  4. In VICE, open the monitor (File > Activate monitor) and type "r":
//     it shows the registers A, X and Y and where the CPU is.
//
//  NEXT LESSON: Lesson 4, "Loops, branches and the status flags".
//==============================================================================
