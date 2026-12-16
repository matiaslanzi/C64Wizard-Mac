// {{title}}
// Plus/4 (TED), built with Kick Assembler. BASIC 3.5 starts at $1001.
// Cmd+B builds, Cmd+R builds and runs it in VICE (xplus4).

.const CHROUT = $ffd2

.const BORDER = $ff19           // TED: border color (bits 0-3 color, 4-6 luminance)

        * = $1001 "Basic"
        BasicUpstart(start)    // BASIC line "10 SYS start" so RUN starts the program

        * = $1010 "Main"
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
        inc BORDER             // next border color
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
