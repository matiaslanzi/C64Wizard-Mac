//==============================================================================
//  ASSEMBLY TUTORIAL  .  Part 1: First steps  .  Lesson 7
//  The C64 memory map
//==============================================================================
//
//  WHAT YOU WILL SEE
//    A live "dashboard" that shows, in hex, what is in five memory locations
//    right now: the raster line, the clock, the joystick, the banking
//    register and a byte of the BASIC ROM. Move the joystick in port 2 and
//    watch its value change.
//
//  WHAT YOU WILL LEARN
//    . what lives where in the 64 KB the CPU can see
//    . that some addresses are RAM, some ROM and some are chip registers
//    . how to print a byte as two hex digits (a routine you'll reuse a lot)
//
//  Explore every address used here, and the rest of the map, in Commodore
//  Navigator: https://commodorenavigator.com/memory-map.html
//
//==============================================================================


//------------------------------------------------------------------------------
//  THE MAP, FROM $0000 TO $FFFF
//------------------------------------------------------------------------------
//  $0000-$00ff  zero page: fast variables, pointers, and $00/$01, the CPU's
//               own port, which switches ROMs in and out.
//               https://commodorenavigator.com/memory-map.html#/zone/zp
//  $0100-$01ff  the stack (Lesson 6)
//               https://commodorenavigator.com/memory-map.html#/zone/stack
//  $0200-$03ff  KERNAL and BASIC work area: buffers, vectors
//               https://commodorenavigator.com/memory-map.html#/zone/sys
//  $0400-$07ff  screen RAM (the default place, it can move: Lesson 29)
//               https://commodorenavigator.com/memory-map.html#/zone/screen
//  $0800-$9fff  free RAM: your BASIC or machine code program goes here
//               https://commodorenavigator.com/memory-map.html#/zone/prg
//  $a000-$bfff  BASIC ROM (with RAM underneath)
//               https://commodorenavigator.com/memory-map.html#/zone/basic
//  $c000-$cfff  4 KB of free RAM that BASIC never touches
//               https://commodorenavigator.com/memory-map.html#/zone/upper
//  $d000-$dfff  I/O: VIC-II, SID, color RAM, CIA 1 and 2
//               (or the character ROM, or RAM, depending on $01)
//               https://commodorenavigator.com/memory-map.html#/zone/vic
//  $e000-$ffff  KERNAL ROM: the operating system (with RAM underneath)
//               https://commodorenavigator.com/memory-map.html#/zone/kernal
//
//  The C64 has 64 KB of RAM, but ROM and I/O sit on top of parts of it.
//  Reading $a000 gives the ROM; writing $a000 writes the RAM beneath. The
//  low bits of $01 choose what the CPU sees (Lesson 22).


//  [KICK ASSEMBLER] BasicUpstart2, .const and .encoding/.text, as in
//  Lessons 3 and 6. PLAIN 6502 VERSION: stub by hand, NAME = value, and the
//  screen codes as .byte numbers.
BasicUpstart2(start)

.const SCREEN = $0400
.const CLEAR_SCREEN = $e544     // https://commodorenavigator.com/memory-map.html#/addr/E544

//  The five addresses we watch:
.const RASTER  = $d012          // VIC-II: the line being drawn now (low 8 bits)
                                // https://commodorenavigator.com/memory-map.html#/addr/D012
.const JIFFY   = $a2            // KERNAL clock, +1 every 1/60 second
                                // https://commodorenavigator.com/memory-map.html#/addr/A2
.const JOY2    = $dc00          // CIA 1 port A: joystick in port 2
                                // https://commodorenavigator.com/memory-map.html#/addr/DC00
.const BANKING = $01            // the CPU port: which ROMs are visible
                                // https://commodorenavigator.com/memory-map.html#/addr/01
.const BASICROM = $a000         // first byte of the BASIC ROM
                                // https://commodorenavigator.com/memory-map.html#/addr/A000

.const OUT = $fb                // pointer: where printHex writes ($fb/$fc)


start:
        jsr CLEAR_SCREEN

//------------------------------------------------------------------------------
//  Print the labels once
//------------------------------------------------------------------------------
//  Each label is 12 characters long and goes on its own line (4, 6, 8, 10,
//  12). One loop of 12 copies all five at once: X is the column, and each
//  label sits 12 bytes further on in the table.

        ldx #0
labels:
        lda labelText, x
        sta SCREEN + 4*40 + 2, x
        lda labelText + 12, x
        sta SCREEN + 6*40 + 2, x
        lda labelText + 24, x
        sta SCREEN + 8*40 + 2, x
        lda labelText + 36, x
        sta SCREEN + 10*40 + 2, x
        lda labelText + 48, x
        sta SCREEN + 12*40 + 2, x
        inx
        cpx #12
        bne labels

//------------------------------------------------------------------------------
//  The live loop: read each address, print it as hex, forever
//------------------------------------------------------------------------------

loop:
        lda #<(SCREEN + 4*40 + 16)      // where to print
        sta OUT
        lda #>(SCREEN + 4*40 + 16)
        sta OUT+1
        lda RASTER                      // read the address ...
        jsr printHex                    // ... and show it

        lda #<(SCREEN + 6*40 + 16)
        sta OUT
        lda #>(SCREEN + 6*40 + 16)
        sta OUT+1
        lda JIFFY
        jsr printHex

        lda #<(SCREEN + 8*40 + 16)
        sta OUT
        lda #>(SCREEN + 8*40 + 16)
        sta OUT+1
        lda JOY2                        // $7f = idle. Each direction and
        jsr printHex                    // fire clears one bit (Lesson 11)

        lda #<(SCREEN + 10*40 + 16)
        sta OUT
        lda #>(SCREEN + 10*40 + 16)
        sta OUT+1
        lda BANKING                     // usually $37: BASIC, I/O, KERNAL
        jsr printHex

        lda #<(SCREEN + 12*40 + 16)
        sta OUT
        lda #>(SCREEN + 12*40 + 16)
        sta OUT+1
        lda BASICROM                    // always $94: it's ROM, it can't
        jsr printHex                    // change (try writing to it!)

        jmp loop


//------------------------------------------------------------------------------
//  printHex: print A as two hex digits at (OUT)
//    in: A = the byte, OUT = screen address.   uses: A, Y
//------------------------------------------------------------------------------
//  A byte is two "nibbles" of 4 bits, each one hex digit 0-F. The high
//  nibble is shifted down with four LSRs; the low one is cut out with AND.
//  A table turns 0-15 into the screen code of the digit.

printHex:
        pha                     // keep the byte for the low nibble
        lsr                     // shift right 4 times: high nibble -> low
        lsr
        lsr
        lsr
        tay
        lda hexDigits, y        // screen code of the digit
        ldy #0
        sta (OUT), y            // first digit
        pla                     // the byte again
        and #%00001111          // keep the low nibble
        tay
        lda hexDigits, y
        ldy #1
        sta (OUT), y            // second digit
        rts

//  Screen codes: digits 0-9 are 48-57, letters A-F are 1-6.
//  [KICK ASSEMBLER] .encoding + .text "0123456789ABCDEF" would do this.
//  PLAIN 6502 VERSION: the numbers themselves:
hexDigits:
        .byte 48,49,50,51,52,53,54,55,56,57,1,2,3,4,5,6

.encoding "screencode_upper"
labelText:
        .text "RASTER $D012"
        .text "CLOCK  $00A2"
        .text "JOY 2  $DC00"
        .text "BANKS  $0001"
        .text "ROM    $A000"


//------------------------------------------------------------------------------
//  TRY THIS
//------------------------------------------------------------------------------
//  1. Add a sixth line that shows $d41b. It's the SID's oscillator 3
//     output, used for random numbers in Lesson 17. (It reads 0 for now:
//     the SID voice isn't running yet.)
//     https://commodorenavigator.com/memory-map.html#/addr/D41B
//  2. Add "sta BASICROM" with any value before "jmp loop". Does the
//     display change? The write went to the RAM under the ROM.
//  3. Look up $d012 in Commodore Navigator. Why does the raster value look
//     random here, when it actually counts up steadily?
//
//  This is the end of Part 1. NEXT: Part 2, "Screen and keyboard", starting
//  with Lesson 8, "Screen RAM and color RAM".
//==============================================================================
