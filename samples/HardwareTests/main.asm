// HardwareTests: a program made to be tested on a real C64 (the Ultimate) or in VICE by
// HardwareTests.hwtest.json (View > Hardware Tests, or c64w-build --hwtest).
//
// It clears the screen, says it is ready and sets `marker` to $42. Then it waits:
// - a key A (typed by a test into the keyboard buffer) counts in `keys` and prints KEY A;
// - `command` set to 1 (written by a test) makes it compute 6 * 7 into `result`, then clear
//   `command` again.

.encoding "petscii_upper"

.const CHROUT = $ffd2
.const GETIN  = $ffe4

BasicUpstart2(start)

start:
        lda #6                  // blue border, black background
        sta $d020
        lda #0
        sta $d021
        sta keys
        sta command
        sta result
        lda #$93                // clear the screen
        jsr CHROUT
        ldx #<ready
        ldy #>ready
        jsr print
        lda #$42
        sta marker

loop:
        lda command
        beq !key+
        lda #0                  // result = 6 * 7, added up
        ldx #7
        clc
!:      adc #6
        dex
        bne !-
        sta result
        lda #0
        sta command
!key:
        jsr GETIN
        beq loop
        cmp #'A'
        bne loop
        inc keys
        ldx #<keyA
        ldy #>keyA
        jsr print
        jmp loop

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

ready:  .text "HARDWARE TESTS READY"
        .byte 13, 0
keyA:   .text "KEY A"
        .byte 13, 0

marker:  .byte 0
keys:    .byte 0
command: .byte 0
result:  .byte 0
