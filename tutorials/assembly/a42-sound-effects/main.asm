//==============================================================================
//  ASSEMBLY TUTORIAL  .  Part 7: Sound  .  Lesson 42
//  Sound effects in an interrupt
//==============================================================================
//
//  WHAT YOU WILL SEE AND HEAR
//    A small menu. Press 1 for a laser, 2 for an explosion, 3 for a coin
//    pickup, 4 for a jump. Press keys quickly: a new effect cuts the old
//    one off, just like in a game. Q quits.
//
//  WHAT YOU WILL LEARN
//    . a sound effect as a table: one row of SID values per frame
//    . playing the table from the interrupt, so the game never waits
//    . using voice 3 for effects, leaving voices 1 and 2 for music
//
//==============================================================================

//  [KICK ASSEMBLER] BasicUpstart2, .const, .encoding/.text, .for.
//  PLAIN 6502 VERSION: hand-written stub, NAME = value, screen codes as
//  .byte numbers, the generated tables typed out.
BasicUpstart2(start)


//------------------------------------------------------------------------------
//  EFFECTS AS TABLES
//------------------------------------------------------------------------------
//  Lesson 40 played notes with a waiting loop: the program could do
//  nothing else meanwhile. A game can't wait. So the sound "plays itself"
//  from the interrupt (Lesson 18): once per frame the IRQ reads the next
//  row of the effect's table and writes it to the SID.
//
//  Each row is 2 bytes:  frequency high byte, control (waveform + gate)
//  A row with control 0 ends the effect.
//
//  The game only says "start effect N": one store into a variable.
//
//  Voice 3 ($d40e-$d414) is used, so music on voices 1-2 could go on.
//    https://commodorenavigator.com/memory-map.html#/addr/D40E

.const V3_FREQ_LO = $d40e
.const V3_FREQ_HI = $d40f
.const V3_PW_HI   = $d411
.const V3_CONTROL = $d412
.const V3_AD      = $d413
.const V3_SR      = $d414
.const VOLUME     = $d418
.const IRQ_VECTOR = $0314
.const GETIN      = $ffe4
.const FX_PTR     = $fb     // where we are in the current table


start:
        ldx #$18
        lda #0
clear:  sta $d400, x
        dex
        bpl clear
        lda #15
        sta VOLUME
        lda #$00                // attack 0 decay 0, sustain 15 release 0:
        sta V3_AD               // the tables control the sound
        lda #$f0
        sta V3_SR
        lda #$08                // pulse width $800 for the pulse effects
        sta V3_PW_HI

        lda #147
        jsr $ffd2
        ldx #0
menu:   lda menuText, x
        beq menuDone
        jsr $ffd2
        inx
        bne menu
menuDone:

        sei                     // hook the IRQ (Lesson 18). The KERNAL's
        lda #<irq               // timer IRQ comes 60 times a second.
        sta IRQ_VECTOR
        lda #>irq
        sta IRQ_VECTOR+1
        cli

//------------------------------------------------------------------------------
//  The "game": wait for keys and start effects
//------------------------------------------------------------------------------
keys:   jsr GETIN
        beq keys
        cmp #'Q'
        beq quit
        sec
        sbc #'1'                // '1'..'4' -> 0..3
        cmp #4
        bcs keys                // any other key: ignore
        tax
        sei                     // change the pointer while no IRQ can
        lda fxLo, x             // read it half-changed (Lesson 18)
        sta FX_PTR
        lda fxHi, x
        sta FX_PTR+1
        cli
        jmp keys

quit:   sei
        lda #$31                // the KERNAL's vector back
        sta IRQ_VECTOR
        lda #$ea
        sta IRQ_VECTOR+1
        cli
        lda #0
        sta V3_CONTROL
        rts


//------------------------------------------------------------------------------
//  The IRQ: one row of the current effect per call
//------------------------------------------------------------------------------
irq:
        lda FX_PTR+1            // pointer high byte 0 = nothing playing
        beq done
        ldy #0
        lda (FX_PTR), y         // frequency high byte
        sta V3_FREQ_HI
        lda #0
        sta V3_FREQ_LO
        iny
        lda (FX_PTR), y         // control
        sta V3_CONTROL
        bne next
        sta FX_PTR+1            // control 0: the effect is over
        beq done
next:   lda FX_PTR              // move on 2 bytes
        clc
        adc #2
        sta FX_PTR
        bcc done
        inc FX_PTR+1
done:   jmp $ea31


//------------------------------------------------------------------------------
//  The effects
//------------------------------------------------------------------------------
fxLo:   .byte <laser, <explosion, <coin, <jump
fxHi:   .byte >laser, >explosion, >coin, >jump

//  Laser: a sawtooth falling fast from high to low.
laser:  .for (var i = 0; i < 16; i++) .byte 60 - i*3, %00100001
        .byte 0, 0

//  Explosion: low noise, getting lower, then the gate goes off and the
//  release fades it. (Noise sounds lower at low "frequencies".)
explosion:
        .for (var i = 0; i < 24; i++) .byte 12 - floor(i/3), %10000001
        .byte 4, %10000000
        .byte 0, 0

//  Coin: two short high notes, the second higher. A frequency of 0 rows
//  with the gate on would make a click, so the notes just switch.
coin:   .for (var i = 0; i < 4; i++) .byte 129, %01000001
        .for (var i = 0; i < 10; i++) .byte 172, %01000001
        .byte 0, 0

//  Jump: a triangle sliding up.
jump:   .for (var i = 0; i < 14; i++) .byte 20 + i*4, %00010001
        .byte 0, 0

//  [KICK ASSEMBLER] .for writes the rows. PLAIN 6502 VERSION: type them,
//  e.g. laser: .byte 60,$21, 57,$21, 54,$21 ... 15,$21, 0,0

menuText:
        .byte 147
        .text "SOUND EFFECTS"
        .byte 13, 13
        .text " 1  LASER"
        .byte 13
        .text " 2  EXPLOSION"
        .byte 13
        .text " 3  COIN"
        .byte 13
        .text " 4  JUMP"
        .byte 13, 13
        .text " Q  QUIT"
        .byte 13, 0
//  (This text is printed with $ffd2, so it is PETSCII: Kick's default
//  .text encoding for upper case letters matches here, Lesson 9.)


//------------------------------------------------------------------------------
//  TRY THIS
//------------------------------------------------------------------------------
//  1. Make a "power up" effect: an arpeggio switching between three notes
//     every frame.
//  2. Add a third byte per row for the pulse width, and sweep it.
//  3. The KERNAL's IRQ runs at 60 per second, the screen at 50 (PAL).
//     Use a raster IRQ (Lesson 19) for exactly one row per frame.
//
//  NEXT LESSON: Lesson 43, "Music in an interrupt".
//==============================================================================
