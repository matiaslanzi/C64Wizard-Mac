//==============================================================================
//  ASSEMBLY TUTORIAL  .  Part 2: Screen and keyboard  .  Lesson 12
//  Printing numbers in hex and decimal
//==============================================================================
//
//  WHAT YOU WILL SEE
//    A 16-bit counter that goes up 50 times a second, shown three ways: in
//    hexadecimal, in decimal, and in binary. It wraps from 65535 back to 0.
//
//  WHAT YOU WILL LEARN
//    . incrementing a 16-bit number
//    . printing a byte in hex (recap of Lesson 7)
//    . printing a 16-bit number in decimal, by subtracting powers of ten
//    . printing a byte in binary with ASL and the carry flag
//
//==============================================================================

//  [KICK ASSEMBLER] BasicUpstart2, .const, .encoding/.text (Lessons 3, 6).
//  PLAIN 6502 VERSION: hand-written stub, NAME = value, screen codes as
//  .byte numbers.
BasicUpstart2(start)

.const SCREEN = $0400   // https://commodorenavigator.com/memory-map.html#/zone/screen
.const RASTER = $d012   // https://commodorenavigator.com/memory-map.html#/addr/D012
.const CLEAR_SCREEN = $e544
.const OUT    = $fb     // where the print routines write ($fb/$fc)
.const NUM    = $fd     // the 16-bit number to print in decimal ($fd/$fe)

.const HEX_AT = SCREEN + 8*40 + 20
.const DEC_AT = SCREEN + 10*40 + 20
.const BIN_AT = SCREEN + 12*40 + 20


start:
        jsr CLEAR_SCREEN
        ldx #0
labels:                         // three 10-character labels
        lda labelText, x
        sta SCREEN + 8*40 + 6, x
        lda labelText + 10, x
        sta SCREEN + 10*40 + 6, x
        lda labelText + 20, x
        sta SCREEN + 12*40 + 6, x
        inx
        cpx #10
        bne labels

loop:
waitLeave:                      // once per frame (as in Lesson 11)
        lda RASTER
        cmp #250
        beq waitLeave
waitLine:
        lda RASTER
        cmp #250
        bne waitLine

//------------------------------------------------------------------------------
//  STEP 1: count up, 16 bits
//------------------------------------------------------------------------------
//  INC the low byte; when it wraps to 0 (Z set), INC the high byte too.

        inc counter
        bne noCarry
        inc counter+1
noCarry:

//------------------------------------------------------------------------------
//  STEP 2: hex. High byte first, it's the left half of the number.
//------------------------------------------------------------------------------

        lda #<HEX_AT
        sta OUT
        lda #>HEX_AT
        sta OUT+1
        lda counter+1
        ldy #0
        jsr printHex            // "12" ...
        lda counter
        ldy #2
        jsr printHex            // ... "34": $1234

//------------------------------------------------------------------------------
//  STEP 3: decimal
//------------------------------------------------------------------------------

        lda counter
        sta NUM
        lda counter+1
        sta NUM+1
        lda #<DEC_AT
        sta OUT
        lda #>DEC_AT
        sta OUT+1
        jsr printDecimal16

//------------------------------------------------------------------------------
//  STEP 4: binary, the high byte then the low byte
//------------------------------------------------------------------------------

        lda #<BIN_AT
        sta OUT
        lda #>BIN_AT
        sta OUT+1
        lda counter+1
        ldy #0
        jsr printBinary
        lda counter
        ldy #8
        jsr printBinary

        jmp loop

counter: .word 0                // .word: 2 bytes, low byte first


//------------------------------------------------------------------------------
//  printHex: A as two hex digits at (OUT) + Y.   uses A, X, Y
//------------------------------------------------------------------------------

printHex:
        pha
        lsr
        lsr
        lsr
        lsr
        tax
        lda hexDigits, x
        sta (OUT), y
        iny
        pla
        and #$0f
        tax
        lda hexDigits, x
        sta (OUT), y
        rts

hexDigits: .byte 48,49,50,51,52,53,54,55,56,57,1,2,3,4,5,6   // 0-9, A-F


//------------------------------------------------------------------------------
//  printDecimal16: NUM (0-65535) as five decimal digits at (OUT)
//------------------------------------------------------------------------------
//  How many 10000s fit in NUM? Subtract 10000 until it goes below zero,
//  counting. That count is the first digit. Then the same with 1000, 100,
//  10 and 1. At most 9 subtractions per digit, 45 in all: fast enough.
//
//  A 16-bit subtraction: SEC, then SBC the low bytes, then SBC the high
//  bytes. The carry carries the "borrow" from the low byte to the high
//  byte. If the carry is clear afterwards, the result went below zero.

printDecimal16:
        ldx #0                  // X: which power of ten (0 = 10000)
digitLoop:
        ldy #0                  // Y: the digit, counting subtractions
subtract:
        lda NUM
        sec
        sbc powLo, x
        sta tmpLo               // keep the result in tmp until we know
        lda NUM+1               // it didn't go below zero
        sbc powHi, x
        bcc digitDone           // borrow: too far, don't keep it
        sta NUM+1
        lda tmpLo
        sta NUM
        iny
        bne subtract
digitDone:
        tya                     // the digit
        ora #48                 // -> screen code "0"-"9"
        pha
        txa                     // the column is the same as X: digit 0 at
        tay                     // the left, digit 4 at the right
        pla
        sta (OUT), y
        inx
        cpx #5
        bne digitLoop
        rts

tmpLo:  .byte 0

//  The powers of ten, split into low and high bytes.
//  < and > (low and high byte) work in every assembler.
powLo:  .byte <10000, <1000, <100, <10, <1
powHi:  .byte >10000, >1000, >100, >10, >1


//------------------------------------------------------------------------------
//  printBinary: A as eight 0/1 digits at (OUT) + Y
//------------------------------------------------------------------------------
//  ASL shifts bit 7 out into the carry. Eight ASLs = eight bits, left to
//  right. Carry set -> "1", clear -> "0".

printBinary:
        ldx #8
bitLoop:
        asl
        pha
        lda #48                 // "0"
        adc #0                  // + carry: "0" or "1"
        sta (OUT), y
        pla
        iny
        dex
        bne bitLoop
        rts


.encoding "screencode_upper"
labelText:
        .text "HEX     $ "
        .text "DECIMAL   "
        .text "BINARY  % "


//------------------------------------------------------------------------------
//  TRY THIS
//------------------------------------------------------------------------------
//  1. Count down instead of up. (DEC the low byte; how do you know when to
//     DEC the high byte? Hint: test for 0 BEFORE the DEC.)
//  2. Leave out the leading zeros of the decimal number: print spaces until
//     the first digit that isn't 0.
//  3. The 6502 also has a decimal mode (SED): ADC then counts in BCD, where
//     each nibble is one decimal digit, and printHex prints it as decimal.
//     Make the counter a BCD counter: SED, CLC, LDA, ADC #1, STA ..., CLD.
//
//  This is the end of Part 2. NEXT: Part 3, "Maths and data", starting
//  with Lesson 13, "16-bit addition and subtraction".
//==============================================================================
