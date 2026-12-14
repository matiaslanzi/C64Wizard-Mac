// C128Demo: a Commodore 128 program for the 80-column screen (the VDC), built with Kick
// Assembler.
//
// Cmd+R builds and runs it in VICE's x128 with -80col; F5 debugs it there: the breakpoint
// on "inc counter" below stops when counter == 3.
//
// It prints a message with the KERNAL, then draws a line of balls across row 10, each in
// the next of the VDC's 16 colors. The VDC has its own 16K of RAM: the CPU reaches it only
// through two registers, $d600 (which VDC register) and $d601 (its value). Register 18/19
// is the address to write next, register 31 writes a byte there (and moves on).

.label counter = $fb                // zero-page: the column the next ball goes to
.const CHROUT   = $ffd2
.const VDC_ADDR = $d600             // write: register number; read: bit 7 = ready
.const VDC_DATA = $d601             // the register's value
.const SCREEN   = $0000             // VDC RAM: the 80 x 25 screen
.const ATTRS    = $0800             // VDC RAM: one attribute (color) byte per character
.const ROW      = 10

        * = $1c01 "Basic"
        BasicUpstart(start)         // "10 SYS 7184": RUN starts the program at start

        * = $1c10 "Main"
start:
        lda #147                    // clear the screen
        jsr CHROUT
        ldx #0
!print: lda message,x               // print with the KERNAL (it knows the VDC)
        beq !done+
        jsr CHROUT
        inx
        jmp !print-
!done:  lda #0
        sta counter

loop:
        lda #>(SCREEN + 80*ROW)     // the ball: screen code $51 at row 10, column counter
        ldx #18
        jsr vdcWrite
        lda #<(SCREEN + 80*ROW)
        clc
        adc counter
        ldx #19
        jsr vdcWrite
        lda #$51
        ldx #31
        jsr vdcWrite
        lda #>(ATTRS + 80*ROW)      // its attribute: color = column (bits 0-3: R, G, B, I)
        ldx #18
        jsr vdcWrite
        lda #<(ATTRS + 80*ROW)
        clc
        adc counter
        ldx #19
        jsr vdcWrite
        lda counter
        and #$0f
        ora #$01                    // never black
        ldx #31
        jsr vdcWrite
        inc counter                 // <- breakpoint here: stops when counter == 3
        lda counter
        cmp #80
        bne !+
        lda #0
        sta counter
!:      jsr wait
        jmp loop

// VDC register X = A: wait until the VDC is ready, then write.
vdcWrite:
        stx VDC_ADDR
!:      bit VDC_ADDR
        bpl !-
        sta VDC_DATA
        rts

// About a twentieth of a second at 1 MHz.
wait:   ldy #40
!y:     ldx #0
!x:     dex
        bne !x-
        dey
        bne !y-
        rts

        .encoding "petscii_mixed"
message:
        .text "hello from the c128's 80-column screen"
        .byte 13, 0
