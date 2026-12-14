// CbmDemo: a CBM-II program (a CBM 610: 80 columns, 128K), built with Kick Assembler. It runs on
// the 620, 710 and 720 too (Project Settings > Model; the 510 keeps BASIC in bank 0, see below).
//
// Cmd+R builds and runs it in VICE's xcbm2; F5 debugs it there: the breakpoint on
// "inc counter" below stops when counter == 3.
//
// The CBM-II's 6509 sees one 64K bank at a time: $0000 holds the bank code runs in, $0001 the
// bank LDA (zp),Y and STA (zp),Y use. BASIC programs live in bank 1, but the KERNAL, the
// screen ($d000) and the I/O are in bank 15, the system bank.
//
// The program runs in bank 1, where it was loaded, so it can be as large as the bank. Only the
// few bytes from start to stubEnd are copied to bank 15 (to the same address, $0400) by the
// BASIC line, which starts them there:
//
//   10 BANK1:FORI=0TO<stub size-1>:BANK1:A=PEEK(1024+I):BANK15:POKE1024+I,A:NEXT:SYS1024
//
// They switch the 6509 to bank 1, where the same bytes are, and it carries on there. KERNAL
// calls go through "chrout" in those bytes: it switches to bank 15 for the call and back.
// Interrupts are allowed only while in bank 15, where their vectors are. The screen is written
// with STA (zp),Y, with $0001 set to bank 15.
// (BANK is BASIC 4.0's command for the bank PEEK, POKE and SYS use.)

.const CHROUT = $ffd2
.const SCREEN = $d000               // the 80 x 25 text screen (bank 15)
.const WIDTH  = 80
.const ROW    = 12
.const row    = $fe                 // a pointer in bank 1's zero page (BASIC's text is below)

        * = $0003 "Basic"           // a CBM-II BASIC program starts at $0003 in bank 1
        .word basicEnd              // the next line
        .word 10                    // line number
        .byte $dc                   // BANK
        .text "1:"
        .byte $81                   // FOR
        .text "I"
        .byte $b2                   // =
        .text "0"
        .byte $a4                   // TO
        .text toIntString(stubEnd - start - 1)
        .text ":"
        .byte $dc                   // BANK
        .text "1:A"
        .byte $b2, $c2              // = PEEK
        .text "(1024"
        .byte $aa                   // +
        .text "I):"
        .byte $dc                   // BANK
        .text "15:"
        .byte $97                   // POKE
        .text "1024"
        .byte $aa                   // +
        .text "I,A:"
        .byte $82                   // NEXT
        .text ":"
        .byte $9e                   // SYS
        .text toIntString(start)
        .byte 0
basicEnd:
        .word 0                     // no more lines

        * = $0400 "Main"
// ---- from here to stubEnd: in bank 1 and, copied, in bank 15 at the same addresses
start:  sei                         // (in bank 15) no interrupts while in bank 1
        lda #1
        sta $00                     // run in bank 1: the next instruction comes from there
        jmp main                    // (in bank 1 from here on)

// CHROUT from bank 1: A = the character; keeps X and Y.
chrout: stx xsave
        ldx #15
        stx $00                     // to bank 15 (these bytes are there too)
        cli
        jsr CHROUT
        sei
        ldx #1
        stx $00                     // back to bank 1
        ldx xsave
        rts
stubEnd:                            // the BASIC line copies up to here

// ---- the rest runs in bank 1 only, and can be as long as the bank allows
main:
        lda #15                     // STA (zp),Y writes to bank 15: the screen
        sta $01
        lda #<(SCREEN + WIDTH * ROW)
        sta row
        lda #>(SCREEN + WIDTH * ROW)
        sta row + 1
        lda #147                    // clear the screen
        jsr chrout
        ldx #0
!print: lda message,x               // print with the KERNAL
        beq !done+
        jsr chrout
        inx
        jmp !print-
!done:
loop:
        ldy pos                     // erase the ball
        lda #32
        sta (row),y
        inc counter                 // <- breakpoint here: stops when counter == 3
        inc pos                     // move it right, around the 80 columns
        lda pos
        cmp #WIDTH
        bne !+
        lda #0
        sta pos
!:      tay
        lda #$51                    // the ball
        sta (row),y
        jsr wait
        jmp loop

// About a twentieth of a second at 2 MHz.
wait:   ldy #80
!y:     ldx #0
!x:     dex
        bne !x-
        dey
        bne !y-
        rts

counter: .byte 0                    // how many times the ball moved
pos:     .byte 0                    // its column
xsave:   .byte 0

        .encoding "petscii_mixed"
message:
        .text "hello from the cbm-ii, running in bank 1"
        .byte 13, 0
end:
