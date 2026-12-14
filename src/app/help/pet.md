# PET

Choose **PET** in **File > New Project…** or **Project > Project Settings…**, and the model:

| Model | BASIC | Screen | petcat |
|---|---|---|---|
| 4032 (the default) | 4.0 | 40x25 | `-w40` |
| 8032 | 4.0 | 80x25 | `-w40` |
| 3032 | 2.0 | 40x25 | `-w2` |
| 2001 | 1.0 | 40x25 | `-w1p` |

Projects run and debug in VICE's **xpet**, started with `-model <model>`.

## Programs

- BASIC starts at **$0401** on every PET: the starter `main.asm` puts `BasicUpstart` there and
  its code at $0410.
- The screen is at **$8000**, one byte per character, with no colors. The KERNAL's `CHROUT`
  ($FFD2) prints as on the C64.
- PETSCII graphics characters are the way to draw: the starter and the sample use the
  uppercase / graphics character set.

## Graphics

The PET has no character mode of its own in the graphics file formats: a PET screen is a *C64 hires*
screen, 40 or 80 columns wide, with the PET's characters. New charsets and screens start with
them, read from VICE's character ROM (the 2001's for a 2001). Colors are only for looking at
it in the editor: the PET draws everything in one color.

## Sample

**PetDemo** (Help > Open Sample Project) draws a frame with PETSCII line characters and
bounces a ball inside it. F5 stops at `inc counter` when `counter` is 3.
