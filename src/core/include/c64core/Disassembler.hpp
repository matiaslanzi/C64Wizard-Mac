#pragma once
// Minimal 6502 disassembler (documented opcodes) for the debugger's "no source here" case.

#include <cstddef>
#include <cstdint>
#include <string>

namespace c64 {

struct Instruction {
  std::string text;     // e.g. "LDA #$80", "BNE $0830", ".BYTE $02" for unknown opcodes
  int length = 1;       // bytes used (1..3)
};

// bytes: up to 3 bytes at pc (fewer near the end of a buffer are allowed).
Instruction disassemble(const std::uint8_t* bytes, std::size_t available, std::uint16_t pc);

}  // namespace c64
