// DtvDemo: a program for the C64 DTV (the C64 Direct-to-TV joystick), built with Kick
// Assembler with the DTV's CPU (.cpu dtv: the 6502 plus BRA, SAC and SIR).
//
// Cmd+R builds and runs it in VICE's x64dtv; F5 debugs it there: the breakpoint on
// "inc counter" below stops when counter == 3.
//
// The DTV is a C64 with extras behind $d03f: writing 1 there turns them on. One of them is
// the palette at $d200-$d20f: each of the 16 C64 colors can be any of 256 (bits 0-3
// luminance, bits 4-7 hue). This program cycles the background's palette entry through them.

.cpu dtv

.label counter = $fb                // zero-page: the background's DTV color

BasicUpstart2(start)                // "10 SYS 2064": RUN starts the program at start

        * = $0810 "Main"
start:
        jsr $e544                   // clear the screen
        lda #1                      // turn on the DTV's extended registers
        sta $d03f
        lda #0
        sta $d021                   // background: C64 color 0 ...
        ldx #0
!print: lda message,x
        beq !done+
        sta $0400 + 40*12 + 6, x
        lda #1                      // white
        sta $d800 + 40*12 + 6, x
        inx
        bra !print-                 // the DTV's branch always
!done:  lda #0
        sta counter

loop:
        inc counter                 // <- breakpoint here: stops when counter == 3
        lda counter
        sta $d200                   // ... whose palette entry steps through 256 colors
        ldy #20                     // a short wait
!y:     ldx #0
!x:     dex
        bne !x-
        dey
        bne !y-
        bra loop

        .encoding "screencode_mixed"
message:
        .text "hello from the c64 dtv's palette"
        .byte 0
