//==============================================================================
//  ASSEMBLY TUTORIAL  .  Part 7: Sound  .  Lesson 43
//  Music in an interrupt: init, play, and .sid files
//==============================================================================
//
//  WHAT YOU WILL SEE AND HEAR
//    A short three-voice tune (bass, chords, melody) that loops forever,
//    while BASIC stays usable. A thin colored band in the border shows
//    how much time the music takes each frame.
//
//  WHAT YOU WILL LEARN
//    . the "init" and "play" convention every C64 music player follows
//    . calling play once per frame from a raster interrupt
//    . measuring raster time with the border color
//    . what's inside a .sid file, and how to use one in your program
//
//==============================================================================

//  [KICK ASSEMBLER] BasicUpstart2, .const, .function, .fill, .for.
//  PLAIN 6502 VERSION: hand-written stub, NAME = value, and the frequency
//  table typed out (96 low bytes and 96 high bytes).
BasicUpstart2(start)


//------------------------------------------------------------------------------
//  INIT AND PLAY
//------------------------------------------------------------------------------
//  Nearly all C64 music, from tiny game tunes to the big trackers, is
//  driven the same way:
//    INIT  called once, with the song number in A. Sets up the SID.
//    PLAY  called once per frame (50 times a second on PAL), usually from
//          a raster interrupt. Does one "tick" of the music.
//  So a game or demo only needs two addresses to use any tune.
//
//  .SID FILES
//  The music collections (like the High Voltage SID Collection) store
//  tunes as .sid files: a header, then the music as a normal program.
//  The header (version 2: $7c bytes) holds, big-endian (high byte first):
//    +$08 load address (0 = taken from the first 2 bytes of the data)
//    +$0a init address  +$0c play address  +$0e number of songs
//  [KICK ASSEMBLER] does it in one line:
//      .var music = LoadSid("tune.sid")
//      * = music.location
//      .fill music.size, music.getData(i)
//    and then  lda #0 / jsr music.init  and  jsr music.play.
//  PLAIN 6502 VERSION: look up the three addresses in the header, cut the
//  header off (and the 2-byte load address) and include the rest at that
//  address:  .import binary "tune.sid", $7e  (ACME: !binary "tune.sid",,$7e)
//
//  Our own little player below follows the same convention.
//  The SID registers it writes (Lesson 40):
//    https://commodorenavigator.com/memory-map.html#/zone/sid

.const SID         = $d400
.const VIC_CTRL1   = $d011
.const VIC_RASTER  = $d012
.const VIC_IRQ     = $d019
.const VIC_IRQMASK = $d01a
.const CIA1_ICR    = $dc0d
.const BORDER      = $d020
.const IRQ_VECTOR  = $0314
.const SPEED       = 7      // frames per row of the tune
.const PLAY_LINE   = 20     // the IRQ line: top border


start:
        lda #0                  // song 0
        jsr init

        sei
        lda #%01111111
        sta CIA1_ICR
        lda CIA1_ICR
        lda #1
        sta VIC_IRQMASK
        lda #PLAY_LINE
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


irq:
        lda #1
        sta VIC_IRQ
        inc BORDER              // the border changes color while PLAY
        jsr play                // runs: the band's height shows its time
        dec BORDER
        jmp $ea31               // keyboard + cursor (Lesson 19)


//==============================================================================
//  THE MUSIC PLAYER
//==============================================================================
//  The tune is three lists of notes, one per voice, all the same length.
//  Each byte is a note number: 12 * octave + semitone (C = 0 ... B = 11),
//  or 0 for "hold the previous note". Every SPEED frames, the player moves
//  to the next row and starts the new notes. $ff at the end of track 0
//  means: back to the start.

init:
        ldx #$18
        lda #0
initClr:
        sta SID, x
        dex
        bpl initClr
        lda #15
        sta SID + $18           // volume
        ldx #2                  // the three voices' sounds
initV:  ldy voiceOffset, x
        lda waveform, x
        sta wave, x
        lda attackDecay, x
        sta SID + 5, y
        lda sustainRelease, x
        sta SID + 6, y
        lda #$08
        sta SID + 3, y          // pulse width $800
        dex
        bpl initV
        lda #0
        sta row
        lda #1
        sta tick                // play the first row at once
        rts

play:
        dec tick
        bne playDone
        lda #SPEED
        sta tick

        ldy row                 // end of the tune? ($ff in track 0)
        lda track0, y
        cmp #$ff
        bne notEnd
        lda #0                  // yes: start over
        sta row
notEnd:
        ldx #2                  // for each voice ...
voice:  ldy row
        lda track0, y           // pick the voice's track
        cpx #1
        bne notV1
        lda track1, y
notV1:  cpx #2
        bne notV2
        lda track2, y
notV2:
        cmp #0                  // 0 = hold
        beq hold                // 0: keep the old note sounding
        tay                     // Y = note number
        lda voiceOffset, x
        sta offs
        txa
        pha
        ldx offs
        lda freqLo, y
        sta SID + 0, x
        lda freqHi, y
        sta SID + 1, x
        pla
        tax
        ldy offs
        lda wave, x             // gate off, then on: restart the envelope
        sta SID + 4, y
        ora #1
        sta SID + 4, y
hold:   dex
        bpl voice
        inc row
playDone:
        rts

row:    .byte 0
tick:   .byte 1
offs:   .byte 0
wave:   .fill 3, 0

//                  bass       chords     melody
voiceOffset:    .byte 0,         7,         14
waveform:       .byte %00100000, %01000000, %00010000   // saw, pulse, tri
attackDecay:    .byte $09,       $0a,       $28
sustainRelease: .byte $40,       $40,       $a8


//------------------------------------------------------------------------------
//  The frequency table: 96 notes, C0 to B7
//------------------------------------------------------------------------------
.function hz(n)   { .return 440 * pow(2, (n - 57) / 12) }   // n 57 = A4
.function freq(n) { .return min(65535, round(hz(n) * 16777216 / 985248)) }
freqLo: .fill 96, <freq(i)
freqHi: .fill 96, >freq(i)


//------------------------------------------------------------------------------
//  The tune (an original, 16 rows of 4 bars). Note names for reading:
//  C=0 D=2 E=4 F=5 G=7 A=9 B=11, octave * 12 added.
//------------------------------------------------------------------------------
.const C = 0
.const D = 2
.const E = 4
.const F = 5
.const G = 7
.const A = 9
.const B = 11
.function n(note, octave) { .return note + 12 * octave }

track0: // bass
        .byte n(C,2),0,n(C,3),0, n(A,1),0,n(A,2),0, n(F,1),0,n(F,2),0, n(G,1),0,n(G,2),0
        .byte n(C,2),0,n(C,3),0, n(A,1),0,n(A,2),0, n(F,1),0,n(F,2),0, n(G,1),n(G,2),n(B,1),n(D,2)
        .byte $ff
track1: // chords: one chord tone per row, a simple broken chord
        .byte n(E,4),n(G,4),n(C,5),n(G,4), n(E,4),n(A,4),n(C,5),n(A,4)
        .byte n(F,4),n(A,4),n(C,5),n(A,4), n(D,4),n(G,4),n(B,4),n(G,4)
        .byte n(E,4),n(G,4),n(C,5),n(G,4), n(E,4),n(A,4),n(C,5),n(A,4)
        .byte n(F,4),n(A,4),n(C,5),n(A,4), n(D,4),n(G,4),n(B,4),n(D,5)
track2: // melody
        .byte n(G,5),0,0,n(E,5), n(A,5),0,n(G,5),0, n(F,5),0,n(E,5),n(D,5), n(D,5),0,0,0
        .byte n(G,5),0,0,n(E,5), n(C,6),0,n(B,5),n(A,5), n(A,5),0,n(G,5),n(F,5), n(G,5),0,0,0


//------------------------------------------------------------------------------
//  TRY THIS
//------------------------------------------------------------------------------
//  1. Change SPEED to 5: faster. To 10: slower.
//  2. Transpose the whole tune: add 2 to every note before looking it up.
//  3. Move the band: change PLAY_LINE to 150. The music doesn't care
//     where on the screen it plays, as long as it's once per frame.
//
//  NEXT LESSON: Lesson 44, "A tiny music player with instruments".
//==============================================================================
