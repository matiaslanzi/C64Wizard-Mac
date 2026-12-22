# C64 65XE NES Debugger

**C64 65XE NES Debugger**, now called **Retro Debugger**, is by Marcin Skoczylas (Slajerek). It is a C64, Atari XL/XE and NES emulator with its own debugger windows: disassembly, memory maps, VIC and SID state, raster lines, sprites and more. C64Wizard can start your program in it with your source, labels and breakpoints.

It is optional. The debugger built into C64Wizard uses VICE and works without it.

## Getting it

1. Download the macOS .zip from [its GitHub releases](https://github.com/slajerek/RetroDebugger/releases).
2. Unzip it and move the app to Applications.
3. In **Help › Setup Wizard…**, on the C64 65XE NES Debugger page, click Re-check. You can also click **Find** in Preferences, or choose the app with Browse…/Choose….

C64Wizard looks for the app in these places:

- `/Applications` and `~/Applications`, under the names *Retro Debugger.app*, *RetroDebugger.app* and *C64 Debugger.app*;
- Homebrew;
- anywhere else Spotlight knows it.

## Using it

In **Preferences › General**:

- **Debug with** (F5): *VICE (built-in debugger)* or *C64 65XE NES Debugger*.
- **Run with** (Cmd+R): *VICE* or *C64 65XE NES Debugger*.

Both stay VICE until you change them.

When Start Debugging uses C64 65XE NES Debugger, C64Wizard first builds as usual. It then starts the debugger with:

- the program: a PRG, or a D64/G64, TAP or CRT build target. A PRG starts at its BASIC SYS line, and a disk starts its first program;
- **source and labels** from Kick Assembler's debug file (`.dbg`). Without one, it passes the VICE label file;
- **your breakpoints**: C64Wizard works out their addresses from the `.dbg` and writes them to `<program>.breakpoints.txt` next to the program.

You can debug in the C64 65XE NES Debugger window and from C64Wizard at the same time. With **Control the C64 65XE NES Debugger from C64Wizard's panels** on in Preferences (the default), Continue, Pause, Step Into and Step Over work from C64Wizard, and its Registers, Memory and Watches panels show the debugger's state. [The debugger](debugger.md) lists what works that way. With the option off, you debug in the debugger's own window only. **Stop Debugging** (Shift+F5) closes the debugger that C64Wizard started, and nothing else.

BASIC programs load but don't start by themselves: type `RUN` in the emulator.

## What C64Wizard passes

| Option | What for |
|---|---|
| `-c64 -wait 700` | the C64 emulator; wait until it has started |
| `-debuginfo main.dbg` | Kick Assembler source lines and labels |
| `-symbols main.vs` | VICE labels, when there is no .dbg |
| `-breakpoints main.breakpoints.txt` | one `break 0810` line per breakpoint |
| `-prg main.prg -autojmp` | load the program and jump to its SYS address |
| `-d64 disk.d64 -autorundisk` | a disk, starting its first program |
| `-tap` / `-crt` | tapes and cartridges |

C64Wizard's panels control the debugger through its WebSockets server. The server is off by default; C64Wizard turns it on in the debugger's settings file, and keeps a copy of that file, unless you turn the option off.
