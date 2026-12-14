//==============================================================================
//  ASSEMBLY TUTORIAL  .  Part 10: Projects  .  Lesson 59
//  Kick Assembler power tools
//==============================================================================
//
//  WHAT YOU WILL SEE
//    Three colored boxes drawn on the screen, a line of text, and the
//    border flashing through a color table. Small, because this lesson
//    is about how the SOURCE is written: macros, pseudo commands, scopes,
//    namespaces, scripts and memory blocks. Each tool is shown next to the
//    plain 6502 it stands for.
//
//  WHAT YOU WILL LEARN
//    . .macro: a block of code you can "call" at assembly time
//    . .pseudocommand: your own instruction, with addressing modes
//    . scopes and namespaces: local labels that don't clash
//    . assembly-time scripts: .var, .for, .if, .function, .print
//    . named memory blocks, and what segments are for
//
//==============================================================================

//  EVERYTHING in this lesson is [KICK ASSEMBLER]. Other assemblers have
//  their own versions (ACME: !macro, 64tass: .macro / .block, ca65:
//  .macro / .proc / .segment), with different spelling but the same
//  ideas. The "PLAIN 6502" notes show what the assembler writes out.


//------------------------------------------------------------------------------
//  MEMORY BLOCKS AND SEGMENTS: where things go
//------------------------------------------------------------------------------
//  "* = address" starts a new block of memory. Kick lets you give it a
//  name, shown in the memory map of the build output:
//      * = $2000 "Data"
//  For big projects Kick also has SEGMENTS (.segmentdef, .segment): named
//  memory areas you can send code or data to from anywhere in the source,
//  and choose which ones go into which output file. See the Kick
//  Assembler manual, chapter "Segments".
//  PLAIN 6502 VERSION: "* = $2000", without the name.

BasicUpstart2(start)            // (Lesson 3: a macro that comes with Kick)


//------------------------------------------------------------------------------
//  MACROS
//------------------------------------------------------------------------------
//  A macro is pasted in where it's used, with its parameters filled in.
//  It's not a subroutine: no JSR, no RTS, no time lost, but the code is
//  there as many times as you use it.
.macro fillBox(screenAddr, width, height, char, color) {
    .for (var row = 0; row < height; row++) {
        ldx #width - 1
    !:  lda #char
        sta screenAddr + row * 40, x
        lda #color
        sta screenAddr + row * 40 + $d400, x   // $0400 + $d400 = $d800
        dex
        bpl !-                  // "!-": the nearest "!" label backwards
    }
}
//  fillBox($0400 + 2*40 + 2, 6, 3, 160, 2) writes out, for each of the 3
//  rows (PLAIN 6502 VERSION):
//        ldx #5
//  l1:   lda #160
//        sta $0452, x
//        lda #2
//        sta $d852, x
//        dex
//        bpl l1


//------------------------------------------------------------------------------
//  PSEUDO COMMANDS
//------------------------------------------------------------------------------
//  Like macros, but used like an instruction, and the parameters keep
//  their addressing mode: "mov #5 : $d020" or "mov $fb : $d020".
//  Parameters are separated with ":".
.pseudocommand mov source : target {
    lda source
    sta target
}
//  A 16-bit one. _16bit_nextArgument() turns "#$1234" into "#$12" (high)
//  and "$fb" into "$fc": the next byte of the same argument.
.pseudocommand mov16 source : target {
    lda source
    sta target
    lda _16bitnextArgument(source)
    sta _16bitnextArgument(target)
}
.function _16bitnextArgument(arg) {
    .if (arg.getType() == AT_IMMEDIATE)
        .return CmdArgument(arg.getType(), >arg.getValue())
    .return CmdArgument(arg.getType(), arg.getValue() + 1)
}
//  PLAIN 6502 VERSION of  mov16 #$1234 : $fb
//        lda #$34
//        sta $fb
//        lda #$12
//        sta $fc
//  (Careful: for the immediate case the FIRST lda must take the low byte.
//  "lda #$1234" in Kick uses the low byte automatically.)


//------------------------------------------------------------------------------
//  SCRIPTS: the assembler as a calculator
//------------------------------------------------------------------------------
//  .var, .const, .function, .for, .if and .print run while assembling.
//  Lessons 46, 50, 54 and 57 used them to make tables, packed data and
//  even sounds. .print writes to the assembler's output: handy to check.
.var boxCount = 3
.print "Boxes: " + boxCount
.function boxAddress(n) { .return $0400 + (4 + n * 5) * 40 + 4 + n * 10 }


start:
        mov #0 : $d021          // black background
        lda #147
        jsr $ffd2

        .for (var n = 0; n < boxCount; n++) {
            fillBox(boxAddress(n), 8, 4, 160, n + 2)
        }

        mov16 #message : $fb    // a pointer, set in one line
        jsr Text.print

        ldx #0                  // flash the border through the table
flash:  lda #200                // (wait for the raster, Lesson 20)
wait:   cmp $d012
        bne wait
        lda Colors.table, x    // a label inside a namespace
        sta $d020
        inx
        cpx #Colors.SIZE
        bne flash
        mov #14 : $d020
        mov #6 : $d021
        rts


//------------------------------------------------------------------------------
//  SCOPES AND NAMESPACES
//------------------------------------------------------------------------------
//  A { } block is a scope: labels inside it are local. Two routines can
//  both have a "loop" label. A named scope (label + braces) or a
//  .namespace can be reached from outside with a dot: Text.print.
//  PLAIN 6502 VERSION: unique label names (text_print, text_loop ...).
Text: {
print:  ldy #0
loop:   lda ($fb), y
        beq done
        jsr $ffd2
        iny
        bne loop
done:   rts
}

* = $2000 "Data"                // data goes to $2000, from here
.namespace Colors {
    .label SIZE = 16            // (".label" names a number, like .const)
    table: .fill SIZE, i        // all 16 colors
}
message:
        .byte 19, 5             // HOME, white
        .text "MACROS, PSEUDO COMMANDS, SCOPES."
        .byte 0
//  https://commodorenavigator.com/memory-map.html#/addr/D020


//------------------------------------------------------------------------------
//  TRY THIS
//------------------------------------------------------------------------------
//  1. Change boxCount to 5. Where does the 5th box land? Fix boxAddress.
//  2. Write a pseudo command "add16 source : target" for 16-bit adds
//     (Lesson 13), using _16bitnextArgument.
//  3. Look at the build output: "Boxes: 3" from .print, and the memory
//     map with the "Data" block.
//
//  NEXT LESSON: Lesson 60, "A complete game".
//==============================================================================
