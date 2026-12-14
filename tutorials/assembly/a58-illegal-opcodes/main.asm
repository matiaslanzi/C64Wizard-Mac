//==============================================================================
//  ASSEMBLY TUTORIAL  .  Part 9: Demo effects  .  Lesson 58
//  Illegal opcodes
//==============================================================================
//
//  WHAT YOU WILL SEE
//    Five instructions that are in no Commodore manual, each run once with
//    its result printed next to the result of the "legal" instructions it
//    replaces. Then a loop timed both ways: the illegal one is faster.
//
//  WHAT YOU WILL LEARN
//    . where "illegal" (undocumented) opcodes come from
//    . the safe, useful ones: LAX, SAX, DCP, ISC, ALR
//    . which ones to avoid
//    . writing them as .byte when an assembler doesn't know them
//
//==============================================================================

//  [KICK ASSEMBLER] BasicUpstart2, .const, .encoding/.text. Kick Assembler
//  knows the illegal opcodes by name (lax, sax, dcp, isc, alr ...).
//  PLAIN 6502 VERSION: hand-written stub, NAME = value, text as PETSCII
//  bytes, and for an assembler without illegal opcodes, the bytes:
//      lax $fb   = .byte $a7, $fb      sax $fc   = .byte $87, $fc
//      dcp $fd   = .byte $c7, $fd      isc $fe   = .byte $e7, $fe
//      alr #$f0  = .byte $4b, $f0
BasicUpstart2(start)


//------------------------------------------------------------------------------
//  WHERE THEY COME FROM
//------------------------------------------------------------------------------
//  The 6502 decodes an opcode byte with a small grid of logic, not a
//  table. Of the 256 possible bytes, 151 are official instructions. The
//  other 105 still DO something: usually two official instructions mixed,
//  because two parts of the grid switch on together. For example $a7
//  switches on both "LDA zp" and "LDX zp": that's LAX.
//
//  The reliable ones behave the same on every C64, and demos and games
//  use them for speed. A few (XAA/ANE, SHA, SHX, SHY, TAS, LAS, and
//  LAX #imm) depend on the chip's temperature or the exact CPU: avoid
//  those. And the "KIL"/"JAM" opcodes ($02, $12 ...) stop the CPU dead.
//
//  The useful ones:
//    LAX  load A and X with the same value       (LDA + TAX in one)
//    SAX  store A AND X, flags unchanged         (no AND needed)
//    DCP  decrement memory, then compare with A  (DEC + CMP)
//    ISC  increment memory, then subtract it     (INC + SBC)
//    ALR  AND #value, then LSR A                 (AND + LSR)
//  (Also SLO, RLA, SRE, RRA, ANC, ARR, SBX: see any 6502 illegal opcode
//  table, like the one in "No More Secrets" by groepaz.)

.const CHROUT  = $ffd2
.const CIA2_TA = $dd04  // https://commodorenavigator.com/memory-map.html#/addr/DD04
.const CIA2_CRA = $dd0e
.const ZP1     = $fb
.const ZP2     = $fc
.const ZP3     = $fd
.const ZP4     = $fe


start:
        lda #<title
        ldy #>title
        jsr printText

//  1. LAX: A and X both get $5a.
        lda #$5a
        sta ZP1
        lda #0
        ldx #0
        lax ZP1                 // = LDA ZP1 + TAX
        jsr showAX              // prints A and X

//  2. SAX: memory = A AND X. ($3c AND $0f = $0c)
        lda #<l2
        ldy #>l2
        jsr printText
        lda #$3c
        ldx #$0f
        sax ZP2                 // = STA tmp / TXA / AND tmp / STA ZP2
        lda ZP2                 //   (and much shorter)
        jsr printHex

//  3. DCP: memory - 1, then CMP. $10 - 1 = $0f; A = $0f: equal.
        lda #<l3
        ldy #>l3
        jsr printText
        lda #$10
        sta ZP3
        lda #$0f
        dcp ZP3                 // = DEC ZP3 + CMP ZP3
        php                     // keep the flags of the compare
        lda ZP3
        jsr printHex
        plp
        bne notEqual            // Z set: A was equal to the new value
        lda #<equalText
        ldy #>equalText
        jsr printText
notEqual:

//  4. ISC: memory + 1, then SBC: $50 - ($41 + 1) = $0e.
        lda #<l4
        ldy #>l4
        jsr printText
        lda #$41
        sta ZP4
        lda #$50
        sec
        isc ZP4                 // = INC ZP4 + SBC ZP4
        jsr printHex            // $50 - $42 = $0e

//  5. ALR: AND then shift right. ($f5 AND $f0) / 2 = $78
        lda #<l5
        ldy #>l5
        jsr printText
        lda #$f5
        alr #$f0                // = AND #$f0 + LSR
        jsr printHex

//  6. A countdown from 255 to 100, timed with CIA 2 (Lesson 45).
        lda #<l6
        ldy #>l6
        jsr printText
        sei
        lda #255
        sta ZP1
        jsr timerStart          // (+2 cycles: the LDA #100 below
        nop                     //  has a twin here, for a fair race)
loop1:  dec ZP1                 // 5
        lda ZP1                 // 3
        cmp #100                // 2
        bne loop1               // 3 = 13 cycles a round
        jsr timerStop
        cli
        jsr printResult

        lda #<l7
        ldy #>l7
        jsr printText
        sei
        lda #255
        sta ZP1
        jsr timerStart          // (it changes A: set A after it)
        lda #100                // A holds the target ...
loop2:  dcp ZP1                 // 5   ... DCP: DEC ZP1 + CMP ZP1
        bne loop2               // 3 = 8 cycles a round
        jsr timerStop
        cli
        jsr printResult
        lda #13
        jmp CHROUT


//------------------------------------------------------------------------------
//  Helpers
//------------------------------------------------------------------------------
showAX: stx saveX
        jsr printHex
        lda #<andX
        ldy #>andX
        jsr printText
        lda saveX
        jmp printHex
saveX:  .byte 0

timerStart:
        lda #$ff
        sta CIA2_TA
        sta CIA2_TA + 1
        lda #%00011001
        sta CIA2_CRA
        rts
timerStop:
        lda #0
        sta CIA2_CRA
        lda #$ff
        sec
        sbc CIA2_TA
        sta result
        lda #$ff
        sbc CIA2_TA + 1
        sta result + 1
        rts
result: .word 0

printResult:                    // the cycle count as 4 hex digits
        lda result + 1
        jsr printHex
        lda result
        jsr printHex
        lda #<cyclesText
        ldy #>cyclesText
        jmp printText

printHex:                       // A as 2 hex digits (Lesson 12)
        pha
        lsr
        lsr
        lsr
        lsr
        tax
        lda hexDigits, x
        jsr CHROUT
        pla
        and #$0f
        tax
        lda hexDigits, x
        jmp CHROUT

printText:                      // 0-terminated text at A/Y
        sta text + 1
        sty text + 2
        ldx #0
text:   lda $ffff, x
        beq printed
        jsr CHROUT
        inx
        bne text
printed:
        rts

hexDigits: .text "0123456789ABCDEF"
title:  .byte 147
        .text "ILLEGAL OPCODES"
        .byte 13, 13
        .text "1 LAX       A=$"
        .byte 0
andX:   .text "  X=$"
        .byte 0
l2:     .byte 13
        .text "2 SAX       $3C AND $0F = $"
        .byte 0
l3:     .byte 13
        .text "3 DCP       $10-1 = $"
        .byte 0
equalText:
        .text "  EQUAL TO A"
        .byte 0
l4:     .byte 13
        .text "4 ISC       $50-($41+1) = $"
        .byte 0
l5:     .byte 13
        .text "5 ALR       ($F5 AND $F0)/2 = $"
        .byte 0
l6:     .byte 13, 13
        .text "155 ROUNDS DEC+LDA+CMP: $"
        .byte 0
l7:     .byte 13
        .text "155 ROUNDS DCP:         $"
        .byte 0
cyclesText:
        .text " CYCLES"
        .byte 0


//------------------------------------------------------------------------------
//  TRY THIS
//------------------------------------------------------------------------------
//  0. The counts include the timer calls and the cycles the VIC-II takes
//     on badlines (Lesson 24), so they're a bit higher than 155 x 13 and
//     155 x 8. The difference between them is what counts.
//  1. Look at the program in C64Wizard's disassembler or a monitor: how
//     does it show $a7?
//  2. Use LAX in Lesson 45's copy loop: "lax (SRC), y" loads A and X.
//  3. Write a 16-bit counter with ISC: "isc lo / bne / isc hi".
//
//  NEXT LESSON: Part 10 begins. Lesson 59, "Kick Assembler power tools".
//==============================================================================
