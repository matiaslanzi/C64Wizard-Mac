# C64 with a SuperCPU

The SuperCPU is a cartridge that puts a 20 MHz 65816 in a C64. Choose **Commodore 64** as the
machine and **C64 with SuperCPU** as the model in **File > New Project…** or **Project >
Project Settings…**. Projects run and debug in VICE's **xscpu64**.

## 6502 code only

**Kick Assembler has no 65816 instructions**, so programs are written in 6502 code. The 65816
starts in 6502 emulation mode and runs them as they are, up to 20 times faster. The 65816's
own instructions, 16-bit registers and its 16 MB address space aren't available from Kick
Assembler (another assembler would be needed for them).

## Speed

- Writing any value to **$D07B** turns the turbo on (20 MHz), to **$D07A** back to 1 MHz.
- Code that times itself with loops runs 20 times faster in turbo; wait for the raster
  ($D012) or the CIA timers instead.

## Debugging

As on the C64: breakpoints, stepping, memory and watches.

## Sample

**ScpuDemo** (Help > Open Sample Project) counts how many times a loop runs while the raster
draws 100 lines, in turbo and at 1 MHz in turn, and shows the count. F5 stops at
`inc counter` when `counter` is 3.
