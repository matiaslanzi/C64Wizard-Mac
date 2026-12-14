//==============================================================================
//  ASSEMBLY TUTORIAL  .  Part 6: Sprites  .  Lesson 36
//  Sprite collisions
//==============================================================================
//
//  WHAT YOU WILL SEE
//    A ship flies left and right across the screen. In its path float a
//    ball and a column of blocks. Whenever the ship touches the ball, the
//    border turns red; whenever it touches the blocks, the background
//    flashes. The words SPRITE and WALL light up at the top to show which.
//
//  WHAT YOU WILL LEARN
//    . the VIC-II's two collision registers, $d01e and $d01f
//    . that they latch: they remember a hit until you read them
//    . reading them once per frame, and testing one sprite's bit
//    . why collisions are "pixel perfect" for free
//
//==============================================================================

//  [KICK ASSEMBLER] BasicUpstart2, .const, .align, .encoding/.text.
//  PLAIN 6502 VERSION: hand-written stub, NAME = value, "* =" a multiple of
//  64 instead of .align 64, screen codes as .byte numbers.
BasicUpstart2(start)


//------------------------------------------------------------------------------
//  COLLISIONS
//------------------------------------------------------------------------------
//  While drawing, the VIC-II notices when a sprite's pixel lands on another
//  sprite's pixel, or on a pixel of the text/graphics (not the background
//  color). It sets that sprite's bit in:
//    $d01e  sprite-sprite collisions
//    $d01f  sprite-background collisions
//    https://commodorenavigator.com/memory-map.html#/addr/D01E
//    https://commodorenavigator.com/memory-map.html#/addr/D01F
//
//  The bits stay set until the CPU reads the register. Reading clears it.
//  So read each register ONCE per frame into a variable, then test the
//  variable as often as you like.
//
//  Only pixels that are set count. The empty corners of the 24 x 21 box
//  never collide: "pixel perfect" detection, with no maths at all.
//  (For multicolor sprites, color %01 does not count as a pixel for
//  background collisions.)

.const SPR_X      = $d000
.const SPR_Y      = $d001
.const SPR_ENABLE = $d015
.const SPR_MCOL   = $d01c
.const SPR_HITSPR = $d01e
.const SPR_HITBG  = $d01f
.const SPR_MC0    = $d025
.const SPR_MC1    = $d026
.const SPR_COL    = $d027
.const SPR_PTRS   = $07f8
.const RASTER     = $d012
.const BORDER     = $d020
.const BGCOL      = $d021
.const SCREEN     = $0400


start:
        lda #147
        jsr $ffd2

        ldx #5                  // the words SPRITE and WALL, dark for now
word1:  lda wordSprite, x
        sta SCREEN + 2, x
        lda #11
        sta $d800 + 2, x
        dex
        bpl word1
        ldx #3
word2:  lda wordWall, x
        sta SCREEN + 12, x
        lda #11
        sta $d800 + 12, x
        dex
        bpl word2

        ldx #8                  // a column of blocks at column 28
wall:   lda rowLo, x
        sta wallPtr
        lda rowHi, x
        sta wallPtr+1
        lda #160
        .byte $8d               // STA absolute: the address is in wallPtr
wallPtr: .word 0                // (self-modifying code, Lesson 47)
        inx
        cpx #17
        bne wall

        lda #ship / 64          // sprite 0: the ship
        sta SPR_PTRS
        lda #ball / 64          // sprite 1: the ball
        sta SPR_PTRS + 1
        lda #7
        sta SPR_COL
        lda #2
        sta SPR_COL + 1
        lda #1
        sta SPR_MC0
        lda #11
        sta SPR_MC1
        lda #%00000010
        sta SPR_MCOL
        lda #120                // ball position
        sta SPR_X + 2
        lda #110
        sta SPR_Y + 2
        lda #%00000011
        sta SPR_ENABLE

frame:  lda RASTER
        cmp #255
        bne frame

//  Move the ship: x goes 30 ... 250 and back; y drifts down and up so it
//  sometimes misses the ball.
        lda shipX
        clc
        adc dir
        sta shipX
        cmp #250
        bcc notRight
        lda #$ff                // -1: go left
        sta dir
notRight:
        lda shipX
        cmp #30
        bcs notLeft
        lda #1
        sta dir
        inc shipY               // a little lower each pass ...
        lda shipY
        cmp #150
        bcc notLeft
        lda #95                 // ... then back to the top
        sta shipY
notLeft:
        lda shipX
        sta SPR_X
        lda shipY
        sta SPR_Y

//  Read both registers ONCE, then test sprite 0's bit (bit 0).
        lda SPR_HITSPR
        sta hitSprite
        lda SPR_HITBG
        sta hitWall

        lda #14                 // normal colors unless something hit
        ldx #11
        ldy #6
        lsr hitSprite           // bit 0 into the carry
        bcc noSpriteHit
        lda #2                  // ship touched the ball: red border
        ldx #1
noSpriteHit:
        sta BORDER
        txa
        ldx #5
lightS: sta $d800 + 2, x
        dex
        bpl lightS

        ldx #11
        lsr hitWall
        bcc noWallHit
        ldy #4                  // ship touched the blocks: purple flash
        ldx #1
noWallHit:
        sty BGCOL
        txa
        ldx #3
lightW: sta $d800 + 12, x
        dex
        bpl lightW
        jmp frame

shipX:     .byte 30
shipY:     .byte 95
dir:       .byte 1
hitSprite: .byte 0
hitWall:   .byte 0

rowLo:  .fill 25, <(SCREEN + i*40 + 28)
rowHi:  .fill 25, >(SCREEN + i*40 + 28)

.encoding "screencode_upper"
wordSprite: .text "SPRITE"
wordWall:   .text "WALL"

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
ball:
        .byte 0, 60, 0
        .byte 0, 255, 0
        .byte 1, 127, 192
        .byte 13, 106, 240
        .byte 5, 90, 176
        .byte 5, 90, 176
        .byte 53, 90, 188
        .byte 57, 106, 172
        .byte 57, 106, 172
        .byte 58, 170, 172
        .byte 58, 170, 172
        .byte 58, 170, 172
        .byte 58, 170, 172
        .byte 58, 170, 172
        .byte 62, 170, 188
        .byte 14, 170, 176
        .byte 14, 170, 176
        .byte 15, 170, 240
        .byte 3, 255, 192
        .byte 0, 255, 0
        .byte 0, 60, 0
        .byte 0


//------------------------------------------------------------------------------
//  TRY THIS
//------------------------------------------------------------------------------
//  1. Read $d01e twice in a row and test the second value. Why does it
//     never see a hit?
//  2. Make the ship bounce back when it hits the wall.
//  3. Put a space in the middle of the wall: a gap to fly through.
//
//  NEXT LESSON: Lesson 37, "Sprite animation".
//==============================================================================
