// {{title}}
// Commodore 128 in 80 columns (VDC), built with Kick Assembler. BASIC 7.0 starts at $1C01.
// Cmd+B builds, Cmd+R builds and runs it in VICE (x128).

.const CHROUT = $ffd2

.const VDC_ADDR = $d600         // VDC: register number (write), status bit 7 (read)
.const VDC_DATA = $d601         // VDC: the register's value

        * = $1c01 "Basic"
        BasicUpstart(start)    // BASIC line "10 SYS start" so RUN starts the program

        * = $1c10 "Main"
start:
        lda #147               // clear the screen
        jsr CHROUT
        lda #14                // lowercase characters, so the text shows as written
        jsr CHROUT
        ldx #0
print:
        lda message,x          // print with the KERNAL
        beq loop
        jsr CHROUT
        inx
        jmp print
loop:
        ldx #18                // VDC update address = 79: the top right character
        lda #0
        jsr vdcWrite
        ldx #19
        lda #79
        jsr vdcWrite
        ldx #31                // write the next character there
        inc counter
        lda counter
        jsr vdcWrite
        ldy #0
wait:   ldx #0
wait2:  dex
        bne wait2
        dey
        bne wait
        jmp loop

vdcWrite:                      // VDC register X = A
        stx VDC_ADDR
vdcWait: bit VDC_ADDR           // wait until the VDC is ready
        bpl vdcWait
        sta VDC_DATA
        rts
counter: .byte 0

        .encoding "petscii_mixed"
message:
        .text "Hello World!"
        .byte 13, 0
end:
