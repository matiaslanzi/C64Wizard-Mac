//==============================================================================
//  ASSEMBLY TUTORIAL  .  Part 8: Memory techniques  .  Lesson 49
//  Saving and loading files with the KERNAL
//==============================================================================
//
//  WHAT YOU WILL SEE
//    A screen of patterns. The program saves the screen memory to disk as
//    the file "SCREEN", clears the screen, and loads the file straight
//    back into screen memory: the picture reappears. Then try LOAD"$",8
//    and LIST: the file is on the disk. (A disk must be in drive 8: in
//    C64Wizard, attach a disk image; Lesson 27 of the BASIC tutorial.)
//
//  WHAT YOU WILL LEARN
//    . the KERNAL file routines: SETLFS, SETNAM, OPEN, CLOSE, LOAD, SAVE
//    . loading to the file's own address, or to one you choose
//    . sending a command to the drive (deleting a file)
//    . checking for errors: carry set, and the error number in A
//
//==============================================================================

//  [KICK ASSEMBLER] BasicUpstart2, .const, .encoding/.text.
//  PLAIN 6502 VERSION: hand-written stub, NAME = value, the names as
//  PETSCII .byte numbers ("S" = 83 ...).
BasicUpstart2(start)


//------------------------------------------------------------------------------
//  THE KERNAL FILE ROUTINES
//------------------------------------------------------------------------------
//  The same calls BASIC's LOAD, SAVE, OPEN use, in a fixed "jump table" at
//  the top of the KERNAL, the same on every C64:
//    SETLFS $ffba  A = file number, X = device (8 = disk drive),
//                  Y = secondary address
//    SETNAM $ffbd  A = name length, X/Y = name address (low/high)
//    OPEN   $ffc0  open the file set up by SETLFS + SETNAM
//    CLOSE  $ffc3  A = file number
//    LOAD   $ffd5  A = 0 (load; 1 = verify), X/Y = where to load (if the
//                  secondary address was 0)
//    SAVE   $ffd8  A = a zero page address holding the start address,
//                  X/Y = end address + 1
//  On return, carry set means an error, with its number in A:
//    4 = file not found, 5 = device not present.
//  https://commodorenavigator.com/memory-map.html#/addr/FFD5
//
//  SECONDARY ADDRESS FOR LOAD
//    0: load to the address in X/Y (like LOAD"NAME",8)
//    1: load to the address saved in the file (like LOAD"NAME",8,1)
//  A saved file always starts with its 2-byte load address.

.const SETLFS = $ffba
.const SETNAM = $ffbd
.const OPEN   = $ffc0
.const CLOSE  = $ffc3
.const LOAD   = $ffd5
.const SAVE   = $ffd8
.const CHROUT = $ffd2
.const START  = $fb         // zero page pointer for SAVE
.const SCREEN = $0400


start:
//  A pattern to save: every screen byte gets its position's low byte.
        ldx #0
pattern:
        txa
        sta SCREEN, x
        sta SCREEN + $100, x
        sta SCREEN + $200, x
        sta SCREEN + $2e8, x
        inx
        bne pattern

//------------------------------------------------------------------------------
//  1. Delete an old "SCREEN" file, if there is one: the command "S0:SCREEN"
//     sent to the drive's command channel, 15. (BASIC: OPEN 15,8,15,"S0:..")
//------------------------------------------------------------------------------
        lda #scratchEnd - scratch
        ldx #<scratch
        ldy #>scratch
        jsr SETNAM
        lda #15                 // file 15, device 8, secondary 15: the
        ldx #8                  // command channel
        ldy #15
        jsr SETLFS
        jsr OPEN                // opening it sends the name as a command
        bcs error
        lda #15
        jsr CLOSE

//------------------------------------------------------------------------------
//  2. Save $0400-$07e7 as "SCREEN"
//------------------------------------------------------------------------------
        lda #nameEnd - name
        ldx #<name
        ldy #>name
        jsr SETNAM
        lda #1
        ldx #8
        ldy #0
        jsr SETLFS
        lda #<SCREEN            // the start, in zero page
        sta START
        lda #>SCREEN
        sta START + 1
        lda #START              // A = WHERE the start pointer is
        ldx #<(SCREEN + 1000)   // the end + 1
        ldy #>(SCREEN + 1000)
        jsr SAVE
        bcs error

//------------------------------------------------------------------------------
//  3. Clear the screen, then load the file back to $0400
//------------------------------------------------------------------------------
        lda #147
        jsr CHROUT
        lda #nameEnd - name     // (SETNAM and SETLFS again: SAVE may
        ldx #<name              //  have changed the settings)
        ldy #>name
        jsr SETNAM
        lda #1
        ldx #8
        ldy #0                  // 0: load to X/Y, not the file's address
        jsr SETLFS
        lda #0                  // 0 = load
        ldx #<SCREEN
        ldy #>SCREEN
        jsr LOAD
        bcs error
        ldx #0                  // (X/Y now hold the end address + 1)
        lda #<doneText
        ldy #>doneText
        jmp print

error:  pha                     // A = the error number
        lda #<errText
        ldy #>errText
        jsr print
        pla
        clc
        adc #48                 // 0-9 as a PETSCII digit
        jsr CHROUT
        lda #13
        jmp CHROUT

//  print: print the 0-terminated text at A/Y. (Self-modifying, Lesson 47.)
print:  sta text + 1
        sty text + 2
        ldx #0
text:   lda $ffff, x
        beq printed
        jsr CHROUT
        inx
        bne text
printed:
        rts


.encoding "petscii_upper"
scratch:    .text "S0:SCREEN"
scratchEnd:
name:       .text "SCREEN"
nameEnd:
doneText:   .byte 19            // HOME: print at the top
            .fill 23, 17        // cursor down 23 times: the bottom rows
            .text "LOADED BACK FROM DISK!"
            .byte 13, 0
errText:    .byte 13
            .text "DISK ERROR "
            .byte 0


//------------------------------------------------------------------------------
//  NOTES
//------------------------------------------------------------------------------
//  . Only the screen codes are saved; color RAM ($d800) is separate.
//  . The KERNAL uses interrupts and the CIAs while loading: don't switch
//    the KERNAL out (Lesson 48) or disable the IRQ when you call it.
//  . Games load their levels and music exactly like this, usually with
//    secondary address 1 so each file goes back where it came from. Many
//    use a "fastloader" instead: their own drive code, many times faster.
//    That's an advanced topic of its own.


//------------------------------------------------------------------------------
//  TRY THIS
//------------------------------------------------------------------------------
//  1. Load the file to $0400 + 200 instead: the picture shifts 5 rows.
//  2. Save color RAM too, as a second file "COLORS".
//  3. Change the name to "NOFILE" in step 3 only: error 4, file not found.
//  4. Detach the disk and run again: which error now? (An empty drive
//     gives 4, file not found. No drive at all gives 5.)
//
//  NEXT LESSON: Lesson 50, "Packing data: RLE and crunchers".
//==============================================================================
