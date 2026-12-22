//==============================================================================
//  ASSEMBLY TUTORIAL  .  Part 1: First steps  .  Lesson 4
//  Loops, branches and the status flags
//==============================================================================
//
//  WHAT YOU WILL SEE
//    A row of 40 stars across the middle of the screen, a rainbow line under
//    it, and the stars slowly cycling through all 16 colors.
//
//  WHAT YOU WILL LEARN
//    . the status flags Z (zero), N (negative) and C (carry)
//    . branch instructions: BNE, BEQ, BCC, BCS, BPL, BMI
//    . CMP, CPX and CPY: comparing without changing anything
//    . counting loops up and down, and loops inside loops
//
//==============================================================================

//  [KICK ASSEMBLER] BasicUpstart2 and .const, as in Lesson 3.
//  PLAIN 6502 VERSION: hand-written stub (Lesson 2) and NAME = value.
BasicUpstart2(start)

.const SCREEN = $0400           // https://commodorenavigator.com/memory-map.html#/zone/screen
.const COLOR  = $d800           // https://commodorenavigator.com/memory-map.html#/zone/color
.const CLEAR_SCREEN = $e544     // KERNAL: clear the screen (Lesson 10)
.const ROW    = 12              // the middle line of the 25
.const STAR   = 42              // screen code of "*"


//------------------------------------------------------------------------------
//  THE STATUS FLAGS
//------------------------------------------------------------------------------
//  After most instructions the CPU sets some bits in its status register P,
//  the "flags". Branch instructions look at one flag and jump, or don't.
//
//    Z  zero      set when the result was 0           BEQ jumps if set,
//                                                     BNE jumps if clear
//    N  negative  copy of bit 7 of the result         BMI if set, BPL if clear
//    C  carry     set by compares, adds, shifts       BCS if set, BCC if clear
//
//  LDA, LDX, LDY, INX, DEX, INY, DEY, AND, ORA and friends all set Z and N.
//  STA, STX, STY and JMP don't change any flags.
//
//  A branch can only jump about 127 bytes forwards or 128 back. For longer
//  jumps, branch over a JMP.


start:
        jsr CLEAR_SCREEN

//------------------------------------------------------------------------------
//  LOOP 1: counting up with CPX
//------------------------------------------------------------------------------
//  Fill line 12 with stars. X goes 0, 1, 2 ... 39, and stops at 40.
//  CPX #40 compares X with 40 by working out X - 40 without keeping the
//  answer. It only sets the flags: Z is set when X = 40.

        ldx #0                  // start with X = 0
fill:
        lda #STAR
        sta SCREEN + ROW*40, x  // ", x" means: address + X. So this writes
                                // to $05e0, $05e1, ... as X counts up.
                                // (Indexed addressing; more in Lesson 5.)
        inx                     // next column
        cpx #40                 // did we reach 40?
        bne fill                // Branch if Not Equal (Z clear): loop again

//------------------------------------------------------------------------------
//  LOOP 2: counting down, with no compare at all
//------------------------------------------------------------------------------
//  DEX sets the Z flag by itself when X reaches 0. Counting down to zero
//  saves the CPX, which is why you'll see this pattern everywhere.
//  Here: give the line below the stars a rainbow of colors.
//  We write 40 cells, X = 40 down to 1, so the address is "minus 1".

        ldx #40
rainbow:
        lda #160                // screen code 160: a solid (reversed) space
        sta SCREEN + (ROW+1)*40 - 1, x
        txa                     // A = X ...
        and #15                 // ... keep the low 4 bits: a color 0 to 15
        sta COLOR + (ROW+1)*40 - 1, x
        dex                     // X = X - 1, and Z is set when it hits 0
        bne rainbow             // not zero yet: loop

//------------------------------------------------------------------------------
//  LOOP 3: loops inside loops, to wait
//------------------------------------------------------------------------------
//  The CPU is fast. To see the colors change, we waste time between steps.
//  Y counts 256 times; for each Y, X counts 256 times: 65536 rounds, about
//  a third of a second. (Part 4 shows the proper way to time things.)
//
//  The trick: LDX #0 then DEX gives 255, not -1. Registers wrap around:
//  0 - 1 = 255, and 255 + 1 = 0. So "start at 0, DEX, BNE" loops 256 times.

        ldy #0                  // Y holds the current color for the stars
cycle:
        tya                     // A = color
        ldx #39
paint:
        sta COLOR + ROW*40, x   // color every star with A
        dex
        bpl paint               // Branch if PLus: while X is 0 or more.
                                // After X = 0, DEX gives 255 = %11111111,
                                // bit 7 is set, N is set, and we stop.
                                // (Works because we start below 128.)

        ldx #0                  // the delay: two loops, one inside the other
delayOuter:
        lda #0                  // X and Y are busy, so A is the inner counter
delayInner:
        sec                     // A has no "DEC A" on the 6502: subtract 1
        sbc #1                  // with SEC + SBC instead (Lesson 13)
        bne delayInner          // 256 rounds
        dex
        bne delayOuter          // 256 times that

        iny                     // next color
        cpy #16                 // all 16 done?
        bcc cycle               // Branch if Carry Clear: Y is LESS than 16.
                                // CPY sets C when Y >= 16, clears it when less.
        ldy #0                  // start the colors again
        jmp cycle


//------------------------------------------------------------------------------
//  COMPARE CHEAT SHEET (CMP, CPX, CPY all work the same way)
//------------------------------------------------------------------------------
//    register =  value   ->  BEQ
//    register <> value   ->  BNE
//    register >= value   ->  BCS   (unsigned: 0..255)
//    register <  value   ->  BCC
//
//------------------------------------------------------------------------------
//  TRY THIS
//------------------------------------------------------------------------------
//  1. Make the star line only 20 stars long, centered on the screen.
//  2. Change the delay so the colors cycle twice as fast.
//  3. Change "bcc cycle" to "bne cycle". Does it still work? Why?
//  4. Fill the whole screen with stars: 1000 cells is more than X can count,
//     but four loops of 250 work. Try it.
//
//  NEXT LESSON: Lesson 5, "Addressing modes": all the ways an instruction
//  can find its data.
//==============================================================================
