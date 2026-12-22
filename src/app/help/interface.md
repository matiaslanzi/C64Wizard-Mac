# The C64Wizard window

A tour of the window: what each part is for, and the mouse and keyboard tricks that work
everywhere.

## One window per project

Each project has a window of its own. Opening or creating another project opens a new window
and leaves this one as it is. The **Window** menu and **Project > Open Projects** list the open
projects; choose one to bring its window to the front. **File > New Window** gives an empty
window, **File > Close Project** (Shift+Cmd+W) closes the project and its window. Cmd+W closes
only the current tab. See
[Projects and files](projects.md), "Several projects at once".

## The parts of a window

| Part | What it shows |
|---|---|
| **Project** panel (left) | the project's files; double-click to open one, right-click to show it in Finder, rename it, delete it and more. The main document is in bold |
| **Tabs** (middle) | the open files: sources, graphics, disk images, byte editors |
| **Output** panel (bottom) | what builds, runs and the debugger report |
| **Problems** panel | build errors and warnings; click one to go to its line |
| **Find in Project** | the results of Shift+Cmd+F |
| Debugger panels | **Registers**, **Memory**, **Watches**, **Breakpoints**, **Disassembly**; see [The debugger](debugger.md) |
| **Ultimate**, **Hardware Tests** | a real C64 through the Ultimate; see [Running on a real C64](ultimate.md) |

In an empty window the middle says **Create or load project**, and in a project with no files
the Project panel says **Create or load files**. Click **Create** or **load** to do just that.

Show or hide any panel in the **View** menu, and drag a panel by its title to move it, dock it
beside another or float it.

## Option-click: links and memory addresses

In a source tab, hold **Option** (⌥) and click:

| Option-click on | Opens |
|---|---|
| a web address: `https://…`, `http://…`, `www.…` | the page, in your default web browser |
| a memory address: `$d020`, `0xd020`, `53280`, `POKE 53280,0` | the [Commodore Navigator memory map](https://commodorenavigator.com/memory-map.html) at that address |
| an opcode: `lda`, `sta`, `lax` | Commodore Navigator's [legal](https://commodorenavigator.com/memory-map.html#/opcodes/legal) or [illegal](https://commodorenavigator.com/memory-map.html#/opcodes/illegal) opcode table |

- While Option is held, the mouse becomes a **pointing hand** over anything that opens.
- **Right-click** shows the same command: **Open Link**, **Open $D020 in the Memory Map** or **Open LDA in the Opcode Table**.
- A plain click (without Option) only moves the text cursor, as usual.
- Not taken for addresses: immediate values (`lda #$10`), binary numbers (`%1010`), digits in
  a label (`loop2`), numbers above `$FFFF`, and a BASIC line's own line number.
- The memory map is the C64's. For a VIC-20, Plus/4, PET or other project the page may describe
  something else at that address.

More in [The source editor](source-editor.md), "Links and memory addresses".

## Your own keyboard shortcuts

**Preferences > Keybindings** (Cmd+,) lists every menu command. Click one, then press the keys
you want for it. The defaults and the rules are in [Keyboard shortcuts](shortcuts.md).

## Other mouse tricks in a source tab

- Click in the **margin** left of the line numbers to set or clear a breakpoint.
- Click or drag in the **minimap** on the right to scroll.
- **Right-click** a label for **Add Watch**, and anywhere for **Run to Cursor** and the
  breakpoint and source tools.
- Drop files from Finder on the window to open them; a dropped `.c64proj` opens in its own
  window.
