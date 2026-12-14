// Vic20Demo: a VIC-20 program (unexpanded, 3.5K) built with Kick Assembler.
//
// Cmd+R builds and runs it in VICE's xvic; F5 debugs it there, like a C64 program: the
// breakpoint on "inc counter" below stops when counter == 3.
//
// It copies the ROM characters to RAM at $1c00, redefines character 0 (@) as a smiley,
// prints a message and moves the smiley along row 12 while the border changes color.
// The VIC-20 screen is 22 x 23; color RAM holds colors 0-7 (8-15 make multicolor chars).

.label counter = $fb                // zero-page: how far the smiley has moved
.const SCREEN  = $1e00              // text screen of an unexpanded VIC-20
.const COLORS  = $9600              // its color RAM
.const CHARS   = $1c00              // RAM characters (VIC sees them at $1c00 too)
.const VIC     = $9000              // the VIC chip
.const ROW     = 12

        * = $1001 "Basic"
        BasicUpstart(start)         // "10 SYS 4112": RUN starts the program at start

        * = $1010 "Main"
start:
        lda #147                    // clear the screen
        jsr $ffd2
        lda #$08                    // black background and border, normal video
        sta VIC + 15
        ldx #0
!copy:  lda $8000,x                 // the first 64 ROM characters (@, A-Z, digits ...)
        sta CHARS,x
        lda $8100,x
        sta CHARS + $100,x
        inx
        bne !copy-
        ldx #7
!def:   lda smiley,x                // character 0 becomes a smiley
        sta CHARS,x
        dex
        bpl !def-
        lda VIC + 5                 // characters from $1c00 (low nibble 15)
        ora #$0f
        sta VIC + 5
        ldx #0
!print: lda message,x
        beq !done+
        sta SCREEN + 22*2 + 1,x
        lda #7                      // yellow
        sta COLORS + 22*2 + 1,x
        inx
        jmp !print-
!done:  lda #0
        sta counter

loop:
        ldx counter
        lda #32                     // erase the smiley
        sta SCREEN + 22*ROW,x
        inc counter                 // <- breakpoint here: stops when counter == 3
        lda counter
        cmp #22
        bne !+
        lda #0
        sta counter
!:      ldx counter
        lda #0                      // character 0: the smiley
        sta SCREEN + 22*ROW,x
        lda #5                      // green
        sta COLORS + 22*ROW,x
        txa                         // border color from the position (0-7)
        and #$07
        ora #$08
        sta VIC + 15
        jsr wait
        jmp loop

// About a tenth of a second at 1 MHz.
wait:   ldy #80
!y:     ldx #0
!x:     dex
        bne !x-
        dey
        bne !y-
        rts

smiley:
        .byte %00111100
        .byte %01000010
        .byte %10100101
        .byte %10000001
        .byte %10100101
        .byte %10011001
        .byte %01000010
        .byte %00111100

        .encoding "screencode_mixed"
message:
        .text "hello vic-20"
        .byte 0
