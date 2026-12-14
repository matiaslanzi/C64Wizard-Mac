# Find and replace

The **Edit > Find** menu searches the current source file or the whole project, and can replace
what it finds.

## In the current file

**Cmd+F** opens the find bar at the top of the source editor. Selected text becomes the search.

- **Return** or **Cmd+G** goes to the next match, **Shift+Return** or **Shift+Cmd+G** to the
  previous one. The search wraps around at the end of the file.
- **Cmd+E** puts the selected text in the find bar without opening it.
- The bar shows where you are, for example "3 of 12". Every match is highlighted in the text
  and marked in orange in the minimap.
- **Esc** closes the bar.

Three toggles change how the search matches:

| Toggle | Meaning |
|---|---|
| **Aa** | match case |
| **W** | whole words only |
| **.\*** | regular expression; a pattern with a mistake turns red |

## Replace

**Option+Cmd+F** shows the replace field. **Replace** changes the current match and moves to the
next one; **Replace All** changes every match. Replace All is one undo step, so one Cmd+Z takes
all of it back.

In regular expression mode:

- `^` and `$` match at the start and end of lines.
- A pattern can span lines with `\n`.
- The replacement can use groups with `\1` or `$1`, plus `\n` and `\t`. Write `$$` for a
  dollar sign, which matters because hex numbers start with `$`.

For example, find `lda #(\d+)` and replace with `ldx #\1` (regular expression on) to turn every
`lda` of a decimal number into an `ldx`.

## Find in Project

**Shift+Cmd+F** opens the **Find in Project** panel, and **Option+Shift+Cmd+F** opens it with the
replace field.

- Search the **whole project**, only the **open files**, or the **current file's folder**.
- Limit it to some files with a filter such as `*.asm, *.inc`.
- The search runs in the background. **Stop** cancels it.
- Open files are searched as they are in the editor, with unsaved changes.
- Results are listed by file and line with the match highlighted. Double-click a result (or
  select it and press Return) to open it.

### Replacing across files

With the replace field shown, an **After Replace** column previews every change. Untick the
matches or files you want to leave alone, then click **Replace Checked…**.

- Open files are changed in their editors: one undo step per file, saved when you save.
- Files that are not open are written on disk after you confirm how many changes will be made.

Only text sources are searched and changed: never graphics, disk images, programs, the project
file or anything that looks binary. Very large results show the first 10,000 lines, but every
match is counted.
