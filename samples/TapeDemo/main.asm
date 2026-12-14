// TapeDemo: a loader that loads the next program from the same tape through the KERNAL.
//
// The project builds to a datasette tape (target "tap"): the program below is recorded first,
// as TAPEDEMO, and build/part2.prg (written by the .file line) after it, as PART2, both the
// way the KERNAL's SAVE records them. Cmd+R starts VICE with the tape; autostart LOADs and
// RUNs the loader, which LOADs PART2 from the tape (device 1) to $C000 and jumps there.
// It works with VICE's fast tape traps on (the default) and off (the C64 reads the pulses).

.encoding "petscii_upper"

.segmentdef Part2 [start=$c000]
.file [name="part2.prg", segments="Part2"]

.const CHROUT = $ffd2
.const SETLFS = $ffba
.const SETNAM = $ffbd
.const LOAD   = $ffd5
.label marker = $02              // PART2 sets this to $42 (the tests read it)

BasicUpstart2(start)

start:
        lda #0
        sta marker
        ldx #<loading
        ldy #>loading
        jsr print

        lda #1                   // logical file 1
        ldx #1                   // device 1: the datasette
        ldy #1                   // secondary address 1: load to the address in the file
        jsr SETLFS
        lda #part2NameEnd - part2Name
        ldx #<part2Name
        ldy #>part2Name
        jsr SETNAM               // the KERNAL skips files with other names on the way
        lda #0                   // 0 = LOAD (1 would VERIFY)
        jsr LOAD
        bcs failed               // carry set: A holds the KERNAL error number
        jmp part2Start

failed:
        sta $d020                // the border shows the error
        ldx #<loadError
        ldy #>loadError
        jmp print

// prints the zero-terminated text at X (low) / Y (high)
print:
        stx $fb
        sty $fc
        ldy #0
!:      lda ($fb),y
        beq !+
        jsr CHROUT
        iny
        bne !-
!:      rts

loading:    .byte $93            // clear the screen
            .text "LOADING PART2 FROM TAPE..."
            .byte 13, 0
loadError:  .text "LOAD ERROR - SEE THE BORDER COLOR"
            .byte 13, 0
part2Name:  .text "PART2"
part2NameEnd:

// ---------------------------------------------------------------- the second file

.segment Part2
part2Start:
        lda #7                   // yellow border, black background
        sta $d020
        lda #0
        sta $d021
        ldx #<loaded
        ldy #>loaded
        jsr print
        lda #$42
        sta marker
part2Done:
        rts                      // back to BASIC

loaded:     .byte 5              // white text
            .text "PART2 LOADED FROM TAPE AND RUNNING."
            .byte 13, 0
