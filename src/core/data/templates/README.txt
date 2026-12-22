C64Wizard templates
===================

New Project and New File start their sources from the files in this folder. Edit one and
the next new project or file uses it; no restart is needed. {{title}} is replaced with the
project's name (New Project) or the file's name (New File).

Names, most specific first (the first file that is here is used):

  project-<machine>-<model>.asm   project-<machine>.asm   project.asm     New Project
  new-file-<machine>-<model>.asm  new-file-<machine>.asm  new-file.asm    New File, assembler
  new-file-<machine>-<model>.bas  new-file-<machine>.bas  new-file.bas    New File, BASIC

<machine> is c64, vic20, c128, plus4, pet, cbm2, mega65 or x16; <model> is the model chosen
in New Project or Project Settings (dtv, scpu, 3k, 8k, 16k, 24k, 80, c16, 8032, 3032, 2001,
620, 710, 720, 510). Delete a file to use the next name in its row, or C64Wizard's own
template when none is here. Preferences > General > Reset Templates puts every file C64Wizard
made back as it was; files you added yourself are kept.
