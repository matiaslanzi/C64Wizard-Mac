//==============================================================================
//  ASSEMBLY TUTORIAL  .  Part 10: Projects  .  Lesson 60
//  A complete game: Meteor Run
//==============================================================================
//
//  WHAT YOU WILL SEE
//    A title screen. Press fire (joystick in port 2) to play: steer your
//    ship left and right at the bottom of the screen and dodge the falling
//    meteors. Every meteor you dodge scores a point, and every 10 points
//    they fall faster. Three hits and the game is over; the title screen
//    shows your score and the best score.
//
//  WHAT YOU WILL LEARN
//    . how a whole game is organised: set-up, states, one loop per frame
//    . syncing the game to the screen with a raster IRQ
//    . a score in BCD with SED/CLD, and why IRQs must be off meanwhile
//    . putting the earlier lessons together: sprites (33-37), joystick
//      (11), collisions (36), random numbers (17), sound (40, 42)
//
//==============================================================================

//  [KICK ASSEMBLER] BasicUpstart2, .const, .encoding/.text, .align, .fill.
//  PLAIN 6502 VERSION: hand-written stub, NAME = value, screen codes as
//  .byte numbers, "* =" a multiple of 64 for .align 64.
BasicUpstart2(start)


//------------------------------------------------------------------------------
//  THE PLAN
//------------------------------------------------------------------------------
//  A game is a loop that runs once per frame (50 times a second):
//        wait for the frame -> read the joystick -> move things ->
//        check collisions -> update the score -> back to the start
//  and a few STATES it moves between:
//        TITLE --fire--> PLAYING --3 hits--> GAME OVER --> TITLE
//  Each state is its own small loop below.
//
//  Waiting for the frame: a raster IRQ at line 250 (below the playfield)
//  sets a flag; the game loop waits for it. So the game runs at exactly
//  the screen's speed, and moves sprites while the beam is in the border
//  where nothing visible is drawn: no flicker.
//    https://commodorenavigator.com/memory-map.html#/addr/D012

.const VIC_CTRL1   = $d011
.const VIC_RASTER  = $d012
.const VIC_IRQ     = $d019
.const VIC_IRQMASK = $d01a
.const SPR_X       = $d000
.const SPR_Y       = $d001
.const SPR_XHI     = $d010
.const SPR_ENABLE  = $d015
.const SPR_HIT     = $d01e  // sprite-sprite collisions (Lesson 36)
.const SPR_COL     = $d027
.const SPR_PTRS    = $07f8
.const BORDER      = $d020
.const BACKGROUND  = $d021
.const SID         = $d400
.const RANDOM      = $d41b  // voice 3 noise (Lesson 17)
.const JOYSTICK    = $dc00  // port 2 (Lesson 11)
.const CIA1_ICR    = $dc0d
.const IRQ_VECTOR  = $0314
.const SCREEN      = $0400
.const METEORS     = 4      // sprites 1-4
.const PLAYER_Y    = 220


start:
        sei
        lda #%01111111          // raster IRQ instead of the timer one
        sta CIA1_ICR            // (Lesson 19)
        lda CIA1_ICR
        lda #<irq
        sta IRQ_VECTOR
        lda #>irq
        sta IRQ_VECTOR+1
        lda #1
        sta VIC_IRQMASK
        lda #250
        sta VIC_RASTER
        lda VIC_CTRL1
        and #%01111111
        sta VIC_CTRL1
        cli

        ldx #$18                // SID: silence, volume 15
        lda #0
sidClr: sta SID, x
        dex
        bpl sidClr
        lda #$ff                // voice 3: noise, fast, for RANDOM
        sta SID + 14
        sta SID + 15
        lda #%10000000
        sta SID + 18
        lda #%10001111          // volume 15, voice 3 not heard (bit 7)
        sta SID + 24

        lda #0
        sta BORDER
        sta BACKGROUND
        lda #shipData / 64      // sprite 0: the ship, 1-4: meteors
        sta SPR_PTRS
        lda #meteorData / 64
        ldx #METEORS
ptrs:   sta SPR_PTRS, x
        dex
        bne ptrs
        lda #7                  // yellow ship, grey meteors
        sta SPR_COL
        ldx #METEORS
mcol:   lda meteorColors - 1, x
        sta SPR_COL, x
        dex
        bne mcol
        lda #PLAYER_Y
        sta SPR_Y


//==============================================================================
//  STATE 1: TITLE
//==============================================================================
title:
        lda #0
        sta SPR_ENABLE
        lda #147
        jsr $ffd2
        lda #<titleText
        ldy #>titleText
        jsr printScreen
        jsr showScores
waitUp: jsr waitFrame           // fire released first ...
        lda JOYSTICK
        and #%00010000
        beq waitUp
waitFire:                       // ... then pressed
        jsr waitFrame
        lda JOYSTICK
        and #%00010000
        bne waitFire


//==============================================================================
//  STATE 2: PLAYING
//==============================================================================
newGame:
        lda #0
        sta score
        sta score + 1
        sta flash
        lda #3
        sta lives
        lda #1
        sta speed
        lda #<172               // the ship in the middle
        sta xLo
        lda #>172
        sta xHi
        jsr resetMeteors
        lda #147
        jsr $ffd2
        lda #%00011111          // sprites 0-4 on
        sta SPR_ENABLE
        lda SPR_HIT             // forget old collisions

gameLoop:
        jsr waitFrame
        jsr updateSprites       // first: the border is still being drawn
        jsr movePlayer
        jsr moveMeteors
        jsr checkHit
        jsr showScores
        lda flash               // a hit flashes the border for a while
        beq noFlash
        dec flash
        lda flash
        and #2
        sta BORDER              // 0 or 2: black or red
noFlash:
        lda lives
        bne gameLoop


//==============================================================================
//  STATE 3: GAME OVER
//==============================================================================
        lda #0
        sta BORDER
        lda #<overText
        ldy #>overText
        jsr printScreen
        lda score + 1           // a new best? (16-bit compare, BCD works
        cmp best + 1            //  the same as binary for this)
        bcc notBest
        bne newBest
        lda score
        cmp best
        bcc notBest
newBest:
        lda score
        sta best
        lda score + 1
        sta best + 1
notBest:
        ldx #150                // 3 seconds, then the title again
pause:  jsr waitFrame
        dex
        bne pause
        jmp title


//==============================================================================
//  THE FRAME IRQ
//==============================================================================
irq:    asl VIC_IRQ             // acknowledge
        inc frameFlag           // "a new frame has started"
        jmp $ea31               // keyboard etc. (Lesson 19)

waitFrame:
        lda #0
        sta frameFlag
wf:     lda frameFlag
        beq wf
        rts


//------------------------------------------------------------------------------
//  movePlayer: joystick left/right, 3 pixels a frame, kept on the screen
//------------------------------------------------------------------------------
movePlayer:
        lda JOYSTICK
        and #%00000100          // left (0 = pushed)
        bne notLeft
        lda xLo
        sec
        sbc #3
        sta xLo
        lda xHi
        sbc #0
        sta xHi
        bne notLeft             // 256+: fine
        lda xLo
        cmp #24                 // the left edge
        bcs notLeft
        lda #24
        sta xLo
notLeft:
        lda JOYSTICK
        and #%00001000          // right
        bne notRight
        lda xLo
        clc
        adc #3
        sta xLo
        lda xHi
        adc #0
        sta xHi
        beq notRight
        lda xLo                 // right edge: 320 = 256 + 64
        cmp #64
        bcc notRight
        lda #64
        sta xLo
notRight:
        rts


//------------------------------------------------------------------------------
//  moveMeteors: each falls; past the bottom it scores and starts again
//------------------------------------------------------------------------------
moveMeteors:
        ldx #METEORS
mm:     lda delay, x            // still waiting to start?
        beq falling
        dec delay, x
        jmp nextM
falling:
        lda yPos, x
        clc
        adc speed
        sta yPos, x
        cmp #250                // past the bottom?
        bcc nextM
        jsr newMeteor           // start again at the top ...
        jsr addPoint            // ... and score
nextM:  dex
        bne mm
        rts

//  newMeteor: meteor X back to the top, at a random x, after a short wait.
newMeteor:
        lda #20
        sta yPos, x
        lda RANDOM              // x = 24 + 0..255
        clc
        adc #24
        sta xLo, x
        lda #0
        adc #0
        sta xHi, x
        lda RANDOM              // wait 0-31 frames
        and #31
        sta delay, x
        rts

resetMeteors:
        ldx #METEORS
rm:     jsr newMeteor
        txa                     // spread them out: meteor n waits n*25
        asl                     // frames more
        asl
        asl
        sta tmp
        asl
        adc tmp
        adc delay, x
        sta delay, x
        dex
        bne rm
        rts


//------------------------------------------------------------------------------
//  addPoint: score + 1 in BCD, faster every 10 points, a little blip
//------------------------------------------------------------------------------
//  BCD ("binary coded decimal"): each 4 bits hold one decimal digit, so
//  $0123 means 123 and printing is easy: one hex digit = one decimal
//  digit. In decimal mode (SED) the 6502's ADC and SBC count in BCD:
//  $09 + 1 = $10.
//  The KERNAL's IRQ routine doesn't switch decimal mode off, and an IRQ
//  in the middle would do its own sums in BCD: wrong. So SEI first.
addPoint:
        sei
        sed
        lda score
        clc
        adc #1
        sta score
        lda score + 1
        adc #0
        sta score + 1
        cld
        cli
        lda score               // every 10 points (low digit 0): faster
        and #$0f
        bne blip
        lda speed
        cmp #6
        bcs blip
        inc speed
blip:   lda #$00                // voice 1: a short high triangle blip
        sta SID + 5             // attack 0, decay 0
        lda #$09                // sustain 0, release 9
        sta SID + 6
        lda #60
        sta SID + 1
        lda #%00010001          // triangle, gate on ...
        sta SID + 4
        lda #%00010000          // ... and off: it fades
        sta SID + 4
        rts


//------------------------------------------------------------------------------
//  checkHit: did the ship touch a meteor?
//------------------------------------------------------------------------------
checkHit:
        lda SPR_HIT             // reading clears it (Lesson 36)
        and #%00000001          // the ship was involved?
        beq noHit
        lda flash               // still flashing from the last hit: the
        bne noHit               // player gets a moment to escape
        dec lives
        lda #50
        sta flash
        lda #$0a                // voice 1: noise, a crash
        sta SID + 6
        lda #8
        sta SID + 1
        lda #%10000001
        sta SID + 4
        lda #%10000000
        sta SID + 4
        jsr resetMeteors
noHit:  rts


//------------------------------------------------------------------------------
//  updateSprites: positions to the VIC-II, with the 9th x bits
//------------------------------------------------------------------------------
updateSprites:
        lda #0
        sta hiBits
        ldx #METEORS            // sprites 4 ... 0
us:     txa
        asl
        tay                     // Y = 2X: the x/y register pair
        lda xLo, x
        sta SPR_X, y
        lda xHi, x
        lsr                     // bit 0 -> carry -> into hiBits
        rol hiBits
        cpx #0
        beq us1                 // the ship's y never changes
        lda delay, x
        beq onScreen
        lda #0                  // waiting: hide it above the screen
        beq setY
onScreen:
        lda yPos, x
setY:   sta SPR_Y, y
us1:    dex
        bpl us
        lda hiBits              // ROL put sprite 4 first: shift it all
        sta SPR_XHI             // to bits 4 ... 0, exactly right
        rts


//------------------------------------------------------------------------------
//  showScores: SCORE, LIVES and BEST on the top line
//------------------------------------------------------------------------------
showScores:
        ldx #0
        lda score + 1
        jsr bcdOut
        lda score
        jsr bcdOut
        lda lives               // one digit, after "LIVES "
        ora #48
        sta SCREEN + 20
        ldx #27
        lda best + 1
        jsr bcdOut
        lda best
        jsr bcdOut
        jmp printLabels

//  bcdOut: the two digits of A at SCREEN + 6 + X, X += 2.
bcdOut: pha
        lsr
        lsr
        lsr
        lsr
        ora #48                 // screen code of "0" + digit
        sta SCREEN + 6, x
        pla
        and #$0f
        ora #48
        sta SCREEN + 7, x
        inx
        inx
        rts

printLabels:                    // the words of the top line: its
        ldx #39                 // spaces are skipped, so the digits
pl:     lda topLine, x          // written above stay
        cmp #32
        beq skipL
        sta SCREEN, x
skipL:  dex
        bpl pl
        ldx #39
        lda #1                  // white text
col:    sta $d800, x
        dex
        bpl col
        rts

//  printScreen: screen-code text at A/Y: pairs of (offset low, offset
//  high, text ..., 0), ended by $ff.
printScreen:
        sta src + 1
        sty src + 2
next:   jsr getByte
        cmp #$ff
        beq printed
        sta dst + 1
        jsr getByte
        clc
        adc #>SCREEN
        sta dst + 2
        ldx #0
chars:  jsr getByte
        beq next
dst:    sta $ffff, x
        inx
        bne chars
printed:
        rts
getByte:
src:    lda $ffff
        inc src + 1
        bne gb
        inc src + 2
gb:     cmp #0                  // the INCs changed the flags: set Z
        rts                     // from A again, for the BEQs above


//------------------------------------------------------------------------------
//  Variables. Index 0 is the ship, 1-4 the meteors.
//------------------------------------------------------------------------------
xLo:       .fill 5, 0
xHi:       .fill 5, 0
yPos:      .fill 5, 0
delay:     .fill 5, 0
score:     .word 0              // BCD: $0123 = 123
best:      .word 0
lives:     .byte 0
speed:     .byte 0
flash:     .byte 0
frameFlag: .byte 0
hiBits:    .byte 0
tmp:       .byte 0
meteorColors: .byte 15, 12, 11, 15

.encoding "screencode_upper"
topLine:   .text "SCORE         LIVES         BEST        "
titleText: .word 9 * 40 + 15
           .text "METEOR RUN"
           .byte 0
           .word 12 * 40 + 8
           .text "STEER WITH THE JOYSTICK"
           .byte 0
           .word 13 * 40 + 9
           .text "IN PORT 2. DODGE!"
           .byte 0
           .word 16 * 40 + 14
           .text "PRESS FIRE"
           .byte 0, $ff
overText:  .word 11 * 40 + 15
           .text "GAME OVER"
           .byte 0, $ff


//------------------------------------------------------------------------------
//  Sprite shapes
//------------------------------------------------------------------------------
.align 64
shipData:
        .byte 0, 16, 0, 0, 56, 0, 0, 56, 0
        .byte 0, 124, 0, 0, 108, 0, 0, 68, 0
        .byte 0, 198, 0, 0, 254, 0, 0, 254, 0
        .byte 1, 255, 0, 3, 255, 128, 7, 255, 192
        .byte 15, 255, 224, 31, 255, 240, 63, 255, 248
        .byte 62, 254, 248, 60, 124, 120, 56, 56, 56
        .byte 48, 16, 24, 0, 68, 0, 0, 130, 0
        .byte 0
meteorData:
        .byte 0, 252, 0, 3, 255, 0, 15, 63, 192
        .byte 31, 159, 224, 63, 255, 208, 63, 63, 240
        .byte 127, 115, 248, 127, 255, 184, 126, 127, 240
        .byte 127, 255, 250, 63, 207, 240, 63, 189, 240
        .byte 31, 255, 248, 15, 255, 192, 3, 255, 0
        .byte 0, 248, 0, 0, 0, 0, 0, 0, 0
        .byte 0, 0, 0, 0, 0, 0, 0, 0, 0
        .byte 0


//------------------------------------------------------------------------------
//  TRY THIS
//------------------------------------------------------------------------------
//  1. Add a fifth meteor (sprite 5): METEORS = 5, and make the tables 6
//     entries long.
//  2. Let the ship move up and down too, between y 150 and 229.
//  3. Play Lesson 43's tune during the title screen: call its play
//     routine from the IRQ.
//  4. Save the best score to disk (Lesson 49) when it changes.
//
//  NEXT LESSON: Lesson 61, "A demo intro".
//==============================================================================
