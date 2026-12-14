//==============================================================================
//  ASSEMBLY TUTORIAL  .  Part 7: Sound  .  Lesson 41
//  Waveforms, envelopes and the filter
//==============================================================================
//
//  WHAT YOU WILL SEE AND HEAR
//    One long, buzzing note whose tone keeps changing: the filter sweeps
//    it from dull to bright and back, first as a low-pass filter, then
//    band-pass, then high-pass. The name of the filter type and a bar for
//    the cutoff are on screen. Then the same with a pulse wave whose width
//    changes all the time ("pulse width modulation"). RUN/STOP ends it.
//
//  WHAT YOU WILL LEARN
//    . the filter registers $d415-$d418
//    . routing a voice through the filter
//    . low-pass, band-pass and high-pass, and resonance
//    . pulse width modulation: the classic "fat" C64 sound
//
//==============================================================================

//  [KICK ASSEMBLER] BasicUpstart2, .const, .encoding/.text.
//  PLAIN 6502 VERSION: hand-written stub, NAME = value, screen codes as
//  .byte numbers.
BasicUpstart2(start)


//------------------------------------------------------------------------------
//  THE FILTER
//------------------------------------------------------------------------------
//  The SID has one analogue filter, shared by all voices:
//    $d415  cutoff frequency, low 3 bits
//    $d416  cutoff frequency, high 8 bits  (11 bits in all, 0-2047)
//    $d417  high 4 bits: resonance (0-15, a "whistle" at the cutoff)
//           low 4 bits: which voices go through the filter (bit 0 = voice
//           1, bit 1 = voice 2, bit 2 = voice 3, bit 3 = external input)
//    $d418  high 4 bits: filter type (bit 4 low-pass, bit 5 band-pass,
//           bit 6 high-pass, bit 7 switches voice 3 off), low 4: volume
//    https://commodorenavigator.com/memory-map.html#/addr/D415
//    https://commodorenavigator.com/memory-map.html#/addr/D418
//
//  Low-pass lets the low frequencies through: low cutoff = dull, muffled.
//  High-pass keeps the high ones: thin, buzzy. Band-pass keeps a band
//  around the cutoff: nasal, like "wah".
//
//  The filters of the old 6581 SID and the newer 8580 sound quite
//  different. Tunes are usually written for one of them.

.const SID        = $d400
.const PULSE_LO   = SID + 2
.const PULSE_HI   = SID + 3
.const CONTROL    = SID + 4
.const AD         = SID + 5
.const SR         = SID + 6
.const CUTOFF_LO  = SID + $15
.const CUTOFF_HI  = SID + $16
.const RES_ROUTE  = SID + $17
.const MODE_VOL   = SID + $18
.const RASTER     = $d012
.const SCREEN     = $0400
.const STOP_KEY   = $91


start:
        lda #147
        jsr $ffd2
        ldx #$18
        lda #0
clear:  sta SID, x
        dex
        bpl clear

        lda #<2230              // a low note: about 131 Hz, C3
        sta SID
        lda #>2230
        sta SID + 1
        lda #$00                // attack 0, decay 0, sustain 15:
        sta AD                  // the note stays at full volume
        lda #$f0
        sta SR
        lda #%11110001          // resonance 15, voice 1 through the filter
        sta RES_ROUTE
        lda #%00100001          // sawtooth + gate
        sta CONTROL

        lda #0                  // mode = 0, 1, 2: low, band, high
        sta mode
nextMode:
        ldy mode                // (kept in memory: sweep uses X and Y)
        lda modes, y
        sta MODE_VOL
        jsr showName
        jsr sweep               // one sweep up and down: about 5 seconds
        bcs quit                // carry set: RUN/STOP was pressed
        inc mode
        lda mode
        cmp #3
        bne nextMode

//  Pulse width modulation: no filter, a pulse wave whose width sweeps.
        lda #%00001111          // filter off, volume 15
        sta MODE_VOL
        lda #%00000000          // no voice through the filter
        sta RES_ROUTE
        lda #%01000001          // pulse + gate
        sta CONTROL
        ldy #3
        jsr showName
        jsr pwm
quit:
        lda #0
        sta CONTROL
        sta MODE_VOL
        rts


//------------------------------------------------------------------------------
//  sweep: cutoff high byte 0 -> 255 -> 0, 2 steps per frame
//------------------------------------------------------------------------------
sweep:
        lda #0
        sta cutoff
        lda #2
        sta step
sweepFrame:
        jsr waitFrame
        lda cutoff
        clc
        adc step
        sta cutoff
        cmp #254
        bcc noTurn
        lda #$fe                // -2: go down again
        sta step
noTurn: lda cutoff
        sta CUTOFF_HI
        jsr showBar
        lda STOP_KEY
        cmp #$7f
        beq stopped
        lda step
        bpl sweepFrame          // still going up
        lda cutoff
        bne sweepFrame          // going down, not at 0 yet
        clc
        rts
stopped:
        sec
        rts


//------------------------------------------------------------------------------
//  pwm: pulse width 16 -> 3216 -> 16 (of 0-4095), 4 seconds
//------------------------------------------------------------------------------
pwm:
        lda #1
        sta cutoff              // reuse "cutoff" as the width's high byte
        ldx #200
pwmFrame:
        jsr waitFrame
        txa
        pha
        cpx #100
        bcc down
        lda cutoff
        clc
        adc #2
        jmp setW
down:   lda cutoff
        sec
        sbc #2
setW:   sta cutoff
        sta PULSE_LO            // width = cutoff * 16: low byte ...
        lsr
        lsr
        lsr
        lsr
        sta PULSE_HI            // ... and high 4 bits
        lda cutoff
        jsr showBar
        pla
        tax
        dex
        bne pwmFrame
        rts


//------------------------------------------------------------------------------
//  Screen helpers
//------------------------------------------------------------------------------
waitFrame:
        lda RASTER
        cmp #255
        bne waitFrame
wf2:    lda RASTER
        cmp #255
        beq wf2
        rts

//  showName: write name Y (10 characters) on row 5
showName:
        tya
        pha
        asl                     // Y * 10 = Y*8 + Y*2
        sta nameOfs
        asl
        asl
        clc
        adc nameOfs
        tax
        ldy #0
name:   lda names, x
        sta SCREEN + 5*40 + 4, y
        lda #1
        sta $d800 + 5*40 + 4, y
        inx
        iny
        cpy #10
        bne name
        pla
        tay
        rts
nameOfs: .byte 0

//  showBar: a bar of A / 8 blocks on row 8 (0-31 blocks)
showBar:
        lsr
        lsr
        lsr
        tax
        ldy #0
bar:    lda #160                // a solid block, while X > 0
        cpx #0
        beq barEmpty
        sta SCREEN + 8*40 + 4, y
        dex
        jmp barNext
barEmpty:
        lda #32
        sta SCREEN + 8*40 + 4, y
barNext:
        lda #7
        sta $d800 + 8*40 + 4, y
        iny
        cpy #32
        bne bar
        rts

modes:  .byte %00011111, %00101111, %01001111   // LP, BP, HP + volume 15
cutoff: .byte 0
mode:   .byte 0
step:   .byte 2

.encoding "screencode_upper"
names:  .text "LOW-PASS  "
        .text "BAND-PASS "
        .text "HIGH-PASS "
        .text "PULSE PWM "


//------------------------------------------------------------------------------
//  TRY THIS
//------------------------------------------------------------------------------
//  1. Set resonance to 0 (the high 4 bits of $d417). The sweep loses its
//     whistle.
//  2. Combine modes: %01010000 is low-pass + high-pass = a "notch".
//  3. Run the pulse wave through the low-pass filter as well: the classic
//     C64 bass sound.
//
//  NEXT LESSON: Lesson 42, "Sound effects in an interrupt".
//==============================================================================
