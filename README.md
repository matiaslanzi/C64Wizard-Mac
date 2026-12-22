# C64Wizard

<img src="src/app/resources/images/wizard.png" alt="C64Wizard" width="480">

A Commodore 64 development IDE for macOS (Apple Silicon and Intel, macOS 14.4+), written in
C++20 and Qt 6. It is based on [C64 Studio](https://github.com/GeorgRottensteiner/C64Studio)
and adds features of its own. Programs are built with
[Kick Assembler](http://theweb.dk/KickAssembler/) (assembly) or VICE's `petcat` (BASIC V2)
and run and debugged in [VICE](https://vice-emu.sourceforge.io/).

## Features

- Several projects open at once, each in its own window with its own build and debugger.
- Kick Assembler and BASIC V2 editors with highlighting, a minimap, find and replace in the
  project, and source tools (renumber, re-indent).
- Build and run in VICE, and a source-level debugger: breakpoints with conditions,
  watchpoints, watches, registers, memory, disassembly, raster and BASIC line breakpoints.
- Sprite, charset, character screen, map and bitmap editors that read and write C64 Studio's
  file formats, with Kick Assembler, raw, PNG and GIF exports.
- A media manager for D64/D71/D81/G64 disks, T64 and TAP tapes and REL files, and a byte editor.
- Every machine VICE emulates: C64, C64 DTV, SuperCPU, VIC-20, C128, Plus/4 and C16, PET, CBM-II.
- Optional: external debugging in Retro Debugger, and a real C64 through the web remote of an
  Ultimate 64 / C64 Ultimate / 1541 Ultimate-II+ (Build & Run, live editing, hardware tests).
- Assembly and BASIC tutorials, sample projects and in-app help.

[docs/FEATURES.md](docs/FEATURES.md) describes each part in detail.

## Requirements

- macOS 14.4 or newer.
- [VICE](https://vice-emu.sourceforge.io/) 3.x (`brew install vice`, or the official build in
  Applications). C64Wizard reads the Commodore character ROMs from it: no ROMs are included.
- Java 8 or newer and [Kick Assembler](http://theweb.dk/KickAssembler/) for assembly programs.

### Connecting a real C64 (optional)

For a Commodore 64 Ultimate, Ultimate 64 or 1541 Ultimate-II+ (firmware 3.11 or newer):

1. Put the Ultimate on the same network as the Mac (Ethernet, or Wi-Fi where it has it) and
   read its IP address from its menu.
2. In its configuration (F2), make sure remote control is on in the network settings;
   optionally set a network password.
3. In C64Wizard, open **Preferences › Ultimate**, enter the address (and the password, which
   is kept in the Keychain), and click **Test Connection**.
4. Use **Build › Build & Run on Ultimate**.

Help › Connecting to the Commodore 64 Ultimate has the details and troubleshooting.

At first launch the **Setup Wizard** finds and checks each tool and says where to get what is
missing. It never downloads or installs anything itself.

## Building

Requires Xcode (or the Command Line Tools) and Homebrew.

```sh
brew install cmake ninja qt nlohmann-json googletest
cmake -S . -B build -G Ninja -DCMAKE_PREFIX_PATH="$(brew --prefix qt)"
cmake --build build
open build/bin/C64Wizard.app
```

If `nlohmann-json` or `googletest` is missing, it is fetched automatically. Build only the
core library and its tests with `-DC64W_BUILD_APP=OFF` (no Qt needed).
`scripts/package-macos.sh` makes a signed DMG; see [docs/DISTRIBUTION.md](docs/DISTRIBUTION.md).

## Tests

```sh
ctest --test-dir build --output-on-failure
C64W_VICE_TESTS=1 ctest --test-dir build --output-on-failure
```

The GUI suites run offscreen. Tests that start real VICE emulators run only with
`C64W_VICE_TESTS=1`. Tests that need Kick Assembler, VICE or its ROMs skip when they are not
installed. [docs/REVIEW.md](docs/REVIEW.md) lists the suites and the other test switches.

## Repository layout

```
src/core/       c64::core, a C++ library without Qt: projects, file formats, media, tools
                (its data files, such as the color schemes, are in src/core/data/)
src/app/        the Qt 6 Widgets application (C64Wizard.app)
src/app/help/   the in-app help pages (Markdown)
src/cli/        c64w-build: headless builds and hardware tests
tests/          GoogleTest suites for the core; tests/gui/ the QtTest GUI suites
samples/        sample projects (Help > Open Sample Project)
tutorials/      the Assembly and BASIC tutorial lessons
templates/      the New Project and New File templates (editable; see templates/README.txt)
docs/           features, review checklist, distribution notes
cmake/          build helpers
scripts/        release packaging
```

## Credits

- **C64Wizard is based on C64 Studio by Georg Rottensteiner**
  ([GeorgRottensteiner/C64Studio](https://github.com/GeorgRottensteiner/C64Studio)).
  The design and the project and file formats are his work, released under the MIT License.
- **New features by Matias Lanzi** ([@matiaslanzi](https://matiaslanzi.com)).
- Programs are built with [Kick Assembler](http://theweb.dk/KickAssembler/) by Mads Nielsen
  and run in [VICE](https://vice-emu.sourceforge.io/), the Versatile Commodore Emulator.
  Neither is bundled. The Commodore character ROMs (© Commodore Business Machines) are read
  from the installed VICE.
- Optional external debugging in [Retro Debugger](https://github.com/slajerek/RetroDebugger)
  by Marcin Skoczylas (Slajerek); not bundled.
- [Commodore Navigator](https://commodorenavigator.com/) (also under Help).

C64Wizard is not affiliated with or endorsed by the original author or by Commodore. Please
send issues with C64Wizard here, not to the C64 Studio project.

## License

MIT License: see [LICENSE](LICENSE).
