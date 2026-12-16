// {{title}}
// CBM 710 (128K, 80 columns), built with Kick Assembler.
// Cmd+B builds, Cmd+R builds and runs it in VICE (xcbm2).
//
// The 6509 sees one 64K bank at a time: $0000 holds the bank code runs in, $0001 the bank
// LDA (zp),Y and STA (zp),Y use. The program loads into bank 1 at $0003 and runs there, so it
// can be as large as the bank; the KERNAL, the screen and the I/O are in bank 15. The BASIC
// line copies only start..stubEnd to bank 15 (the same address) and starts it there; it
// switches to bank 1, where the same bytes are. KERNAL calls go through chrout below.
// Interrupts are allowed only while in bank 15, where their vectors are.

.const CHROUT = $ffd2
.const TEXT_BANK = 1

        * = $0003 "Basic"
        // 10 BANK1:FORI=0TO<stub size-1>:BANK1:A=PEEK(1024+I):BANK15:POKE1024+I,A:NEXT:SYS1024
        .word basicEnd
        .word 10
        .byte $dc              // BANK
        .text "1:"
        .byte $81              // FOR
        .text "I"
        .byte $b2              // =
        .text "0"
        .byte $a4              // TO
        .text toIntString(stubEnd - start - 1)
        .text ":"
        .byte $dc
        .text "1:A"
        .byte $b2, $c2         // = PEEK
        .text "(1024"
        .byte $aa              // +
        .text "I):"
        .byte $dc
        .text "15:"
        .byte $97              // POKE
        .text "1024"
        .byte $aa
        .text "I,A:"
        .byte $82              // NEXT
        .text ":"
        .byte $9e              // SYS
        .text toIntString(start)
        .byte 0
basicEnd:
        .word 0

        * = $0400 "Main"
// ---- start..stubEnd: here and, copied, in bank 15
start:  sei                    // (in bank 15) no interrupts while in bank 1
        lda #TEXT_BANK
        sta $00                // the next instruction comes from bank 1
        jmp main
chrout: stx xsave              // CHROUT in bank 15; keeps X and Y
        ldx #15
        stx $00
        cli
        jsr CHROUT
        sei
        ldx #TEXT_BANK
        stx $00
        ldx xsave
        rts
stubEnd:

// ---- the rest runs in bank 1 only
main:
        lda #147               // clear the screen
        jsr chrout
        ldx #0
print:
        lda message,x          // print with the KERNAL
        beq loop
        jsr chrout
        inx
        jmp print
loop:
        inc counter            // something to watch in the debugger
        ldy #0
wait:   ldx #0
wait2:  dex
        bne wait2
        dey
        bne wait
        jmp loop

counter: .byte 0
xsave:   .byte 0

        .encoding "petscii_mixed"
message:
        .byte 14               // lowercase characters, so the text shows as written
        .text "Hello World!"
        .byte 13, 0
end:
