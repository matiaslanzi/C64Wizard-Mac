# Kick Assembler quick reference

C64Wizard builds with [Kick Assembler](http://theweb.dk/KickAssembler/) by Mads Nielsen. This
page lists the parts you will use most. The full manual (`KickAssembler.pdf`) comes in the
Kick Assembler download and is also on its website.

## A minimal program

```
BasicUpstart2(start)          // "10 SYS 2064": RUN starts the program

        * = $0810 "Main"      // put the code here; the name shows in the memory map
start:  lda #0
        sta $d020             // black border
        rts
```

## Numbers

| Write | Means |
|---|---|
| `42` | decimal |
| `$2a` | hex |
| `%00101010` | binary |
| `'a'` | a character |
| `#$2a` | the value itself (immediate), as in `lda #$2a` |
| `<label` / `>label` | the low / high byte of a 16-bit value |

## Labels

```
loop:   dex                   // a label
        bne loop
!:      dey                   // a nameless label
        bne !-                // the previous nameless label (!+ is the next one)
!loop:  inx                   // a local label: many !loop can exist
        bne !loop-
```

A `{ ... }` block makes the labels inside it local. `.label name = $d020` names an address.

## Data

```
.byte $01, $02, 3             // bytes (also .by)
.word $1234, start            // 16-bit words, low byte first (also .wo)
.dword $12345678              // 32-bit
.text "HELLO"                 // characters, in the current .encoding
.fill 40, $20                 // 40 bytes of $20
.fill 256, sin(i*PI/128)*127  // generated data; i counts from 0
.align $100                   // move to the next page boundary
```

`.encoding "screencode_upper"`, `"screencode_mixed"`, `"petscii_upper"` or `"petscii_mixed"`
chooses how `.text` turns characters into bytes.

## Constants and variables

```
.const SCREEN = $0400         // a constant
.var count = 0                // a variable for the assembler (changes as it runs)
.eval count = count + 1
```

## Including other files

```
#import "macros.asm"          // another source file (#importonce at its top: include it only once)
.import binary "chars.bin"    // the bytes of a file
.import binary "music.sid", $7e   // skip a header
.import c64 "picture.prg"     // a PRG file without its 2-byte load address
```

Graphics exported from C64Wizard's editors are normally pulled in this way.

## Macros, functions and loops

```
.macro SetBorder(color) {
        lda #color
        sta $d020
}
        SetBorder(2)          // write : in front (:SetBorder(2)) in older code

.function screenAddress(x, y) { .return SCREEN + y*40 + x }

.for (var i = 0; i < 8; i++) {
        lda #i
        sta $d027 + i
}

.if (count > 3) { nop } else { brk }
```

## Preprocessor

```
#define DEBUG                 // or set it in the project's defines (see Building)
#if DEBUG
        inc $d020
#elif PAL
        // ...
#else
        // ...
#endif
```

## Segments and output files

```
.file [name="part2.prg", segments="Part2"]
.segment Part2 [start=$c000]
        // code that goes into part2.prg
```

The DiskDemo sample uses this to write a second program next to the main one.

## Other useful directives

| Directive | What it does |
|---|---|
| `.pc = $c000` | the same as `* = $c000` |
| `.print "text"` | prints while assembling (shows in the Output panel) |
| `.error "text"` | stops the build with an error |
| `.assert "name", a, b` | checks that two values are equal |
| `.cpu _6502` | allows the illegal opcodes (the default, `_6502NoIllegals`, does not) |

The [6510 instruction set](cpu-6510.md) lists every instruction.
