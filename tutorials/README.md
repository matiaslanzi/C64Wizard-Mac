# Tutorials

Help > Assembly Tutorial and Help > BASIC Tutorial in C64Wizard. Every lesson is an ordinary
C64Wizard project; its comments are the lesson. Choosing a lesson opens its project here, or, when
Preferences > General says to copy them, copies it to `<folder>/C64Wizard Tutorials/<tutorial>/<lesson>`
(Documents by default) and opens the copy (see `src/app/Tutorials.cpp` and `src/app/SampleLibrary.hpp`).

```
tutorials/<assembly|basic>/tutorial.json            parts and lessons, in menu order
tutorials/<assembly|basic>/<lesson>/<lesson>.c64proj
tutorials/<assembly|basic>/<lesson>/main.asm|main.bas
```

## Writing a lesson

- Start with the header block: the lesson's title, WHAT YOU WILL SEE, WHAT YOU WILL LEARN.
  End with TRY THIS (two to four exercises) and NEXT LESSON.
- Walk through the code in small commented steps; explain every non-obvious line where it is used.
- Assembly: Kick Assembler syntax, but stay assembler-agnostic. Mark anything Kick-only
  (`BasicUpstart2`, `.const`, `.encoding`/`.text`, macros, pseudo-commands, scripting) with
  `[KICK ASSEMBLER]` and show the PLAIN 6502 VERSION next to it.
- Link every address or register the lesson uses to Commodore Navigator's memory map:
  `https://commodorenavigator.com/memory-map.html#/addr/D020` (also `#/zone/<id>`, `#/page/<hex>`).
- BASIC: BASIC V2 in petcat's text format (lowercase, control codes like `{clr}` in strings).
  Never put `{...}` control codes in a REM line: they would act when the line is LISTed.
- Add the lesson to `tutorial.json`. `c64wizard_tutorials_gui_tests` checks the format and, when
  the tools are configured, assembles or tokenizes every lesson.
