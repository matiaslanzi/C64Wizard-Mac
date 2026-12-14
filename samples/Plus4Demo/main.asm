// Plus4Demo: a Commodore Plus/4 program (it runs on the C16 too: Project Settings > Model),
// built with Kick Assembler.
//
// Cmd+R builds and runs it in VICE's xplus4; F5 debugs it there: the breakpoint on
// "inc counter" below stops when counter == 3.
//
// The TED has 121 colors: 16 colors in 8 luminances (color byte = luminance * 16 + color;
// black is the same in every luminance). This program fills eight rows with them, one row
// per luminance, then steps the border through all 128 color bytes.

.const CHROUT  = $ffd2
.const SCREEN  = $0c00              // the text screen, 40 x 25
.const COLORS  = $0800              // its color (attribute) bytes
.const BORDER  = $ff19              // TED: border color (bits 0-3 color, 4-6 luminance)

        * = $1001 "Basic"
        BasicUpstart(start)         // "10 SYS 4112": RUN starts the program at start

        * = $1010 "Main"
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
        ldy #31                     // columns 4-35: two per color
!col:   tya
        lsr                         // the color, 0-15
        sta color
        .for (var lum = 0; lum < 8; lum++) {
          lda color                 // row 4 + luminance: luminance * 16 + color
          ora #lum * 16
          sta COLORS + 40 * (4 + lum) + 4, y
          lda #160                  // a reversed space: a solid block in that color
          sta SCREEN + 40 * (4 + lum) + 4, y
        }
        dey
        bpl !col-

loop:
        inc counter                 // <- breakpoint here: stops when counter == 3
        lda counter
        and #$7f                    // the next of the 128 color bytes
        sta BORDER
        jsr wait
        jmp loop

// About a tenth of a second.
wait:   ldy #100
!y:     ldx #0
!x:     dex
        bne !x-
        dey
        bne !y-
        rts

counter: .byte 0                    // how many times the loop ran
color:   .byte 0

        .encoding "petscii_mixed"
message:
        .text "the ted's colors: a row per luminance"
        .byte 13, 0
