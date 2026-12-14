//==============================================================================
//  ASSEMBLY TUTORIAL  .  Part 5: VIC-II graphics  .  Lesson 31
//  Smooth scrolling
//==============================================================================
//
//  WHAT YOU WILL SEE
//    A message glides smoothly from right to left along the middle of the
//    screen, one pixel per frame, forever. The rest of the screen stands
//    still, and BASIC still works.
//
//  WHAT YOU WILL LEARN
//    . the fine scroll bits: $d016 bits 0-2 (sideways), $d011 bits 0-2
//    . 38-column mode, to hide the column that's being changed
//    . fine scroll (0-7 pixels) + coarse scroll (move the characters)
//    . scrolling one band of the screen with two raster splits
//
//==============================================================================

//  [KICK ASSEMBLER] BasicUpstart2, .const, .encoding/.text.
//  PLAIN 6502 VERSION: hand-written stub, NAME = value, screen codes as
//  .byte numbers.
BasicUpstart2(start)


//------------------------------------------------------------------------------
//  FINE SCROLLING
//------------------------------------------------------------------------------
//  $d016 bits 0-2 shift the whole picture 0 to 7 pixels to the RIGHT. 
//  Normal value: 0 ($c8 with the other bits).
//    https://commodorenavigator.com/memory-map.html#/addr/D016
//  Bit 3 = 0 switches to 38 columns: the first and last column are covered
//  by the border, so the column that changes is hidden.
//  ($d011 bits 0-2 and bit 3 do the same vertically: 24 rows.)
//
//  To scroll left:
//    1. count the fine scroll down: 7, 6, 5 ... 0  (one pixel a frame)
//    2. when it would go below 0: set it back to 7, move every character
//       of the row one place left, and put the next letter in the last
//       column. That's the "coarse" scroll: 8 pixels at once.
//  Together they look like one smooth movement.
//
//  Only row 12 should move, so a raster IRQ just above it sets the scroll
//  value, and one just below it puts $d016 back to normal (Lesson 21).

.const SCREEN      = $0400
.const ROW         = 12
.const VIC_CTRL1   = $d011
.const VIC_RASTER  = $d012
.const VIC_CTRL2   = $d016
.const VIC_IRQ     = $d019
.const VIC_IRQMASK = $d01a
.const CIA1_ICR    = $dc0d
.const IRQ_VECTOR  = $0314
.const LINE_ABOVE  = 50 + ROW*8 - 3     // just above the row
.const LINE_BELOW  = 50 + ROW*8 + 9     // just below it
.const TEXT_PTR    = $fb


start:
        sei
        lda #<message
        sta TEXT_PTR
        lda #>message
        sta TEXT_PTR+1
        lda #%01111111
        sta CIA1_ICR
        lda CIA1_ICR
        lda #1
        sta VIC_IRQMASK
        lda #LINE_ABOVE
        sta VIC_RASTER
        lda VIC_CTRL1
        and #%01111111
        sta VIC_CTRL1
        lda #<irqAbove
        sta IRQ_VECTOR
        lda #>irqAbove
        sta IRQ_VECTOR+1
        ldx #39
        lda #7                  // the row in yellow
color: sta $d800 + ROW*40, x
        dex
        bpl color
        cli
        rts


irqAbove:
        lda #1
        sta VIC_IRQ
        lda fine                // 38 columns + the fine scroll
        ora #%11000000          // (bits 6-7 of $d016 are unused: 1s)
        sta VIC_CTRL2
        lda #LINE_BELOW
        sta VIC_RASTER
        lda #<irqBelow
        sta IRQ_VECTOR
        lda #>irqBelow
        sta IRQ_VECTOR+1
        jmp $ea81


irqBelow:
        lda #1
        sta VIC_IRQ
        lda #$c8                // 40 columns, no scroll: the normal value
        sta VIC_CTRL2

//  Now the beam is below the row: safe to change it for the next frame.
        dec fine                // one pixel further
        bpl done                // still 0-7: that's all
        lda #7                  // wrapped: back to 7 ...
        sta fine

        ldx #0                  // ... and move the row left by one char
shift:  lda SCREEN + ROW*40 + 1, x
        sta SCREEN + ROW*40, x
        inx
        cpx #39
        bne shift

        ldy #0                  // the next letter of the message
        lda (TEXT_PTR), y
        bne notEnd
        lda #<message           // 0 marks the end: start again
        sta TEXT_PTR
        lda #>message
        sta TEXT_PTR+1
        lda (TEXT_PTR), y
notEnd: sta SCREEN + ROW*40 + 39
        inc TEXT_PTR
        bne done
        inc TEXT_PTR+1

done:   lda #LINE_ABOVE
        sta VIC_RASTER
        lda #<irqAbove
        sta IRQ_VECTOR
        lda #>irqAbove
        sta IRQ_VECTOR+1
        jmp $ea31               // keyboard and cursor, once a frame

fine:   .byte 7

.encoding "screencode_upper"
message:
        .text "HELLO FROM THE SMOOTH SCROLLER! ONE PIXEL A FRAME, "
        .text "8 PIXELS A CHARACTER, 50 FRAMES A SECOND...      "
        .byte 0


//------------------------------------------------------------------------------
//  TRY THIS
//------------------------------------------------------------------------------
//  1. Scroll 2 pixels a frame: subtract 2 instead of DEC. What must change
//     where it wraps?
//  2. Remove the 38-column bit (ORA #%11001000 instead of #%11000000). Look
//     at the right edge: now you can see the new letters pop in.
//  3. Make it scroll vertically: use $d011 bits 0-2 and move rows up.
//
//  NEXT LESSON: Lesson 32, "A full-screen scroller".
//==============================================================================
