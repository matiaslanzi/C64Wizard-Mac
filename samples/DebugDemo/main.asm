// DebugDemo: a small program for trying the C64Wizard debugger.
//
// F5 builds, starts VICE and stops at the breakpoint saved in this project: the red dot
// with a white plus on "inc counter" below. The plus means it has a condition: it only
// stops when counter == 5. The Watches dock shows counter, the border color and the
// message; values that changed since the last stop are red. Then:
//   F10        step over (runs a whole JSR as one step)
//   F11        step into (goes inside setBorder)
//   Shift+F11  step out (finishes setBorder and returns to the loop)
//   Cmd+F10    run to the line the cursor is on
//   F5         continue to the next stop
//   Shift+F5   stop debugging and close VICE
// The Breakpoints dock lists the breakpoint and a watchpoint on $d020 (the border):
// tick the watchpoint and press F5 to stop whenever the program writes the border color.

BasicUpstart2(start)                // "10 SYS 2064": RUN starts the program at start

.label counter = $fb                // zero-page variable (a watch, and the condition)
.const BORDER  = $d020              // VIC-II border color register (the watchpoint)

        * = $0810 "Main"
start:
        ldx #0
!copy:  lda message,x               // put the message on the screen
        sta $0400,x
        inx
        cpx #message_end - message
        bne !copy-
        lda #0
        sta counter                 // counter = 0

loop:
        inc counter                 // <- breakpoint here: stops when counter == 5
        lda counter                 // A = counter (see the Registers dock)
        jsr setBorder               // F11 steps into setBorder, F10 steps over it
        lda counter
        cmp #200                    // set a breakpoint here to stop once per lap
        bne loop
        lda #0                      // counter reached 200: start again
        sta counter
        jmp loop

// Sets the border color from the low 4 bits of A.
setBorder:
        and #$0f                    // colors are 0-15
        sta BORDER                  // the $d020 watchpoint stops just after this write, on rts
        rts                         // Shift+F11 (step out) returns to the loop

message:
        .text "hello debugger"      // screen codes: the "message" watch shows them as text
message_end:
