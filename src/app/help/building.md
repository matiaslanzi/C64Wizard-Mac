# Building with Kick Assembler

**Build > Build** (Cmd+B) turns your source into a C64 program. **Build > Build and Run**
(Cmd+R) also starts it in [VICE](running.md). Both save every open file first.

## What gets built

- When a **BASIC** file (`.bas`) is in the front tab, that file is converted with VICE's
  `petcat`.
- Otherwise the project's **main document** is assembled (shown in bold in the project
  tree; see [Projects](projects.md)). Your main source can pull in other files with
  `#import "file.asm"`, so most projects have one main document.
- Without a project, the source in the front tab is built.

## Where the output goes

Everything is written to a `build` folder next to the source:

| File | What it is |
|---|---|
| `build/main.prg` | the program, named after the source |
| `build/main.dbg` | Kick Assembler's debug information: which address belongs to which line |
| `build/main.vs` | the labels, for VICE's monitor |
| `build/main.info` | assembler information the IDE reads (errors, labels) |

The debugger needs the `.dbg` and `.vs` files, so you never have to turn them on yourself.
Files your source writes with Kick Assembler's `.file` directive go to the same folder.

## Errors and warnings

The **Output** panel shows Kick Assembler's own output. Errors and warnings are also listed in
the **Problems** panel with the file and line. Double-click a problem (or select it and press
Return) to jump to that line. The `build` folder's old program is deleted before each build,
so a failed build never runs an old program by mistake.

## Defines

Kick Assembler's preprocessor can switch code on and off:

```
#if DEBUG
        inc $d020
#endif
```

The names that are defined come from the project's current build configuration: the
`defines` field of the entry in `configs` in the `.c64proj` (for example `"DEBUG;PAL"`).
Each name is passed to Kick Assembler as `-define NAME`.

## Building to a disk image

A project can build straight onto a D64 or D81 disk image. Set the main element's `target`
in the `.c64proj` to a disk:

```
"target": {
  "type": "d64",
  "file": "build/mygame.d64",
  "diskFiles": [ "build/part2.prg", "music.seq" ]
}
```

After assembling, C64Wizard writes a fresh disk with the program first (named after the disk,
so `LOAD"*",8,1` finds it) followed by every file in `diskFiles`. `.seq` and `.usr` files keep
their file type. Cmd+R then boots the disk in VICE. The DiskDemo sample is set up this way.
A target of type `tap` or `t64` records the same files on a tape instead (see
[Datasette tapes](tapes.md); the TapeDemo sample). An open tab of the disk reloads after the build; you can look at the result in the
[media manager](media-manager.md).

## C64 Studio sources

C64Wizard only builds with Kick Assembler. If a project came from C64 Studio and its sources
are written for C64 Studio's own assembler, the build asks before trying, and it will most
likely fail until the source is converted to Kick Assembler syntax.

## Building from Terminal

The `c64w-build` tool (built next to the app from the same source) runs the same Kick
Assembler build without the IDE:

```
c64w-build --jar /Applications/KickAssembler/KickAss.jar [--java java] [--define NAME] main.asm
```
