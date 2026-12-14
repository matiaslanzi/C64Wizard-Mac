//==============================================================================
//  ASSEMBLY TUTORIAL  .  Part 3: Maths and data  .  Lesson 13
//  16-bit addition and subtraction
//==============================================================================
//
//  WHAT YOU WILL SEE
//    Four sums worked out by the 6502 and printed in decimal, including one
//    that is too big for 16 bits and one that goes below zero. The C (carry)
//    column shows what the carry flag said afterwards.
//
//  WHAT YOU WILL LEARN
//    . ADC and SBC, and why you need CLC and SEC before them
//    . chaining bytes together with the carry: 16, 24, 32 bits ...
//    . what the carry means after an add (overflow) and a subtract (borrow)
//    . the V flag, for signed numbers, in a few words
//
//==============================================================================

//  [KICK ASSEMBLER] BasicUpstart2, .const, .encoding/.text and .word.
//  PLAIN 6502 VERSION: hand-written stub (Lesson 2), NAME = value, screen
//  codes as .byte numbers, and .word (ACME: !word, DASM: dc.w).
BasicUpstart2(start)

.const SCREEN = $0400   // https://commodorenavigator.com/memory-map.html#/zone/screen
.const CLEAR_SCREEN = $e544
.const OUT    = $fb     // print position ($fb/$fc)
.const NUM    = $fd     // number to print ($fd/$fe)


//------------------------------------------------------------------------------
//  ADC AND SBC
//------------------------------------------------------------------------------
//  ADC = add with carry:       A = A + value + C
//  SBC = subtract with carry:  A = A - value - (1 - C)
//
//  The carry is how a sum continues into the next byte. For the lowest
//  byte there's nothing to continue, so:
//      CLC before the first ADC    (carry 0: nothing to add)
//      SEC before the first SBC    (carry 1: nothing to borrow)
//  Forgetting these is the most common 6502 bug: the result is sometimes
//  off by one, depending on what the carry happened to be.
//
//  After ADC: C = 1 means the result didn't fit (it "carried out").
//  After SBC: C = 0 means it went below zero (it "borrowed").


start:
        jsr CLEAR_SCREEN
        ldx #0
heading:                        // the column headings, and what each row
        lda headingText, x      // adds up (four labels of 11 characters)
        sta SCREEN + 3*40 + 8, x
        lda sumText, x
        sta SCREEN + 5*40 + 22, x
        lda sumText + 11, x
        sta SCREEN + 7*40 + 22, x
        lda sumText + 22, x
        sta SCREEN + 9*40 + 22, x
        lda sumText + 33, x
        sta SCREEN + 11*40 + 22, x
        inx
        cpx #11
        bne heading

//------------------------------------------------------------------------------
//  1000 + 2345 = 3345
//------------------------------------------------------------------------------
//  Add the low bytes with CLC first, then the high bytes. The carry from
//  the low byte flows into the high byte's ADC by itself.

        clc
        lda a1                  // low byte of 1000
        adc b1                  // + low byte of 2345
        sta result
        lda a1+1                // high bytes, plus the carry
        adc b1+1
        sta result+1
        jsr showResult          // prints result, and the carry, on row 5
        .byte 5                 // (the row is stored after the JSR: see
                                //  showResult below for the trick)

//------------------------------------------------------------------------------
//  40000 + 30000 = 70000: too big for 16 bits (max 65535)
//------------------------------------------------------------------------------
//  The result wraps around to 70000 - 65536 = 4464 and the carry is set.
//  With a third byte you could keep going: ADC #0 into it adds the carry.

        clc
        lda a2
        adc b2
        sta result
        lda a2+1
        adc b2+1
        sta result+1
        jsr showResult
        .byte 7

//------------------------------------------------------------------------------
//  5000 - 1234 = 3766
//------------------------------------------------------------------------------

        sec
        lda a3
        sbc b3
        sta result
        lda a3+1
        sbc b3+1
        sta result+1
        jsr showResult          // carry 1: no borrow, the answer is right
        .byte 9

//------------------------------------------------------------------------------
//  1234 - 5000: below zero
//------------------------------------------------------------------------------
//  It wraps around to 65536 - 3766 = 61770, and the carry is clear. If you
//  treat the number as signed (two's complement), 61770 IS -3766: the top
//  bit set means negative. That's how the 6502 does negative numbers.

        sec
        lda a4
        sbc b4
        sta result
        lda a4+1
        sbc b4+1
        sta result+1
        jsr showResult          // carry 0: it borrowed
        .byte 11

wait:   jmp wait


//------------------------------------------------------------------------------
//  The numbers
//------------------------------------------------------------------------------
//  .word stores 16 bits, low byte first. 1000 = $03e8 becomes $e8, $03.

a1:     .word 1000
b1:     .word 2345
a2:     .word 40000
b2:     .word 30000
a3:     .word 5000
b3:     .word 1234
a4:     .word 1234
b4:     .word 5000
result: .word 0


//------------------------------------------------------------------------------
//  showResult: print "result" in decimal and the carry, on the row given
//  in the byte right after the JSR
//------------------------------------------------------------------------------
//  The trick: JSR pushes (address of its last byte) on the stack. So the
//  byte after the JSR is at (that address + 1). We pull the address, read
//  the byte, add 1 to the address and push it back, so RTS skips the byte.
//  You'll see this "inline parameter" trick in many C64 programs.
//
//  First of all we save the carry, because everything below changes it.

showResult:
        php                     // save the flags (with our carry)
        pla
        and #1                  // bit 0 of the flags is C
        ora #48                 // 0/1 -> "0"/"1"
        sta carryDigit

        pla                     // return address, low byte
        sta OUT
        pla                     // high byte
        sta OUT+1
        ldy #1
        lda (OUT), y            // the byte after the JSR: our row
        tax
        inc OUT                 // return address + 1 ...
        bne noWrap
        inc OUT+1
noWrap:
        lda OUT+1               // ... pushed back for RTS
        pha
        lda OUT
        pha

        lda rowLo, x            // print position: column 8 of that row
        clc
        adc #8
        sta OUT
        lda rowHi, x
        adc #0
        sta OUT+1

        lda result
        sta NUM
        lda result+1
        sta NUM+1
        jsr printDecimal16      // five digits at (OUT)
        ldy #10
        lda carryDigit
        sta (OUT), y            // the carry in column 18
        rts

carryDigit: .byte 0


//------------------------------------------------------------------------------
//  printDecimal16: NUM as five digits at (OUT). From Lesson 12.
//------------------------------------------------------------------------------

printDecimal16:
        ldx #0
digitLoop:
        ldy #0
subtract:
        lda NUM
        sec
        sbc powLo, x
        sta tmp
        lda NUM+1
        sbc powHi, x
        bcc digitDone
        sta NUM+1
        lda tmp
        sta NUM
        iny
        bne subtract
digitDone:
        tya
        ora #48
        pha
        txa
        tay
        pla
        sta (OUT), y
        inx
        cpx #5
        bne digitLoop
        rts

tmp:    .byte 0
powLo:  .byte <10000, <1000, <100, <10, <1
powHi:  .byte >10000, >1000, >100, >10, >1

//  [KICK ASSEMBLER] .fill with i, as in Lesson 9. PLAIN 6502 VERSION: the
//  25 values typed out (Lesson 9 lists them).
rowLo:  .fill 25, <(SCREEN + i*40)
rowHi:  .fill 25, >(SCREEN + i*40)

.encoding "screencode_upper"
headingText:
        .text "RESULT    C"         // C = the carry flag afterwards
sumText:
        .text "1000+2345  "
        .text "40000+30000"
        .text "5000-1234  "
        .text "1234-5000  "


//------------------------------------------------------------------------------
//  TRY THIS
//------------------------------------------------------------------------------
//  1. Remove the CLC before the first sum. Run it a few times: is the
//     answer always 3345?
//  2. Add a 24-bit sum: give each number a third byte and add it with a
//     third ADC. 40000 + 30000 now fits.
//  3. Add 1 to a 16-bit number with ADC instead of INC (Lesson 12 used
//     INC + BNE). Which is shorter?
//  4. The V flag is set when a signed result is wrong (e.g. 100 + 100 in
//     one byte: 200 is not a valid signed byte, -128..127). BVS branches on
//     it. Try "clc / lda #100 / adc #100" and look at the flags in the VICE
//     monitor.
//
//  NEXT LESSON: Lesson 14, "Multiplication and division".
//==============================================================================
