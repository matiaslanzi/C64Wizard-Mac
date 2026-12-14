//==============================================================================
//  ASSEMBLY TUTORIAL  .  Part 5: VIC-II graphics  .  Lesson 29
//  VIC-II banks: $dd00 and $d018
//==============================================================================
//
//  WHAT YOU WILL SEE
//    Four different screens, each filled with its own pattern and message.
//    Press a key (1 to 4) to flip between them instantly. Screen 4 lives in
//    another VIC-II bank, at $4400, with its own copy of the font.
//
//  WHAT YOU WILL LEARN
//    . the VIC-II only sees 16 KB at a time: the four banks
//    . choosing the bank with CIA 2's port A ($dd00)
//    . choosing screen and charset inside the bank with $d018
//    . the character ROM "shadow" in banks 0 and 2
//    . telling the KERNAL where the screen is ($0288)
//
//==============================================================================

//  [KICK ASSEMBLER] BasicUpstart2, .const, .encoding/.text, .fill.
//  PLAIN 6502 VERSION: hand-written stub, NAME = value, screen codes as
//  .byte numbers.
BasicUpstart2(start)


//------------------------------------------------------------------------------
//  THE VIC-II SEES 16 KB
//------------------------------------------------------------------------------
//  The VIC-II has only 14 address lines: it can reach 16 KB. Two bits of
//  CIA 2's port A ($dd00, bits 0-1) supply the missing top two bits. They
//  are inverted:
//
//    $dd00 bits 1-0   bank   VIC-II sees
//         %11          0     $0000-$3fff   (the power-on bank)
//         %10          1     $4000-$7fff
//         %01          2     $8000-$bfff
//         %00          3     $c000-$ffff
//    https://commodorenavigator.com/memory-map.html#/addr/DD00
//
//  Inside the bank, $d018 chooses:
//    bits 7-4: the screen, in 1 KB steps    (%0001 = bank + $0400)
//    bits 3-1: the charset, in 2 KB steps   (%010  = bank + $1000)
//    https://commodorenavigator.com/memory-map.html#/addr/D018
//
//  In banks 0 and 2 the VIC-II sees the character ROM at $1000-$1fff (and
//  $9000-$9fff) instead of RAM: that's how it finds the font while the CPU
//  sees RAM there. Banks 1 and 3 have no font: you must copy one in.
//
//  The KERNAL prints to the page in $0288 (648). If you move the screen
//  and want PRINT or $ffd2 to follow, change $0288 too.
//    https://commodorenavigator.com/memory-map.html#/addr/288

.const CIA2_PRA = $dd00
.const VIC_MEM  = $d018
.const SCR_PAGE = $0288
.const GETIN    = $ffe4
.const PTR      = $fb

//  The four screens:
//    1: bank 0, screen $0400 (normal)    $d018 = %0001 010 1 = $15
//    2: bank 0, screen $0c00             $d018 = %0011 010 1 = $35
//       (not $0800: this program is there)
//    3: bank 0, screen $2000             $d018 = %1000 010 1 = $85
//    4: bank 1 ($4000), screen $4400, our copy of the font at $4800
//                                        $d018 = %0001 001 1 = $13
//       (inside the bank: screen at +$0400, font at +$0800)

start:
        jsr fillScreens

loop:   jsr GETIN               // wait for a key
        cmp #'1'
        beq show1
        cmp #'2'
        beq show2
        cmp #'3'
        beq show3
        cmp #'4'
        beq show4
        cmp #'Q'
        bne loop
        jmp show1q

show1:  lda #%11                // bank 0
        ldx #$15
        ldy #$04
        jmp setScreen
show2:  lda #%11
        ldx #$35
        ldy #$0c
        jmp setScreen
show3:  lda #%11
        ldx #$85
        ldy #$20
        jmp setScreen
show4:  lda #%10                // bank 1
        ldx #$13
        ldy #$44
        jmp setScreen

show1q: lda #%11                // Q: back to screen 1 and BASIC
        ldx #$15
        ldy #$04
        jsr setScreenOnly
        rts

setScreen:
        jsr setScreenOnly
        jmp loop

//  A = bank bits, X = $d018, Y = screen page for the KERNAL
setScreenOnly:
        sta bankBits
        lda CIA2_PRA
        and #%11111100          // keep the other 6 bits (serial bus!)
        ora bankBits
        sta CIA2_PRA
        stx VIC_MEM
        sty SCR_PAGE
        rts
bankBits: .byte 0


//------------------------------------------------------------------------------
//  fillScreens: a pattern and a message on each screen
//------------------------------------------------------------------------------
fillScreens:
//  Screen 4 needs a font: copy the upper case ROM font (2 KB) to $4800.
        sei
        lda #$33
        sta $01
        ldx #0
font:
        .for (var p = 0; p < 8; p++) {
        lda $d000 + p*$100, x
        sta $4800 + p*$100, x
        }
        inx
        bne font
        lda #$37
        sta $01
        cli
//  [KICK ASSEMBLER] .for repeats the two lines for p = 0 to 7.
//  PLAIN 6502 VERSION: write the 16 lines out, or use the pointer loop of
//  Lesson 27.

        ldx #0
        lda #$04                // screen 1 at $0400
        ldy #0
        jsr fillOne
        lda #$0c                // screen 2 at $0c00
        ldy #1
        jsr fillOne
        lda #$20                // screen 3 at $2000
        ldy #2
        jsr fillOne
        lda #$44                // screen 4 at $4400
        ldy #3
        jsr fillOne

//  Color RAM is NOT part of the bank: it's always at $d800, shared by all
//  four screens. One color setup for all of them.
        ldx #0
        lda #1
color: sta $d800, x
        sta $d900, x
        sta $da00, x
        sta $dae8, x
        inx
        bne color
        rts

//  A = screen page, Y = screen number 0-3
fillOne:
        sta PTR+1
        lda #0
        sta PTR
        lda patterns, y
        ldx #4                  // 4 pages (the last 24 bytes are the
fillPage:                       // sprite pointers: harmless here)
        sty saveY
        ldy #0
fp:     sta (PTR), y
        iny
        bne fp
        inc PTR+1
        ldy saveY
        dex
        bne fillPage
        dec PTR+1               // back to the first page ...
        dec PTR+1
        dec PTR+1
        dec PTR+1
        lda #<(10*40 + 10)      // ... and write the message on row 10
        sta PTR
        lda #>(10*40 + 10)
        clc
        adc PTR+1
        sta PTR+1
        tya
        asl                     // Y * 20: the message's offset
        asl
        sta saveY
        asl
        asl
        clc
        adc saveY
        tax
        ldy #0
msg:    lda messages, x
        sta (PTR), y
        inx
        iny
        cpy #20
        bne msg
        rts
saveY:  .byte 0

patterns: .byte 102, 86, 81, 160    // checker, cross, ball, block

.encoding "screencode_upper"
messages:
        .text " SCREEN 1 AT $0400  "
        .text " SCREEN 2 AT $0C00  "
        .text " SCREEN 3 AT $2000  "
        .text " BANK 1, AT $4400!  "


//------------------------------------------------------------------------------
//  TRY THIS
//------------------------------------------------------------------------------
//  1. Write a key loop that flips screens 1 and 2 every frame: double
//     buffering. Draw on the hidden one, then show it.
//  2. Move screen 4 to bank 3 ($c000): $dd00 bits = %00. Where can the font
//     go there? (Not $d000: that's I/O for the CPU, but the VIC-II sees RAM.)
//  3. Press 3, then type: where do the letters appear? Why?
//
//  NEXT LESSON: Lesson 30, "Bitmap graphics".
//==============================================================================
