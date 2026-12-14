//==============================================================================
//  ASSEMBLY TUTORIAL  .  Part 5: VIC-II graphics  .  Lesson 27
//  Custom character sets
//==============================================================================
//
//  WHAT YOU WILL SEE
//    The normal screen, but now the letters A to E are little pictures: a
//    heart, a ghost, a key, a door and a brick wall. A row of bricks along
//    the bottom, and the ghost and key in a small "game" scene.
//
//  WHAT YOU WILL LEARN
//    . the 8-byte layout of a character
//    . copying the character ROM to RAM (it hides under the I/O chips)
//    . pointing the VIC-II at your own characters with $d018
//    . writing pixels in binary with %
//
//==============================================================================

//  [KICK ASSEMBLER] BasicUpstart2, .const, .encoding/.text (Lessons 3, 6).
//  PLAIN 6502 VERSION: hand-written stub, NAME = value, screen codes typed
//  as .byte numbers. Binary numbers with % work in nearly every assembler.
BasicUpstart2(start)


//------------------------------------------------------------------------------
//  HOW A CHARACTER IS STORED
//------------------------------------------------------------------------------
//  Each character is 8 x 8 pixels: 8 bytes, one per row, the leftmost
//  pixel in bit 7. The VIC-II looks up screen code N at charset + N * 8.
//  A whole set of 256 characters is 2 KB.
//
//  Normally the VIC-II reads the character ROM. It sits at $d000-$dfff,
//  "under" the I/O chips: the CPU only sees it with $01 = $33 (Lesson 22).
//    https://commodorenavigator.com/memory-map.html#/zone/char
//
//  $d018, bits 1-3, tell the VIC-II where the characters are, in 2 KB
//  steps inside its 16 KB bank (Lesson 29 explains the bank):
//    %xxxx010x = $1000 (the ROM, as the VIC-II sees it: upper case)
//    %xxxx011x = $1800 (ROM, lower case)
//    %xxxx110x = $3000 (RAM: ours)
//  Bits 4-7 say where the screen is: %0001 = $0400.
//    https://commodorenavigator.com/memory-map.html#/addr/D018

.const CHARSET  = $3000
.const SCREEN   = $0400
.const COLOR   = $d800
.const VIC_MEM  = $d018
.const PORT     = $01
.const SRC      = $fb       // two zero-page pointers
.const DST      = $fd


start:
//------------------------------------------------------------------------------
//  Step 1: copy the 2 KB upper case set from ROM to $3000
//------------------------------------------------------------------------------
//  SEI first: with $01 = $33 the I/O chips are gone, and the KERNAL's IRQ
//  could not reach the CIA or the keyboard.

        sei
        lda #$33                // character ROM in at $d000
        sta PORT

        lda #<$d000
        sta SRC
        lda #>$d000
        sta SRC+1
        lda #<CHARSET
        sta DST
        lda #>CHARSET
        sta DST+1
        ldx #8                  // 8 pages of 256 bytes = 2 KB
        ldy #0
copy:   lda (SRC), y
        sta (DST), y
        iny
        bne copy
        inc SRC+1               // next page
        inc DST+1
        dex
        bne copy

        lda #$37                // everything back to normal
        sta PORT
        cli

//------------------------------------------------------------------------------
//  Step 2: our own pictures over A to E (screen codes 1 to 5)
//------------------------------------------------------------------------------
        ldx #0
newChars:
        lda shapes, x
        sta CHARSET + 1*8, x    // A is screen code 1: CHARSET + 8
        inx
        cpx #5*8
        bne newChars

//------------------------------------------------------------------------------
//  Step 3: switch the VIC-II to our set
//------------------------------------------------------------------------------
        lda VIC_MEM
        and #%11110001          // clear the charset bits
        ora #%00001100          // $3000
        sta VIC_MEM

//------------------------------------------------------------------------------
//  Step 4: draw a scene with the new characters
//------------------------------------------------------------------------------
        lda #147                // clear the screen with the KERNAL
        jsr $ffd2

        ldx #39
bricks:
        lda #5                  // E = the brick
        sta SCREEN + 22*40, x
        lda #8                  // orange
        sta COLOR + 22*40, x
        dex
        bpl bricks

        ldx #0
scene:
        lda sceneText, x
        sta SCREEN + 10*40 + 6, x
        lda sceneColors, x
        sta COLOR + 10*40 + 6, x
        inx
        cpx #sceneColors - sceneText
        bne scene

        ldx #0
title:
        lda titleText, x
        sta SCREEN + 2*40 + 4, x
        lda #1
        sta COLOR + 2*40 + 4, x
        inx
        cpx #titleColors - titleText
        bne title

        rts


//------------------------------------------------------------------------------
//  The shapes, drawn in binary: 1 = pixel on
//------------------------------------------------------------------------------
shapes:
        .byte %01100110         // A: a heart
        .byte %11111111
        .byte %11111111
        .byte %11111111
        .byte %01111110
        .byte %00111100
        .byte %00011000
        .byte %00000000

        .byte %00111100         // B: a ghost
        .byte %01111110
        .byte %11011011
        .byte %11011011
        .byte %11111111
        .byte %11111111
        .byte %11111111
        .byte %10101010

        .byte %00111000         // C: a key
        .byte %01000100
        .byte %01000100
        .byte %00111000
        .byte %00010000
        .byte %00011000
        .byte %00010000
        .byte %00011000

        .byte %01111110         // D: a door
        .byte %01000010
        .byte %01000010
        .byte %01000010
        .byte %01000110
        .byte %01000010
        .byte %01000010
        .byte %01111110

        .byte %11111111         // E: bricks
        .byte %00100000
        .byte %00100000
        .byte %11111111
        .byte %00000100
        .byte %00000100
        .byte %11111111
        .byte %00000000


//------------------------------------------------------------------------------
//  Screen data. The letters A-E now show our pictures, so the title is
//  written with other letters only. Even READY. changes, when the program
//  ends: R, heart, brick, heart, door, Y.
//------------------------------------------------------------------------------
.encoding "screencode_upper"
sceneText:
        .text "B    C    D   AAA"
sceneColors:
        .byte 3,0,0,0,0,7,0,0,0,0,9,0,0,0,2,2,2
titleText:
        .text "MY TINY TOWN"
titleColors:


//------------------------------------------------------------------------------
//  TRY THIS
//------------------------------------------------------------------------------
//  1. Type on the screen after the program ends: every A, B, C, D, E is
//     now a picture. Type "BEAD" for a tiny scene.
//  2. Turn the zero into a zero with a slash: screen code 48.
//  3. Copy the lower case set instead (ROM $d800) and change the charset
//     bits to match.
//  4. C64Wizard has a character set editor: draw there and export the
//     bytes.
//
//  NEXT LESSON: Lesson 28, "Multicolor and extended color characters".
//==============================================================================
