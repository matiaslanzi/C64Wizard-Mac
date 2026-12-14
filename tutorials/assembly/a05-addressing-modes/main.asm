//==============================================================================
//  ASSEMBLY TUTORIAL  .  Part 1: First steps  .  Lesson 5
//  Addressing modes: how an instruction finds its data
//==============================================================================
//
//  WHAT YOU WILL SEE
//    A white border, a diagonal line of balls from the top left corner
//    downwards, a word copied from a table, and a solid bar drawn through
//    a pointer.
//
//  WHAT YOU WILL LEARN
//    The 6502 has one LDA instruction, but many ways to tell it where the
//    value comes from. These are the "addressing modes":
//      immediate, absolute, zero page, absolute indexed (X and Y),
//      zero page indexed, indirect indexed (zp),y, implied/accumulator,
//      relative (branches) and indirect (JMP only).
//
//==============================================================================

//  [KICK ASSEMBLER] BasicUpstart2 and .const, as in Lesson 3.
//  PLAIN 6502 VERSION: hand-written stub (Lesson 2) and NAME = value.
BasicUpstart2(start)

.const SCREEN = $0400           // https://commodorenavigator.com/memory-map.html#/zone/screen
.const COLOR  = $d800           // https://commodorenavigator.com/memory-map.html#/zone/color
.const CLEAR_SCREEN = $e544     // KERNAL: clear the screen (Lesson 10)

//------------------------------------------------------------------------------
//  ZERO PAGE
//------------------------------------------------------------------------------
//  Addresses $00 to $ff are the "zero page". Instructions that use them are
//  one byte shorter and one cycle faster, and only the zero page can hold
//  the pointers used by (zp),y addressing. BASIC and the KERNAL use most of
//  it, but $fb to $fe are free for your own programs.
//    https://commodorenavigator.com/memory-map.html#/zone/zp
//    https://commodorenavigator.com/memory-map.html#/addr/FB

.const PTR = $fb                // a 2-byte pointer at $fb (low) and $fc (high)


start:
        jsr CLEAR_SCREEN

//------------------------------------------------------------------------------
//  1. IMMEDIATE:   lda #value
//------------------------------------------------------------------------------
//  The value is part of the instruction. "#" means immediate.

        lda #1                  // A = 1 (white)

//------------------------------------------------------------------------------
//  2. ABSOLUTE:    sta $address   (a full 16-bit address)
//------------------------------------------------------------------------------

        sta $d020               // border white. Without # it's an address!
                                // "lda 1" would read memory location 1.

//------------------------------------------------------------------------------
//  3. ZERO PAGE:   sta $zz   (an 8-bit address, $00 to $ff)
//------------------------------------------------------------------------------
//  The assembler picks this mode by itself when the address fits in a byte.

        lda #<(SCREEN + 20*40)  // < takes the low byte of a 16-bit number,
        sta PTR                 // > takes the high byte. We store the
        lda #>(SCREEN + 20*40)  // address of line 20 in our pointer,
        sta PTR+1               // low byte first.
                                // < and > are not Kick-only: ACME, ca65 and
                                // 64tass write them the same way.

//------------------------------------------------------------------------------
//  4. ABSOLUTE INDEXED:   lda table, x   and   lda table, y
//------------------------------------------------------------------------------
//  The address plus X (or Y). Perfect for walking through a table.

        ldx #0
copyWord:
        lda word, x             // read byte number X of the table "word"
        beq copyDone            // a 0 marks the end of the table
        sta SCREEN + 2*40 + 15, x // write it to line 2, column 15 onwards
        inx
        bne copyWord            // (always taken here: X never wraps to 0)
copyDone:

//------------------------------------------------------------------------------
//  5. ZERO PAGE INDEXED:   lda $zz, x
//------------------------------------------------------------------------------
//  Like absolute indexed, but on the zero page. Note: it wraps inside the
//  zero page ($ff + 2 = $01, not $0101). Here: read our pointer's two bytes.

        ldx #1
        lda PTR, x              // reads $fb + 1 = $fc, the pointer's high byte
                                // (we don't need it, it's just an example)

//------------------------------------------------------------------------------
//  6. INDIRECT INDEXED:   sta (zp), y
//------------------------------------------------------------------------------
//  The most powerful mode. The CPU reads a 16-bit address from the zero page
//  (PTR, PTR+1), adds Y, and uses that. Change the pointer and the same code
//  works anywhere in memory. Here: a bar of 30 solid cells on line 20.

        lda #160                // a solid block
        ldy #29
bar:
        sta (PTR), y            // address = (contents of $fb/$fc) + Y
        dey
        bpl bar

//------------------------------------------------------------------------------
//  7. A DIAGONAL, with the pointer moving
//------------------------------------------------------------------------------
//  Start at the top left. Each step: draw a ball at (PTR), then add 41 to the
//  pointer (one line down, one column right). Adding 41 to a 16-bit number
//  needs the carry flag: add to the low byte, then add the carry into the
//  high byte. (16-bit maths is Lesson 13; this is a first taste.)

        lda #<SCREEN
        sta PTR
        lda #>SCREEN
        sta PTR+1

        ldx #18                 // 18 balls
diagonal:
        ldy #0
        lda #81                 // screen code 81: a ball
        sta (PTR), y

        clc                     // 8. IMPLIED: no operand at all (CLC, INX,
                                //    RTS, TAX ...). The instruction says it all.
        lda PTR
        adc #41                 // add 41 to the low byte; C = 1 if it overflowed
        sta PTR
        lda PTR+1
        adc #0                  // add 0 plus the carry to the high byte
        sta PTR+1

        dex
        bne diagonal            // 9. RELATIVE: branches store a distance,
                                //    -128..+127 bytes, not an address.

//------------------------------------------------------------------------------
//  10. ACCUMULATOR:   asl  (shift A itself)
//  11. INDIRECT:      jmp ($address)   (JMP only: jump to the address stored
//                                       at $address, used for jump tables)
//------------------------------------------------------------------------------

        lda #%00000011          // % means binary
        asl                     // shift left: %00000110 = 6 (blue)
        sta $d021               // background blue
                                // (Kick writes "asl"; some assemblers want
                                //  "asl a" for this mode. Same instruction.)

        jmp (vector)            // jumps to the address stored at "vector"

vector:
        .word wait              // .word stores a 16-bit value, low byte first
                                // (ACME: !word, DASM: dc.w)
wait:
        jmp wait


//------------------------------------------------------------------------------
//  DATA
//------------------------------------------------------------------------------
//  Screen codes for the word MODES, then a 0 to end it. (Screen codes:
//  A=1, B=2 ... see Lesson 8.)

word:
        .byte 13, 15, 4, 5, 19, 0   // M O D E S, end


//------------------------------------------------------------------------------
//  TRY THIS
//------------------------------------------------------------------------------
//  1. Make the diagonal go the other way (down and to the left): add 39.
//  2. Point PTR at color RAM ($d800) instead of the screen and make the bar
//     draw colors. (Store a color number, not 160.)
//  3. Change "word" to spell your name.
//  4. Open the assembler's listing or the disassembler in C64Wizard: check
//     how many bytes "sta $fb" (zero page) takes compared to "sta $d020".
//
//  NEXT LESSON: Lesson 6, "Subroutines and the stack".
//==============================================================================
