//==============================================================================
//  ASSEMBLY TUTORIAL  .  Part 3: Maths and data  .  Lesson 17
//  Random numbers with the SID noise channel
//==============================================================================
//
//  WHAT YOU WILL SEE
//    Colored confetti filling the screen at random places, faster than you
//    can follow. Hold SPACE and the confetti comes from a second random
//    generator, written in software, instead of the SID.
//
//  WHAT YOU WILL LEARN
//    . using the SID's voice 3 noise as a free random number source
//    . reading it through $d41b, without making a sound
//    . a software generator (a linear feedback shift register) for when the
//      SID is busy playing music
//    . picking a random number in a range
//
//==============================================================================

//  [KICK ASSEMBLER] BasicUpstart2, .const (Lesson 3).
//  PLAIN 6502 VERSION: hand-written stub (Lesson 2) and NAME = value.
BasicUpstart2(start)

.const SCREEN = $0400   // https://commodorenavigator.com/memory-map.html#/zone/screen
.const COLOR  = $d800   // https://commodorenavigator.com/memory-map.html#/zone/color
.const PTR    = $fb     // ($fb/$fc)
.const CPTR   = $fd     // ($fd/$fe)

//  SID voice 3 registers. The whole SID: https://commodorenavigator.com/memory-map.html#/zone/sid
.const V3_FREQ_LO = $d40e   // https://commodorenavigator.com/memory-map.html#/addr/D40E
.const V3_FREQ_HI = $d40f   // https://commodorenavigator.com/memory-map.html#/addr/D40F
.const V3_CONTROL = $d412   // waveform + gate: https://commodorenavigator.com/memory-map.html#/addr/D412
.const V3_OSC     = $d41b   // read: voice 3's waveform output right now
                            // https://commodorenavigator.com/memory-map.html#/addr/D41B
.const CIA1_PRA   = $dc00
.const CIA1_PRB   = $dc01


//------------------------------------------------------------------------------
//  THE SID AS A RANDOM NUMBER GENERATOR
//------------------------------------------------------------------------------
//  Each SID voice can play a "noise" waveform: a stream of random values,
//  used for drums and explosions. $d41b lets the CPU read voice 3's output
//  at any moment. Set voice 3 to noise at the highest frequency and every
//  read gives a new random byte.
//
//  It makes no sound as long as the volume ($d418) is 0, or voice 3 is
//  switched off from the output (bit 7 of $d418), and the gate bit is off.
//  The oscillator runs anyway, which is all we need.


start:
        lda #$ff                // highest frequency: the values change
        sta V3_FREQ_LO          // fastest
        sta V3_FREQ_HI
        lda #%10000000          // bit 7: noise waveform. Gate (bit 0) off:
        sta V3_CONTROL          // silent, but running
        sei                     // we read the keyboard directly (Lesson 11)
        lda #0
        sta $d020
        sta $d021

//------------------------------------------------------------------------------
//  THE MAIN LOOP: one piece of confetti per round
//------------------------------------------------------------------------------

loop:
        lda #%01111111          // keyboard row 7 ...
        sta CIA1_PRA
        lda CIA1_PRB
        and #%00010000          // ... column 4: SPACE
        beq useSoftware         // pressed: use the software generator

        jsr sidRandom           // A = random byte, from the SID
        jmp gotRandom
useSoftware:
        jsr lfsrRandom          // A = random byte, from software
gotRandom:

//  A random cell 0-999. One byte only reaches 255, so: the random byte
//  picks one of four 250-cell blocks with its low 2 bits, and a second
//  random byte gives the cell inside the block, if it's below 250.

        and #3
        tax                     // X = which quarter of the screen
retry:
        jsr pick
        cmp #250
        bcs retry               // 250-255: try again (keeps it fair)
        clc
        adc quarterLo, x
        sta PTR
        sta CPTR
        lda quarterHi, x
        adc #0
        sta PTR+1
        clc
        adc #>(COLOR - SCREEN)
        sta CPTR+1

        ldy #0
        jsr pick
        and #%00111111          // one of 64 screen codes ...
        ora #%01000000          // ... from 64-127: the graphic symbols
        sta (PTR), y
        jsr pick
        and #15                 // a random color 0-15
        bne notBlack
        lda #1                  // (0 is black on black: use white)
notBlack:
        sta (CPTR), y
        jmp loop

//  pick: a random byte from whichever generator SPACE chose
pick:
        lda CIA1_PRB
        and #%00010000
        beq lfsrRandom          // JMP-like: lfsrRandom's RTS returns for us
        // fall through to sidRandom

//------------------------------------------------------------------------------
//  sidRandom: A = random byte from SID voice 3
//------------------------------------------------------------------------------
sidRandom:
        lda V3_OSC
        rts

//------------------------------------------------------------------------------
//  lfsrRandom: A = random byte, no hardware needed
//------------------------------------------------------------------------------
//  An 8-bit "linear feedback shift register": shift left; if a 1 fell out,
//  EOR with a magic constant ($1d). It runs through all 255 values except
//  0 in a scrambled order before it repeats. Good enough for games, tiny,
//  and it never touches the SID, so it works while music plays.
//  The seed must never be 0, or it stays 0 forever.

lfsrRandom:
        lda seed
        asl
        bcc noEor
        eor #$1d
noEor:
        sta seed
        rts

seed:   .byte $a5


//------------------------------------------------------------------------------
//  Data
//------------------------------------------------------------------------------
//  The start of each 250-cell quarter of the screen.
quarterLo:  .byte <SCREEN, <(SCREEN+250), <(SCREEN+500), <(SCREEN+750)
quarterHi:  .byte >SCREEN, >(SCREEN+250), >(SCREEN+500), >(SCREEN+750)


//------------------------------------------------------------------------------
//  A RANDOM NUMBER IN A RANGE
//------------------------------------------------------------------------------
//  For 0 to 2^n - 1 (0-3, 0-15, 0-63 ...): AND with 2^n - 1. Exact and fair.
//  For other ranges, 0 to N-1: take a byte, and if it's N or more, take
//  another ("retry" above). Or multiply: (random x N) / 256, which is the
//  high byte of multiply8 from Lesson 14. Tiny bias, no retries.


//------------------------------------------------------------------------------
//  NOT QUITE RANDOM
//------------------------------------------------------------------------------
//  Look closely at the SID confetti: you may see streaks and patterns.
//  The noise output only moves on every few cycles, so two reads close
//  together give related values. Games often combine both generators:
//  "jsr lfsrRandom / eor V3_OSC" is cheap and much better mixed.


//------------------------------------------------------------------------------
//  TRY THIS
//------------------------------------------------------------------------------
//  1. Turn the volume up ($d418 = 15) and set the gate bit ($d412 = $81):
//     now you can hear the random numbers.
//  2. Roll a die: a number from 1 to 6 on the screen each time you press a
//     key. Use the retry method with N = 6.
//  3. Change the LFSR constant $1d to $1c and hold SPACE. The pattern
//     repeats far sooner: only some constants give all 255 values.
//
//  This is the end of Part 3. NEXT: Part 4, "Interrupts and timing",
//  starting with Lesson 18, "What an interrupt is".
//==============================================================================
