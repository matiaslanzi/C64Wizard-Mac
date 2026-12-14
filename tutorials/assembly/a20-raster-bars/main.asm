//==============================================================================
//  ASSEMBLY TUTORIAL  .  Part 4: Interrupts and timing  .  Lesson 20
//  Raster bars
//==============================================================================
//
//  WHAT YOU WILL SEE
//    A glowing color bar, many shades from dark to bright and back, moving
//    up and down across the screen and the border, smoothly, while BASIC
//    stays usable underneath.
//
//  WHAT YOU WILL LEARN
//    . changing a color on every single raster line
//    . waiting for the next line by watching $d012
//    . color ramps: the classic C64 color sequences
//    . moving the bar with a sine table (Lesson 15)
//
//==============================================================================

//  [KICK ASSEMBLER] BasicUpstart2, .const and .fill (Lessons 3, 15).
//  PLAIN 6502 VERSION: hand-written stub, NAME = value, and the sine table
//  typed out (Lesson 15 shows how to generate it).
BasicUpstart2(start)

.const VIC_CTRL1   = $d011  // https://commodorenavigator.com/memory-map.html#/addr/D011
.const VIC_RASTER  = $d012  // https://commodorenavigator.com/memory-map.html#/addr/D012
.const VIC_IRQ     = $d019  // https://commodorenavigator.com/memory-map.html#/addr/D019
.const VIC_IRQMASK = $d01a  // https://commodorenavigator.com/memory-map.html#/addr/D01A
.const CIA1_ICR    = $dc0d  // https://commodorenavigator.com/memory-map.html#/addr/DC0D
.const BORDER      = $d020
.const BGCOL       = $d021
.const IRQ_VECTOR  = $0314


start:
        sei
        lda #%01111111
        sta CIA1_ICR            // CIA 1 timer interrupts off (Lesson 19)
        lda CIA1_ICR
        lda #1
        sta VIC_IRQMASK         // raster interrupt on
        lda #40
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


//------------------------------------------------------------------------------
//  The interrupt: draw the bar, then move it
//------------------------------------------------------------------------------
//  The IRQ comes one line above the bar's top. For each of the bar's lines:
//  wait until $d012 changes (the beam has moved on to the next line), then
//  store the next color into both border and background.
//
//  The color changes a little way into each line, not exactly at its
//  start, and on some lines a little later than on others: that's the
//  jitter from Lesson 19. On "badlines" (Lesson 24) the CPU is paused for
//  40 cycles, which makes some bars look stepped inside the text area.
//  Watching $d012 at least keeps every change on the right line.

irq:
        lda #1
        sta VIC_IRQ             // acknowledge

        ldx #0
barLine:
        lda VIC_RASTER
waitNext:
        cmp VIC_RASTER          // still the same line?
        beq waitNext            // yes: wait
        lda colors, x          // new line: next color
        sta BORDER
        sta BGCOL
        inx
        cpx #colorsEnd - colors   // the bar's height in lines
        bne barLine
        lda #14
        sta BORDER              // the border back to its usual light blue

//  Move the bar: next position from the sine table, for the next frame.
        inc phase
        ldx phase
        lda sine, x
        sta VIC_RASTER          // the next IRQ comes at this line

        jmp $ea31               // keyboard and cursor, once a frame


//------------------------------------------------------------------------------
//  Data
//------------------------------------------------------------------------------
//  A color ramp, dark -> bright -> dark, ending with the normal colors.
//  These sequences are classics: brown/orange/yellow/white and
//  blue/purple/light blue/cyan/white are smooth on a real C64 palette.

colors:
        .byte 0, 9, 2, 8, 10, 15, 7, 1, 1, 7, 15, 10, 8, 2, 9, 0
        .byte 0, 6, 4, 14, 3, 13, 1, 1, 13, 3, 14, 4, 6, 0
        .byte 6                 // last line: back to blue (the background)
colorsEnd:

phase:  .byte 0

//  Bar position: lines 40 to 240, a full sine wave in 256 frames.
//  (The bar's last line must stay below line 256, or $d012 wraps.)
sine:   .fill 256, round(140 + 95 * sin(toRadians(i * 360 / 256)))


//------------------------------------------------------------------------------
//  TRY THIS
//------------------------------------------------------------------------------
//  1. Change only the border, not the background: the bar runs behind the
//     text area. Then only the background.
//  2. Add a second bar, half a sine wave behind the first. (Careful: two
//     bars must never overlap in time. Why?)
//  3. Make the bar twice as tall by changing the color every second line.
//
//  NEXT LESSON: Lesson 21, "Several raster splits on one screen".
//==============================================================================
