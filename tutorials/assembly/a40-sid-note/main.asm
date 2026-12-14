//==============================================================================
//  ASSEMBLY TUTORIAL  .  Part 7: Sound  .  Lesson 40
//  Playing a note on the SID
//==============================================================================
//
//  WHAT YOU WILL SEE AND HEAR
//    The border flashes with each note while the C64 plays a rising
//    arpeggio, C E G C, four times, then a long final note that fades.
//
//  WHAT YOU WILL LEARN
//    . the SID's registers: three voices of 7 registers, plus filter/volume
//    . frequency numbers, and how to work them out
//    . the gate bit: starting and releasing a note
//    . timing notes by counting frames ($d012), not with delay loops
//
//==============================================================================

//  [KICK ASSEMBLER] BasicUpstart2, .const, and the frequency formula as an
//  expression. PLAIN 6502 VERSION: hand-written stub, NAME = value, and the
//  frequency numbers worked out on a calculator.
BasicUpstart2(start)


//------------------------------------------------------------------------------
//  THE SID (6581 / 8580)
//------------------------------------------------------------------------------
//  Voice 1 at $d400, voice 2 at $d407, voice 3 at $d40e. For voice 1:
//    $d400/$d401  frequency, low/high
//    $d402/$d403  pulse width (12 bits), for the pulse wave
//    $d404        control: bit 0 gate, bits 4-7 waveform
//                 (16 triangle, 32 saw, 64 pulse, 128 noise)
//    $d405        attack (high 4 bits), decay (low 4 bits)
//    $d406        sustain level (high 4 bits), release (low 4 bits)
//  And for all voices:
//    $d418        volume (low 4 bits), filter mode (high 4 bits)
//    https://commodorenavigator.com/memory-map.html#/zone/sid
//    https://commodorenavigator.com/memory-map.html#/addr/D400
//
//  The SID registers are write-only (except a few at $d419-$d41c): you
//  can't read back what you wrote. Keep your own copy if you need it.
//
//  FREQUENCY: number = Hz * 16777216 / CPU clock
//    PAL clock 985248 Hz: A (440 Hz) = 7493
//  Each octave up doubles the number.

.const SID       = $d400
.const FREQ_LO   = SID + 0
.const FREQ_HI   = SID + 1
.const CONTROL   = SID + 4
.const AD        = SID + 5
.const SR        = SID + 6
.const VOLUME    = SID + $18
.const RASTER    = $d012
.const BORDER    = $d020
.const TRIANGLE  = %00010000
.const SAWTOOTH  = %00100000
.const GATE      = %00000001


start:
        ldx #$18                // clear all SID registers first: they
        lda #0                  // may hold anything after power-on
clear:  sta SID, x
        dex
        bpl clear

        lda #15
        sta VOLUME              // full volume
        lda #$09                // attack 0 (instant), decay 9
        sta AD
        lda #$a8                // sustain 10, release 8
        sta SR

        ldy #0                  // Y = which note in the table
nextNote:
        lda notesLo, y
        beq finished            // 0 = end of the table
        sta FREQ_LO
        lda notesHi, y
        sta FREQ_HI

        lda #SAWTOOTH | GATE    // gate ON: attack, decay, then sustain
        sta CONTROL
        inc BORDER
        ldx #8                  // hold it for 8 frames
        jsr waitFrames

        lda #SAWTOOTH           // gate OFF: the release starts
        sta CONTROL
        ldx #2                  // a short gap
        jsr waitFrames
        iny
        jmp nextNote

finished:
        lda #<freq(523.25)      // the last note: C, a long one
        sta FREQ_LO
        lda #>freq(523.25)
        sta FREQ_HI
        lda #TRIANGLE | GATE
        sta CONTROL
        ldx #50
        jsr waitFrames
        lda #TRIANGLE           // release: it fades over about a second
        sta CONTROL
        ldx #100
        jsr waitFrames
        lda #14
        sta BORDER
        rts


//------------------------------------------------------------------------------
//  waitFrames: wait X frames (50 per second on PAL)
//------------------------------------------------------------------------------
//  Wait for line 255, then for the line to change, X times. Timing with
//  frames keeps the tempo exact, whatever else the program does.
waitFrames:
waitTop:
        lda RASTER
        cmp #255
        bne waitTop
waitOff:
        lda RASTER
        cmp #255
        beq waitOff
        dex
        bne waitTop
        rts


//------------------------------------------------------------------------------
//  The notes
//------------------------------------------------------------------------------
//  [KICK ASSEMBLER] a function computes the SID number for a frequency.
//  PLAIN 6502 VERSION: C4 = 4455, E4 = 5613, G4 = 6675, C5 = 8910 ...
//  written as two tables of low and high bytes.
.function freq(hz) { .return round(hz * 16777216 / 985248) }

.var arp = List().add(261.63, 329.63, 392.00, 523.25)
notesLo:
        .for (var r = 0; r < 4; r++) .for (var n = 0; n < 4; n++) .byte <freq(arp.get(n) * pow(2, r / 2))
        .byte 0
notesHi:
        .for (var r = 0; r < 4; r++) .for (var n = 0; n < 4; n++) .byte >freq(arp.get(n) * pow(2, r / 2))


//------------------------------------------------------------------------------
//  TRY THIS
//------------------------------------------------------------------------------
//  1. Use voice 2 ($d407-$d40d) for a second, lower note at the same time.
//  2. Change $d406 to $00: no sustain, every note is a short pluck.
//  3. Use the pulse wave (64) and set the pulse width $d402/$d403 to
//     $0800 (a square wave).
//
//  NEXT LESSON: Lesson 41, "Waveforms, envelopes and the filter".
//==============================================================================
