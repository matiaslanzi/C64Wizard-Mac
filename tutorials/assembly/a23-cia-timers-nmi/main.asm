//==============================================================================
//  ASSEMBLY TUTORIAL  .  Part 4: Interrupts and timing  .  Lesson 23
//  CIA timers and NMI
//==============================================================================
//
//  WHAT YOU WILL SEE
//    Two counters ticking at different speeds: one driven by a CIA 1 timer
//    through the IRQ (25 times a second), one by a CIA 2 timer through the
//    NMI (20 times a second). Press RESTORE (Page Up in VICE) and the border
//    changes color: RESTORE is an NMI too.
//
//  WHAT YOU WILL LEARN
//    . the CIA's two 16-bit timers, and how to program a rate
//    . CIA 1 interrupts go to the IRQ line, CIA 2 interrupts go to the NMI
//    . acknowledging a CIA interrupt by reading its ICR
//    . telling a timer NMI from a RESTORE NMI
//
//==============================================================================

//  [KICK ASSEMBLER] BasicUpstart2, .const, .encoding/.text, .fill.
//  PLAIN 6502 VERSION: hand-written stub, NAME = value, screen codes and
//  the row table as .byte numbers.
BasicUpstart2(start)


//------------------------------------------------------------------------------
//  THE CIA TIMERS
//------------------------------------------------------------------------------
//  Each CIA (6526) has two timers, A and B. A timer counts down from a
//  "latch" value once per CPU cycle. When it reaches 0 it can raise an
//  interrupt and reload itself from the latch: a perfectly regular tick.
//
//    rate = CPU clock / (latch + 1)
//    CPU clock: 985248 Hz on PAL, 1022727 Hz on NTSC
//    25 per second on PAL: latch = 985248 / 25 - 1 = 39409
//
//  CIA 1 ($dc00): its interrupts go to the IRQ (the one SEI can block).
//    https://commodorenavigator.com/memory-map.html#/zone/cia1
//  CIA 2 ($dd00): its interrupts go to the NMI: "non-maskable", SEI can't
//  stop it. The RESTORE key is wired to the NMI too.
//    https://commodorenavigator.com/memory-map.html#/zone/cia2
//
//  Registers (the same layout in both CIAs; CIA 2 is $dd04 ... $dd0e):
//    $dc04/$dc05  timer A latch (write), counter (read)
//                 https://commodorenavigator.com/memory-map.html#/addr/DC04
//    $dc0d        interrupt control: write %1xxxxxxx to switch ON the bits
//                 given, %0xxxxxxx to switch them OFF. Reading it tells
//                 which ones fired AND acknowledges them.
//                 https://commodorenavigator.com/memory-map.html#/addr/DC0D
//    $dc0e        timer A control: bit 0 start, bit 3 one-shot, bit 4 load
//                 https://commodorenavigator.com/memory-map.html#/addr/DC0E

.const CIA1_TA_LO = $dc04
.const CIA1_TA_HI = $dc05
.const CIA1_ICR   = $dc0d
.const CIA1_CRA   = $dc0e
.const CIA2_TA_LO = $dd04
.const CIA2_TA_HI = $dd05
.const CIA2_ICR   = $dd0d
.const CIA2_CRA   = $dd0e
.const SCREEN     = $0400
.const BORDER     = $d020
.const IRQ_VECTOR = $fffe
.const NMI_VECTOR = $fffa
.const OUT        = $fb

.const IRQ_LATCH  = 985248 / 25 - 1    // 39409: 25 ticks per second (PAL)
.const NMI_LATCH  = 985248 / 20 - 1    // 49261: 20 ticks per second


start:
        sei
        lda #%01111111
        sta CIA1_ICR            // all CIA interrupts off while we set up
        sta CIA2_ICR
        lda CIA1_ICR
        lda CIA2_ICR
        lda #0
        sta $d01a               // no VIC-II interrupts either
        lda #$35                // KERNAL out, our own vectors (Lesson 22)
        sta $01
        lda #<irq
        sta IRQ_VECTOR
        lda #>irq
        sta IRQ_VECTOR+1
        lda #<nmi
        sta NMI_VECTOR
        lda #>nmi
        sta NMI_VECTOR+1

        jsr drawLabels

//  CIA 1 timer A -> IRQ, 25 times a second
        lda #<IRQ_LATCH
        sta CIA1_TA_LO
        lda #>IRQ_LATCH
        sta CIA1_TA_HI
        lda #%00010001          // bit 4: load the latch now, bit 0: start.
        sta CIA1_CRA            // bit 3 = 0: continuous (reload and go on)
        lda #%10000001          // switch ON (bit 7) the timer A interrupt
        sta CIA1_ICR            // (bit 0)

//  CIA 2 timer A -> NMI, 20 times a second
        lda #<NMI_LATCH
        sta CIA2_TA_LO
        lda #>NMI_LATCH
        sta CIA2_TA_HI
        lda #%00010001
        sta CIA2_CRA
        lda #%10000001
        sta CIA2_ICR

        cli
wait:   jmp wait                // all the work happens in the interrupts


//------------------------------------------------------------------------------
//  IRQ: CIA 1 timer A
//------------------------------------------------------------------------------
irq:
        pha
        txa
        pha
        tya
        pha
        lda CIA1_ICR            // acknowledge (reading clears it)
        inc irqCount
        bne irqShow
        inc irqCount+1
irqShow:
        lda irqCount+1
        ldx #8
        ldy #20
        jsr printHex
        lda irqCount
        ldx #8                  // (printHex changed X: set the row again)
        ldy #22
        jsr printHex
        pla
        tay
        pla
        tax
        pla
        rti


//------------------------------------------------------------------------------
//  NMI: CIA 2 timer A, or RESTORE
//------------------------------------------------------------------------------
//  Reading CIA2's ICR acknowledges the timer and tells us whether it was
//  the timer: bit 0 set. If not, the NMI came from the RESTORE key.
//
//  An NMI can arrive in the middle of our IRQ handler (SEI doesn't stop
//  it), so it must save every register it uses, like the IRQ does.

nmi:
        pha
        txa
        pha
        tya
        pha
        lda CIA2_ICR            // acknowledge, and see who it was
        and #%00000001
        beq restoreKey
        inc nmiCount
        bne nmiShow
        inc nmiCount+1
nmiShow:
        lda nmiCount+1
        ldx #10
        ldy #20
        jsr printHex
        lda nmiCount
        ldx #10
        ldy #22
        jsr printHex
        jmp nmiDone
restoreKey:
        inc BORDER              // RESTORE pressed
nmiDone:
        pla
        tay
        pla
        tax
        pla
        rti

irqCount: .word 0
nmiCount: .word 0


//------------------------------------------------------------------------------
//  printHex: A as two hex digits at row X, column Y (changes A, X, Y)
//------------------------------------------------------------------------------
//  Both interrupts call this. If the NMI arrives while the IRQ is inside
//  printHex, OUT gets overwritten halfway: the IRQ's digits may land in the
//  wrong place for one tick. Real programs give each interrupt its own
//  zero-page bytes. TRY THIS 2 asks you to fix it.

printHex:
        pha
        tya
        clc
        adc rowLo, x
        sta OUT
        lda rowHi, x
        adc #0
        sta OUT+1
        pla
        pha
        lsr
        lsr
        lsr
        lsr
        tax
        lda hexDigits, x
        ldy #0
        sta (OUT), y
        pla
        and #$0f
        tax
        lda hexDigits, x
        iny
        sta (OUT), y
        rts

drawLabels:
        lda #32
        ldx #0
clear:
        sta SCREEN, x
        sta SCREEN + 250, x
        sta SCREEN + 500, x
        sta SCREEN + 750, x
        inx
        cpx #250
        bne clear
        ldx #0
labels:
        lda labelText, x
        sta SCREEN + 8*40 + 4, x
        lda labelText + 15, x
        sta SCREEN + 10*40 + 4, x
        lda labelText + 30, x
        sta SCREEN + 13*40 + 4, x
        inx
        cpx #15
        bne labels
        rts

hexDigits: .byte 48,49,50,51,52,53,54,55,56,57,1,2,3,4,5,6
rowLo:  .fill 25, <(SCREEN + i*40)
rowHi:  .fill 25, >(SCREEN + i*40)

.encoding "screencode_upper"
labelText:
        .text "IRQ 25/SEC   $"
        .text " "
        .text "NMI 20/SEC   $"
        .text " "
        .text "RESTORE=BORDER "


//------------------------------------------------------------------------------
//  TRY THIS
//------------------------------------------------------------------------------
//  1. Make the IRQ tick exactly once a second. The latch would be 985247:
//     too big for 16 bits. Use timer B counting timer A's underflows
//     ($dc0f, bits 5-6 = %10). Or count 25 IRQs in software.
//  2. Give the NMI its own pointer (say $f7/$f8) and its own printHex.
//  3. Use one-shot mode (bit 3 of $dc0e) to get a single interrupt
//     500 ms after a key press.
//
//  NEXT LESSON: Lesson 24, "Cycle counting and badlines".
//==============================================================================
