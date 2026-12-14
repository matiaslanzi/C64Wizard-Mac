//==============================================================================
//  ASSEMBLY TUTORIAL  .  Part 6: Sprites  .  Lesson 35
//  Moving sprites with the joystick, and the 9th X bit
//==============================================================================
//
//  WHAT YOU WILL SEE
//    The ship on an empty screen. Joystick in port 2 flies it anywhere,
//    including the right-hand part of the screen past x = 255, smoothly at
//    50 moves a second. Fire makes it go twice as fast. RUN/STOP quits.
//
//  WHAT YOU WILL LEARN
//    . keeping a 16-bit x position and splitting it into $d000 + $d010
//    . moving once per frame: waiting for the raster beam
//    . reading the joystick bits (Lesson 11) and clamping to the screen
//
//==============================================================================

//  [KICK ASSEMBLER] BasicUpstart2, .const, .align.
//  PLAIN 6502 VERSION: hand-written stub, NAME = value, "* =" a multiple of
//  64 instead of .align 64.
BasicUpstart2(start)


//------------------------------------------------------------------------------
//  THE 9TH BIT
//------------------------------------------------------------------------------
//  The screen with its borders is 344+ pixels wide, but $d000 holds only
//  0-255. The 9th bit of every sprite's x lives in $d010, one bit per
//  sprite. Sprite 0's x = $d000 + 256 * (bit 0 of $d010).
//    https://commodorenavigator.com/memory-map.html#/addr/D010
//
//  So the program keeps x as a 16-bit number (posX, posX+1), and after
//  each move copies the low byte to $d000 and bit 0 of the high byte into
//  bit 0 of $d010, without touching the other 7 sprites' bits.
//
//  Visible range for an unexpanded sprite: x 24-320, y 50-229 (the whole
//  sprite inside the text area).

.const SPR0_X     = $d000
.const SPR0_Y     = $d001
.const SPR_XMSB   = $d010
.const SPR_ENABLE = $d015
.const SPR0_COL   = $d027
.const SPR_PTRS   = $07f8
.const RASTER     = $d012
.const JOY2       = $dc00   // https://commodorenavigator.com/memory-map.html#/addr/DC00
.const STOP_KEY   = $91     // the KERNAL's RUN/STOP flag: $7f when pressed
.const MIN_X      = 24
.const MAX_X      = 320
.const MIN_Y      = 50
.const MAX_Y      = 229


start:
        lda #147
        jsr $ffd2               // clear the screen
        lda #ship / 64
        sta SPR_PTRS
        lda #7
        sta SPR0_COL
        lda #1
        sta SPR_ENABLE

//------------------------------------------------------------------------------
//  The main loop: once per frame
//------------------------------------------------------------------------------
frame:
waitLine:
        lda RASTER              // wait for line 255: below the text area,
        cmp #255                // so the sprite never moves while it's
        bne waitLine            // being drawn

        lda #1                  // speed: 1 pixel, or 2 with fire
        sta speed
        lda JOY2
        and #%00010000          // bit 4: fire (0 = pressed)
        bne noFire
        asl speed
noFire:

//  Up and down: y is only 8 bits.
        lda JOY2
        and #%00000001          // up
        bne notUp
        lda posY
        sec
        sbc speed
        cmp #MIN_Y
        bcc notUp               // would go above the top: don't
        sta posY
notUp:
        lda JOY2
        and #%00000010          // down
        bne notDown
        lda posY
        clc
        adc speed
        cmp #MAX_Y + 1
        bcs notDown
        sta posY
notDown:

//  Left and right: 16-bit arithmetic (Lesson 13).
        lda JOY2
        and #%00000100          // left
        bne notLeft
        lda posX
        sec
        sbc speed
        sta newX
        lda posX+1
        sbc #0
        sta newX+1
        jsr clampAndKeep
notLeft:
        lda JOY2
        and #%00001000          // right
        bne notRight
        lda posX
        clc
        adc speed
        sta newX
        lda posX+1
        adc #0
        sta newX+1
        jsr clampAndKeep
notRight:

//  Write the position to the VIC-II.
        lda posY
        sta SPR0_Y
        lda posX
        sta SPR0_X              // low 8 bits
        lda SPR_XMSB
        and #%11111110          // clear sprite 0's 9th bit ...
        ldx posX+1
        beq msbDone
        ora #%00000001          // ... and set it if x >= 256
msbDone:
        sta SPR_XMSB

        lda STOP_KEY            // RUN/STOP pressed?
        cmp #$7f
        beq quit
        jmp frame               // "bne frame" would not reach: a branch can
                                // only jump 128 bytes back or 127 forward.
                                // The assembler says "jump distance is too
                                // far". The fix: branch over a JMP.
quit:   lda #0
        sta SPR_ENABLE
        rts


//  clampAndKeep: accept newX only if MIN_X <= newX <= MAX_X.
clampAndKeep:
        lda newX+1              // 16-bit compare: newX < MIN_X ?
        bne notTooSmall         // high byte > 0: big enough
        lda newX
        cmp #MIN_X
        bcc reject
notTooSmall:
        lda newX                // newX > MAX_X ?  (a 16-bit compare:
        cmp #<(MAX_X + 1)       // CMP on the low bytes, SBC on the high
        lda newX+1              // bytes; carry set means newX >= MAX_X+1)
        sbc #>(MAX_X + 1)
        bcs reject
        lda newX
        sta posX
        lda newX+1
        sta posX+1
reject: rts


posX:   .word 160
posY:   .byte 140
newX:   .word 0
speed:  .byte 1

.align 64
ship:
        .byte 0, 16, 0, 0, 56, 0, 0, 56, 0
        .byte 0, 124, 0, 0, 108, 0, 0, 68, 0
        .byte 0, 198, 0, 0, 254, 0, 0, 254, 0
        .byte 1, 255, 0, 3, 255, 128, 7, 255, 192
        .byte 15, 255, 224, 31, 255, 240, 63, 255, 248
        .byte 62, 254, 248, 60, 124, 120, 56, 56, 56
        .byte 48, 16, 24, 0, 68, 0, 0, 130, 0
        .byte 0


//------------------------------------------------------------------------------
//  TRY THIS
//------------------------------------------------------------------------------
//  1. Let the ship wrap around: past the right edge it comes back at the
//     left.
//  2. Add inertia: keep a speed that grows while the stick is held and
//     shrinks when it's let go.
//  3. Remove the wait for line 255. The ship now moves hundreds of times a
//     frame: too fast to control, and it may tear.
//
//  NEXT LESSON: Lesson 36, "Sprite collisions".
//==============================================================================
