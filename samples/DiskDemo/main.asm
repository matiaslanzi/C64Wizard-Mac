// DiskDemo: a loader that loads a second program from the same disk through the KERNAL.
//
// The project builds to a disk (target "d64"): the program below becomes the first file,
// DISKDEMO, and build/part2.prg (written by the .file line) the second, PART2. Cmd+R starts
// VICE with the disk; LOAD"*",8,1 and RUN start the loader, which LOADs PART2 to $C000 and
// jumps there. It works with true drive emulation on and off.

.encoding "petscii_upper"

.segmentdef Part2 [start=$c000]
.file [name="part2.prg", segments="Part2"]

.const CHROUT = $ffd2
.const SETLFS = $ffba
.const SETNAM = $ffbd
.const LOAD   = $ffd5
.label lastDevice = $ba          // the drive the loader itself came from
.label marker = $02              // PART2 sets this to $42 (the tests read it)

BasicUpstart2(start)

start:
        lda #0
        sta marker
        ldx #<loading
        ldy #>loading
        jsr print

        lda #1                   // logical file 1
        ldx lastDevice
        bne !+
        ldx #8                   // started some other way: drive 8
!:      ldy #1                   // secondary address 1: load to the address in the file
        jsr SETLFS
        lda #part2NameEnd - part2Name
        ldx #<part2Name
        ldy #>part2Name
        jsr SETNAM
        lda #0                   // 0 = LOAD (1 would VERIFY)
        jsr LOAD
        bcs failed               // carry set: A holds the KERNAL error number
        jmp part2Start

failed:
        sta $d020                // the border shows the error (4 = file not found)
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
            .text "LOADING PART2 FROM DISK..."
            .byte 13, 0
loadError:  .text "LOAD ERROR - SEE THE BORDER COLOR"
            .byte 13, 0
part2Name:  .text "PART2"
part2NameEnd:

// ---------------------------------------------------------------- the second file

.segment Part2
part2Start:
        lda #5                   // green border, black background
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
            .text "PART2 LOADED FROM DISK AND RUNNING."
            .byte 13, 0
