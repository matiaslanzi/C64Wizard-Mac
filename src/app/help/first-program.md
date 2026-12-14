# Your first program

This walk-through makes a new project, changes the border color and runs the program in VICE.
It takes about two minutes once the tools are [set up](getting-started.md).

## 1. Make a project

Choose **File > New Project…** (Shift+Cmd+N), give it a name and pick a folder. C64Wizard
makes a folder with a project file (`.c64proj`) and a starter `main.asm`, and opens it.

## 2. Write some code

Replace the text of `main.asm` with:

```
BasicUpstart2(start)      // a BASIC line "10 SYS 2064", so RUN starts the program

        * = $0810 "Main"
start:  inc $d020         // next border color
        jmp start         // and again, forever
```

`BasicUpstart2` is a Kick Assembler macro that puts a one-line BASIC program in front of your
code, so the C64 starts it after loading. `$d020` is the VIC-II register for the border color.

## 3. Build and run

- **Cmd+B** builds. The Output panel shows what Kick Assembler did. Errors are listed in the
  Problems panel; double-click one to jump to the line.
- **Cmd+R** builds and starts the program in VICE. You should see a flickering, striped border.

Close VICE when you are done, or leave it open: the next Cmd+R starts a fresh one.

## 4. Debug it

Click in the grey margin left of the `inc $d020` line number to set a breakpoint (a red dot),
then press **F5**. VICE starts and stops on that line, and the Registers and Memory panels show
the state of the CPU. Press **F10** to step one instruction at a time and watch the border
color change; **Shift+F5** ends the session. See [The debugger](debugger.md) for the rest.

## Where to go from here

- **Help > Open Sample Project > HelloTest** prints a message and runs a raster bar.
- [Kick Assembler quick reference](kick-assembler.md) lists the directives you will use most.
- [6510 instruction set](cpu-6510.md) and [C64 memory map](c64-memory-map.md) are handy
  while you write code.
- **Option-click** an address in your code, such as `$d020`, to open the Commodore Navigator
  memory map at it, or a web address to open it in your browser. See
  [The C64Wizard window](interface.md).
