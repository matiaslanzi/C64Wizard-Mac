# Running in VICE

**Build > Build and Run** (Cmd+R, or **Build and Run** in the toolbar) builds the program and starts
VICE's `x64sc` with it. VICE autostarts the program: it loads it and types RUN for you.

- A program (`.prg`) is autostarted directly.
- When the project builds to a disk image, the disk is attached as drive 8 and its first file
  is autostarted. See [Building to a disk image](building.md).
- When it builds to a tape (`tap`), the tape is put in the datasette and autostarted. See
  [Datasette tapes](tapes.md).
- In the [media manager](media-manager.md), **Run Disk** starts VICE with the open disk and
  **Run File** loads only the selected file from it.

Each Cmd+R starts a new VICE. Close the old window when you no longer need it.

The Output panel shows the exact command that started VICE, which helps when something does
not work as expected.

## Running versus debugging

Cmd+R runs the program without the debugger, the way a real C64 would. To stop at
breakpoints, step through code and look at memory, use **Debug > Start Debugging** (F5)
instead. See [The debugger](debugger.md).

## VICE tips

- VICE's **warp mode** runs the emulator as fast as it can, handy for long loads.
- **True drive emulation** is on by default in VICE, so disks load as slowly as on a real
  1541. Programs that load files only through the KERNAL also work with it off (VICE then
  needs *Virtual device* turned on for drive 8).
- VICE has a monitor of its own, but you rarely need it: the [debugger](debugger.md) does
  the same from inside C64Wizard, with your source and labels.

**Preferences > General > Run with** can start your programs in the
[C64 65XE NES Debugger](c64-debugger.md) instead of VICE.

If VICE does not start, check its location in Preferences (see
[Setting up](getting-started.md)) and [Troubleshooting](troubleshooting.md).
