# Machines

C64Wizard supports every machine VICE emulates: the **Commodore 64** (the default), the
**VIC-20**, the **C128**, the **Plus/4 and C16**, the **PET**, the **CBM-II** and two C64
variants, the **C64 DTV** and the **C64 with a SuperCPU**. The machine and its model decide
where programs load, which BASIC petcat speaks, which VICE emulator Run and Debug start, and
the graphics modes new files start in.

## Choosing the machine

- **File > New Project…** asks for the machine and its model (the VIC-20's memory, the PET
  8032 ...). A note under them says which VICE emulator runs it, its BASIC and where programs
  start. The new `main.asm` is a starter program for that machine and model.
- **Project > Project Settings…** changes them later. The project file (`.c64proj`) keeps
  them. The window title shows them, for example *MyGame (PET 8032)*.
- New files follow the machine: a BASIC file gets a starter for its BASIC, and new charsets
  and character screens start in the machine's mode, palette, screen size and characters.
- The starters are templates you can change: **Preferences › General › Show Templates Folder**
  opens the `templates` folder of the C64Wizard source folder the app was built from (or the
  copy inside the app). It has one file per machine (and per model where it differs), such as
  `project-c64.asm` for New Project and `new-file-c64.bas` for a new BASIC file. Edit one and
  the next new project or file uses it; `{{title}}` becomes the name. **Reset Templates…** puts
  the defaults back. `README.txt` in the folder lists the names.

| Machine | Models | BASIC starts at | BASIC (petcat) | Text screen | VICE |
|---|---|---|---|---|---|
| Commodore 64 | C64, C64 DTV, SuperCPU | $0801 | V2 (`-w2`) | 40x25 at $0400 | x64sc, x64dtv, xscpu64 |
| VIC-20 | unexpanded to +24K | $1001 / $0401 / $1201 | V2 (`-w2`) | 22x23 | xvic |
| Commodore 128 | 40 or 80 columns | $1C01 | 7.0 (`-w70`) | 40x25 VIC-II, 80x25 VDC | x128 |
| Plus/4 and C16 | Plus/4, C16 | $1001 | 3.5 (`-w3`) | 40x25 at $0C00 | xplus4 |
| PET | 4032, 8032, 3032, 2001 | $0401 | 4.0 / 2.0 / 1.0 | 40 or 80x25 at $8000 | xpet |
| CBM-II | 610, 620, 710, 720, 510 | $0003 (bank 1; 510: bank 0) | 4.0 (`-w40`) | 80x25 at $D000 (510: 40) | xcbm2, xcbm5x0 |

For machines other than the C64, petcat also gets `-l <address>`, so a BASIC program loads
where that machine expects it.

The emulators come with VICE, in the same folder as x64sc, so there is nothing more to
install. The setup wizard and **Preferences > Machines** show where each one is; set one
there only to use another copy.

## Run and Debug

Run starts the machine's emulator with the model's options (`-80col`, `-model 8032` ...).
Debug starts it with VICE's binary monitor, so everything in [the debugger](debugger.md)
works on every machine: breakpoints with conditions, stepping, registers, memory, watches and
watchpoints. Memory is read as the CPU sees it (on the C128 in the current bank
configuration, on the CBM-II in the bank the code runs in).

## Graphics

| Machine | Charset and screen modes | Palette | Characters of new files |
|---|---|---|---|
| C64, DTV, SuperCPU | C64 hires, multicolor, ECM | C64 | the C64's ROM |
| VIC-20 | VIC-20 8x8, 8x16 | VIC-20 | the VIC-20's ROM |
| C128 | C64 modes; **C128 VDC 80x25** (80 columns) | VDC: 16 RGBI colors | the C128's ROM |
| Plus/4, C16 | **TED hires**, **TED multicolor**, **TED ECM** | TED: 128 color bytes | the Plus/4's ROM |
| PET, CBM-II | C64 hires (40 or 80 columns); CBM-II 710/720: **CBM-II 7x0** (8x14) | | the PET's or CBM-II's ROM |

The characters come from the VICE you installed (its `share/vice` folder): C64Wizard bundles
no ROMs of these machines. Without VICE, new files start with the C64's characters. The
PET, TED and CBM-II ROMs hold 128 characters per set (the hardware draws the other 128
reversed), so characters 128-255 are filled with the reversed ones.

Modes of machines VICE doesn't emulate (MEGA65, Commander X16) and the files that
use them open **read-only**: they are shown and saved
unchanged, but can't be edited.

## Projects for other machines

Imported `.c64` projects can be for the MEGA65 or Commander X16. C64Wizard opens them with a notice and
the offer to switch them to the C64; until then Build works, but Run and Debug are off.

## Samples

**Help > Open Sample Project** has one for each machine: Vic20Demo, C128Demo, Plus4Demo,
PetDemo, CbmDemo, DtvDemo and ScpuDemo. Each stops at a breakpoint when you press F5. See the
machine's page: [VIC-20](vic20.md), [C128](c128.md), [Plus/4 and C16](plus4.md),
[PET](pet.md), [CBM-II](cbm2.md), [C64 DTV](c64dtv.md), [SuperCPU](supercpu.md).
