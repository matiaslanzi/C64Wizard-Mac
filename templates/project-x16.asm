// {{title}}
// Commander X16, built with Kick Assembler for the 65C02.
// Cmd+B builds, Cmd+R builds and runs it in x16emu.

        .cpu _65c02

.const VERA_BORDER = $9f2c     // DC_BORDER (with DCSEL 0): the border's palette index

        * = $0801 "Basic"
        BasicUpstart(start)    // BASIC line "10 SYS start"

        * = $0810 "Main"
start:
        lda #147               // clear the screen
        jsr $ffd2
        ldx #0
print:
        lda message,x          // print with the KERNAL's CHROUT
        beq loop
        jsr $ffd2
        inx
        bra print              // a 65C02 instruction
loop:
        inc VERA_BORDER        // next border color
        ldx #8
wait:   wai                    // wait for the next interrupt (60 per second)
        dex
        bne wait
        bra loop

        .encoding "petscii_mixed"
message:
        .byte 14               // lowercase characters, so the text shows as written
        .text "Hello World!"
        .byte 13, 0
