//==============================================================================
//  ASSEMBLY TUTORIAL  .  Part 4: Interrupts and timing  .  Lesson 22
//  Turning off the ROMs: banking with $01 and your own vectors
//==============================================================================
//
//  WHAT YOU WILL SEE
//    Four lines that read the same two addresses, $a000 and $e000, with the
//    ROMs switched in and switched out, and get different answers. A raster
//    split keeps running, now with no KERNAL at all behind it.
//
//  WHAT YOU WILL LEARN
//    . the processor port $01 and what its low 3 bits switch
//    . using the RAM under the BASIC and KERNAL ROMs
//    . the hardware vectors at $fffa-$ffff, and setting them yourself
//    . a "bare metal" interrupt handler: saving registers, RTI
//    . making RESTORE harmless with an empty NMI handler
//
//==============================================================================

//  [KICK ASSEMBLER] BasicUpstart2, .const, .encoding/.text (Lessons 3, 6).
//  PLAIN 6502 VERSION: hand-written stub, NAME = value, screen codes as
//  .byte numbers.
BasicUpstart2(start)


//------------------------------------------------------------------------------
//  $01, THE PROCESSOR PORT
//------------------------------------------------------------------------------
//  The 6510 has a little I/O port built in, at addresses $00 and $01. Its
//  lowest three bits decide what the CPU sees in three places:
//    https://commodorenavigator.com/memory-map.html#/addr/01
//
//    $01    $a000-$bfff   $d000-$dfff   $e000-$ffff
//    $37    BASIC ROM     I/O           KERNAL ROM    (the power-on value)
//    $36    RAM           I/O           KERNAL ROM
//    $35    RAM           I/O           RAM           (most demos and games)
//    $34    RAM           RAM           RAM           (no I/O: careful!)
//    $33    BASIC ROM     CHAR ROM      KERNAL ROM    (to read the font)
//
//  Writes ALWAYS go to RAM, even with a ROM switched in. Only reads change.
//  Try the bank menu in Commodore Navigator to see each layout:
//    https://commodorenavigator.com/memory-map.html#/?bank=5
//
//  With the KERNAL switched out, the CPU reads its interrupt vectors from
//  RAM at $fffa-$ffff. Nothing is there unless we put it there:
//    $fffa/$fffb  NMI   (the RESTORE key, CIA 2)
//    $fffc/$fffd  RESET (only read at power-on, from ROM)
//    $fffe/$ffff  IRQ   (VIC-II, CIA 1)
//    https://commodorenavigator.com/memory-map.html#/addr/FFFE

.const PORT        = $01
.const SCREEN      = $0400
.const VIC_CTRL1   = $d011
.const VIC_RASTER  = $d012
.const VIC_IRQ     = $d019
.const VIC_IRQMASK = $d01a
.const CIA1_ICR    = $dc0d
.const CIA2_ICR    = $dd0d  // https://commodorenavigator.com/memory-map.html#/addr/DD0D
.const BORDER      = $d020
.const BGCOL       = $d021
.const NMI_VECTOR  = $fffa
.const IRQ_VECTOR  = $fffe
.const OUT         = $fb


start:
        sei                     // nothing may interrupt while we switch
        lda #%01111111
        sta CIA1_ICR            // CIA 1 interrupts off
        sta CIA2_ICR            // CIA 2 (NMI) interrupts off
        lda CIA1_ICR            // clear anything pending
        lda CIA2_ICR

        lda #$35                // RAM / I/O / RAM: BASIC and KERNAL out
        sta PORT

//  Set the vectors in RAM. From now on there's no KERNAL to fall back on.
        lda #<irq
        sta IRQ_VECTOR
        lda #>irq
        sta IRQ_VECTOR+1
        lda #<nmi
        sta NMI_VECTOR
        lda #>nmi
        sta NMI_VECTOR+1

        lda #1
        sta VIC_IRQMASK         // a raster interrupt, as in Lesson 19
        lda #150
        sta VIC_RASTER
        lda VIC_CTRL1
        and #%01111111
        sta VIC_CTRL1
        cli

//------------------------------------------------------------------------------
//  The experiment: the same addresses, read with different $01 values
//------------------------------------------------------------------------------
//  Without the KERNAL, there's no clear screen routine: we clear it
//  ourselves (Lesson 9).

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

        lda #$42                // write $42 to $a000 and $e000. Writes go
        sta $a000               // to RAM whatever $01 says, so this is safe
        sta $e000               // even with the ROMs in.

        ldx #0                  // the labels
labels:
        lda labelText, x
        sta SCREEN + 5*40 + 4, x
        lda labelText + 16, x
        sta SCREEN + 7*40 + 4, x
        lda labelText + 32, x
        sta SCREEN + 9*40 + 4, x
        lda labelText + 48, x
        sta SCREEN + 11*40 + 4, x
        inx
        cpx #16
        bne labels

        sei                     // no IRQ while the ROMs are in: with the
        lda #$37                // KERNAL visible, the CPU would take the
        sta PORT                // KERNAL's IRQ vector, not ours
        lda $a000               // ROMs IN: we read the ROM
        sta valueA
        lda $e000
        sta valueE
        lda #$35                // ROMs OUT again
        sta PORT
        cli
        lda valueA
        ldx #5
        jsr show
        lda valueE
        ldx #7
        jsr show

        lda $a000               // ROMs OUT: we read the RAM: $42
        ldx #9
        jsr show
        lda $e000
        ldx #11
        jsr show

wait:   jmp wait                // nowhere to return to: BASIC is gone


//------------------------------------------------------------------------------
//  show: print A in hex at column 22 of row X
//------------------------------------------------------------------------------
show:
        pha
        lda rowLo, x
        clc
        adc #22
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


//------------------------------------------------------------------------------
//  The IRQ handler, bare metal
//------------------------------------------------------------------------------
//  The CPU only saves the flags and the return address. Saving A, X and Y
//  is our job now (the KERNAL did it for us in Lessons 18-21), and we end
//  with RTI ("return from interrupt"), which restores the flags and jumps
//  back. A split at line 150 changes the background; the next IRQ, at line
//  0, changes it back.

irq:
        pha                     // save A
        txa
        pha                     // save X (we only use A and X)

        lda #1
        sta VIC_IRQ             // acknowledge
        ldx toggle
        lda splitColor, x
        sta BGCOL
        lda splitLine, x
        sta VIC_RASTER
        txa
        eor #1                  // 0 -> 1 -> 0 ...
        sta toggle

        pla                     // restore X ...
        tax
        pla                     // ... and A, in reverse order
        rti

toggle:      .byte 0
splitColor: .byte 11, 0        // dark gray below line 150, black above
splitLine:   .byte 0, 150       // the line of the NEXT interrupt


//------------------------------------------------------------------------------
//  The NMI handler: do nothing
//------------------------------------------------------------------------------
//  RESTORE causes an NMI, which can't be switched off with SEI. With the
//  KERNAL gone, an NMI with no handler would jump into random RAM. This
//  one returns at once: RESTORE now does nothing.

nmi:
        rti


//------------------------------------------------------------------------------
//  Data
//------------------------------------------------------------------------------
hexDigits: .byte 48,49,50,51,52,53,54,55,56,57,1,2,3,4,5,6
//  [KICK ASSEMBLER] .fill with i, as in Lesson 9 (PLAIN 6502: typed out).
rowLo:  .fill 25, <(SCREEN + i*40)
rowHi:  .fill 25, >(SCREEN + i*40)
valueA: .byte 0
valueE: .byte 0

.encoding "screencode_upper"
labelText:
        .text "$37: $A000 ROM ="
        .text "$37: $E000 ROM ="
        .text "$35: $A000 RAM ="
        .text "$35: $E000 RAM ="


//------------------------------------------------------------------------------
//  TRY THIS
//------------------------------------------------------------------------------
//  1. With $01 = $35 you have 60 KB of RAM: $0800-$ffff minus I/O. Fill
//     $e000-$efff with a pattern and check it with the debugger's memory
//     view in C64Wizard.
//  2. Set $01 = $33 for a moment and copy 2 KB of the character ROM from
//     $d000 to $3000. (SEI first: with I/O switched out, the VIC-II and
//     CIA can't be reached either!) Lesson 27 uses this.
//  3. Replace the NMI's RTI with "inc BORDER / rti" and press RESTORE.
//
//  NEXT LESSON: Lesson 23, "CIA timers and NMI".
//==============================================================================
