// HelloTest: a small Kick Assembler program for C64Wizard.
// Cmd+B builds, Cmd+R builds and runs it in VICE.
// Shows a message, color-cycles it and runs a raster bar.

BasicUpstart2(start)               // adds "10 SYS 2064" so the program starts with RUN

.const SCREEN = $0400
.const COLORS = $d800
.const ROW    = 12
.const MESSAGE = "HELLO FROM KICK ASSEMBLER"
.const MESSAGE_LENGTH = MESSAGE.size()
.const column = (40 - MESSAGE_LENGTH) / 2

.macro SetBorderAndBackground(border, background) {
        lda #border
        sta $d020
        lda #background
        sta $d021
}

        * = $0810 "Main"
start:
        sei
        :SetBorderAndBackground(0, 0)
        jsr clearScreen

        ldx #0
!print:
        lda message,x
        beq !done+
        sta SCREEN + ROW*40 + column,x
        inx
        jmp !print-
!done:

mainLoop:
        lda #$80                   // wait for raster line $80
!wait:  cmp $d012
        bne !wait-
        inc $d020                  // a one-line raster bar
        ldy #8
!delay: dey
        bne !delay-
        dec $d020

        inc frame
        lda frame
        and #%00000111
        bne mainLoop
        inc colorIndex             // every 8 frames: next color
        ldx colorIndex
        lda palette,x
        bne !color+
        sta colorIndex
        lda palette
!color:
        ldx #MESSAGE_LENGTH - 1
!fill:  sta COLORS + ROW*40 + column,x
        dex
        bpl !fill-
        jmp mainLoop

clearScreen:
        lda #' '
        ldx #0
!loop:  sta SCREEN,x
        sta SCREEN + $100,x
        sta SCREEN + $200,x
        sta SCREEN + $2e8,x
        dex
        bne !loop-
        rts

frame:      .byte 0
colorIndex: .byte 0
palette:    .byte 1, 15, 12, 11, 12, 15, 0   // white to grey and back, 0 ends the list

        .encoding "screencode_upper"
message:
        .text MESSAGE
        .byte 0
