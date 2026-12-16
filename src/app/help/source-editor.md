# The source editor

Kick Assembler sources (`.asm`, `.s`, `.inc`) and BASIC V2 listings (`.bas`) open in the
source editor. Each file gets a tab; a dot (•) after the name means unsaved changes.

## Editing

- **Syntax coloring** for Kick Assembler (mnemonics, directives such as `.byte` and
  `.macro`, labels, numbers, strings, comments) and for BASIC V2 (keywords, numbers, strings).
- **Line numbers** in the margin.
- **Return** keeps the indentation of the line above.
- **Tab** and **Shift+Tab** indent and outdent the selected lines.
- The **Edit** menu has tools for the kind of file: Renumber Lines for BASIC, Re-indent and
  number conversion for assembler, comments, duplicate and sort. See
  [Source tools](editing-tools.md).
- The usual Mac editing keys work: Cmd+Z / Shift+Cmd+Z for undo and redo, Cmd+X, Cmd+C,
  Cmd+V, Option+arrows to move by word, Cmd+arrows to move to the start or end of a line or file.

## Links and memory addresses

Hold **Option** and click:

- a **web address** (`https://…`, `http://…` or `www.…`, in a comment or anywhere else) to open
  it in your default web browser;
- a **memory address** such as `$d020`, `0xd020` or `53280` (in BASIC, `POKE 53280,0`) to open
  the [Commodore Navigator memory map](https://commodorenavigator.com/memory-map.html) at that
  address, which says what the address is for;
- an **opcode** such as `lda` or `sta` (or an illegal one, such as `lax`) to open Commodore
  Navigator's table of the legal or illegal opcodes, where **Find** narrows it to that
  instruction. Only the instruction itself opens, not the same word in a comment or a label.

While Option is held, the mouse turns into a pointing hand over anything that opens. The
right-click menu has the same command (**Open Link**, **Open $D020 in the Memory Map** or **Open LDA in the Opcode Table**).

Some numbers are not addresses and do nothing: an immediate value (`lda #$10`), a binary
number (`%1010`), a digit in a label (`loop2`), a number larger than $FFFF and a BASIC line's
own line number. The memory map is the C64's; for other machines the page may not match.

## Find and replace

**Cmd+F** opens the find bar at the top of the editor, and **Shift+Cmd+F** searches the whole
project. See [Find and replace](find-replace.md).

## The minimap

On the right of every source editor is a **minimap**: the whole file in miniature, in its
syntax colors. The part you can see is shown as a box. Errors are marked red, breakpoints as
red dots, and the debugger's current line in yellow.

- **Click or drag** in the minimap to scroll there. The mouse wheel scrolls the source.
- Long files scroll along with the editor.
- Turn it off with **View > Show Minimap** or in Preferences.

## The breakpoint margin

The shaded margin left of the line numbers holds breakpoints for the
[debugger](debugger.md).

- **Click** the margin or a line number, or press **F9**, to set or clear a breakpoint.
  Hovering shows a faint dot where it will go.
- **Right-click** a line for **Toggle Breakpoint**, **Disable/Enable Breakpoint**,
  **Breakpoint Condition…** and **Run to Cursor**.
- **Right-click a word** (a label, for example) for **Add Watch "word"**, which adds it to the
  Watches panel.

A breakpoint on a line without code (a comment or a label) moves to the next line with code
when the program is built. One that has no code anywhere near is drawn hollow. Disabled
breakpoints are hollow too, and a breakpoint with a condition or an ignore count has a small
plus.

## Errors

After a build, Kick Assembler's errors are listed in the **Problems** panel with the file and
line. Double-click one (or select it and press Return) to jump to it. See
[Building](building.md).

## BASIC programs

A `.bas` file is a BASIC V2 listing in plain text, one numbered line per line, in the text
format of VICE's `petcat`:

```
10 print "hello"
20 goto 10
```

### Uppercase, as the C64 shows it

In petcat's format a **lowercase** letter is a key pressed without Shift, which the C64 shows
as an **uppercase** letter. An **uppercase** letter is a key pressed with **Shift**, which the
C64 shows as a **graphics character** (Shift+A is ♠). So the file above appears on the C64 as
`PRINT "HELLO"`.

The editor shows BASIC the same way:

- Lowercase letters are drawn in **uppercase**, so the listing looks as it does on the C64.
- Uppercase (shifted) letters are marked as graphics characters: a dotted underline in the
  control-code color. With the **C64 font** (Preferences > Appearance) they are drawn as the
  C64's own graphics characters, from the character ROM.
- Only lowercase keywords are colored as keywords. `PRINT` typed with Shift is five graphics
  characters to the C64, not a command, and the coloring shows it.

Only the drawing changes: the file keeps petcat's text, so the program builds and runs on the
C64 as before. To keep it that way while you type:

- A letter typed **without Shift** goes in unshifted, also when **Caps Lock** is on. Hold
  **Shift** for a graphics character, as on the C64.
- A listing **pasted all in uppercase** (from a book or a web page, `10 PRINT "HELLO"`) is
  pasted in lowercase, which is what the C64 means by it. Text with both cases is pasted as it is.
- An older file written in uppercase: **Edit > Lowercase Everything (Typed-In Listing)** turns
  it into what the C64 would run ([Source tools](editing-tools.md)).

To see the letters as they are in the file, turn off **Show BASIC in uppercase, as the C64
does** in Preferences > General.

In a `.bas` file, **Cmd+L** goes to a BASIC line number, and **Edit > Renumber Lines…**
renumbers the listing with its GOTOs and GOSUBs ([Source tools](editing-tools.md)).

Cmd+B turns it into a C64 program with VICE's `petcat`; Cmd+R also runs it. Use petcat's
`{...}` codes for control characters and colors inside strings, for example
`print "{clr}{wht}hello"`. The `{...}` codes are shown as you wrote them.
