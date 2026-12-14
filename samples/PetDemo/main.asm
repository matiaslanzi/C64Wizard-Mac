// PetDemo: a PET program (a 4032: 40 columns, BASIC 4), built with Kick Assembler. It runs on
// the 8032, 3032 and 2001 too (Project Settings > Model).
//
// Cmd+R builds and runs it in VICE's xpet; F5 debugs it there: the breakpoint on
// "inc counter" below stops when counter == 3.
//
// The PET has no colors and no sprites: everything is characters on the screen at $8000.
// This program draws a frame with the PETSCII line characters and bounces a ball inside it.

.const CHROUT = $ffd2
.const SCREEN = $8000               // the text screen, 40 x 25 (one byte per character)
.const WIDTH  = 40
.const ROW    = 12

        * = $0401 "Basic"
        BasicUpstart(start)         // "10 SYS 1040": RUN starts the program at start

        * = $0410 "Main"
start:
        lda #147                    // clear the screen
        jsr CHROUT
        ldx #0
!print: lda message,x               // print with the KERNAL
        beq !done+
        jsr CHROUT
        inx
        jmp !print-
!done:
        ldx #WIDTH - 3              // the frame: rows 2 and 22, columns 1-38
!h:     lda #$40                    // horizontal line
        sta SCREEN + WIDTH * 2 + 1, x
        sta SCREEN + WIDTH * 22 + 1, x
        dex
        bpl !h-
        lda #$5d                    // vertical lines, rows 3-21
        .for (var row = 3; row < 22; row++) {
          sta SCREEN + WIDTH * row
          sta SCREEN + WIDTH * row + WIDTH - 1
        }
        lda #$70                    // the corners
        sta SCREEN + WIDTH * 2
        lda #$6e
        sta SCREEN + WIDTH * 2 + WIDTH - 1
        lda #$6d
        sta SCREEN + WIDTH * 22
        lda #$7d
        sta SCREEN + WIDTH * 22 + WIDTH - 1

loop:
        ldx pos                     // erase the ball
        lda #32
        sta SCREEN + WIDTH * ROW + 1, x
        inc counter                 // <- breakpoint here: stops when counter == 3
        lda pos                     // move it: right, then left at the frame
        clc
        adc dir
        sta pos
        beq !turn+
        cmp #WIDTH - 3
        bne !draw+
!turn:  lda #0                      // dir = -dir
        sec
        sbc dir
        sta dir
!draw:  ldx pos
        lda #$51                    // the ball
        sta SCREEN + WIDTH * ROW + 1, x
        jsr wait
        jmp loop

// About a twentieth of a second at 1 MHz.
wait:   ldy #40
!y:     ldx #0
!x:     dex
        bne !x-
        dey
        bne !y-
        rts

counter: .byte 0                    // how many times the ball moved
pos:     .byte 0                    // its column inside the frame, 0-37
dir:     .byte 1                    // +1 or -1

        .encoding "petscii_mixed"
message:
        .text "hello from the pet"
        .byte 13, 0
