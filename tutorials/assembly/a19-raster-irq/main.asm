//==============================================================================
//  ASSEMBLY TUTORIAL  .  Part 4: Interrupts and timing  .  Lesson 19
//  Raster interrupts
//==============================================================================
//
//  WHAT YOU WILL SEE
//    Back at READY, but the screen is split: the top part has a blue
//    background, the middle red and the bottom black, and the border
//    changes with it. You can still type and use BASIC. The splits stay
//    put while text scrolls through them.
//
//  WHAT YOU WILL LEARN
//    . the raster beam and raster lines
//    . asking the VIC-II for an interrupt at a chosen line ($d012, $d01a)
//    . acknowledging the interrupt ($d019), or it fires again at once
//    . switching off the CIA timer interrupt
//    . chaining interrupts: each one sets up the next
//
//==============================================================================

//  [KICK ASSEMBLER] BasicUpstart2, .const (Lesson 3).
//  PLAIN 6502 VERSION: hand-written stub (Lesson 2) and NAME = value.
BasicUpstart2(start)


//------------------------------------------------------------------------------
//  THE RASTER BEAM
//------------------------------------------------------------------------------
//  The VIC-II draws the picture one line at a time, top to bottom: 312
//  lines on a PAL C64 (263 on NTSC), 50 times a second. The visible text
//  area runs from line 51 to line 250. $d012 holds the line being drawn
//  now (the 9th bit is bit 7 of $d011, for lines 256-311).
//
//  Writing a line number to $d012 tells the VIC-II: "when you reach this
//  line, raise an IRQ". If we change a color then, everything below that
//  line is drawn in the new color: a split screen.

.const VIC_CTRL1   = $d011  // bit 7 = bit 8 of the raster line
                            // https://commodorenavigator.com/memory-map.html#/addr/D011
.const VIC_RASTER  = $d012  // https://commodorenavigator.com/memory-map.html#/addr/D012
.const VIC_IRQ     = $d019  // which VIC interrupts happened; write 1s to
                            // acknowledge: https://commodorenavigator.com/memory-map.html#/addr/D019
.const VIC_IRQMASK = $d01a  // which VIC interrupts are switched on
                            // https://commodorenavigator.com/memory-map.html#/addr/D01A
.const CIA1_ICR    = $dc0d  // CIA 1 interrupt control
                            // https://commodorenavigator.com/memory-map.html#/addr/DC0D
.const BORDER      = $d020
.const BGCOL       = $d021
.const IRQ_VECTOR  = $0314

.const LINE_TOP    = 0      // the three split lines
.const LINE_MID    = 120
.const LINE_BOTTOM = 190


start:
        sei
        lda #%01111111          // bit 7 = 0: "switch OFF" the bits below.
        sta CIA1_ICR            // All CIA 1 interrupts off: no more timer
        lda CIA1_ICR            // IRQs. Reading it clears any pending one.

        lda #%00000001          // bit 0: raster interrupt ON
        sta VIC_IRQMASK

        lda #LINE_TOP           // first interrupt at line 0
        sta VIC_RASTER
        lda VIC_CTRL1
        and #%01111111          // bit 8 of the line number = 0
        sta VIC_CTRL1

        lda #<irqTop
        sta IRQ_VECTOR
        lda #>irqTop
        sta IRQ_VECTOR+1
        cli
        rts                     // back to BASIC


//------------------------------------------------------------------------------
//  The three handlers. Each one changes the colors, then points $d012 and
//  the vector at the next one. The last points back to the first.
//------------------------------------------------------------------------------
//  ACKNOWLEDGE: the VIC-II keeps the IRQ line active until we write a 1 to
//  bit 0 of $d019. Forget it, and the IRQ starts again the moment we
//  return: the C64 hangs.
//
//  ENDING: since the CIA timer is off, the KERNAL no longer scans the
//  keyboard by itself. So one handler (once per frame) ends with JMP $ea31,
//  which does the keyboard and cursor. The others end with JMP $ea81, which
//  only restores A, X, Y and returns.

irqTop:
        lda #1
        sta VIC_IRQ             // acknowledge
        lda #14
        sta BORDER              // light blue border ...
        lda #6
        sta BGCOL               // ... blue background: the normal colors
        lda #LINE_MID
        sta VIC_RASTER
        lda #<irqMid
        sta IRQ_VECTOR
        lda #>irqMid
        sta IRQ_VECTOR+1
        jmp $ea31               // keyboard, cursor, clock: once per frame

irqMid:
        lda #1
        sta VIC_IRQ
        lda #10
        sta BORDER              // light red border
        lda #2
        sta BGCOL               // red background
        lda #LINE_BOTTOM
        sta VIC_RASTER
        lda #<irqBottom
        sta IRQ_VECTOR
        lda #>irqBottom
        sta IRQ_VECTOR+1
        jmp $ea81               // just return
                                // https://commodorenavigator.com/memory-map.html#/addr/EA81

irqBottom:
        lda #1
        sta VIC_IRQ
        lda #11
        sta BORDER              // dark grey border
        lda #0
        sta BGCOL               // black background
        lda #LINE_TOP
        sta VIC_RASTER
        lda #<irqTop
        sta IRQ_VECTOR
        lda #>irqTop
        sta IRQ_VECTOR+1
        jmp $ea81


//------------------------------------------------------------------------------
//  WHY IS THE SPLIT A BIT RAGGED?
//------------------------------------------------------------------------------
//  Look closely at the edge of each color change: it isn't at the start
//  of the line, and it may flicker left and right. The CPU finishes its
//  current instruction before taking the interrupt (that takes 2 to 7
//  cycles), and the KERNAL's entry code takes time too. Every cycle is 8
//  pixels. Lessons 24 to 26 deal with this "jitter".


//------------------------------------------------------------------------------
//  TRY THIS
//------------------------------------------------------------------------------
//  1. Add a fourth split at line 230 with yellow on purple.
//  2. Move the middle split up and down with the joystick: change LINE_MID
//     into a variable that the main program changes.
//  3. Use a split at line 250 (bottom of the text area) to change the
//     border only. Splits in the border have no text in the way.
//
//  NEXT LESSON: Lesson 20, "Raster bars".
//==============================================================================
