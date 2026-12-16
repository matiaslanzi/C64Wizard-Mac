// {{title}}
// PET 2001 (40 columns, BASIC 1), built with Kick Assembler. BASIC starts at $0401.
// Cmd+B builds, Cmd+R builds and runs it in VICE (xpet).

.const CHROUT = $ffd2

.const SCREEN = $8000           // text screen, 40 x 25 (no colors)

        * = $0401 "Basic"
        BasicUpstart(start)    // BASIC line "10 SYS start" so RUN starts the program

        * = $0410 "Main"
start:
        lda #147               // clear the screen
        jsr CHROUT
        lda #14                // lowercase characters (the VIA's CA2), so the text shows as written
        sta $e84c
        ldx #0
print:
        lda message,x          // print with the KERNAL
        beq loop
        jsr CHROUT
        inx
        jmp print
loop:
        inc SCREEN + 39      // the top right character changes
        ldy #0
wait:   ldx #0
wait2:  dex
        bne wait2
        dey
        bne wait
        jmp loop

        .encoding "petscii_mixed"
message:
        .text "hELLO wORLD!"    // shows as Hello World!: the 2001's lowercase set swaps the cases
        .byte 13, 0
end:
