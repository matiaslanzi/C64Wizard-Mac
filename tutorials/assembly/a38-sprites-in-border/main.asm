//==============================================================================
//  ASSEMBLY TUTORIAL  .  Part 6: Sprites  .  Lesson 38
//  Sprites in the border
//==============================================================================
//
//  WHAT YOU WILL SEE
//    Four ships fly through the BOTTOM border and four balls through the
//    TOP border, places where normally nothing can be shown. BASIC keeps
//    working on the screen in between.
//
//  WHAT YOU WILL LEARN
//    . sprites can be placed anywhere, but the border covers them
//    . the trick that switches the top and bottom border off
//    . the "ghost byte" at $3fff that the VIC-II draws in the open border
//
//==============================================================================

//  [KICK ASSEMBLER] BasicUpstart2, .const, .align.
//  PLAIN 6502 VERSION: hand-written stub, NAME = value, "* =" a multiple of
//  64 instead of .align 64.
BasicUpstart2(start)


//------------------------------------------------------------------------------
//  HOW THE BORDER CAN BE OPENED
//------------------------------------------------------------------------------
//  The VIC-II draws the border with a simple switch. At the end of the
//  last text line it checks: "is this the line where the border starts?"
//  If yes, it switches the border on until the top of the next frame.
//  The line it checks for depends on $d011 bit 3 (25 or 24 rows):
//    25 rows: the border starts at line 251
//    24 rows: the border starts at line 247
//    https://commodorenavigator.com/memory-map.html#/addr/D011
//
//  The trick: in 25-row mode, wait until the beam is between line 247 and
//  251 (say 249), then switch to 24 rows. The VIC-II has already passed
//  247, and at 251 it is no longer looking for that line: it never
//  switches the border on. The top and bottom borders stay open for the
//  whole frame. Switch back to 25 rows any time after line 251, ready for
//  the next frame.
//
//  Sprites show in the opened area. So does one more thing: the VIC-II
//  keeps reading graphics there, and what it reads is the last byte of
//  its bank, $3fff here: the "ghost byte". Its bits are drawn in black,
//  repeated across every line. We set it to 0 to keep the border clean.
//  Part 9 plays with it (and opens the side borders too).
//    https://commodorenavigator.com/memory-map.html#/addr/3FFF

.const SPR_X       = $d000
.const SPR_Y       = $d001
.const SPR_ENABLE  = $d015
.const SPR_MCOL    = $d01c
.const SPR_MC0     = $d025
.const SPR_MC1     = $d026
.const SPR_COL     = $d027
.const SPR_PTRS    = $07f8
.const VIC_CTRL1   = $d011
.const VIC_RASTER  = $d012
.const VIC_IRQ     = $d019
.const VIC_IRQMASK = $d01a
.const CIA1_ICR    = $dc0d
.const IRQ_VECTOR  = $0314
.const GHOST       = $3fff


start:
        sei
        lda #0
        sta GHOST               // a clean, empty open border

        ldx #7
setup:  lda pointers, x
        sta SPR_PTRS, x
        lda colors, x
        sta SPR_COL, x
        txa
        asl
        tay
        lda xs, x
        sta SPR_X, y
        lda ys, x
        sta SPR_Y, y
        dex
        bpl setup
        lda #%11110000          // sprites 4-7 (the balls) multicolor
        sta SPR_MCOL
        lda #1
        sta SPR_MC0
        lda #11
        sta SPR_MC1
        lda #$ff
        sta SPR_ENABLE

        lda #%01111111          // one raster IRQ at line 249 (Lesson 19)
        sta CIA1_ICR
        lda CIA1_ICR
        lda #1
        sta VIC_IRQMASK
        lda #249
        sta VIC_RASTER
        lda VIC_CTRL1
        and #%01111111
        sta VIC_CTRL1
        lda #<irq
        sta IRQ_VECTOR
        lda #>irq
        sta IRQ_VECTOR+1
        cli
        rts


irq:
        lda #1
        sta VIC_IRQ             // acknowledge
        lda VIC_CTRL1
        and #%11110111          // line 249: 24 rows. The border never
        sta VIC_CTRL1           // starts!

wait:   lda VIC_RASTER          // wait until line 252 ...
        cmp #252
        bcc wait
        lda VIC_CTRL1
        ora #%00001000          // ... then back to 25 rows for the next
        sta VIC_CTRL1           // frame

//  Move the sprites while we're down here: ships right, balls left.
        ldx #0
move:   inc SPR_X, x            // sprites 0-3: x registers $d000-$d006
        dec SPR_X + 8, x        // sprites 4-7: $d008-$d00e
        inx
        inx
        cpx #8
        bne move

        jmp $ea31               // keyboard and cursor, once a frame


//               ships (bottom border)            balls (top border)
pointers: .byte  ship/64, ship/64, ship/64, ship/64, ball/64, ball/64, ball/64, ball/64
colors:  .byte  7, 5, 3, 13, 2, 4, 8, 6
xs:       .byte  30, 90, 150, 210, 60, 120, 180, 240
ys:       .byte  252, 255, 252, 255, 18, 24, 18, 24
//  Sprite y is 8 bits: 0-255. The bottom border runs from line 251, so
//  y = 252-255 puts a ship there. The top border ends at line 50; lines 16
//  to 50 are visible on a PAL screen, so y = 18-24 puts a ball up there.
//  Look at the very bottom: the balls show up there too! The VIC-II only
//  compares the low 8 bits of the line number with sprite y, so line 274
//  (256 + 18) matches y = 18 as well. With the border closed you never
//  see it.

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
//  1. Remove the ORA #%00001000 part: what happens to the bottom of the
//     text screen?
//  2. Store $55 in $3fff: the ghost byte draws a pattern of stripes.
//  3. Change the IRQ line from 249 to 240. Too early: the VIC-II hasn't
//     reached line 247 yet, and the border closes again.
//
//  NEXT LESSON: Lesson 39, "Sprite multiplexing: more than 8 sprites".
//==============================================================================
