# Troubleshooting

## "Kick Assembler not found"

C64Wizard does not know where `KickAss.jar` is. Run **Help > Setup Wizard…** or set it in
Preferences (Cmd+,). See [Setting up](getting-started.md).

## The build fails straight away, or nothing happens

- Check the Output panel: it shows the exact command and Kick Assembler's own messages.
- If it says Java could not be started, or macOS asks you to install Java, install a JDK
  (`brew install openjdk`) and set the Java path in Preferences. Kick Assembler needs Java 8
  or newer.
- If the error is about syntax in a project that came from C64 Studio, the source is probably
  written for C64 Studio's own assembler. C64Wizard builds with Kick Assembler only.

## "VICE not found", or Cmd+R does nothing

Set the location of `x64sc` in Preferences. It is inside the VICE folder in `/Applications`,
for example `/Applications/vice-arm64-gtk3-3.10/bin/x64sc`. Use the whole VICE folder: BASIC
builds need `petcat` and disk images use `c1541` from the same folder.

macOS may block VICE the first time because it was downloaded from the internet. Open it once
from Finder (right-click > Open), or allow it in System Settings > Privacy & Security.

## The program does not start in VICE

- Programs need a way to start: `BasicUpstart2(start)` at the top adds a BASIC line that
  runs them. Without it, type `SYS` and the start address in VICE yourself.
- When building to a disk, the first file on the disk is started. See
  [Building](building.md).

## The debugger does not stop at my breakpoint

- A hollow breakpoint has no code near it, or it is disabled. Move it to a line with an
  instruction.
- Check the Breakpoints panel for a condition or an ignore count.
- The code may simply not run. Try a breakpoint on the first line after `start:`.
- F5 builds before debugging, so breakpoints always match the current source.

## The F-keys do not work

On a Mac keyboard, hold **fn** with F5, F9, F10 and F11, or turn on *Use F1, F2, etc. keys as
standard function keys* in System Settings > Keyboard. macOS uses F11 for Show Desktop; change
that in System Settings > Keyboard > Keyboard Shortcuts. The Debug menu and toolbar always work.

## A shortcut does nothing, or runs another command

It may have been changed. Look the command up in **Preferences > Keybindings**: changed shortcuts
are in bold. **Use Default** puts one back, **Reset All** every one. See
[Keyboard shortcuts](shortcuts.md).

## VICE stops answering while debugging

The Output panel tells you after 5 seconds. Press Shift+F5 to end the session and F5 to start
again. To see what is going on, start C64Wizard from Terminal with `C64W_VICE_TRACE=1` set; the
monitor traffic is printed there.

## A graphics export refuses to write

A bitmap with color clashes cannot be exported: use **Fix Clashes** in the
[bitmap editor](bitmap-editor.md). Koala files must be multicolor and Art Studio files hires.

## The build can't find a file I renamed

Renaming a file in the Project panel doesn't change the sources that import it. Put the new name
in their `#import` and `.import` lines; **Find in Project** (Shift+Cmd+F) finds them.

## Files I added to the build disk disappeared

A build that writes a disk image writes it afresh each time. List extra files in the project's
`target.diskFiles` (see [Building](building.md)) or keep your own disk image next to the
project.
