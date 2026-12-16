// {{title}}
// MEGA65, built with Kick Assembler. Cmd+B builds, Cmd+R builds and runs it in Xemu.
// Kick Assembler has no 45GS02 CPU: only the 6502 instructions assemble.
// The program starts in C65 mode (BASIC 65), where RUN calls SYS start.

        * = $2001 "Basic"
        BasicUpstart(start)    // BASIC line "10 SYS start"

        * = $2010 "Main"
start:
        lda #147               // clear the screen
        jsr $ffd2
        ldx #0
print:
        lda message,x          // print with the KERNAL's CHROUT
        beq loop
        jsr $ffd2
        inx
        jmp print
loop:
        inc $d020              // flash the border
        ldy #0
wait:   ldx #0
wait2:  dex
        bne wait2
        dey
        bne wait
        jmp loop

        .encoding "petscii_mixed"
message:
        .byte 14               // lowercase characters, so the text shows as written
        .text "Hello World!"
        .byte 13, 0
