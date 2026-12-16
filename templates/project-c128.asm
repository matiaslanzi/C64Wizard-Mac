// {{title}}
// Commodore 128 in 40 columns (VIC-II), built with Kick Assembler. BASIC 7.0 starts at $1C01.
// Cmd+B builds, Cmd+R builds and runs it in VICE (x128).

.const CHROUT = $ffd2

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
        inc $d020              // next border color (the VIC-II's; the 40-column screen)
        ldy #0
wait:   ldx #0
wait2:  dex
        bne wait2
        dey
        bne wait
        jmp loop

        .encoding "petscii_mixed"
message:
        .text "Hello World!"
        .byte 13, 0
end:
