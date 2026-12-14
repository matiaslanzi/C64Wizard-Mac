//==============================================================================
//  ASSEMBLY TUTORIAL  .  Part 6: Sprites  .  Lesson 33
//  Your first sprite
//==============================================================================
//
//  WHAT YOU WILL SEE
//    A yellow spaceship in the middle of the screen, on top of the text.
//    The program returns to BASIC; the sprite stays where it is.
//
//  WHAT YOU WILL LEARN
//    . what a sprite is: a 24 x 21 picture the VIC-II draws by itself
//    . the 63 bytes of sprite data, and where they must be in memory
//    . the sprite pointers at the end of the screen ($07f8-$07ff)
//    . switching a sprite on, placing it and coloring it
//
//==============================================================================

//  [KICK ASSEMBLER] BasicUpstart2, .const, "* = address" and .align.
//  PLAIN 6502 VERSION: hand-written stub, NAME = value. Setting the
//  address with "* = $2000" works in almost every assembler (ACME uses
//  "* = $2000" too, ca65 uses .org or a linker segment).
BasicUpstart2(start)


//------------------------------------------------------------------------------
//  SPRITES
//------------------------------------------------------------------------------
//  The VIC-II has 8 sprites (also called MOBs, "movable object blocks").
//  Each one is a 24 x 21 pixel picture that it draws over (or under) the
//  screen, at any position, without the CPU drawing anything. Moving a
//  sprite = changing two numbers.
//
//  The picture: 21 rows of 3 bytes = 63 bytes, leftmost pixel in bit 7 of
//  the first byte. It lives in a 64-byte block somewhere in the VIC-II's
//  16 KB bank (Lesson 29). The block number is address / 64.
//
//  The pointer: the last 8 bytes of the screen, $07f8-$07ff, hold the block
//  number of sprites 0-7. (They move with the screen: screen + $3f8.)
//    https://commodorenavigator.com/memory-map.html#/addr/7F8
//
//  The registers:
//    $d000/$d001  sprite 0 x and y   ($d002/$d003 sprite 1, and so on)
//    $d015        sprite enable, one bit per sprite
//    $d027        sprite 0 color    ($d028 ... $d02e sprites 1-7)
//    https://commodorenavigator.com/memory-map.html#/addr/D000
//    https://commodorenavigator.com/memory-map.html#/addr/D015
//
//  Coordinates: x = 24, y = 50 is the top left of the text area. A sprite
//  at x = 0 is hidden behind the left border. The middle of the screen is
//  about x = 172 - 12, y = 150 - 10 (minus half the sprite).

.const SPR0_X     = $d000
.const SPR0_Y     = $d001
.const SPR_ENABLE = $d015
.const SPR0_COL   = $d027
.const SPR_PTRS   = $07f8
.const SHIP_BLOCK = ship / 64   // $2000 / 64 = $80 = 128


start:
        lda #SHIP_BLOCK         // 1. the pointer: "sprite 0 shows block 128"
        sta SPR_PTRS
        lda #160                // 2. the position
        sta SPR0_X
        lda #140
        sta SPR0_Y
        lda #7                  // 3. the color: yellow
        sta SPR0_COL
        lda #%00000001          // 4. switch on sprite 0
        sta SPR_ENABLE
        rts


//------------------------------------------------------------------------------
//  The picture, at $2000: a multiple of 64, inside bank 0, and not in
//  $1000-$1fff (the VIC-II sees the character ROM there, Lesson 29).
//------------------------------------------------------------------------------
* = $2000 "Sprite data"
ship:
        .byte %00000000, %00010000, %00000000
        .byte %00000000, %00111000, %00000000
        .byte %00000000, %00111000, %00000000
        .byte %00000000, %01111100, %00000000
        .byte %00000000, %01101100, %00000000
        .byte %00000000, %01000100, %00000000
        .byte %00000000, %11000110, %00000000
        .byte %00000000, %11111110, %00000000
        .byte %00000000, %11111110, %00000000
        .byte %00000001, %11111111, %00000000
        .byte %00000011, %11111111, %10000000
        .byte %00000111, %11111111, %11000000
        .byte %00001111, %11111111, %11100000
        .byte %00011111, %11111111, %11110000
        .byte %00111111, %11111111, %11111000
        .byte %00111110, %11111110, %11111000
        .byte %00111100, %01111100, %01111000
        .byte %00111000, %00111000, %00111000
        .byte %00110000, %00010000, %00011000
        .byte %00000000, %01000100, %00000000
        .byte %00000000, %10000010, %00000000
        .byte 0                 // byte 64: unused, pads the block


//------------------------------------------------------------------------------
//  TRY THIS
//------------------------------------------------------------------------------
//  1. From BASIC, POKE 53248,24 and POKE 53249,50: the top left corner.
//     Then POKE 53249,30: the ship slides under the top border.
//  2. Switch on sprite 1 too, using the same picture: store 128 in $07f9
//     and set its position in $d002/$d003.
//  3. Draw the ship upside down by reversing the order of the rows.
//  4. C64Wizard has a sprite editor: draw there and export the bytes.
//
//  NEXT LESSON: Lesson 34, "Multicolor, expanded and behind the text".
//==============================================================================
