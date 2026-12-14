// ScpuDemo: a program for a C64 with a SuperCPU (a 20 MHz 65816 accelerator), built with Kick
// Assembler.
//
// Cmd+R builds and runs it in VICE's xscpu64; F5 debugs it there: the breakpoint on
// "inc counter" below stops when counter == 3.
//
// Kick Assembler has no 65816 instructions, so this is 6502 code: the 65816 runs it as it is,
// up to 20 times faster. Writing to $d07b turns the turbo on, to $d07a back to 1 MHz. The
// program counts how many times a short loop runs while the raster beam draws 100 lines, in
// turbo and at 1 MHz in turn, and shows the count in hex.

.label counter = $fb                // zero-page: how many measurements
.label count   = $fc                // and $fd: loops in 100 raster lines
.const LINE    = $0400 + 40*12      // row 12 of the screen

BasicUpstart2(start)                // "10 SYS 2064": RUN starts the program at start

        * = $0810 "Main"
start:
        jsr $e544                   // clear the screen
        ldx #0
!print: lda message,x
        beq !done+
        sta $0400 + 40*10, x
        inx
        jmp !print-
!done:  lda #0
        sta counter

loop:
        inc counter                 // <- breakpoint here: stops when counter == 3
        lda counter                 // turbo for 4 measurements, 1 MHz for 4
        and #$04
        beq !turbo+
        sta $d07a                   // 1 MHz
        lda #'1'
        jmp !show+
!turbo: sta $d07b                   // turbo
        lda #'t'
!show:  sta LINE + 20
        lda #0
        sta count
        sta count + 1
        lda #50                     // from raster line 50 ...
!:      cmp $d012
        bne !-
!count: inc count
        bne !+
        inc count + 1
!:      lda $d012                   // ... to line 150
        cmp #150
        bne !count-
        ldx #22                     // the count, in hex
        lda count + 1
        jsr hex
        lda count
        jsr hex
        ldy #8                      // wait a few frames
!:      lda $d012
        bne !-
!:      lda $d012
        beq !-
        dey
        bne !--
        jmp loop

// A as two hex digits at LINE + X.
hex:    pha
        lsr
        lsr
        lsr
        lsr
        jsr digit
        pla
        and #$0f
digit:  cmp #10
        bcc !num+
        sbc #9                      // 10-15: the screen codes of A-F
        bne !put+
!num:   ora #$30
!put:   sta LINE, x
        inx
        rts

        .encoding "screencode_mixed"
message:
        .text "loops in 100 raster lines (t turbo, 1 1mhz)"
        .byte 0
