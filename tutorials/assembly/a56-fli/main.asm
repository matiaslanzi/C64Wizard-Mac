//==============================================================================
//  ASSEMBLY TUTORIAL  .  Part 9: Demo effects  .  Lesson 56
//  FLI: two new colors on every line
//==============================================================================
//
//  WHAT YOU WILL SEE
//    A woven pattern of two rainbows crossing each other, in hires bitmap
//    mode, with smooth color changes on every single pixel line. Normal
//    hires mode can only change colors every 8 lines. The 3 grey columns
//    on the left are part of the trick (the "FLI bug").
//    RUN/STOP goes back to BASIC.
//
//  WHAT YOU WILL LEARN
//    . where hires bitmap colors come from (Lesson 30)
//    . forcing a badline on every line with $d011
//    . switching between 8 screens with $d018, line by line
//    . why this needs a stable raster and exactly 23 cycles per line
//
//==============================================================================

//  [KICK ASSEMBLER] BasicUpstart2, .const, .fill, .for, .align, List().
//  PLAIN 6502 VERSION: hand-written stub, NAME = value, the tables typed
//  out (or computed by the program at start-up), * = for .align.
BasicUpstart2(start)


//------------------------------------------------------------------------------
//  WHY COLORS NORMALLY CHANGE EVERY 8 LINES
//------------------------------------------------------------------------------
//  In hires bitmap mode (Lesson 30) each 8 x 8 cell takes its two colors
//  from one byte of screen memory: high nibble for the 1 bits, low nibble
//  for the 0 bits. The VIC-II reads the 40 screen bytes of a row on a
//  badline (Lesson 24), once every 8 lines, and keeps them for the 8
//  lines of the row.
//
//  FLI, "flexible line interpretation":
//    . write $d011 on every line so its scroll bits equal the line's low
//      3 bits (Lesson 53 did the opposite!). Every line becomes a badline:
//      the VIC-II reads screen bytes again on every line.
//    . write $d018 on every line to point at a DIFFERENT screen: 8 screens
//      for the 8 lines of a row.
//  Now each 8 x 1 cell has its own two colors: 8 times the color.
//    https://commodorenavigator.com/memory-map.html#/addr/D018
//
//  THE PRICE
//  . A badline leaves the CPU only 23 cycles of the 63. The loop below is
//    exactly 23 cycles, and it must start on the right cycle: a stable
//    raster (Lesson 25). Nothing else runs during the picture.
//  . Memory: 8 screens (8 KB) + the bitmap (8 KB) = a whole VIC bank.
//  . The FLI bug: on a forced badline the VIC-II can't read the first 3
//    screen bytes in time and shows grey ($ff) there. Most FLI pictures
//    simply leave those 3 columns empty.
//
//  MEMORY, VIC bank 1 ($4000-$7fff, Lesson 29):
//    $4000, $4400 ... $5c00   screens 0-7   ($d018 high nibble 0-7)
//    $6000-$7f3f              the bitmap    ($d018 bit 3)

.const VIC_CTRL1   = $d011
.const VIC_RASTER  = $d012
.const VIC_MEMORY  = $d018
.const VIC_IRQ     = $d019
.const VIC_IRQMASK = $d01a
.const CIA1_ICR    = $dc0d
.const CIA2_ICR    = $dd0d
.const CIA2_PORTA  = $dd00
.const IRQ_VECTOR  = $fffe
.const NMI_VECTOR  = $fffa
.const SCREENS     = $4000
.const BITMAP      = $6000
.const IRQ_LINE    = 46     // the double IRQ: stable on line 48
.const SRC         = $fb
.const DST         = $fd


start:
        sei
        lda #%01111111          // the set-up of Lesson 51
        sta CIA1_ICR
        sta CIA2_ICR
        lda CIA1_ICR
        lda CIA2_ICR
        lda #$35
        sta $01

//  The bitmap: $aa and $55 on alternate lines: a fine checker, so every
//  8 x 1 cell shows both of its colors.
        lda #<BITMAP
        sta DST
        lda #>BITMAP
        sta DST + 1
        ldy #0                  // 32 pages = 8 KB ("pages" counts them)
bitmap: tya                     // even bytes $aa, odd bytes $55: byte
        and #1                  // n of a cell is its line n
        tax
        lda checker, x
        sta (DST), y
        iny
        bne bitmap
        inc DST + 1
        dec pages
        bne bitmap

//  The 8 screens, made at assembly time (screenData below), copied to
//  $4000-$5fff: 32 pages.
        lda #<screenData
        sta SRC
        lda #>screenData
        sta SRC + 1
        lda #<SCREENS
        sta DST
        lda #>SCREENS
        sta DST + 1
        ldx #32
        ldy #0
copy:   lda (SRC), y
        sta (DST), y
        iny
        bne copy
        inc SRC + 1
        inc DST + 1
        dex
        bne copy

        lda CIA2_PORTA          // VIC bank 1: bits 0-1 = %10 (Lesson 29)
        and #%11111100
        ora #%00000010
        sta CIA2_PORTA
        lda #$08                // screen 0, bitmap at +$2000
        sta VIC_MEMORY
        lda #$3b                // bitmap mode, screen on, 25 rows
        sta VIC_CTRL1
        lda #0
        sta $d020

        lda #<irq1
        sta IRQ_VECTOR
        lda #>irq1
        sta IRQ_VECTOR+1
        lda #<nmi
        sta NMI_VECTOR
        lda #>nmi
        sta NMI_VECTOR+1
        lda #1
        sta VIC_IRQMASK
        lda #IRQ_LINE
        sta VIC_RASTER
        lda #$7f
        sta $dc00
        cli

wait:   lda $dc01               // RUN/STOP quits
        and #%10000000
        bne wait

        sei                     // everything back (as in Lesson 51)
        lda #0
        sta VIC_IRQMASK
        asl VIC_IRQ
        lda CIA2_PORTA          // VIC bank 0
        ora #%00000011
        sta CIA2_PORTA
        lda #$15
        sta VIC_MEMORY
        lda #$1b
        sta VIC_CTRL1
        lda #14
        sta $d020
        lda #$37
        sta $01
        lda #%10000001
        sta CIA1_ICR
        cli
        lda #147
        jmp $ffd2

pages:  .byte 32
checker: .byte $aa, $55


//------------------------------------------------------------------------------
//  The double IRQ (Lesson 25), then the FLI loop
//------------------------------------------------------------------------------
irq1:   pha
        txa
        pha
        tya
        pha
        lda #<irq2
        sta IRQ_VECTOR
        lda #>irq2
        sta IRQ_VECTOR+1
        inc VIC_RASTER
        asl VIC_IRQ
        tsx
        cli
        .fill 30, $ea

irq2:   txs
        ldx #8
wait1:  dex
        bne wait1
        bit $00
        lda VIC_RASTER
        cmp VIC_RASTER
        beq stable
stable:                         // line 48, no jitter

//  200 lines, 23 cycles each. Line n gets screen (n AND 7) and scroll
//  bits (n AND 7): every line is a badline, each with its own screen.
//  (The tables are on their own pages: a page crossing would add a cycle.)
        ldx #0                  //                       cycles
fli:    lda d018Table, x        //  4
        sta VIC_MEMORY          //  4   which screen for this line
        lda d011Table, x        //  4
        sta VIC_CTRL1           //  4   force the badline
        inx                     //  2
        cpx #200                //  2
        bne fli                 //  3 = 23
//  (In a real FLI routine you'd unroll this, Lesson 46, to save the 7
//  loop cycles. The rule is the same.)

        lda #$3b                // normal again for the rest of the frame
        sta VIC_CTRL1
        lda #$08
        sta VIC_MEMORY
        lda #<irq1
        sta IRQ_VECTOR
        lda #>irq1
        sta IRQ_VECTOR+1
        lda #IRQ_LINE
        sta VIC_RASTER
        asl VIC_IRQ
        pla
        tay
        pla
        tax
        pla
nmi:    rti


.align $100
d018Table: .fill 200, (mod(i, 8) << 4) | %1000   // screen 0-7, bitmap
.align $100
d011Table: .fill 200, $38 | mod(i, 8)            // bitmap, on, scroll


//------------------------------------------------------------------------------
//  The 8 screens: two rainbows, one sliding right, one left, line by line
//------------------------------------------------------------------------------
//  Screen k, row r, column c is pixel line L = 8r + k. High nibble: the
//  color of the 1 bits, low nibble: the 0 bits (Lesson 30).
.var bright = List().add(2, 8, 7, 1, 7, 8, 2, 4, 14, 3, 1, 3, 14, 4, 6, 9)
.var dark   = List().add(0, 11, 9, 2, 9, 11, 0, 6, 11, 12, 15, 12, 11, 6, 0, 9)
.align $100
screenData:
.for (var k = 0; k < 8; k++) {
    .for (var r = 0; r < 25; r++) {
        .for (var c = 0; c < 40; c++) {
            .var L = r * 8 + k
            .byte (bright.get(mod(floor((c * 2 + L) / 6), 16)) << 4) | dark.get(mod(floor((c * 2 - L + 600) / 6), 16))
        }
    }
    .fill 24, 0                 // 1000 + 24 = 1024: the next screen
}


//------------------------------------------------------------------------------
//  TRY THIS
//------------------------------------------------------------------------------
//  1. Make the d011Table use mod(i + 1, 8): no line matches, so no
//     badlines at all. What does the picture do? (Lesson 53!)
//  2. Fill all 8 screens with the same data: it looks like plain hires.
//  3. Change the / 6 to / 2 in the screen data: thinner rainbows.
//
//  NEXT LESSON: Lesson 57, "Digital samples through the SID".
//==============================================================================
