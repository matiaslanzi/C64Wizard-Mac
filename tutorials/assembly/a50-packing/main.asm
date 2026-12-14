//==============================================================================
//  ASSEMBLY TUTORIAL  .  Part 8: Memory techniques  .  Lesson 50
//  Packing data: run-length encoding and crunchers
//==============================================================================
//
//  WHAT YOU WILL SEE
//    A framed title screen in color stripes. It's stored in the program
//    packed: 2000 bytes of screen and color shrink to a few hundred. A
//    little routine unpacks it straight into screen and color memory.
//    The bottom line shows the two sizes.
//
//  WHAT YOU WILL LEARN
//    . run-length encoding (RLE): the simplest packer
//    . packing at assembly time, unpacking at run time
//    . the 6502 unpacker: 16-bit pointers that move by variable amounts
//    . crunchers like Exomizer: packing a whole program
//
//==============================================================================

//  [KICK ASSEMBLER] BasicUpstart2, .const, .encoding/.text, and the
//  script below that builds and packs the screen (.function, .while,
//  List()). PLAIN 6502 VERSION: draw the screen in an editor such as
//  a character screen editor, save it, pack it with a packing
//  tool, and include the result:  .import binary "title.rle"
//  (ACME: !binary "title.rle"). The unpacker is plain 6502 either way.
BasicUpstart2(start)


//------------------------------------------------------------------------------
//  RUN-LENGTH ENCODING
//------------------------------------------------------------------------------
//  A title screen is mostly long runs of the same byte: 300 spaces, 38
//  line pieces, 40 of one color. RLE stores each run as two bytes:
//        count, value          e.g.  200, 32  = "200 spaces"
//  and a count of 0 marks the end. Bad for data without runs (it can even
//  double the size), great for screens, maps and color.
//  It unpacks into screen and color RAM:
//    https://commodorenavigator.com/memory-map.html#/addr/D800

.const SCREEN    = $0400
.const COLORRAM = $d800
.const SRC       = $fb
.const DST       = $fd


start:
        lda #0
        sta $d020
        sta $d021

        lda #<screenPacked      // unpack the screen ...
        ldx #>screenPacked
        ldy #>SCREEN
        jsr unpack
        lda #<colorPacked      // ... and the colors
        ldx #>colorPacked
        ldy #>COLORRAM
        jsr unpack

        ldx #0                  // the sizes on the bottom line
sizes:  lda sizeText, x
        beq wait
        sta SCREEN + 24 * 40, x
        lda #1
        sta COLORRAM + 24 * 40, x
        inx
        bne sizes

wait:   lda $dc01               // wait for RUN/STOP (Lesson 15)
        and #%10000000
        bne wait
        lda #147
        jsr $ffd2
        lda #14
        sta $d020
        lda #6
        sta $d021
        rts


//------------------------------------------------------------------------------
//  unpack: RLE data at A/X (low/high) to the page Y
//------------------------------------------------------------------------------
unpack:
        sta SRC
        stx SRC + 1
        sty DST + 1
        lda #0
        sta DST
run:    ldy #0
        lda (SRC), y            // the count
        beq unpacked            // 0: the end
        tax                     // X = count
        iny
        lda (SRC), y            // A = the value
        ldy #0
fill:   sta (DST), y            // count copies of it
        iny
        dex
        bne fill
        tya                     // DST += count (Y = count now)
        clc
        adc DST
        sta DST
        bcc noCarry
        inc DST + 1
noCarry:
        lda SRC                 // SRC += 2
        clc
        adc #2
        sta SRC
        bcc run
        inc SRC + 1
        bne run                 // (always: SRC+1 is never 0 here)
unpacked:
        rts


//==============================================================================
//  BUILDING AND PACKING THE SCREEN AT ASSEMBLY TIME
//==============================================================================
//  [KICK ASSEMBLER] script: none of this ends up in the program except
//  the two .byte lists at the end.

.function rle(data) {
    .var out = List()
    .var i = 0
    .while (i < data.size()) {
        .var value = data.get(i)
        .var count = 1
        .while (i + count < data.size() && data.get(i + count) == value && count < 255) {
            .eval count++
        }
        .eval out.add(count, value)
        .eval i = i + count
    }
    .eval out.add(0)
    .return out
}

//  Screen codes for text (Lesson 9): A-Z are 1-26, the rest as PETSCII.
.function code(ch) {
    .if (ch >= 'a' && ch <= 'z') .return ch - 'a' + 1
    .return ch
}

.var scr = List()
.var col = List()
.for (var i = 0; i < 1000; i++) {
    .eval scr.add(32)
    .eval col.add(List().add(6, 14, 3, 1, 3, 14).get(mod(floor(i / 40), 6)))
}
.for (var x = 1; x < 39; x++) {             // the frame
    .eval scr.set(x + 1 * 40, $40)
    .eval scr.set(x + 22 * 40, $40)
}
.for (var y = 2; y < 22; y++) {
    .eval scr.set(1 + y * 40, $5d)
    .eval scr.set(38 + y * 40, $5d)
}
.eval scr.set(1 + 1 * 40, $70)
.eval scr.set(38 + 1 * 40, $6e)
.eval scr.set(1 + 22 * 40, $6d)
.eval scr.set(38 + 22 * 40, $7d)
.var lines = List().add("c64 wizard", "assembly tutorial", "part 8", "packed with rle")
.var rows = List().add(8, 10, 13, 15)
.for (var l = 0; l < lines.size(); l++) {
    .var t = lines.get(l)
    .for (var c = 0; c < t.size(); c++) {
        .eval scr.set(20 - floor(t.size() / 2) + c + rows.get(l) * 40, code(t.charAt(c)))
    }
}

.var screenRle = rle(scr)
.var colorRle = rle(col)
screenPacked: .fill screenRle.size(), screenRle.get(i)
colorPacked: .fill colorRle.size(), colorRle.get(i)

.encoding "screencode_upper"
sizeText:
        .text "RAW 2000 BYTES. PACKED "
        .text toIntString(screenRle.size() + colorRle.size())
        .text " BYTES."
        .byte 0


//------------------------------------------------------------------------------
//  CRUNCHERS: PACKING A WHOLE PROGRAM
//------------------------------------------------------------------------------
//  Better packers look for repeated SEQUENCES, not just runs ("the same 12
//  bytes as 300 bytes ago"): the LZ family. On the C64 the best known is
//  Exomizer (free, runs on your Mac). It packs a finished .prg into a
//  self-extracting one:
//        exomizer sfx sys main.prg -o main-packed.prg
//  The packed file unpacks itself in a second or two and starts the
//  program. Programs often shrink to half or less, so they load faster.
//  Exomizer can also pack single data files ("exomizer mem"), unpacked by
//  a small 6502 routine that comes with it, like ours above.
//  Demos use a cruncher on everything: Lesson 46's generated speedcode is
//  another way to keep files small.


//------------------------------------------------------------------------------
//  TRY THIS
//------------------------------------------------------------------------------
//  1. Make the colors change every character instead of every row
//     (mod(i, 6)): watch the packed size explode. RLE needs runs.
//  2. Add your name in the frame.
//  3. Improve the format: a count with bit 7 set could mean "copy the
//     next count bytes as they are", for data without runs.
//
//  NEXT LESSON: Part 9 begins. Lesson 51, "Opening the top and bottom
//  borders".
//==============================================================================
