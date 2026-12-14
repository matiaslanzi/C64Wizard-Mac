//==============================================================================
//  ASSEMBLY TUTORIAL  .  Part 4: Interrupts and timing  .  Lesson 18
//  What an interrupt is: the IRQ vector
//==============================================================================
//
//  WHAT YOU WILL SEE
//    The program returns to BASIC straight away, with READY. But the border
//    keeps changing color, slowly, all by itself, while you type and even
//    while you LIST or RUN other things. Your code is running "in the
//    background", 60 times a second.
//
//  WHAT YOU WILL LEARN
//    . what an interrupt (IRQ) is and where the C64 gets them from
//    . the KERNAL's IRQ vector at $0314/$0315, and how to hook it
//    . SEI and CLI, and why you need them while changing the vector
//    . passing control on to the KERNAL with JMP $ea31
//
//==============================================================================

//  [KICK ASSEMBLER] BasicUpstart2, .const (Lesson 3).
//  PLAIN 6502 VERSION: hand-written stub (Lesson 2) and NAME = value.
BasicUpstart2(start)


//------------------------------------------------------------------------------
//  INTERRUPTS
//------------------------------------------------------------------------------
//  An interrupt is a signal from a chip that says "stop what you're doing,
//  run this, then carry on". The CPU finishes its current instruction,
//  pushes the return address and the flags on the stack, and jumps to the
//  address stored at $fffe/$ffff (in the KERNAL ROM).
//
//  On a normal C64, CIA 1's timer fires an IRQ 60 times a second. The
//  KERNAL's IRQ handler then blinks the cursor, scans the keyboard and
//  updates the clock (TI). Before doing that, it jumps through a vector in
//  RAM, at $0314/$0315. That RAM vector is our way in: point it at our own
//  code, and our code runs on every IRQ.
//    https://commodorenavigator.com/memory-map.html#/addr/314
//
//  At the end, our code jumps to $ea31, where the KERNAL's normal handler
//  continues: the cursor, keyboard and clock keep working.
//    https://commodorenavigator.com/memory-map.html#/addr/EA31

.const IRQ_VECTOR = $0314
.const KERNAL_IRQ = $ea31
.const BORDER     = $d020   // https://commodorenavigator.com/memory-map.html#/addr/D020


start:
//------------------------------------------------------------------------------
//  Hook the vector
//------------------------------------------------------------------------------
//  The vector is two bytes. If an IRQ came between writing the low byte and
//  the high byte, the CPU would jump to a half-old, half-new address and
//  crash. SEI ("set interrupt disable") holds IRQs back until CLI.

        sei
        lda #<irq
        sta IRQ_VECTOR
        lda #>irq
        sta IRQ_VECTOR+1
        cli
        rts                     // back to BASIC. Our IRQ stays hooked!


//------------------------------------------------------------------------------
//  The interrupt handler: runs 60 times a second
//------------------------------------------------------------------------------
//  The KERNAL has already saved A, X and Y on the stack before jumping
//  through $0314, and it restores them at the end. So we can use them.
//  Rule for all interrupt code: be quick. The main program is frozen while
//  it runs.

irq:
        dec delay               // only change the color every 15th IRQ,
        bne done                // 4 times a second, or it's a blur
        lda #15
        sta delay
        inc BORDER              // next border color
done:
        jmp KERNAL_IRQ          // let the KERNAL do its usual work

delay:  .byte 15


//------------------------------------------------------------------------------
//  WHY THIS IS SO USEFUL
//------------------------------------------------------------------------------
//  Music players, raster effects, scrolling text, game timing: nearly every
//  C64 program does its regular work in an interrupt. The main program can
//  do something else, or nothing at all, and the timing stays perfect.
//
//  Don't RUN this twice: the second time, BASIC's RUN keeps the vector, but
//  if you load another program over $0810, the IRQ jumps into the new
//  program's bytes and crashes. RUN/STOP + RESTORE puts the vector back to
//  $ea31.


//------------------------------------------------------------------------------
//  TRY THIS
//------------------------------------------------------------------------------
//  1. Change the background ($d021) instead, every 60th IRQ: once a second.
//  2. Show a ticking counter in the top right corner of the screen
//     ($0427), incrementing on every IRQ. Then type on the screen.
//  3. Replace JMP $ea31 with JMP $ea81: that skips the KERNAL's work but
//     still ends the interrupt properly. What stops working?
//     https://commodorenavigator.com/memory-map.html#/addr/EA81
//
//  NEXT LESSON: Lesson 19, "Raster interrupts".
//==============================================================================
