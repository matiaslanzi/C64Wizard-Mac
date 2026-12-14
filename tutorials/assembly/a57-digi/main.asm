//==============================================================================
//  ASSEMBLY TUTORIAL  .  Part 9: Demo effects  .  Lesson 57
//  Digital samples through the SID
//==============================================================================
//
//  WHAT YOU WILL SEE AND HEAR
//    A menu. Press 1 for a drum, 2 for a plucked string, 3 for a zap. These
//    are not SID notes: they are recorded-style sound waves, played back
//    8000 times a second through the SID's volume register. Q quits.
//
//  WHAT YOU WILL LEARN
//    . what a digital sample is
//    . the $d418 trick: the volume setting as a 4-bit loudspeaker
//    . playing from an NMI at a steady rate (CIA 2 timer, Lesson 23)
//    . making sound data at assembly time
//
//==============================================================================

//  [KICK ASSEMBLER] BasicUpstart2, .const, .fill, .for, .function, .align.
//  PLAIN 6502 VERSION: hand-written stub, NAME = value, and the samples
//  as binary files made with a sound editor (4-bit, 8000 Hz) included
//  with .import binary "drum.raw" (ACME: !binary).
BasicUpstart2(start)


//------------------------------------------------------------------------------
//  SAMPLES AND THE VOLUME REGISTER
//------------------------------------------------------------------------------
//  A sound is a wave: air pressure going up and down. A digital sample
//  measures it many times a second: here 8000 times, each measurement a
//  number 0-15. Play the numbers back at the same speed through something
//  that can set a "speaker position", and you hear the sound.
//
//  The C64 has no sample player. But on the original SID (the 6581) every
//  change of the volume ($d418 bits 0-3) makes a small click, because the
//  SID's output has a constant offset that the volume scales. Set the
//  volume to the sample values, 8000 times a second, and the clicks become
//  the sound. Many C64 games used it for speech and drums.
//    https://commodorenavigator.com/memory-map.html#/addr/D418
//
//  On the newer SID (8580, in later C64Cs) the offset is tiny and this is
//  very quiet. Players for the 8580 add a trick (a voice held at a fixed
//  level with the test bit); it's left out here to keep things simple.
//  In VICE, use the 6581 SID model (the default) to hear it.
//
//  8000 TIMES A SECOND
//  CIA 2's timer A counts 985248 cycles a second (PAL): an underflow every
//  123 cycles is 8010 times a second. CIA 2 sends NMIs (Lesson 23): they
//  can't be blocked by SEI, so they always come on time.

.const VOLUME     = $d418
.const CIA2_TA    = $dd04
.const CIA2_ICR   = $dd0d
.const CIA2_CRA   = $dd0e
.const NMI_VECTOR = $0318   // the KERNAL's NMI jumps through here
.const GETIN      = $ffe4
.const RATE       = 8000
.const PERIOD     = round(985248 / RATE)


start:
        lda #8                  // the "silence" level, the middle
        sta VOLUME
        lda #<nmi
        sta NMI_VECTOR
        lda #>nmi
        sta NMI_VECTOR+1
        lda #<PERIOD            // the timer's start value
        sta CIA2_TA
        lda #>PERIOD
        sta CIA2_TA+1

        ldx #0
print:  lda menu, x
        beq keys
        jsr $ffd2
        inx
        bne print

keys:   jsr GETIN
        beq keys
        cmp #'Q'
        beq quit
        sec
        sbc #'1'                // '1'-'3' -> 0-2
        cmp #3
        bcs keys
        tax
        jsr play
        jmp keys

quit:   lda #%01111111          // no more timer NMIs
        sta CIA2_ICR
        lda #$47                // the KERNAL's NMI handler back ($fe47)
        sta NMI_VECTOR
        lda #$fe
        sta NMI_VECTOR+1
        lda #15
        sta VOLUME
        rts


//------------------------------------------------------------------------------
//  play: start sample X
//------------------------------------------------------------------------------
play:   lda #%01111111          // stop the NMIs while we change the
        sta CIA2_ICR            // pointer (SEI can't stop an NMI)
        lda startLo, x
        sta sample + 1
        lda startHi, x
        sta sample + 2
        lda endHi, x
        sta endPage
        lda #%00010001          // load the start value and run, repeating
        sta CIA2_CRA
        lda #%10000001          // timer A underflow -> NMI on
        sta CIA2_ICR
        rts


//------------------------------------------------------------------------------
//  The NMI: one sample to the SID, 8000 times a second
//------------------------------------------------------------------------------
//  As short as possible: it runs 8000 times a second, and every cycle
//  here is a cycle the main program doesn't get. (About 30 of 123.)
nmi:    pha
        lda CIA2_ICR            // acknowledge: reading clears it
sample: lda $ffff               // the next sample (address patched,
        sta VOLUME              // Lesson 47)
        inc sample + 1
        bne nmiDone
        inc sample + 2          // next page: the end?
        lda sample + 2
        cmp endPage
        bne nmiDone
        lda #%01111111          // the end: NMIs off, back to silence
        sta CIA2_ICR
        lda #8
        sta VOLUME
nmiDone:
        pla
        rti

endPage: .byte 0


//------------------------------------------------------------------------------
//  The samples, made by the assembler (all original sounds)
//------------------------------------------------------------------------------
//  Each is a list of values from -1 to 1, turned into 0-15. Lengths are
//  whole pages (256 samples, 1/31 of a second) so the NMI only checks for
//  the end once per page.
//  [KICK ASSEMBLER] .function, sin(), exp(), random().

.function to4bit(v) { .return max(0, min(15, round(7.5 + 7.5 * v))) }

//  Drum: a sine that drops quickly in pitch, plus a little noise, dying away.
.function drum(n) {
    .var t = n / RATE
    .var phase = 2 * PI * (50 * t + 2.5 * (1 - exp(-t * 30)))
    .return to4bit(exp(-t * 9) * (0.9 * sin(phase) + 0.25 * (random() - 0.5)))
}
//  Pluck: a string at 196 Hz (G3) with two overtones, fading.
.function pluck(n) {
    .var t = n / RATE
    .var w = 2 * PI * 196 * t
    .return to4bit(exp(-t * 4) * (0.6 * sin(w) + 0.3 * sin(2 * w) + 0.15 * sin(3 * w)))
}
//  Zap: a square wave sliding from 1500 Hz down to 100 Hz.
.function zap(n) {
    .var t = n / RATE
    .var phase = 1500 * t - 700 * t * t * 2
    .return to4bit(0.8 * exp(-t * 3) * (mod(floor(phase * 2), 2) * 2 - 1))
}

.align $100
drumData:  .fill 16 * 256, drum(i)
pluckData: .fill 24 * 256, pluck(i)
zapData:   .fill 12 * 256, zap(i)
dataEnd:

startLo: .byte <drumData, <pluckData, <zapData
startHi: .byte >drumData, >pluckData, >zapData
endHi:   .byte >pluckData, >zapData, >dataEnd

menu:   .byte 147
        .text "DIGITAL SAMPLES"
        .byte 13, 13
        .text " 1  DRUM"
        .byte 13
        .text " 2  PLUCKED STRING"
        .byte 13
        .text " 3  ZAP"
        .byte 13, 13
        .text " Q  QUIT"
        .byte 13, 0


//------------------------------------------------------------------------------
//  TRY THIS
//------------------------------------------------------------------------------
//  1. Change RATE to 4000: half the data per second. The sounds play an
//     octave lower and twice as long. Make the lengths match.
//  2. Pack two 4-bit samples into each byte (high and low nibble): half
//     the memory. The NMI then needs a flag for which half comes next.
//  3. Play a sample while the music player of Lesson 44 runs. (Hint: the
//     music writes $d418 too: keep its volume bits out of it.)
//
//  NEXT LESSON: Lesson 58, "Illegal opcodes".
//==============================================================================
