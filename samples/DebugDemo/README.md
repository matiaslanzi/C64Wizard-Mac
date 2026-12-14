# DebugDemo

A short Kick Assembler program for trying the debugger in C64Wizard.
It counts in a zero-page variable, calls a subroutine, and changes the border color.

The project comes with:

- a breakpoint on line 33 (`inc counter`) with the condition `counter == 5`: the red dot
  carries a white plus because it has a condition;
- three watches: `counter` (decimal), `$d020` (the border color, hex) and `message`
  (14 bytes shown as screen codes);
- a watchpoint on writes to `$d020`, switched off.

1. Open it: Help > Open Sample Project > DebugDemo (or File > Open Project… and choose
   `DebugDemo.c64proj`). `main.asm` opens in the editor.
2. Press F5 (Debug > Start Debugging). The app builds the program, starts VICE and stops
   at line 33 the first time `counter` is 5. A yellow arrow marks the line. The Registers
   dock shows A = $05; the Watches dock shows `counter` 5, the border color and
   "HELLO DEBUGGER".
3. Press F10 (Step Over). `counter` becomes 6 and turns red: it changed since the last stop.
   On `jsr setBorder`, F10 runs the whole subroutine as one step; F11 (Step Into) goes
   inside, Shift+F11 (Step Out) comes back.
4. View > Disassembly shows the machine code around the yellow arrow, with `loop:` and the
   source lines next to it. The red dot in its left column is the breakpoint.
5. Click on line 46 (`sta BORDER`) and press Cmd+F10 (Debug > Run to Cursor). The program
   runs to that line and stops.
6. Open the Breakpoints tab (next to Output at the bottom). Untick `main.asm:33` and tick
   `$d020 · write`, then press F5. The program stops on line 47, just after `sta BORDER`
   wrote the border color. Press F5 again: it stops on the next write. The Hits column
   counts them.
7. Double-click the breakpoint's Condition cell in the Breakpoints tab (or right-click its
   red dot > Breakpoint Condition…) to
   change the condition, for example `counter == 100`, or set "Ignore first" to let a
   number of hits pass. The helper row builds comparisons such as `A >= $10`.
8. Add your own watch: type `counter+1` in the Watches dock, or right-click `BORDER` in the
   editor > Add Watch. Right-click a watch to show it as binary, signed, a word or a dump,
   or to stop when the program writes it (Break on Write).
9. Click the margin next to another line, for example `cmp #200`, to add a plain
   breakpoint; click a red dot to remove it. F9 toggles the breakpoint on the cursor line.
10. Press Shift+F5 (Debug > Stop Debugging) to stop. VICE closes. Watches, breakpoints and
    watchpoints are saved in `DebugDemo.c64proj`.

On a Mac keyboard you may need to hold fn for the F keys. macOS uses F11 for Show Desktop
by default; Debug > Step Into and the toolbar buttons work either way.
