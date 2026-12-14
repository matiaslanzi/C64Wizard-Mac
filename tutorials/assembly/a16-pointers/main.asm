//==============================================================================
//  ASSEMBLY TUTORIAL  .  Part 3: Maths and data  .  Lesson 16
//  Zero-page pointers and indirect indexed addressing
//==============================================================================
//
//  WHAT YOU WILL SEE
//    A screen full of messages, picked from a table of pointers. Press SPACE:
//    the whole screen is saved to memory at $c000 and a new screen appears.
//    Press SPACE again and the saved screen is copied back, instantly.
//
//  WHAT YOU WILL LEARN
//    . a table of pointers: finding the Nth string, the Nth level, ...
//    . copying blocks bigger than 256 bytes, page by page, with (zp),y
//    . a general "copy N bytes from A to B" routine
//    . (zp,x), the other indirect mode, and why it's rarely used
//
//==============================================================================

//  [KICK ASSEMBLER] BasicUpstart2, .const, .encoding/.text (Lessons 3, 6).
//  PLAIN 6502 VERSION: hand-written stub, NAME = value, and screen codes
//  as .byte numbers.
BasicUpstart2(start)

.const SCREEN = $0400   // https://commodorenavigator.com/memory-map.html#/zone/screen
.const BUFFER = $c000   // 4 KB of RAM that BASIC never uses
                        // https://commodorenavigator.com/memory-map.html#/zone/upper
.const GETIN  = $ffe4   // https://commodorenavigator.com/memory-map.html#/addr/FFE4
.const CLEAR_SCREEN = $e544

.const SRC    = $fb     // copy source pointer       ($fb/$fc)
.const DST    = $fd     // copy destination pointer  ($fd/$fe)
.const COUNT  = $f7     // bytes to copy, 16 bits    ($f7/$f8)
                        // https://commodorenavigator.com/memory-map.html#/page/00


start:
        jsr CLEAR_SCREEN

//------------------------------------------------------------------------------
//  STEP 1: a table of pointers
//------------------------------------------------------------------------------
//  "messages" holds the address of each message: two bytes per entry. To
//  get message N, read entry N*2 (low byte) and N*2+1 (high byte) into a
//  zero-page pointer, then read the text through it with (SRC),y.
//  Here we print the 4 messages on every other row, 3 times over.

        lda #0
        sta row
fillScreen:
        lda row                 // rows 0, 2, 4, 6 ...
        lsr                     // /2: 0, 1, 2, 3 ...
        and #3                  // message 0, 1, 2, 3, 0, 1 ...
        asl                     // x2: each table entry is 2 bytes
        tax
        lda messages, x
        sta SRC
        lda messages + 1, x
        sta SRC+1

        ldx row                 // destination: start of the row
        lda rowLo, x
        sta DST
        lda rowHi, x
        sta DST+1
        ldy #0
printMsg:
        lda (SRC), y
        beq msgDone
        sta (DST), y
        iny
        bne printMsg
msgDone:
        inc row
        inc row                 // every other row
        lda row
        cmp #24
        bcc fillScreen

//------------------------------------------------------------------------------
//  STEP 2: SPACE saves the screen to $c000, SPACE again restores it
//------------------------------------------------------------------------------

waitSave:
        jsr GETIN
        cmp #32
        bne waitSave

        lda #<SCREEN            // copy(from SCREEN, to BUFFER, 1000 bytes)
        sta SRC
        lda #>SCREEN
        sta SRC+1
        lda #<BUFFER
        sta DST
        lda #>BUFFER
        sta DST+1
        lda #<1000
        sta COUNT
        lda #>1000
        sta COUNT+1
        jsr copy

        lda #160                // a new screen: solid blocks
        ldx #0
blocks:
        sta SCREEN, x
        sta SCREEN + 250, x
        sta SCREEN + 500, x
        sta SCREEN + 750, x
        inx
        cpx #250
        bne blocks

waitRestore:
        jsr GETIN
        cmp #32
        bne waitRestore

        lda #<BUFFER            // copy(from BUFFER, to SCREEN, 1000 bytes)
        sta SRC
        lda #>BUFFER
        sta SRC+1
        lda #<SCREEN
        sta DST
        lda #>SCREEN
        sta DST+1
        lda #<1000
        sta COUNT
        lda #>1000
        sta COUNT+1
        jsr copy
        jmp waitSave


//------------------------------------------------------------------------------
//  copy: copy COUNT bytes from (SRC) to (DST)
//------------------------------------------------------------------------------
//  (SRC),y reaches only 256 bytes past SRC. So: copy whole pages of 256
//  first (COUNT's high byte says how many), moving both pointers on by one
//  page (INC the high byte) after each. Then copy the remaining bytes
//  (COUNT's low byte). 1000 bytes = 3 pages of 256 + 232 bytes.
//
//  Note: if the areas overlap and DST is above SRC, copying forwards would
//  overwrite bytes before they're read. Lesson 45 copies backwards for that.

copy:
        ldy #0
        ldx COUNT+1             // X = number of whole pages
        beq lastBytes
fullPage:
        lda (SRC), y
        sta (DST), y
        iny
        bne fullPage            // 256 bytes, until Y wraps to 0
        inc SRC+1               // next page
        inc DST+1
        dex
        bne fullPage
lastBytes:
        ldx COUNT               // the rest: fewer than 256 bytes
        beq copyDone
lastLoop:
        lda (SRC), y
        sta (DST), y
        iny
        dex
        bne lastLoop
copyDone:
        rts


//------------------------------------------------------------------------------
//  (zp,x): THE OTHER INDIRECT MODE
//------------------------------------------------------------------------------
//  lda (table,x) adds X to the ZERO-PAGE address first, then reads the
//  pointer found there. It's for a table of pointers that lives in the zero
//  page itself, which is rare: zero page space is precious. With X = 0 it's
//  a plain "read through a pointer" without needing Y = 0. You'll see
//  (zp),y in almost every program and (zp,x) in very few.


//------------------------------------------------------------------------------
//  Data
//------------------------------------------------------------------------------

row:    .byte 0

//  The pointer table: .word stores each label's address, low byte first.
messages:
        .word msg0, msg1, msg2, msg3

.encoding "screencode_upper"
msg0:   .text "A POINTER IS AN ADDRESS IN TWO BYTES"
        .byte 0
msg1:   .text "  (SRC),Y READS THROUGH IT"
        .byte 0
msg2:   .text "    A TABLE OF POINTERS FINDS MESSAGE N"
        .byte 0
msg3:   .text "  PRESS SPACE TO SAVE AND RESTORE"
        .byte 0

//  [KICK ASSEMBLER] .fill with i, as in Lesson 9 (PLAIN 6502: typed out).
rowLo:  .fill 25, <(SCREEN + i*40)
rowHi:  .fill 25, >(SCREEN + i*40)


//------------------------------------------------------------------------------
//  TRY THIS
//------------------------------------------------------------------------------
//  1. Save color RAM too (1000 bytes from $d800 to $c400), and color the
//     block screen differently. Restore both.
//  2. Add a fifth message, and make the loop use 5 messages instead of 4.
//     (AND #3 won't work any more: why?)
//  3. Open the memory view in C64Wizard's debugger at $c000 after saving:
//     you'll find the screen codes of your messages.
//
//  NEXT LESSON: Lesson 17, "Random numbers with the SID noise channel".
//==============================================================================
