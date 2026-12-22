# CLAUDE.md

Instructions for AI coding agents (Claude Code and others) working in this repository.

## The project

C64Wizard is a Commodore 64 development IDE for macOS, written in C++20 and Qt 6. Programs are
built with Kick Assembler (assembly) or VICE's `petcat` (BASIC V2), and run and debugged in
VICE or on a real C64 through an Ultimate's REST API. It is based on C64 Studio by Georg
Rottensteiner (MIT License); keep that attribution wherever it already is (LICENSE, README,
`src/app/help/credits.md`, `Branding.cpp`, the bundle copyright in `src/app/CMakeLists.txt`).

## Prerequisites (macOS only)

- macOS on Apple Silicon or Intel. The app's deployment target is macOS 14.4
  (`CMAKE_OSX_DEPLOYMENT_TARGET`); it builds for the host architecture.
- Xcode or the Command Line Tools (`xcode-select --install`), and Homebrew.
- Build dependencies:

  ```sh
  brew install cmake ninja qt nlohmann-json googletest
  ```

  CMake 3.21 or newer. If `nlohmann-json` or `googletest` isn't installed, CMake fetches it
  (`cmake/Dependencies.cmake`), which needs the network.

Optional tools, used by the app and by the tests that need them (those tests skip without
them):

- **Java** 8+ and **Kick Assembler**: the tests look for `KickAss.jar` in `../KickAssembler/`
  next to the repository (cache variable `C64W_KICKASS_JAR`; `C64W_JAVA` picks the java).
- **VICE** 3.x, e.g. `/Applications/vice-arm64-gtk3-3.10` (the official build) or
  `brew install vice`. The VICE tests use `/Applications/vice-arm64-gtk3-3.10/bin/x64sc`
  unless `C64W_X64SC` (and `C64W_C1541` for c1541) say otherwise.
- **No Commodore ROMs are in the repository, and none may be added.** The app reads the
  character ROMs from VICE (or a file chosen in Preferences > Tools); the tests find the C64
  ROM in `/Applications/vice*/` (cache variable / environment variable `C64W_CHARGEN`).

## Build

```sh
cmake -S . -B build -G Ninja -DCMAKE_PREFIX_PATH="$(brew --prefix qt)"
cmake --build build
```

Outputs: `build/bin/C64Wizard.app` (the app) and `build/bin/c64w-build` (the command-line
build and hardware-test tool). Test executables go to `build/tests/`.

CMake options:

| Option | Default | |
|---|---|---|
| `C64W_BUILD_APP` | ON | the Qt app and its GUI tests; OFF builds only the Qt-free core and its tests |
| `C64W_BUILD_TESTS` | ON | the test suites |

The build must produce **no compiler warnings**. The only expected messages are linker
warnings that Homebrew's googletest "was built for newer 'macOS' version" than 14.4.

## Test

```sh
ctest --test-dir build --output-on-failure
C64W_VICE_TESTS=1 ctest --test-dir build --output-on-failure -j4
```

- Core tests use GoogleTest (each test is its own ctest entry); GUI tests use QtTest and run
  offscreen (`QT_QPA_PLATFORM=offscreen`, set by ctest). Each GUI suite is one ctest entry;
  run one directly for details, e.g.
  `QT_QPA_PLATFORM=offscreen build/tests/c64wizard_help_gui_tests`.
- `C64W_VICE_TESTS=1` also runs the tests that start real VICE emulators (about 3 minutes
  with `-j4`). Retro Debugger tests need `C64W_RETRODEBUGGER_TESTS=1` and are skipped
  otherwise.
- All tests must pass before a change is done. `docs/REVIEW.md` lists the suites.

## Run

```sh
open -g build/bin/C64Wizard.app --args --no-splash
```

Use `open -g` (in the background) for test launches, and quit only the process you started.
`C64W_SETTINGS_NAME=<name>` gives a launch its own, fresh preferences.

## Package

`scripts/package-macos.sh [build-dir] [output-dir]` builds a release into `build-release/`
and makes a DMG in `dist/`. Without `C64W_CODESIGN_IDENTITY` the app is signed ad hoc (runs
on this Mac only); notarization runs only when its variables are set. See
`docs/DISTRIBUTION.md`.

## Layout

```
src/core/     c64::core, a C++ library without Qt: projects, file formats, media, tools;
              its text files in src/core/data/ (the original New Project / New File templates,
              the built-in color schemes) are compiled in by cmake/EmbedFiles.cmake
src/app/      the Qt app (and the c64_ultimate library, the Ultimate REST client); help
              pages in src/app/help/*.md, listed in help/contents.txt
src/cli/      c64w-build
tests/        GoogleTest core tests, tests/gui/ QtTest GUI tests, tests/data/ fixtures
samples/      sample projects (Help > Open Sample Project)
tutorials/    the Assembly and BASIC tutorial lessons
templates/    New Project / New File templates ({{title}} = the name); the app reads them
              from here (no rebuild needed), else from its bundle
docs/         FEATURES.md, DISTRIBUTION.md, REVIEW.md
cmake/        dependency and build helpers
scripts/      packaging
```

## Conventions

- C++20. Format with the repository's `.clang-format` before committing:
  `xcrun clang-format -i <files>` (clang-format comes with Xcode).
- Every source file starts with a short comment saying what it is for; comment the why of
  anything that isn't obvious. US spelling ("color").
- Keep `src/core` free of Qt.
- Shared things have one home in `src/app`: file extensions and dialog filters in `FileTypes`,
  setting keys and defaults in `AppSettings`, fonts and status colors in `UiStyle`, paths of the
  tools in `ToolPaths`, Qt/std conversions in `QtConversions`. The app's window is
  `MainWindow*.cpp`, one file per area.
- Project files (`*.c64proj`) are JSON with `"format": "c64wizard-project"` and a `version`
  (`kProjectFormatVersion` in `src/core/include/c64core/ProjectFile.hpp`). Bump the version
  when the schema changes, and update the samples and tutorials.
- Don't name C64 Studio in code, identifiers or files. It appears only in the attributions
  and where the app imports or exports C64 Studio's own `.c64` projects (the code for that is
  `ForeignProject.hpp`/`.cpp`).
- Never commit ROMs or other Commodore binaries, build directories (`build/`, `build-*/`),
  `dist/`, or personal paths.
- A new help page goes in `src/app/help/`, in `contents.txt` and in the list in `index.md`
  (the help tests check both).
