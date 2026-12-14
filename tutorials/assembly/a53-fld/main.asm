//==============================================================================
//  ASSEMBLY TUTORIAL  .  Part 9: Demo effects  .  Lesson 53
//  FLD: pushing the screen down
//==============================================================================
//
//  WHAT YOU WILL SEE
//    The whole text screen bounces up and down like a ball, smoothly, one
//    pixel at a time, while BASIC keeps working: type LIST and watch it
//    bounce. Nothing is copied: the VIC-II is just told to start drawing
//    the text later. RUN/STOP + RESTORE stops it.
//
//  WHAT YOU WILL LEARN
//    . what decides when the VIC-II starts a text row: the badline
//    . FLD ("flexible line distance"): keeping badlines from happening
//    . using it to move the whole screen for free
//
//==============================================================================

//  [KICK ASSEMBLER] BasicUpstart2, .const, .fill with sin().
//  PLAIN 6502 VERSION: hand-written stub, NAME = value, and the 64 bounce
//  values typed out (or made by a BASIC program, Lesson 13 of BASIC).
BasicUpstart2(start)


//------------------------------------------------------------------------------
//  WHEN DOES A TEXT ROW START?
//------------------------------------------------------------------------------
//  Lesson 24: on a "badline" the VIC-II reads the next row of 40
//  characters, and then draws that row over the next 8 lines. A line is a
//  badline when its lowest 3 bits equal the vertical scroll bits of $d011:
//        (raster line AND 7) = ($d011 AND 7)
//  (inside the text area, lines 48-247).
//    https://commodorenavigator.com/memory-map.html#/addr/D011
//
//  FLD: on every line, just before the check, set $d011's scroll bits to
//  something DIFFERENT from the line: (line + 1) AND 7. No badline comes,
//  so the VIC-II doesn't start the next text row. It shows "nothing" (the
//  ghost byte of Lesson 52, 0 here) and waits. When we stop doing it, the
//  next match starts the text row, just further down. Each line of FLD
//  moves everything below it down by one pixel.
//  It costs a few cycles per line and copies nothing: 1000 characters move
//  for free. Games used it for bouncing title screens; demos to open gaps
//  between parts of the picture.

.const VIC_CTRL1   = $d011
.const VIC_RASTER  = $d012
.const VIC_IRQ     = $d019
.const VIC_IRQMASK = $d01a
.const CIA1_ICR    = $dc0d
.const IRQ_VECTOR  = $0314  // the KERNAL stays on: BASIC keeps working
.const GHOST       = $3fff
.const START_LINE  = 40     // the IRQ: before the first text row (51)


start:
        sei
        lda #0
        sta GHOST               // a clean gap (Lesson 52)
        lda #%01111111          // a raster IRQ instead of the timer one
        sta CIA1_ICR            // (Lesson 19)
        lda CIA1_ICR
        lda #<irq
        sta IRQ_VECTOR
        lda #>irq
        sta IRQ_VECTOR+1
        lda #1
        sta VIC_IRQMASK
        lda #START_LINE
        sta VIC_RASTER
        lda VIC_CTRL1
        and #%01111111
        sta VIC_CTRL1
        cli
        rts                     // back to BASIC: the IRQ keeps going


irq:
        asl VIC_IRQ             // acknowledge (Lesson 25)
        inc frame
        lda frame
        and #63
        tay
        ldx bounce, y           // X = how many lines to push down
        beq fldDone             // (0: no FLD this frame)

fldLine:
        lda VIC_RASTER          // wait for the next line to begin
waitLine:
        cmp VIC_RASTER
        beq waitLine
        clc                     // scroll bits = (this line + 1) AND 7:
        adc #2                  // never equal to the line, so no badline.
        and #%00000111          // (A held the line before: + 2 is one
        ora #%00011000          //  ahead of the line we're on now.)
        sta VIC_CTRL1           // + screen on, 25 rows
        dex
        bne fldLine

fldDone:
        lda #%00011011          // normal scroll (3) again: the next line
        sta VIC_CTRL1           // whose bits are 3 starts the text
        jmp $ea31               // the KERNAL's IRQ: cursor, keyboard


frame:  .byte 0

//  A bouncing ball: |sin| makes the bounce, 64 frames per bounce,
//  up to 60 lines down.
//  [KICK ASSEMBLER] .fill with sin() (Lesson 46 used .fill too).
bounce: .fill 64, round(60 * abs(sin(i * PI / 64)))


//------------------------------------------------------------------------------
//  RELATED TRICKS (for when you're ready)
//------------------------------------------------------------------------------
//  FLD plays with the badline condition by making it NOT happen. Others
//  make it happen at odd times, at an exact cycle (a stable raster):
//  . LINE CRUNCH: start a badline and cancel it mid-way. A text row
//    lasts 1 line instead of 8: the screen moves UP, a row at a time.
//  . VSP ("variable screen position"): force a badline in the middle of
//    a line. The VIC-II starts reading the row late, so the WHOLE screen
//    shifts sideways by whole characters, with nothing copied.
//    Careful: on some C64s VSP can corrupt memory (the "VSP crash").
//  . AGSP ("any given screen position"): line crunch + VSP + fine
//    scroll together: a full-screen scroll in any direction in a few
//    hundred cycles. Some fast-scrolling C64 games are built on it.
//  . SPRITE STRETCH / CRUNCH: the same kind of games with $d017, so a
//    sprite's rows are repeated (taller) or skipped (shorter).
//  All of these depend on single cycles, and some act differently between
//  C64 models, so test on real hardware too. The VIC-II article by
//  Christian Bauer ("The MOS 6567/6569 video controller and its
//  application in the Commodore 64") explains each one in detail.


//------------------------------------------------------------------------------
//  TRY THIS
//------------------------------------------------------------------------------
//  1. Make it bounce higher: 100 instead of 60. The bottom rows fall off
//     the screen (into the border): they aren't lost, just not shown.
//  2. Set the ghost byte to $aa: the gap gets stripes.
//  3. Move START_LINE to 100: now the screen splits in two, and only the
//     bottom part bounces. (Use a line that is just before a text row:
//     51 + 8n - 1.)
//
//  NEXT LESSON: Lesson 54, "DYCP: a sine wave scroller".
//==============================================================================
