//==============================================================================
//  ASSEMBLY TUTORIAL  .  Part 6: Sprites  .  Lesson 34
//  Multicolor, expanded and behind the text
//==============================================================================
//
//  WHAT YOU WILL SEE
//    A screen full of text, and five sprites on it: the hires ship, a
//    three-color ball, a ship twice as wide, a ship twice as tall, and a
//    big ball (both doubled) that passes BEHIND the letters.
//
//  WHAT YOU WILL LEARN
//    . multicolor sprites: $d01c and the shared colors $d025/$d026
//    . doubling width ($d01d) and height ($d017)
//    . sprite-to-text priority ($d01b)
//    . the fixed priority between sprites: sprite 0 is always in front
//
//==============================================================================

//  [KICK ASSEMBLER] BasicUpstart2, .const, .align, .encoding/.text.
//  PLAIN 6502 VERSION: hand-written stub, NAME = value, and a "* =" with an
//  address that is a multiple of 64 instead of .align 64.
BasicUpstart2(start)


//------------------------------------------------------------------------------
//  MULTICOLOR SPRITES
//------------------------------------------------------------------------------
//  Like multicolor characters (Lesson 28): pixels pair up, 12 x 21 double
//  wide pixels, and each pair picks a color:
//    %00  transparent
//    %01  shared color 0, $d025
//    %10  the sprite's own color, $d027 + n
//    %11  shared color 1, $d026
//  $d01c, one bit per sprite, turns it on.
//    https://commodorenavigator.com/memory-map.html#/addr/D01C
//
//  EXPANSION: $d01d doubles the width, $d017 the height. Same data, just
//  bigger, blockier pixels.
//    https://commodorenavigator.com/memory-map.html#/addr/D017
//
//  PRIORITY: a 1 bit in $d01b puts that sprite BEHIND the text's pixels
//  (but still in front of the background color).
//    https://commodorenavigator.com/memory-map.html#/addr/D01B
//  Between sprites, the lower number is always in front.

.const SPR_X      = $d000   // + 2*n
.const SPR_Y      = $d001   // + 2*n
.const SPR_ENABLE = $d015
.const SPR_EXP_Y  = $d017
.const SPR_PRIO   = $d01b
.const SPR_MCOL   = $d01c
.const SPR_EXP_X  = $d01d
.const SPR_MC0    = $d025
.const SPR_MC1    = $d026
.const SPR_COL    = $d027   // + n
.const SPR_PTRS   = $07f8


start:
        jsr fillText

        ldx #0                  // pointers, positions and colors from
setup:  lda pointers, x         // tables: one entry per sprite
        sta SPR_PTRS, x
        lda colors, x
        sta SPR_COL, x
        txa
        asl                     // x and y registers come in pairs: 2*n
        tay
        lda xs, x
        sta SPR_X, y
        lda ys, x
        sta SPR_Y, y
        inx
        cpx #5
        bne setup

        lda #1                  // the shared colors: white shine ...
        sta SPR_MC0
        lda #11                 // ... and a dark grey rim
        sta SPR_MC1

        lda #%00010010          // sprites 1 and 4 are multicolor (balls)
        sta SPR_MCOL
        lda #%00010100          // sprites 2 and 4: double width
        sta SPR_EXP_X
        lda #%00011000          // sprites 3 and 4: double height
        sta SPR_EXP_Y
        lda #%00010000          // sprite 4 behind the text
        sta SPR_PRIO
        lda #%00011111          // sprites 0-4 on
        sta SPR_ENABLE
        rts

//               ship     ball     wide     tall     big ball
pointers: .byte  ship/64, ball/64, ship/64, ship/64, ball/64
//        (block number = address / 64, Lesson 33)
colors:  .byte        7,       2,       5,      13,       4
xs:       .byte       40,      90,     130,     200,     250
ys:       .byte       80,      80,      80,      80,     150


//------------------------------------------------------------------------------
//  fillText: the screen full of letters, so you can see the priority
//------------------------------------------------------------------------------
fillText:
        ldx #0
fill:   txa
        and #15
        tay
        lda pattern, y
        sta $0400, x
        sta $0500, x
        sta $0600, x
        sta $06e8, x
        lda #14
        sta $d800, x
        sta $d900, x
        sta $da00, x
        sta $dae8, x
        inx
        bne fill
        rts

.encoding "screencode_upper"
pattern: .text "SPRITES ON TOP! "


//------------------------------------------------------------------------------
//  Sprite data. .align 64 moves to the next multiple of 64.
//------------------------------------------------------------------------------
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
ball:   // multicolor: read the bits in pairs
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
//  1. Move the big ball over sprite 0 (the ship). Who is in front? Swap
//     their numbers.
//  2. Make the ship multicolor too. Why does it look strange? (Its data
//     was drawn for single pixels.)
//  3. Change $d025 and $d026 in a loop: every multicolor sprite changes
//     at once.
//
//  NEXT LESSON: Lesson 35, "Moving sprites with the joystick".
//==============================================================================
