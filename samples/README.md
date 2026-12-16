# Sample projects

Ready-made C64Wizard projects. In the app, **Help > Open Sample Project** opens one from this
folder, or, when Preferences > General says to copy them, copies it to
`<folder>/C64Wizard Samples/<name>` (Documents by default) and opens the copy; the copies in the app bundle are made from
this folder at build time (without any `build/` output). Each sample has its own `README.md`.

| Sample | Shows |
|---|---|
| HelloTest | a message, color cycling and a raster bar; a BASIC program |
| DebugDemo | a program with a breakpoint already set, for trying the debugger |
| GraphicsDemo | a sprite set and a charset, used by a program |
| ScreenDemo | a title screen and a scrolling level map |
| BitmapDemo | a multicolor bitmap picture |
| DiskDemo | a loader that loads a second file from its D64 |
| TapeDemo | the same from a datasette tape (TAP) |
| RelDemo | a BASIC program that writes and reads a REL file |
| HardwareTests | a program with hardware tests for the Ultimate or VICE |
| Vic20Demo, C128Demo, Plus4Demo, PetDemo, CbmDemo, DtvDemo, ScpuDemo | one for each other machine VICE emulates |

A sample is an ordinary project: a `.c64proj` with the same name as its folder, its sources and
the data files its program imports. Add one by making a folder like these; the app lists every
folder that has `<folder>/<folder>.c64proj`.
