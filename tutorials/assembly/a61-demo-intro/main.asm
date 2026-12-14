//==============================================================================
//  ASSEMBLY TUTORIAL  .  Part 10: Projects  .  Lesson 61
//  A demo intro
//==============================================================================
//
//  WHAT YOU WILL SEE AND HEAR
//    A classic C64 "intro": moving raster bars in the border, a title
//    whose colors wash across the letters, a smooth scroller along the
//    bottom of the screen, and the tune from Lesson 43 playing. SPACE
//    ends it and goes back to BASIC.
//
//  WHAT YOU WILL LEARN
//    . a chain of raster IRQs, each doing one job (Lesson 21)
//    . sharing one frame between several effects
//    . reusing earlier code as a module in a namespace (Lesson 59)
//    . that's it: you've reached the end of the course!
//
//==============================================================================

//  [KICK ASSEMBLER] BasicUpstart2, .const, .fill, .for, .encoding/.text,
//  .namespace with labels like Music.play (Lesson 59).
//  PLAIN 6502 VERSION: hand-written stub, NAME = value, the tables typed
//  out, screen codes as .byte numbers, and unique label names
//  (music_play ...) instead of the namespace.
BasicUpstart2(start)


//------------------------------------------------------------------------------
//  ONE FRAME, THREE IRQs
//------------------------------------------------------------------------------
//    line  90  irqBars:   48 lines of color bars in the border
//    line 226  irqScroll: fine scroll on, for the scroller's row (Lesson 31)
//    line 244  irqFrame:  fine scroll off. Then all the per-frame work:
//                         move the scroller, wash the title colors,
//                         move the bars, play the music, and the KERNAL's
//                         keyboard scan (JMP $ea31)
//  Each IRQ sets up the next one (line and vector), so the three take
//  turns forever. The work at line 244 happens in the bottom border, so
//  nothing visible changes while it's being drawn.
//    https://commodorenavigator.com/memory-map.html#/addr/D012

.const VIC_CTRL1   = $d011
.const VIC_RASTER  = $d012
.const VIC_CTRL2   = $d016
.const VIC_IRQ     = $d019
.const VIC_IRQMASK = $d01a
.const BORDER      = $d020
.const BACKGROUND  = $d021
.const CIA1_ICR    = $dc0d
.const IRQ_VECTOR  = $0314
.const SCREEN      = $0400
.const COLORRAM   = $d800
.const SID         = $d400
.const SPEED       = 7      // the music's speed (Lesson 43)
.const SCROLL_ROW  = 23
.const BAR_LINE    = 90
.const BAR_LINES   = 48


start:
        lda #0
        sta BORDER
        sta BACKGROUND
        lda #147
        jsr $ffd2
        ldx #39                 // the title and the line under it
title:  lda titleText, x
        sta SCREEN + 5 * 40, x
        lda creditText, x
        sta SCREEN + 8 * 40, x
        lda #11
        sta COLORRAM + 8 * 40, x
        lda #1
        sta COLORRAM + SCROLL_ROW * 40, x
        dex
        bpl title

        lda #0                  // song 0 (Lesson 43's init)
        jsr Music.init

        sei
        lda #%01111111          // raster IRQs only (Lesson 19)
        sta CIA1_ICR
        lda CIA1_ICR
        lda #<irqBars
        sta IRQ_VECTOR
        lda #>irqBars
        sta IRQ_VECTOR+1
        lda #1
        sta VIC_IRQMASK
        lda #BAR_LINE
        sta VIC_RASTER
        lda VIC_CTRL1
        and #%01111111
        sta VIC_CTRL1
        cli

wait:   jsr $ffe4               // GETIN: wait for SPACE
        cmp #' '
        bne wait

        sei                     // everything back to normal
        lda #0
        sta VIC_IRQMASK
        asl VIC_IRQ
        lda #$31
        sta IRQ_VECTOR
        lda #$ea
        sta IRQ_VECTOR+1
        lda #%10000001          // the KERNAL's timer IRQ again
        sta CIA1_ICR
        lda #$c8
        sta VIC_CTRL2
        lda #0
        sta SID + 24            // music off
        lda #14
        sta BORDER
        lda #6
        sta BACKGROUND
        cli
        lda #147
        jmp $ffd2


//------------------------------------------------------------------------------
//  irqBars: one border color per line, from a moving table (Lesson 20)
//------------------------------------------------------------------------------
irqBars:
        asl VIC_IRQ
        ldx barPos              // start somewhere else in the table each
        ldy #BAR_LINES          // frame: the bars move
bars:   lda VIC_RASTER
barWait:
        cmp VIC_RASTER
        beq barWait
        lda barColors, x
        sta BORDER
        inx
        dey
        bne bars
        lda #0
        sta BORDER

        lda #<irqScroll
        sta IRQ_VECTOR
        lda #>irqScroll
        sta IRQ_VECTOR+1
        lda #226
        sta VIC_RASTER
        jmp $febc               // return without the KERNAL's work


//------------------------------------------------------------------------------
//  irqScroll: the scroller's row gets its fine scroll
//------------------------------------------------------------------------------
irqScroll:
        asl VIC_IRQ
        lda fine                // 38 columns + fine scroll 0-7
        sta VIC_CTRL2
        lda #<irqFrame
        sta IRQ_VECTOR
        lda #>irqFrame
        sta IRQ_VECTOR+1
        lda #244
        sta VIC_RASTER
        jmp $febc


//------------------------------------------------------------------------------
//  irqFrame: scroll off, and the work for the next frame
//------------------------------------------------------------------------------
irqFrame:
        asl VIC_IRQ
        lda #$c8
        sta VIC_CTRL2
        lda #<irqBars
        sta IRQ_VECTOR
        lda #>irqBars
        sta IRQ_VECTOR+1
        lda #BAR_LINE
        sta VIC_RASTER

        jsr scroll
        jsr wash
        inc barPos
        inc barPos
        jsr Music.play
        jmp $ea31               // keyboard (for GETIN) once a frame


//------------------------------------------------------------------------------
//  scroll: 1 pixel a frame; every 8, the row moves one character
//------------------------------------------------------------------------------
scroll: lda fine
        sec
        sbc #1
        and #7
        sta fine
        cmp #7                  // wrapped from 0 to 7?
        bne scrolled
        ldx #0                  // move the row one character left
shift:  lda SCREEN + SCROLL_ROW * 40 + 1, x
        sta SCREEN + SCROLL_ROW * 40, x
        inx
        cpx #39
        bne shift
        ldy textPos             // and a new letter at the right
        lda scrollText, y
        bne notEnd
        ldy #0                  // 0 = the end of the text: start again
        sty textPos
        lda scrollText
notEnd: sta SCREEN + SCROLL_ROW * 40 + 39
        inc textPos
scrolled:
        rts


//------------------------------------------------------------------------------
//  wash: the title's colors slide along, one step a frame
//------------------------------------------------------------------------------
wash:   inc washPos
        lda washPos
        lsr                     // half speed
        sta washStart
        ldx #39
washCol:
        txa
        clc
        adc washStart
        and #15
        tay
        lda washColors, y
        sta COLORRAM + 5 * 40, x
        dex
        bpl washCol
        rts


fine:     .byte 7
textPos:  .byte 0
barPos:   .byte 0
washPos:  .byte 0
washStart: .byte 0
washColors: .byte 1, 7, 15, 10, 8, 2, 9, 2, 8, 10, 15, 7, 1, 13, 3, 13
//  The bars: 4 color ramps, 256 entries so the index can just wrap.
.var ramp = List().add(0, 6, 4, 14, 3, 13, 1, 13, 3, 14, 4, 6, 0, 0, 0, 0,
                       0, 9, 2, 8, 10, 7, 1, 7, 10, 8, 2, 9, 0, 0, 0, 0)
barColors: .fill 256, ramp.get(mod(i, 32))

.encoding "screencode_upper"
titleText:  .text "          C64 WIZARD PRESENTS           "
creditText: .text "  THE END OF THE ASSEMBLY TUTORIAL...   "
scrollText: .text "WELL DONE! YOU WENT ALL THE WAY FROM INC $D020 TO "
            .text "BORDERS, SPRITES, SID MUSIC, FLI AND DIGIS. NOW MAKE "
            .text "YOUR OWN DEMO OR GAME, AND SHOW IT TO THE WORLD.   "
            .text "PRESS SPACE TO QUIT...          "
            .byte 0


//==============================================================================
//  MUSIC: Lesson 43's player and tune, as a module
//==============================================================================
//  Wrapped in a namespace (Lesson 59): its labels (play, row, wave ...)
//  can't clash with ours, and we call it as Music.init and Music.play.
//  (A namespace, not a plain { } scope, because the tune uses .function,
//  which Kick only allows directly in a namespace.)
.namespace Music {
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


}


//------------------------------------------------------------------------------
//  TRY THIS
//------------------------------------------------------------------------------
//  1. Write your own scroll text, with your name in it.
//  2. Use Lesson 44's player and song instead of Lesson 43's.
//  3. Add sprites: Lesson 51's side-border letters, or Lesson 37's
//     animation, moving in a sine wave.
//  4. Pack it with a cruncher (Lesson 50) and put it on a disk image.
//
//  THE END. Thank you for following the course!
//==============================================================================
