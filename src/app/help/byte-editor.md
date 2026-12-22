# Byte editor

The byte editor shows any file as bytes: an offset (or C64 address) column, the bytes in hex,
and the same bytes as text in the C64's own font (PETSCII) or as ASCII.

## Opening files

- Programs and binaries (**.prg**, **.bin**, **.raw**, **.dat**, **.rom** and any file C64Wizard
  has no other editor for) open in the byte editor: double-click them in the project tree,
  use **File > Open File…**, or drop them on the window.
- Any file, even a source or a graphics project: right-click it in the project tree and choose
  **Open With > Byte Editor**, or use **File > Open File in Byte Editor…**.
- A file inside a disk or tape image: select it in the [media manager](media-manager.md) and
  click **Edit Bytes…**. Saving the byte editor (Cmd+S) writes the file back into the image as
  one undoable change there; save the image tab to keep it.
- A new, empty file: **File > New File… > Binary file**, with a size and a fill byte.

## Editing

Click into the hex or the text column (Tab switches between them) and type: hex digits in the
hex column, characters in the text column. Typing **overwrites**; the **Insert** button (or the
Insert key) switches to insert mode, where typing inserts bytes and **Delete** / **Backspace**
remove them. Typing past the end makes the file longer.

Select with the mouse or Shift+arrows. Bytes you changed are orange until you save. Every
change is one undo step (Cmd+Z); typing within one row is one step.

| Right-click menu | |
|---|---|
| **Copy as Hex** | `A9 00 8D 20 D0` (Cmd+C does the same) |
| **Copy as .byte Lines** | Kick Assembler source: `.byte $a9, $00, ...` |
| **Copy Raw Bytes** | the bytes themselves |
| **Paste** | raw bytes or hex text (`A9 00`, `$a9,$00`, `.byte` lines); in the text column, text is typed as characters |
| **Fill Selection…** | sets every selected byte to one value |
| **Delete Bytes** | removes the selected bytes |

## C64 programs

For a **.prg** file, **C64 addresses (PRG)** is on: the first two bytes are the load address
(marked in blue), and the address column shows where each byte lands in the C64's memory.
Change the load address in the field next to it. Turn the option on for any file whose first
two bytes are a load address.

## Go to, find and export

- **Go to…** (Cmd+L): an address in PRG mode (`$c000`, `49152`), otherwise an offset (`$100`,
  `256`); `+n` is always an offset.
- **Find** (Cmd+F, then Cmd+G / Shift+Cmd+G or Return / Shift+Return): hex bytes with `??`
  for any byte (`A9 ?? 8D 20 D0`), ASCII text, or PETSCII text. The bar shows "3 of 12".
  Cmd+E puts the selected bytes in the find field.
- **Export** writes the selection (or the whole file) as Kick Assembler source (`.byte`
  lines), a raw **.bin**, or a **.prg** with a load address you choose. The save window's
  **Include the file in the project** adds the new file to the open project.

The status line under the bytes shows the offset or address, the selection length, and the
byte under the cursor as hex, decimal, binary and signed, plus the 16-bit word (low byte
first) that starts there.

## Shortcuts

| Shortcut | |
|---|---|
| Tab | switch between the hex and text columns |
| Arrows, Page Up / Down, Home / End | move (Shift selects) |
| Cmd+Up / Cmd+Down | start / end of the file |
| Insert | insert / overwrite |
| Cmd+A, Cmd+C, Cmd+V | select all, copy as hex, paste |
| Cmd+Z / Shift+Cmd+Z | undo / redo |
| Cmd+L | go to address or offset |
| Cmd+F, Cmd+G, Shift+Cmd+G, Cmd+E | find |
| Cmd+S | save |
