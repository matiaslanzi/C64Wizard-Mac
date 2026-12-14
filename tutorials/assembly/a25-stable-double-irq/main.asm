//==============================================================================
//  ASSEMBLY TUTORIAL  .  Part 4: Interrupts and timing  .  Lesson 25
//  Stable raster: the double IRQ method
//==============================================================================
//
//  WHAT YOU WILL SEE
//    A red block in the top border with perfectly straight, perfectly still
//    edges, and a white stripe pattern under it that doesn't shimmer. Every
//    color change happens on exactly the same cycle of its line, every
//    frame. Compare with Lesson 24, where the edges shifted around.
//
//  WHAT YOU WILL LEARN
//    . where jitter comes from: the CPU finishes its instruction first
//    . the double IRQ trick: a second interrupt during a row of NOPs
//    . the final 1-cycle fix with CMP $d012 and a branch
//    . that from then on, every cycle of the frame is under your control
//
//==============================================================================

//  [KICK ASSEMBLER] BasicUpstart2, .const, .align (Lessons 3 and 24).
//  PLAIN 6502 VERSION: hand-written stub, NAME = value, and an address
//  ending in $00 instead of .align $100.
BasicUpstart2(start)

.const VIC_CTRL1   = $d011  // https://commodorenavigator.com/memory-map.html#/addr/D011
.const VIC_RASTER  = $d012  // https://commodorenavigator.com/memory-map.html#/addr/D012
.const VIC_IRQ     = $d019  // https://commodorenavigator.com/memory-map.html#/addr/D019
.const VIC_IRQMASK = $d01a
.const CIA1_ICR    = $dc0d
.const CIA2_ICR    = $dd0d
.const BORDER      = $d020
.const IRQ_VECTOR  = $fffe
.const NMI_VECTOR  = $fffa
.const IRQ_LINE    = 20     // the first IRQ. Must not be a badline (Lesson
                            // 24): the border is safe.


//------------------------------------------------------------------------------
//  WHERE JITTER COMES FROM
//------------------------------------------------------------------------------
//  The VIC-II raises its IRQ at a fixed cycle of the line. But the CPU only
//  looks at the IRQ line between instructions. If it was in the middle of a
//  7-cycle instruction, it finishes it first. So the handler starts 0 to 7
//  cycles late (plus the 7 cycles the CPU always needs to start an IRQ),
//  depending on what the main program happened to be doing.
//
//  THE DOUBLE IRQ
//  In the first handler, ask for a second IRQ on the very next line, allow
//  interrupts (CLI), and run a row of NOPs. NOP takes 2 cycles, so when the
//  second IRQ arrives, the CPU is at most 1 cycle away from the end of an
//  instruction: the jitter shrinks from 0-7 to 0-1.
//
//  THE LAST CYCLE
//  Then wait until the very end of that line and read $d012 twice in a
//  row with CMP. Depending on that 1 cycle, the second read either still
//  sees the same line or already the next one. BEQ takes 3 cycles when it
//  branches and 2 when it doesn't: exactly the 1 cycle we need to undo.


start:
        sei
        lda #%01111111
        sta CIA1_ICR
        sta CIA2_ICR
        lda CIA1_ICR
        lda CIA2_ICR
        lda #$35                // KERNAL out, own vectors (Lesson 22)
        sta $01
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
        lda VIC_CTRL1
        and #%01111111
        sta VIC_CTRL1
        cli

//  The main program does something with long instructions, to make the
//  jitter as bad as possible. INC abs,X takes 7 cycles.
mainLoop:
        inc $c000, x
        inc $c000, x
        inc $c000, x
        jmp mainLoop


//------------------------------------------------------------------------------
//  The first interrupt: line IRQ_LINE, jitter 0-7 cycles
//------------------------------------------------------------------------------
irq1:
        pha                     // save the registers (Lesson 22)
        txa
        pha
        tya
        pha
        lda #<irq2              // the next IRQ goes to irq2 ...
        sta IRQ_VECTOR
        lda #>irq2
        sta IRQ_VECTOR+1
        inc VIC_RASTER          // ... on the next line
        asl VIC_IRQ             // acknowledge. ASL reads $d019 and writes it
                                // back: the 1 bits that were set get written
                                // as 1s, which clears them. Same as LDA #1 /
                                // STA, a byte shorter.
        tsx                     // remember the stack pointer
        cli                     // let irq2 in, while we ...
//  ... wait in NOPs: 2 cycles each, so irq2 starts with only 0 or 1 cycle
//  of jitter. There must be enough NOPs to cover the rest of the line in
//  the worst case. If irq2 came after the last NOP, the CPU would run into
//  irq2's code first and then get interrupted inside it: crash.
//  [KICK ASSEMBLER] .fill 30, $ea writes 30 NOP opcodes ($ea).
//  PLAIN 6502 VERSION: write "nop" 30 times.
        .fill 30, $ea

//------------------------------------------------------------------------------
//  The second interrupt: line IRQ_LINE+1, jitter 0-1 cycle
//------------------------------------------------------------------------------
irq2:
        txs                     // throw away irq2's return address: we
                                // never go back into the NOPs
        ldx #8                  // wait until the end of the line
wait1:  dex
        bne wait1
        bit $00                 // 3 more cycles
        lda VIC_RASTER          // on the last cycle of the line or not ...
        cmp VIC_RASTER
        beq stable              // still the same line: branch, +1 cycle
stable:                         // FROM HERE ON: NO JITTER AT ALL

//------------------------------------------------------------------------------
//  Stable code: each line, red from one cycle to another
//------------------------------------------------------------------------------
//  The 63-cycle loop of Lesson 24, now starting at a known cycle. The red
//  part of each line starts and ends at exactly the same place every frame.
//                                        cycles
        ldx #0
blockLine:
        lda #2                  //  2
        sta BORDER              //  4   red from here ...
        lda stripes, x          //  4
        nop                     //  2
        nop                     //  2
        nop                     //  2
        nop                     //  2
        nop                     //  2
        nop                     //  2
        nop                     //  2
        sta BORDER              //  4   ... to here: then the stripe color
        ldy #4                  //  2
blockDelay:
        dey                     //  2 x 4
        bne blockDelay          //  3 x 3 + 2      -> delay loop: 19
        bit $ea                 //  3
        nop                     //  2
        nop                     //  2
        inx                     //  2
        cpx #24                 //  2   24 lines
        bne blockLine           //  3
//                                  -----
//                                  2+4+4+14+4+2+19+3+4+2+2+3 = 63

        lda #14
        sta BORDER

//  Next frame: irq1 again at IRQ_LINE.
        lda #<irq1
        sta IRQ_VECTOR
        lda #>irq1
        sta IRQ_VECTOR+1
        lda #IRQ_LINE
        sta VIC_RASTER
        asl VIC_IRQ             // acknowledge irq2
        pla
        tay
        pla
        tax
        pla
nmi:    rti


.align $100
stripes:
        .for (var i = 0; i < 24; i++) .byte (floor(i / 2) & 1) == 0 ? 1 : 0
//  [KICK ASSEMBLER] .for generates the table (Lesson 24).
//  PLAIN 6502 VERSION: .byte 1,1,0,0,1,1,0,0 ... 24 values.


//------------------------------------------------------------------------------
//  TRY THIS
//------------------------------------------------------------------------------
//  1. Remove the CMP $d012 / BEQ lines. Every other frame, the block now
//     jumps one cycle (8 pixels) to the side.
//  2. Move the red part: add or remove NOPs before the first STA BORDER.
//     Each NOP moves it 16 pixels to the right.
//  3. Change the main loop to plain NOPs. The edges stay put either way:
//     that's the point of a stable raster.
//
//  NEXT LESSON: Lesson 26, "Stable raster: the timer method".
//==============================================================================
