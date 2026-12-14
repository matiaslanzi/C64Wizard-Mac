//==============================================================================
//  ASSEMBLY TUTORIAL  .  Part 2: Screen and keyboard  .  Lesson 8
//  Screen RAM and color RAM
//==============================================================================
//
//  WHAT YOU WILL SEE
//    The whole screen fills with all 256 characters of the C64's character
//    set, in cycling colors. Press SPACE to switch between
//    the upper case / graphics set and the lower case set.
//
//  WHAT YOU WILL LEARN
//    . how the 40 x 25 screen maps to 1000 bytes of screen RAM
//    . screen codes, and why they are not the same as PETSCII
//    . color RAM: 1000 "nibbles", one color per character cell
//    . filling 1000 bytes with an 8-bit index register
//    . switching character sets with $d018
//
//==============================================================================

//  [KICK ASSEMBLER] BasicUpstart2 and .const (Lesson 3).
//  PLAIN 6502 VERSION: the hand-written stub from Lesson 2, and NAME = value.
BasicUpstart2(start)

.const SCREEN = $0400   // https://commodorenavigator.com/memory-map.html#/zone/screen
.const COLOR  = $d800   // https://commodorenavigator.com/memory-map.html#/zone/color
.const VMCSB  = $d018   // VIC-II memory setup: where screen and charset are
                        // https://commodorenavigator.com/memory-map.html#/addr/D018
.const BORDER = $d020   // https://commodorenavigator.com/memory-map.html#/addr/D020
.const BGCOL  = $d021   // https://commodorenavigator.com/memory-map.html#/addr/D021
.const GETIN  = $ffe4   // KERNAL: get a key (Lesson 10)
                        // https://commodorenavigator.com/memory-map.html#/addr/FFE4


//------------------------------------------------------------------------------
//  THE SCREEN IN MEMORY
//------------------------------------------------------------------------------
//  The screen is 40 columns by 25 rows = 1000 cells. Screen RAM holds one
//  byte per cell, row after row:
//
//      row 0:   $0400 ... $0427      (40 bytes)
//      row 1:   $0428 ... $044f
//      ...
//      row 24:  $07c0 ... $07e7
//
//  So the cell at column C, row R is at  SCREEN + R*40 + C.
//  (The last 24 bytes, $07e8-$07ff, are not shown. Lesson 33 uses them.)
//
//  The byte is a SCREEN CODE: the number of the picture in the character
//  set. Screen code 1 is "A", 0 is "@", 32 is a space. 128-255 are the same
//  characters in reverse. PETSCII, the code PRINT uses, numbers things
//  differently: "A" is 65 in PETSCII. Never mix them up.
//
//  COLOR RAM at $d800 has exactly the same layout. Only the low 4 bits of
//  each byte exist (colors 0-15); reading the high 4 bits gives garbage.


start:
        lda #0
        sta BORDER              // black border
        sta BGCOL               // black background

//------------------------------------------------------------------------------
//  STEP 1: Fill 1000 bytes with an 8-bit counter
//------------------------------------------------------------------------------
//  X only counts to 255, but the screen has 1000 cells. The trick: write to
//  four places in each round, 250 bytes apart. 4 x 250 = 1000.
//
//  Character: X itself, so you see screen codes 0-249 repeated.
//  Color: X AND 15 is "column-ish": each cell gets a color from its index.

        ldx #0
fill:
        txa
        sta SCREEN, x           // cells   0-249
        sta SCREEN + 250, x     // cells 250-499
        sta SCREEN + 500, x     // cells 500-749
        sta SCREEN + 750, x     // cells 750-999
        and #15
        bne notBlack            // color 0 would be black on black:
        lda #1                  // use white instead
notBlack:
        sta COLOR, x
        sta COLOR + 250, x
        sta COLOR + 500, x
        sta COLOR + 750, x
        inx
        cpx #250
        bne fill

//  The fill above repeats screen codes 0-249. To show all 256 characters
//  once, write 0-255 from the top: that is 6 rows and 16 cells. One loop of
//  256 rounds does it, because X wraps from 255 back to 0 and BNE stops.

        ldx #0
all256:
        txa
        sta SCREEN, x           // X = 0..255: every screen code once
        inx
        bne all256              // after 255 comes 0: stop

//------------------------------------------------------------------------------
//  STEP 2: Switch the character set with SPACE
//------------------------------------------------------------------------------
//  The C64 has two character sets in ROM. Bit 1 of $d018 picks one:
//      $d018 = $15   upper case + graphics  (the power-on set)
//      $d018 = $17   lower case + upper case
//  The other bits of $d018 say where screen RAM is (Lesson 29). Flipping
//  only bit 1 with EOR keeps them as they are.

waitKey:
        jsr GETIN               // A = key pressed, or 0 if none
        cmp #32                 // PETSCII 32 = space (GETIN returns PETSCII!)
        bne waitKey
        lda VMCSB
        eor #%00000010          // EOR flips the bits that are 1 here
        sta VMCSB
        jmp waitKey


//------------------------------------------------------------------------------
//  TRY THIS
//------------------------------------------------------------------------------
//  1. Put a single "A" (screen code 1) in the bottom right corner. Work out
//     its address first: SCREEN + 24*40 + 39.
//  2. Make every cell the same color by storing one value to color RAM.
//  3. Write "lda COLOR" and look at the value in the VICE monitor. Do the
//     top 4 bits always read the same?
//  4. Change "eor #%00000010" to "eor #%00010000". What happens, and why?
//     Look up the bits: https://commodorenavigator.com/memory-map.html#/addr/D018
//
//  NEXT LESSON: Lesson 9, "Printing text and clearing the screen fast".
//==============================================================================
