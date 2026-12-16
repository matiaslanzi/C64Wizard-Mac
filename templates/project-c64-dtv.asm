// {{title}}
// Built with Kick Assembler. Cmd+B builds, Cmd+R builds and runs in VICE.
// C64 DTV: runs in VICE's x64dtv. Kick Assembler knows the DTV's extra
// instructions (BRA, SAC, SIR) with .cpu dtv.

        .cpu dtv

BasicUpstart2(start)          // BASIC line "10 SYS start" so RUN starts the program

        * = $0810 "Main"
start:
        lda #$00
        sta $d020             // border black
        sta $d021             // background black
        lda #$17
        sta $d018             // lowercase characters, so the text shows as written
        ldx #$00
print:
        lda message,x
        beq loop
        sta $0400 + 40*12 + 10,x
        lda #$01
        sta $d800 + 40*12 + 10,x
        inx
        jmp print
loop:
        inc $d020             // flash the border
        jmp loop

        .encoding "screencode_mixed"
message:
        .text "Hello World!"
        .byte 0
