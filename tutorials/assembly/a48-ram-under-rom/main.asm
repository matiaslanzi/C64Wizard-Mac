//==============================================================================
//  ASSEMBLY TUTORIAL  .  Part 8: Memory techniques  .  Lesson 48
//  The RAM under the ROMs: patching BASIC
//==============================================================================
//
//  WHAT YOU WILL SEE
//    The program copies BASIC and the KERNAL into the RAM underneath them,
//    switches the ROMs off, and changes two messages in the copy. BASIC
//    goes on working, but now says WIZARD instead of READY, and a typing
//    mistake gives ?OOPSIE ERROR. RUN/STOP + RESTORE brings the real ROMs
//    back.
//
//  WHAT YOU WILL LEARN
//    . a "write under ROM" copy: read the ROM, write the same address
//    . running BASIC and the KERNAL from RAM
//    . finding things in ROM, and changing them
//    . how much RAM a C64 really has: 64 KB, all usable
//
//==============================================================================

//  [KICK ASSEMBLER] BasicUpstart2, .const, .encoding/.text.
//  PLAIN 6502 VERSION: hand-written stub, NAME = value, and the messages
//  as PETSCII .byte numbers (W = 87, I = 73 ...).
BasicUpstart2(start)


//------------------------------------------------------------------------------
//  WRITES GO UNDER THE ROM
//------------------------------------------------------------------------------
//  Lesson 22 showed the processor port $01: it decides whether the CPU
//  READS ROM or RAM at $a000-$bfff (BASIC) and $e000-$ffff (KERNAL).
//  WRITES always go to the RAM. So this loop, with the ROMs switched IN,
//        lda $a000, y      reads the ROM
//        sta $a000, y      writes the RAM underneath, same address
//  makes a perfect RAM copy. Then $01 = $35 switches both ROMs out: the
//  CPU now runs the copy, and the copy can be changed.
//    https://commodorenavigator.com/memory-map.html#/addr/01
//
//  Where things are in the ROM: a monitor or a ROM disassembly ("Mapping
//  the C64" lists every routine). C64Wizard's memory view finds text too.
//  Here:  $a378  "READY."  (6 bytes)
//         $a235  "SYNTAX"  (error names end with bit 7 set: $d8 = "X")

.const PORT  = $01
.const PTR   = $fb
.const READY = $a378
.const SYNTAX_ERR = $a235


start:
        sei                     // no IRQ while the ROMs switch
        lda #$37                // both ROMs in (the normal value)
        sta PORT

        lda #$a0                // copy $a000-$bfff ...
        ldx #$20                // ... 32 pages
        jsr copyUnder
        lda #$e0                // copy $e000-$ffff
        ldx #$20
        jsr copyUnder

        lda #$35                // BASIC and KERNAL out, I/O in: from now
        sta PORT                // on the CPU runs our RAM copy

        ldx #5                  // patch "READY." -> "WIZARD"
patch1: lda newReady, x
        sta READY, x
        dex
        bpl patch1
        ldx #5                  // patch "SYNTAX" -> "OOPSIE"
patch2: lda newSyntax, x
        sta SYNTAX_ERR, x
        dex
        bpl patch2

        cli
        ldx #0                  // explain what happened (through the
print:  lda info, x             // patched KERNAL's CHROUT: it works the
        beq done                // same, it's a perfect copy)
        jsr $ffd2
        inx
        bne print
done:   rts                     // back to (our copy of) BASIC


//------------------------------------------------------------------------------
//  copyUnder: copy X pages from page A to the RAM at the same place
//------------------------------------------------------------------------------
copyUnder:
        sta PTR + 1
        lda #0
        sta PTR
        ldy #0
cu:     lda (PTR), y            // reads ROM ...
        sta (PTR), y            // ... writes RAM
        iny
        bne cu
        inc PTR + 1
        dex
        bne cu
        rts


.encoding "petscii_upper"
newReady:
        .text "WIZARD"
newSyntax:
        .text "OOPSI"
        .byte 'E' | $80         // last letter with bit 7 set, like the ROM
info:   .byte 13
        .text "BASIC AND KERNAL NOW RUN FROM RAM."
        .byte 13
        .text "TYPE SOMETHING WRONG, LIKE: PRONT"
        .byte 13
        .text "RUN/STOP+RESTORE BRINGS THE ROMS BACK."
        .byte 13, 0


//------------------------------------------------------------------------------
//  WHY RUN/STOP + RESTORE UNDOES IT
//------------------------------------------------------------------------------
//  RESTORE starts the NMI (Lesson 23). With RUN/STOP held, the KERNAL
//  does a warm start, and part of that (IOINIT, at $fda3) sets $01 back
//  to $37: the real ROMs return, and the RAM copy is simply ignored.
//
//  GAMES AND DEMOS
//  Most never use BASIC or the KERNAL at all. They set $01 = $35 at the
//  start and use $a000-$bfff and $e000-$ffff as normal RAM: 16 KB more.
//  ($34 even gives the RAM under the I/O, $d000-$dfff: all 64 KB.)
//  That's what Lesson 22's own vectors at $fffa-$ffff are for.


//------------------------------------------------------------------------------
//  TRY THIS
//------------------------------------------------------------------------------
//  1. Change "ERROR" too: it's at $a36b, 5 letters.
//  2. Patch the KERNAL: the cursor blinks every 20 IRQs. The 20 is the
//     operand of "lda #$14" at $ea3c, so the byte at $ea3d. Make it 5.
//  3. Patch "LIST" into a different keyword. (The keyword table is at
//     $a09e. Careful: same number of letters!)
//
//  NEXT LESSON: Lesson 49, "Saving and loading files with the KERNAL".
//==============================================================================
