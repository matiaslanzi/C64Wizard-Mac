# Source tools: renumber, re-indent and more

The **Edit** menu shows tools for the kind of file you are editing: BASIC tools in a `.bas`
listing, assembler tools in a Kick Assembler source (`.asm`, `.s`, `.inc`, `.lib`), and line
tools in any text file. The same tools are in the editor's right-click menu.

Every tool is **one undo step**: Cmd+Z puts the text back as it was. A tool works on the
**selected lines** when there is a selection (a selection only needs to touch a line), and on
the whole file otherwise. Toggle Comment, Indent, Outdent and Duplicate Line work on the
cursor's line when nothing is selected.

## BASIC

| Tool | Shortcut | What it does |
|---|---|---|
| Renumber Lines… | Option+Cmd+R | New line numbers, and every reference follows |
| Insert Line Numbers… | | Numbers a listing that has none |
| Toggle REM Comment | Cmd+/ | Puts `rem` after the line number, or takes it away |
| Remove Spaces (Crunch) | | Takes out the spaces outside strings, to save memory |
| Add Spaces Around Keywords | | `10 ifa=1then20` becomes `10 if a=1 then 20` |
| Lowercase Keywords and Names | | For listings typed in capitals |
| Lowercase Everything (Typed-In Listing) | | The same, strings and REM too |
| Go to Line… | Cmd+L | Goes to a BASIC **line number** (or the next one up) |

### Renumber Lines

The dialog asks for the **new first number** and the **step** (10 and 10 to start with), and
can renumber **only lines** from one number to another. When you select some lines first,
that range is filled in for you. The preview under the fields says what will happen, or why
it can't (shown in red, and the Renumber button stays off):

- Every line reference follows its line: `GOTO`, `GO TO`, `GOSUB`, `THEN 100`,
  `ON X GOTO 100,200,300` and `ON X GOSUB …`, `RUN 100`, `LIST 100-200`, and `RESTORE 100`
  (BASIC 7 style; BASIC V2 itself ignores the number).
- Numbers inside **strings**, after **REM** and in **DATA** stay as they are, and so do
  `{control codes}`. A reference inside a word is found the way the C64 finds keywords,
  so `IFA=1THEN20` works.
- A reference to a line that **isn't there** (say `GOTO 999` with no line 999) stays as it
  is, and is listed in the **Problems** panel with its line.
- Line numbers can't go past **63999**. If they would, nothing changes and the dialog says so.
- With a range, the new numbers have to fit between the lines before and after it.
- If the lines aren't in order, C64Wizard offers to **sort them by number** first. Lines with
  the same number twice have to be fixed by hand.

### Crunch and spaces

The C64 stores every space of a line in memory, but ignores them when it runs the program.
**Remove Spaces** takes them out of the code, but leaves strings, REM text and DATA alone. It
keeps a space where taking it away would make a different keyword appear: in `X=F OR Y`,
`FOR` would. **Add Spaces Around Keywords** does the opposite for reading. Neither changes
what the program does.

### Lowercase

`petcat`, which turns the listing into a program, only knows keywords written in lowercase:
`print` is PRINT, but `PRINT` is six shifted letters. A listing copied from a magazine or a
web page is usually in capitals. **Lowercase Keywords and Names** fixes the code and leaves
strings alone. **Lowercase Everything** also lowercases strings and REM text, which is right
for a listing typed in as the C64 shows it (capitals in quotes are then normal letters on
the C64, not graphics). `{control codes}` stay as they are in both.

The editor shows BASIC in uppercase as the C64 does, with shifted letters marked as graphics,
so a listing that still needs lowercasing stands out. See
[The source editor](source-editor.md).

### Insert Line Numbers

For a listing pasted without numbers. Asks for the first number and the step; the first
number continues from the numbered line above the selection. Select only the lines without
numbers: a line that already has one stops it.

## Assembler (Kick Assembler)

| Tool | Shortcut | What it does |
|---|---|---|
| Re-indent | Ctrl+I or Shift+Cmd+I | Lines up labels, code, operands and comments |
| Toggle // Comment | Cmd+/ | Comments the lines out with `//`, or in again |
| Lowercase Mnemonics | | `LDA` becomes `lda` |
| Convert Number ▸ To Hex / Decimal / Binary | | The number at the cursor, or every number in the selection |

### Re-indent

- **Labels** (`start:`, `!loop:`, `!:`) start at column 0.
- **Instructions and data** (`lda`, `.byte`, `:Macro()`) start at the **code column** (8),
  their operands after the mnemonic (`lda #0`).
- **Declarations** (`.const`, `.label`, `.var`, `.macro`, `.function`, `.namespace`,
  `.segment`, `.encoding`, …) start at the left of their block; `#import` and the other `#`
  lines at column 0.
- Inside **{ } blocks** (`.macro`, `.function`, `.if`/`else`, `.for`, scopes like `name: {`),
  the contents go in by one level (2 columns) from the line that opens the block, and the
  closing `}` lines up with that line.
- **End-of-line comments** line up at the **comment column** (40).
- Lines that could go either way (macro calls such as `BasicUpstart2(start)`, `* = $0810`,
  `.if`, `.for`, comment lines) stay at the left if they were left of the code column, and go
  to the code column if they were at or past it. So your choice is kept, and lines up.
- **Strings**, `/* */` comments and the text of comments are not touched. Blank lines stay.
- Re-indenting twice is the same as once. With a selection, only the selected lines change
  (the lines above still count for the blocks).

Set the columns in **Preferences**: code column, block indent, comment column (or "leave as
is"), tabs or spaces, lowercase mnemonics, and **Re-indent when saving** (off to start with).

Kick Assembler only knows **lowercase** mnemonics (`LDA` is an error), so there is no
"uppercase" option: Lowercase Mnemonics is for code copied from other assemblers.

### Convert Number

With the cursor on a number, **To Hex** makes `53280` into `$d020`, **To Binary** into
`%1101000000100000`, **To Decimal** back to `53280`. Hex and binary are padded to 8 or 16
bits. With a selection, every number in it changes (not those in strings, comments or
names like `label1`).

## Any text

| Tool | Shortcut | What it does |
|---|---|---|
| Indent / Outdent | Cmd+] / Cmd+[ | One level in or out (4 spaces, or a tab) |
| Tab / Shift+Tab | | The same, when several lines are selected |
| Duplicate Line | Cmd+D | Copies the line (or the selected lines) below |
| Sort Lines | | Sorts the lines A to Z (not in BASIC listings) |
