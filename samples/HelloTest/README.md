# HelloTest

The smallest C64Wizard project: an assembly program and a BASIC program side by side.

1. **Help > Open Sample Project > HelloTest**. `main.asm` opens as a tab.
2. Press **Cmd+R**. Kick Assembler builds `build/main.prg` and VICE runs it: a centered
   message whose colors cycle, and a raster bar.
3. Open `hello.bas` and press **Cmd+R** with it in front: petcat turns the listing into a
   program and VICE runs it.

Things to try: change `MESSAGE` in `main.asm`, or the text in `hello.bas`, and run again.
