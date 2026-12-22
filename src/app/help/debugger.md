# The debugger

The debugger runs your program in VICE and controls it from C64Wizard: it stops at
breakpoints, steps through your source one instruction at a time, and shows the CPU registers,
memory and the values you care about. It talks to VICE through VICE's binary monitor.

The quickest way to try it is **Help > Open Sample Project > DebugDemo**, which opens with a
breakpoint already set. Its `README.md` walks through every step.

## Starting and stopping

| Command | Key | What it does |
|---|---|---|
| Start Debugging / Continue | F5 | builds, starts VICE, sets the breakpoints and autostarts the program; when paused, continues |
| Pause | | stops the program wherever it is |
| Stop Debugging | Shift+F5 | ends the session and quits VICE |
| Step Over | F10 | runs one instruction; a `jsr` runs the whole subroutine |
| Step Into | F11 | runs one instruction, going into subroutines |
| Step Out | Shift+F11 | runs until the current subroutine returns |
| Run to Cursor | Cmd+F10 | runs until the line with the text cursor |
| Toggle Breakpoint | F9 | sets or clears a breakpoint on the cursor line |

All of them are in the **Debug** menu and on the debug toolbar too. On the toolbar, Start is
the green triangle, Pause the amber bars, Stop the red square, and the three steps are blue
arrows to or from an orange dot. A button is gray while it can't be used.

On a Mac keyboard the function keys may need the **fn** key, and macOS uses F11 for
*Show Desktop* (change it in System Settings > Keyboard > Keyboard Shortcuts). The menu and
toolbar work either way.

When the program stops, a **yellow arrow** in the margin marks the line that runs next.
Where there is no source for the current address (inside the KERNAL, for example), the
Disassembly panel opens by itself, and the status bar shows the instruction.

## Breakpoints

Click the shaded margin left of the line numbers (or the line number), press **F9**, or
right-click > **Toggle Breakpoint**. A red dot marks the breakpoint.

- A breakpoint on a line without code (a label or a comment) binds to the next line with code.
  One with no code near it is drawn hollow after the build.
- Breakpoints are saved in the project and checked again after every build, so they follow
  your code as it changes.
- Right-click a breakpoint for **Disable Breakpoint** (drawn hollow) or
  **Breakpoint Condition…**.

### The Breakpoints panel

**View > Breakpoints** lists every breakpoint with a checkbox to enable it, its location,
condition, ignore count and how many times it was hit (Hits). Double-click a location to go to
the source; double-click a condition, or click **Edit…**, to change it.

### Conditions and ignore counts

A condition makes a breakpoint stop only when it is true. Write it in plain terms:

```
counter == 5
A >= $10 && X != 0
```

- A label means the byte in memory at that label.
- Numbers are decimal, `$` for hex and `%` for binary.
- The registers are `A`, `X`, `Y`, `SP`, `PC` and `FL` (the flags).
- The helper row in the dialog builds one comparison for you.

**Ignore first** lets that many hits pass before the breakpoint stops, counted from the start
of the session. The breakpoint is drawn with a small plus when it has a condition or an
ignore count.

### Raster-line breakpoints

**Break at Raster Line…** in the Breakpoints panel stops the program each frame when the
raster beam reaches a screen line, whatever code is running: handy for timing raster effects.
Lines go from 0 to 311 on a PAL C64 (0 to 261 on NTSC); the first text row starts at line 51.
The program stops at the first instruction that starts in the line (in its first 16 cycles);
the **LIN** and **CYC** registers show where the beam is. **Continue** steps out of the line
before going on, so it stops again on the next frame. A condition and an ignore count work as
for other breakpoints.

Raster-line breakpoints are for the C64, VIC-20, C128 and Plus/4 (the PET's and CBM-II's video
chip has no raster line VICE can break on). They are saved in the project, but the C64 Debugger
and exported .c64 projects don't get them.

### BASIC programs

When the program you debug is a BASIC listing (a `.bas` file), the debugger follows BASIC's
lines instead of the machine code:

- A breakpoint on a BASIC line stops when BASIC starts that line (a breakpoint on an empty
  line binds to the next numbered line). Conditions and ignore counts work too.
- The editor marks the line BASIC is running, and the status bar shows its number.
- **F10**, **F11** or **Debug > Step BASIC Line** run until BASIC starts its next line (a
  `GOTO` to the same line counts). When the program ends, it runs on at `READY.`.
- **Run to Cursor** runs to the BASIC line at the cursor.

This works on the C64 (and the DTV and SuperCPU), the VIC-20, the C128, the Plus/4 and C16,
and the PETs: the debugger watches BASIC's current line number in zero page ($39 on the C64,
VIC-20 and Plus/4, $3B on the C128, $36 on the PET with BASIC 2 or 4, $88 on the PET 2001).
The CBM-II's BASIC runs in another bank, so there a BASIC program is debugged as machine
code.

## Watchpoints

A watchpoint stops the program when an address (or a range of addresses) is written or read,
just after the instruction that did it. Set one with:

- **Add Watchpoint…** in the Breakpoints panel,
- **Break on Write** / **Break on Read** on a watch in the Watches panel,
- **Break on Write** in the Memory panel.

A watchpoint can have a condition as well.

## Registers

**View > Registers** shows A, X, Y, the stack pointer, the program counter and the flags
(N V - B D I Z C). Double-click a register to change its value while the program is paused.

## Memory

**View > Memory** shows memory as hex bytes with the PETSCII characters next to them. Type an
address (`$c000`) or a label in the **Address** field to go there. **Break on Write** adds a
watchpoint on that address. Memory is shown while the program is paused.

To change memory, click a byte and type hex digits, or click in the character column and type
text (its PETSCII bytes are written). Each change goes straight into the machine. **Cmd+Z**
(with the Memory panel focused) writes the old bytes back, and **Shift+Cmd+Z** redoes. Bytes are
only overwritten: memory never grows or shrinks. **Refresh** reads the memory again, and the
Watches and Disassembly panels follow your changes.

The box next to the address chooses which memory you see:

- **CPU**: memory as the program sees it (the default).
- **ram**: the RAM under the BASIC and KERNAL ROMs and the I/O area.
- **rom**, **io**: the ROMs, and the chips' registers.
- **VDC (C128 80 columns)**: the VDC's own 16K, where the 80-column screen ($0000) and its colors
  ($0800) live.

The list is VICE's, so it depends on the machine.

## Watches

**View > Watches** keeps an eye on values by name. Type a label (`counter`), a label with an
offset (`counter+1`) or an address (`$d020`), or right-click a word in the editor >
**Add Watch**. Values refresh every time the program stops; the ones that changed since the
last stop are red.

Right-click a watch for:

- **Show As**: hex, decimal, signed, binary, PETSCII or screen codes,
- **Size**: a byte, a word, 8 or 16 bytes, or any number of bytes (shown as a hex dump),
- **Big Endian Word**, for the rare word stored high byte first,
- **Break on Write** / **Break on Read**, which add a watchpoint.

Watches are saved in the project.

## Disassembly

**View > Disassembly** shows the machine code around the program counter, with your labels
and the source line each instruction came from.

- Type an address or a label in the **Go** field to look elsewhere.
- Click the left column to set a breakpoint.
- Double-click a line to open its source.
- Right-click > **Run to Here**.

## Debugging in the C64 65XE NES Debugger

When Preferences > General has **Debug with** set to the C64 65XE NES Debugger (Retro Debugger),
Start Debugging opens your program there. With **Control the C64 65XE NES Debugger from
C64Wizard's panels** on (the default), C64Wizard also drives it through its WebSockets server:

- Continue, Pause, Step Into (F11) and Step Over (F10) work from C64Wizard as well as from its window.
- The Registers, Memory and Watches panels show its state, and you can edit memory and the PC.
- Breakpoints and watchpoints are sent to it. It stops at addresses only, so breakpoint
  conditions, ignore counts, raster-line breakpoints and BASIC line breakpoints are left out
  (the Output panel lists them once). Step Out isn't available.

To turn the server on, C64Wizard changes one line of its settings file
(`~/Library/RetroDebugger/settings.hjson`, `RunDebuggerServerWebSockets: true`). The first time,
it keeps a copy as `settings.hjson.before-c64wizard`. The port is read from the same file
(3563 unless you changed it). Turn the option off to leave its settings alone.

## When VICE stops answering

If VICE does not answer for 5 seconds, the Output panel says so. Press Shift+F5 to end the
session and F5 to start a fresh one. Setting the environment variable `C64W_VICE_TRACE=1`
before starting the app prints the monitor traffic to the terminal, which helps with bug
reports.

Cmd+R (Build and Run) always starts VICE without the debugger.
