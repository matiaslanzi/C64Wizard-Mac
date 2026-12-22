//==============================================================================
//  ASSEMBLY TUTORIAL  .  Part 7: Sound  .  Lesson 44
//  A tiny music player with instruments
//==============================================================================
//
//  WHAT YOU WILL SEE AND HEAR
//    A tune with real C64 character: a buzzing pulse bass whose tone
//    keeps moving (pulse width modulation), fast arpeggio chords, and a
//    lead with vibrato. Three numbers on screen show where each voice is
//    in its order list. BASIC stays usable.
//
//  WHAT YOU WILL LEARN
//    . how real C64 music players are organized: order lists, patterns
//      and instruments
//    . per-frame effects: arpeggio, vibrato, pulse width modulation
//    . running three voices with one piece of code, indexed by X
//
//==============================================================================

//  [KICK ASSEMBLER] BasicUpstart2, .const, .function, .fill, .for.
//  PLAIN 6502 VERSION: hand-written stub, NAME = value, the frequency
//  table typed out, and the note numbers written as plain numbers.
BasicUpstart2(start)


//------------------------------------------------------------------------------
//  HOW A MUSIC PLAYER IS ORGANIZED
//------------------------------------------------------------------------------
//  ORDER LIST, one per voice: which patterns to play, in what order.
//      order0: 0, 0, 1, 0, $ff ($ff = start the list again)
//  PATTERN: a short phrase of notes, used again and again. Each note is
//      two bytes: note number (0-95, C0-B7) and length in ticks.
//      $c0 + n before a note switches to instrument n. $ff ends it.
//  INSTRUMENT: how a note sounds: waveform, envelope, and the effects
//      that run every frame while it plays:
//        ARPEGGIO: switch between note, note+a, note+b every frame. Fast
//                  enough to sound like a chord from one voice.
//        VIBRATO:  wobble the frequency up and down a little.
//        PWM:      sweep the pulse width (Lesson 41).
//
//  Every frame, PLAY does for each voice: count down the note; when it's
//  over, read the next one from the pattern (and the next pattern from the
//  order list when the pattern ends); then run the instrument's effects.
//  This is how trackers like GoatTracker and SID-Wizard work, too.
//    https://commodorenavigator.com/memory-map.html#/zone/sid

.const SID         = $d400
.const VIC_CTRL1   = $d011
.const VIC_RASTER  = $d012
.const VIC_IRQ     = $d019
.const VIC_IRQMASK = $d01a
.const CIA1_ICR    = $dc0d
.const IRQ_VECTOR  = $0314
.const SCREEN      = $0400
.const PTR         = $fb    // the current voice's pattern pointer


start:
        jsr init
        sei
        lda #%01111111          // a raster IRQ, once per frame (Lesson 43)
        sta CIA1_ICR
        lda CIA1_ICR
        lda #1
        sta VIC_IRQMASK
        lda #20
        sta VIC_RASTER
        lda VIC_CTRL1
        and #%01111111
        sta VIC_CTRL1
        lda #<irq
        sta IRQ_VECTOR
        lda #>irq
        sta IRQ_VECTOR+1
        cli
        rts

irq:    lda #1
        sta VIC_IRQ
        jsr play
        ldx #2                  // show each voice's order position
show:   lda orderPos, x
        ora #$30                // 0-9 as a digit (screen code 48+)
        sta SCREEN + 37, x
        lda #1
        sta $d800 + 37, x
        dex
        bpl show
        jmp $ea31


//==============================================================================
//  INIT
//==============================================================================
init:
        ldx #$18
        lda #0
clr:    sta SID, x
        dex
        bpl clr
        lda #15
        sta SID + $18
        ldx #2
initV:  lda #0
        sta orderPos, x
        lda #1
        sta duration, x         // fetch a note on the first frame
        lda #$ff
        sta patIndex, x         // $ff = "fetch a new pattern"
        dex
        bpl initV
        rts


//==============================================================================
//  PLAY: once per frame
//==============================================================================
play:
        ldx #2
playVoice:
        lda sidOffset, x
        tay                     // Y = this voice's SID register offset
        dec duration, x
        bne effects
        jsr nextNote
effects:
        jsr runEffects
        dex
        bpl playVoice
        rts


//------------------------------------------------------------------------------
//  nextNote: read the next event of voice X's pattern
//------------------------------------------------------------------------------
nextNote:
        lda patIndex, x
        cmp #$ff
        bne havePattern
newPattern:                     // look up the next pattern in the order list
        jsr orderByte
        cmp #$ff
        bne notLoop
        lda #0                  // end of the order list: from the start
        sta orderPos, x
        jsr orderByte
notLoop:
        sta pattern, x
        inc orderPos, x
        lda #0
        sta patIndex, x
havePattern:
        jsr patternPtr          // PTR -> the pattern
readEvent:
        sty saveY
        ldy patIndex, x
        lda (PTR), y
        cmp #$ff
        bne notPatEnd
        ldy saveY
        lda #$ff                // pattern over: the next one, at once
        sta patIndex, x
        jmp newPattern
notPatEnd:
        cmp #$c0
        bcc isNote
        and #%00111111          // $c0 + n: instrument n
        sta instr, x
        inc patIndex, x
        ldy saveY
        jmp readEvent
isNote: sta note, x
        iny
        lda (PTR), y            // the length
        sta duration, x
        iny
        tya
        sta patIndex, x
        ldy saveY

//  Start the note: the instrument's sound, envelope restarted.
        sty saveY
        lda instr, x
        asl                     // instrument records are 8 bytes
        asl
        asl
        tay
        lda instruments + 1, y  // AD
        sta tmpAD
        lda instruments + 2, y  // SR
        sta tmpSR
        lda instruments + 3, y  // pulse start (high nibble used)
        sta pulseHi, x
        lda #0
        sta pulseLo, x
        sta step, x
        lda instruments + 0, y  // waveform
        sta wave, x
        ldy saveY
        lda tmpAD
        sta SID + 5, y
        lda tmpSR
        sta SID + 6, y
        lda wave, x
        sta SID + 4, y          // gate off ...
        ora #1
        sta SID + 4, y          // ... and on: the envelope restarts
        rts


//------------------------------------------------------------------------------
//  runEffects: arpeggio + vibrato -> frequency, PWM -> pulse width
//------------------------------------------------------------------------------
runEffects:
        sty saveY
        inc step, x             // frame counter for this note
        lda instr, x
        asl
        asl
        asl
        sta instOfs

//  Arpeggio: the step (mod 3) picks offset 0, a or b.
        lda step, x
modThree:
        cmp #3
        bcc mod3done
        sbc #3                  // (carry is set here: no SEC needed)
        bcs modThree
mod3done:
        clc
        adc instOfs
        tay
        lda instruments + 4, y  // +4, +5, +6: the three arpeggio offsets
        clc
        adc note, x
        tay                     // Y = the note to sound now
        lda freqLo, y
        sta fLo
        lda freqHi, y
        sta fHi

//  Vibrato: add a small triangle wave to the frequency.
        ldy instOfs
        lda instruments + 7, y  // vibrato depth (0 = none)
        beq noVib
        sta depth
        lda step, x
        and #%00001111          // 16 frames per wobble
        cmp #8
        bcc vibUp
        eor #%00001111          // 8..15 -> 7..0: a triangle shape
vibUp:  sec
        sbc #4                  // -4 .. +3
        sta wobble
        lda #0                  // the sign of wobble as a high byte:
        ldy wobble              // $00 for 0..3, $ff for -4..-1
        bpl positive
        lda #$ff
positive:
        sta wSign
        lda #0                  // wobble * depth, by adding depth times
        sta wHi
        sta wLo
vibMul: lda wLo
        clc
        adc wobble
        sta wLo
        lda wHi
        adc wSign               // 16-bit add of a signed 8-bit number
        sta wHi
        dec depth
        bne vibMul
        lda fLo
        clc
        adc wLo
        sta fLo
        lda fHi
        adc wHi
        sta fHi
noVib:
        ldy saveY
        lda fLo
        sta SID + 0, y
        lda fHi
        sta SID + 1, y

//  PWM: pulse width goes up by $20 per frame, wrapping. 12 bits: lo, hi.
        lda pulseLo, x
        clc
        adc #$20
        sta pulseLo, x
        sta SID + 2, y
        lda pulseHi, x
        adc #0
        and #$0f
        sta pulseHi, x
        sta SID + 3, y
        rts


//------------------------------------------------------------------------------
//  Small helpers for voice X
//------------------------------------------------------------------------------
orderByte:                      // A = order list X, entry orderPos
        sty saveY2
        ldy orderPos, x
        lda order0, y
        cpx #1
        bne ob1
        lda order1, y
ob1:    cpx #2
        bne ob2
        lda order2, y
ob2:    ldy saveY2
        rts

patternPtr:                     // PTR = address of pattern[pattern, x]
        sty saveY2
        ldy pattern, x
        lda patLo, y
        sta PTR
        lda patHi, y
        sta PTR+1
        ldy saveY2
        rts


//------------------------------------------------------------------------------
//  Player variables: one entry per voice
//------------------------------------------------------------------------------
sidOffset: .byte 0, 7, 14
orderPos:  .fill 3, 0
pattern:   .fill 3, 0
patIndex:  .fill 3, 0
duration:  .fill 3, 0
note:      .fill 3, 0
instr:     .fill 3, 0
step:      .fill 3, 0
wave:      .fill 3, 0
pulseLo:   .fill 3, 0
pulseHi:   .fill 3, 0
saveY:     .byte 0
saveY2:    .byte 0
tmpAD:     .byte 0
tmpSR:     .byte 0
instOfs:   .byte 0
fLo:       .byte 0
fHi:       .byte 0
depth:     .byte 0
wobble:    .byte 0
wLo:       .byte 0
wHi:       .byte 0
wSign:     .byte 0


//------------------------------------------------------------------------------
//  Instruments: 8 bytes each
//    wave, AD, SR, pulse start, arp 0, arp a, arp b, vibrato depth
//------------------------------------------------------------------------------
instruments:
        .byte %01000000, $08, $a8, $04, 0, 0, 0, 0       // 0: pulse bass, PWM
        .byte %01000000, $04, $66, $08, 0, 4, 7, 0       // 1: major chord arp
        .byte %01000000, $04, $66, $08, 0, 3, 7, 0       // 2: minor chord arp
        .byte %00100000, $28, $a9, $00, 0, 0, 0, 3       // 3: saw lead, vibrato


//------------------------------------------------------------------------------
//  Frequency table, as in Lesson 43
//------------------------------------------------------------------------------
.function hz(n)   { .return 440 * pow(2, (n - 57) / 12) }
.function freq(n) { .return min(65535, round(hz(n) * 16777216 / 985248)) }
freqLo: .fill 104, <freq(i)
freqHi: .fill 104, >freq(i)
//  (104, not 96: an arpeggio can go up to 7 semitones above the top note)


//------------------------------------------------------------------------------
//  The song: an original. Note numbers: octave * 12 + semitone.
//------------------------------------------------------------------------------
.function n(semi, oct) { .return semi + 12 * oct }
.const INS = $c0

order0: .byte 0, 0, 1, 1, $ff               // bass
order1: .byte 2, 2, 3, 3, $ff               // chords
order2: .byte 4, 4, 5, 4, $ff               // lead

patLo:  .byte <pat0, <pat1, <pat2, <pat3, <pat4, <pat5
patHi:  .byte >pat0, >pat1, >pat2, >pat3, >pat4, >pat5

pat0:   .byte INS+0                          // bass: A minor, F, C, G
        .byte n(9,1),12, n(9,2),12, n(5,1),12, n(5,2),12
        .byte n(0,2),12, n(0,3),12, n(7,1),12, n(7,2),12, $ff
pat1:   .byte INS+0
        .byte n(2,2),12, n(2,3),12, n(7,1),12, n(7,2),12
        .byte n(9,1),12, n(9,2),12, n(4,2),12, n(11,1),12, $ff
pat2:   .byte INS+2, n(9,4),24, INS+1, n(5,4),24, n(0,4),24, n(7,4),24, $ff
pat3:   .byte INS+2, n(2,4),24, INS+1, n(7,4),24, INS+2, n(9,4),24, INS+1, n(4,4),24, $ff
pat4:   .byte INS+3
        .byte n(4,5),18, n(5,5),6, n(4,5),12, n(0,5),12
        .byte n(2,5),24, n(11,4),12, n(7,4),12, $ff
pat5:   .byte INS+3
        .byte n(9,5),18, n(7,5),6, n(5,5),12, n(4,5),12
        .byte n(2,5),12, n(4,5),12, n(0,5),24, $ff


//------------------------------------------------------------------------------
//  TRY THIS
//------------------------------------------------------------------------------
//  1. Make a new instrument: noise with a short decay is a hi-hat. Put it
//     in a fourth pattern on voice 2.
//  2. Change instrument 1's arpeggio to 0, 12, 24: octaves.
//  3. Add a "speed" setting: multiply every length by 2 at load time.
//  4. Write the song in C64Wizard, then try a real tracker such as
//     GoatTracker: you'll recognize every part.
//
//  NEXT LESSON: Part 8 begins. Lesson 45, "Fast copying and filling".
//==============================================================================
