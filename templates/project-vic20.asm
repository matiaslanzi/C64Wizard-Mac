// {{title}}
// VIC-20 (Unexpanded (3.5K)), built with Kick Assembler.
// Cmd+B builds, Cmd+R builds and runs it in VICE (xvic).

.const SCREEN = $1e00          // text screen, 22 x 23
.const COLORS = $9600          // color RAM, colors 0-7
.const VIC_COLORS = $900f      // bits 4-7 background, bit 3 normal video, bits 0-2 border

        * = $1001 "Basic"
        BasicUpstart(start)    // BASIC line "10 SYS start" so RUN starts the program

        * = $1010 "Main"
start:
        lda #147               // clear the screen
        jsr $ffd2
        lda #$08               // black background and border
        sta VIC_COLORS
        lda $9005
        ora #$02               // lowercase characters, so the text shows as written
        sta $9005
        ldx #0
print:
        lda message,x
        beq loop
        sta SCREEN + 22*11 + 2,x
        lda #1                 // white
        sta COLORS + 22*11 + 2,x
        inx
        jmp print
loop:
        lda VIC_COLORS         // next border color
        clc
        adc #1
        and #$07
        ora #$08
        sta VIC_COLORS
        ldy #0
wait:   ldx #0
wait2:  dex
        bne wait2
        dey
        bne wait
        jmp loop

        .encoding "screencode_mixed"
message:
        .text "Hello World!"
        .byte 0
