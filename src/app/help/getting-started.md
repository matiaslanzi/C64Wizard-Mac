# Setting up C64Wizard

C64Wizard uses three free tools that you install yourself. None of them is bundled with the app.

| Tool | What it is for | Where to get it |
|---|---|---|
| **Java** (8 or newer) | Kick Assembler is a Java program | [adoptium.net](https://adoptium.net/) or `brew install --cask temurin` |
| **Kick Assembler** | turns your `.asm` source into a C64 program | [theweb.dk/KickAssembler](http://theweb.dk/KickAssembler/) |
| **VICE** | the C64 emulator that runs and debugs your programs | [vice-emu.sourceforge.io](https://vice-emu.sourceforge.io/) or `brew install vice` |

Without Java and Kick Assembler you can still edit code and graphics, but you cannot build.
Without VICE you can build, but not run or debug.

## Installing the tools

1. **Java.** Install a JDK, for example from Adoptium, or with Homebrew:
   `brew install --cask temurin` (or `brew install openjdk`).
   C64Wizard finds the Java that macOS reports (`/usr/libexec/java_home`) and Homebrew's
   OpenJDK by itself.
2. **Kick Assembler.** Download the zip and unpack it. The folder holds `KickAss.jar`
   and the manual. Putting it in `/Applications/KickAssembler`, `~/Applications/KickAssembler`
   or `~/Downloads/KickAssembler` lets C64Wizard find it without help.
3. **VICE.** Download the macOS build and drag its folder into `/Applications`. C64Wizard
   needs the folder with `x64sc` in it; `petcat` (for BASIC) and `c1541` sit next to it.

## Telling C64Wizard where they are

The **Setup Wizard** runs by itself at the first launch when Java, Kick Assembler or VICE is
missing or does not work. It finds and checks each one (it runs `java -version`, assembles a
test program with KickAss.jar, and looks for `x64sc` with `petcat` and `c1541` next to it) and
says where to get what is missing. It never downloads or installs anything itself. Run it again
from **Help > Setup Wizard…** or from Preferences.

You can also set the paths yourself in **C64Wizard > Preferences…** (Cmd+,):

- **Kick Assembler (KickAss.jar):** the jar file in the Kick Assembler folder.
- **Java:** the `java` program, for example `/opt/homebrew/opt/openjdk/bin/java`.
- **VICE (x64sc):** the `x64sc` program inside the VICE folder.
- **Show splash screen at startup:** the splash stays until you click anywhere: on it, in
  the window, in another app or on the desktop (or press Esc, Return or Space). Turn it off
  here, or start the app with `--no-splash`.
- **Show minimap in source editors:** see [The source editor](source-editor.md).
- **Run Setup Wizard…** checks the tools again.

## Next

Try [Your first program](first-program.md), open one of the samples with
**Help > Open Sample Project**, or start a lesson from **Help > Assembly Tutorial** or
**Help > BASIC Tutorial** (see [Projects](projects.md)). If a build or a run does not start, see
[Troubleshooting](troubleshooting.md).
