# Preferences

Open **C64Wizard > Preferences…** (Cmd+,). The settings are on five tabs. **OK** keeps your
changes, **Cancel** drops them. They apply to every project and every open window.

| Tab | What you set there |
|---|---|
| **General** | Kick Assembler, Java, VICE and the other tools; the source editor; templates; samples and tutorials |
| **Machines** | VICE's emulators for the machines other than the C64 |
| **Appearance** | light or dark, color schemes, the editor's font; see [Appearance](appearance.md) |
| **Keybindings** | the keyboard shortcut of every menu command |
| **Ultimate** | the address and options of a real C64; see [Connecting to the Commodore 64 Ultimate](ultimate-connect.md) |

## General

| Setting | What it does |
|---|---|
| **Kick Assembler**, **Java**, **VICE (x64sc)** | where the tools are; see [Setting up](getting-started.md) |
| **C64 65XE NES Debugger** | optional: the external debugger. **Find** looks for it; see [its page](c64-debugger.md) |
| **C64 character ROM** | optional: a ROM file to use instead of the one that comes with VICE |
| **Debug with**, **Run with** | VICE or the C64 65XE NES Debugger |
| **Control the C64 65XE NES Debugger from C64Wizard's panels** | step, read and change memory from C64Wizard while you debug in it |
| **Show splash screen at startup** | the splash stays until you click anywhere, or press Esc, Return or Space |
| **Show minimap in source editors** | also in **View > Show Minimap** |
| **Show BASIC in uppercase, as the C64 does** | only the drawing changes, not the file; see [The source editor](source-editor.md) |
| **Re-indent** | the columns, tabs and mnemonics of **Edit > Re-indent**, and whether saving re-indents too; see [Source tools](editing-tools.md) |
| **Templates** | **Show Templates Folder** opens the files New Project and New File start from, **Reset Templates…** puts the originals back; see [Machines](machines.md) |
| **Samples and Tutorials** | open them in place, or as copies in a folder you choose; see [Projects and files](projects.md) |
| **Run Setup Wizard…** | finds and checks the tools again |

## Machines

The VIC-20, C128, Plus/4, PET, CBM-II, C64 DTV and SuperCPU emulators are found by themselves
next to `x64sc`. Set one here only to use another copy. See [Machines](machines.md).

## Keybindings

Lists every menu command with its shortcut, and lets you give it another one:

1. Find the command: scroll, or type its name or a shortcut in the search field.
2. Click it, click **Shortcut** and press the new keys. A double-click on the command does
   both clicks at once.
3. Click **OK**. The new shortcut works at once in every open window.

**Remove** takes a shortcut away, **Use Default** puts the original back and **Reset All** does
that for every command. The rules, and all the default shortcuts, are in [Keyboard shortcuts](shortcuts.md).

## Ultimate

The address, the password and **Test Connection**, what happens to disk builds, and the timings.
**How to Connect…** opens the step-by-step help. The other settings are explained in
[Running on a real C64](ultimate.md).
