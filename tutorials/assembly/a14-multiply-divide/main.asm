//==============================================================================
//  ASSEMBLY TUTORIAL  .  Part 3: Maths and data  .  Lesson 14
//  Multiplication and division
//==============================================================================
//
//  WHAT YOU WILL SEE
//    Multiplications and divisions worked out by our own routines and
//    printed in decimal: 13 x 17, 255 x 255, 200 x 3, then 1000 / 7 with its
//    remainder, and 65535 / 255.
//
//  WHAT YOU WILL LEARN
//    . the 6502 has no multiply or divide instruction
//    . multiplying by 2, 4, 8 ... with ASL, dividing with LSR
//    . "shift and add": multiplying any two bytes, like long multiplication
//      on paper, but in binary
//    . "shift and subtract": dividing a 16-bit number by a byte
//
//==============================================================================

//  [KICK ASSEMBLER] BasicUpstart2, .const, .fill, .encoding/.text.
//  PLAIN 6502 VERSION: hand-written stub, NAME = value, the row table typed
//  out (Lesson 9), and screen codes as .byte numbers.
BasicUpstart2(start)

.const SCREEN = $0400   // https://commodorenavigator.com/memory-map.html#/zone/screen
.const CLEAR_SCREEN = $e544
.const OUT    = $fb     // print position ($fb/$fc)
.const NUM    = $fd     // number to print ($fd/$fe)


//------------------------------------------------------------------------------
//  SHIFTING: x2 AND /2 FOR FREE
//------------------------------------------------------------------------------
//  ASL shifts every bit one place left: the value doubles. LSR shifts right:
//  the value halves (rounding down). For 16 bits, shift the low byte first,
//  then ROL / ROR the high byte: they take the bit that fell out (in the
//  carry) and put it in at the other end.
//
//      asl lo   rol hi     // 16-bit x 2
//      lsr hi   ror lo     // 16-bit / 2
//
//  x10 = x8 + x2: shift three times, keep the x2 halfway, add. Many C64
//  programs multiply by constants like this instead of a general routine.


start:
        jsr CLEAR_SCREEN
        ldx #0
labels:
        lda labelText, x
        sta SCREEN + 4*40 + 4, x
        lda labelText + 12, x
        sta SCREEN + 6*40 + 4, x
        lda labelText + 24, x
        sta SCREEN + 8*40 + 4, x
        lda labelText + 36, x
        sta SCREEN + 11*40 + 4, x
        lda labelText + 48, x
        sta SCREEN + 13*40 + 4, x
        inx
        cpx #12
        bne labels

//  13 x 17 = 221
        lda #13
        ldx #17
        jsr multiply8           // result in product (16 bits)
        ldx #4
        jsr showProduct

//  255 x 255 = 65025, the biggest 8-bit product
        lda #255
        ldx #255
        jsr multiply8
        ldx #6
        jsr showProduct

//  200 x 3 = 600
        lda #200
        ldx #3
        jsr multiply8
        ldx #8
        jsr showProduct

//  1000 / 7 = 142, remainder 6
        lda #<1000
        sta dividend
        lda #>1000
        sta dividend+1
        lda #7
        sta divisor
        jsr divide16by8         // quotient in dividend, remainder in remainder
        ldx #11
        jsr showQuotient

//  65535 / 255 = 257, remainder 0
        lda #<65535
        sta dividend
        lda #>65535
        sta dividend+1
        lda #255
        sta divisor
        jsr divide16by8
        ldx #13
        jsr showQuotient

wait:   jmp wait


//------------------------------------------------------------------------------
//  multiply8: product = A x X   (8 bit x 8 bit = 16 bit)
//------------------------------------------------------------------------------
//  Long multiplication in binary. Look at the bits of the multiplier one by
//  one, from the lowest. For every 1 bit, add the multiplicand, shifted to
//  that bit's position, to the product.
//
//    13 x 17:  17 = %00010001  ->  13 x 1  +  13 x 16  =  13 + 208 = 221
//
//  The usual trick: instead of shifting the multiplicand left, shift the
//  product RIGHT as we go. That keeps all the adds in the high byte.

multiply8:
        sta multiplicand
        stx multiplier
        lda #0                  // A = high byte of the product as we go
        ldx #8                  // 8 bits
mulLoop:
        lsr multiplier          // lowest bit of the multiplier -> carry
        bcc noAdd               // 0: nothing to add
        clc
        adc multiplicand        // 1: add the multiplicand to the high byte
noAdd:
        ror                     // shift the product right: A and ...
        ror product             // ... the low byte, through the carry
        dex
        bne mulLoop
        sta product+1           // A held the high byte
        rts

multiplicand: .byte 0
multiplier:   .byte 0
product:      .word 0


//------------------------------------------------------------------------------
//  divide16by8: dividend / divisor
//    out: dividend = quotient (16 bits), remainder = remainder (8 bits)
//------------------------------------------------------------------------------
//  Long division in binary. Shift the dividend's bits, from the top, into
//  the remainder one at a time. Whenever the remainder is at least the
//  divisor, subtract it and set a 1 bit in the quotient. The quotient bits
//  go into the dividend's low end as it shifts out, so no extra space.

divide16by8:
        lda #0
        sta remainder
        ldx #16                 // 16 bits
divLoop:
        asl dividend            // top bit of the dividend ...
        rol dividend+1
        rol remainder           // ... into the remainder
        lda remainder
        bcs doSubtract          // the remainder overflowed 8 bits: it's
                                // certainly bigger than the divisor
        cmp divisor
        bcc noSubtract          // remainder < divisor: quotient bit 0
doSubtract:
        sec
        sbc divisor
        sta remainder
        inc dividend            // quotient bit 1 (bit 0 was free after ASL)
noSubtract:
        dex
        bne divLoop
        rts

dividend:  .word 0
divisor:   .byte 0
remainder: .byte 0


//------------------------------------------------------------------------------
//  Printing
//------------------------------------------------------------------------------

showProduct:                    // product at column 18 of row X
        lda product
        sta NUM
        lda product+1
        sta NUM+1
        jmp showNum

showQuotient:                   // quotient at column 18, remainder at 26
        lda dividend
        sta NUM
        lda dividend+1
        sta NUM+1
        txa
        pha
        jsr showNum
        pla
        tax
        lda #0
        sta NUM+1
        lda remainder
        sta NUM
        lda rowLo, x
        clc
        adc #26
        sta OUT
        lda rowHi, x
        adc #0
        sta OUT+1
        jmp printDecimal16

showNum:
        lda rowLo, x
        clc
        adc #18
        sta OUT
        lda rowHi, x
        adc #0
        sta OUT+1
        jmp printDecimal16      // JMP instead of JSR + RTS: the RTS in
                                // printDecimal16 returns to our caller

//  printDecimal16 from Lesson 12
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
rowLo:  .fill 25, <(SCREEN + i*40)
rowHi:  .fill 25, >(SCREEN + i*40)

.encoding "screencode_upper"
labelText:
        .text "13 X 17   = "
        .text "255 X 255 = "
        .text "200 X 3   = "
        .text "1000 / 7  = "
        .text "65535/255 = "


//------------------------------------------------------------------------------
//  TRY THIS
//------------------------------------------------------------------------------
//  1. Multiply by 10 with shifts and one add (x8 + x2), no multiply8.
//  2. Divide 1000 by 0. What happens, and why? Add a check for it.
//  3. Square every number from 1 to 20 with multiply8 and print them.
//  4. Lesson 15 shows a much faster way: a table of squares, because
//     a x b = ((a+b)^2 - (a-b)^2) / 4.
//
//  NEXT LESSON: Lesson 15, "Lookup tables".
//==============================================================================
