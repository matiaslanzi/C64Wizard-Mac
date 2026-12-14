// A small 6502 disassembler (see c64core/Disassembler.hpp).

#include "c64core/Disassembler.hpp"

#include <cstdio>

namespace c64 {

namespace {

enum Mode : std::uint8_t { NON, IMP, ACC, IMM, ZP, ZPX, ZPY, ABS, ABX, ABY, IND, IZX, IZY, REL };

struct Op {
  const char* name;
  Mode mode;
};

// clang-format off
constexpr Op kOps[256] = {
  {"BRK",IMP},{"ORA",IZX},{0,NON},{0,NON},{0,NON},{"ORA",ZP},{"ASL",ZP},{0,NON},{"PHP",IMP},{"ORA",IMM},{"ASL",ACC},{0,NON},{0,NON},{"ORA",ABS},{"ASL",ABS},{0,NON},
  {"BPL",REL},{"ORA",IZY},{0,NON},{0,NON},{0,NON},{"ORA",ZPX},{"ASL",ZPX},{0,NON},{"CLC",IMP},{"ORA",ABY},{0,NON},{0,NON},{0,NON},{"ORA",ABX},{"ASL",ABX},{0,NON},
  {"JSR",ABS},{"AND",IZX},{0,NON},{0,NON},{"BIT",ZP},{"AND",ZP},{"ROL",ZP},{0,NON},{"PLP",IMP},{"AND",IMM},{"ROL",ACC},{0,NON},{"BIT",ABS},{"AND",ABS},{"ROL",ABS},{0,NON},
  {"BMI",REL},{"AND",IZY},{0,NON},{0,NON},{0,NON},{"AND",ZPX},{"ROL",ZPX},{0,NON},{"SEC",IMP},{"AND",ABY},{0,NON},{0,NON},{0,NON},{"AND",ABX},{"ROL",ABX},{0,NON},
  {"RTI",IMP},{"EOR",IZX},{0,NON},{0,NON},{0,NON},{"EOR",ZP},{"LSR",ZP},{0,NON},{"PHA",IMP},{"EOR",IMM},{"LSR",ACC},{0,NON},{"JMP",ABS},{"EOR",ABS},{"LSR",ABS},{0,NON},
  {"BVC",REL},{"EOR",IZY},{0,NON},{0,NON},{0,NON},{"EOR",ZPX},{"LSR",ZPX},{0,NON},{"CLI",IMP},{"EOR",ABY},{0,NON},{0,NON},{0,NON},{"EOR",ABX},{"LSR",ABX},{0,NON},
  {"RTS",IMP},{"ADC",IZX},{0,NON},{0,NON},{0,NON},{"ADC",ZP},{"ROR",ZP},{0,NON},{"PLA",IMP},{"ADC",IMM},{"ROR",ACC},{0,NON},{"JMP",IND},{"ADC",ABS},{"ROR",ABS},{0,NON},
  {"BVS",REL},{"ADC",IZY},{0,NON},{0,NON},{0,NON},{"ADC",ZPX},{"ROR",ZPX},{0,NON},{"SEI",IMP},{"ADC",ABY},{0,NON},{0,NON},{0,NON},{"ADC",ABX},{"ROR",ABX},{0,NON},
  {0,NON},{"STA",IZX},{0,NON},{0,NON},{"STY",ZP},{"STA",ZP},{"STX",ZP},{0,NON},{"DEY",IMP},{0,NON},{"TXA",IMP},{0,NON},{"STY",ABS},{"STA",ABS},{"STX",ABS},{0,NON},
  {"BCC",REL},{"STA",IZY},{0,NON},{0,NON},{"STY",ZPX},{"STA",ZPX},{"STX",ZPY},{0,NON},{"TYA",IMP},{"STA",ABY},{"TXS",IMP},{0,NON},{0,NON},{"STA",ABX},{0,NON},{0,NON},
  {"LDY",IMM},{"LDA",IZX},{"LDX",IMM},{0,NON},{"LDY",ZP},{"LDA",ZP},{"LDX",ZP},{0,NON},{"TAY",IMP},{"LDA",IMM},{"TAX",IMP},{0,NON},{"LDY",ABS},{"LDA",ABS},{"LDX",ABS},{0,NON},
  {"BCS",REL},{"LDA",IZY},{0,NON},{0,NON},{"LDY",ZPX},{"LDA",ZPX},{"LDX",ZPY},{0,NON},{"CLV",IMP},{"LDA",ABY},{"TSX",IMP},{0,NON},{"LDY",ABX},{"LDA",ABX},{"LDX",ABY},{0,NON},
  {"CPY",IMM},{"CMP",IZX},{0,NON},{0,NON},{"CPY",ZP},{"CMP",ZP},{"DEC",ZP},{0,NON},{"INY",IMP},{"CMP",IMM},{"DEX",IMP},{0,NON},{"CPY",ABS},{"CMP",ABS},{"DEC",ABS},{0,NON},
  {"BNE",REL},{"CMP",IZY},{0,NON},{0,NON},{0,NON},{"CMP",ZPX},{"DEC",ZPX},{0,NON},{"CLD",IMP},{"CMP",ABY},{0,NON},{0,NON},{0,NON},{"CMP",ABX},{"DEC",ABX},{0,NON},
  {"CPX",IMM},{"SBC",IZX},{0,NON},{0,NON},{"CPX",ZP},{"SBC",ZP},{"INC",ZP},{0,NON},{"INX",IMP},{"SBC",IMM},{"NOP",IMP},{0,NON},{"CPX",ABS},{"SBC",ABS},{"INC",ABS},{0,NON},
  {"BEQ",REL},{"SBC",IZY},{0,NON},{0,NON},{0,NON},{"SBC",ZPX},{"INC",ZPX},{0,NON},{"SED",IMP},{"SBC",ABY},{0,NON},{0,NON},{0,NON},{"SBC",ABX},{"INC",ABX},{0,NON},
};
// clang-format on

int lengthOf(Mode m) {
  switch (m) {
    case IMM:
    case ZP:
    case ZPX:
    case ZPY:
    case IZX:
    case IZY:
    case REL:
      return 2;
    case ABS:
    case ABX:
    case ABY:
    case IND:
      return 3;
    default:
      return 1;
  }
}

}  // namespace

Instruction disassemble(const std::uint8_t* b, std::size_t available, std::uint16_t pc) {
  char buf[32];
  if (available == 0) return {"", 0};
  const Op& op = kOps[b[0]];
  const int len = lengthOf(op.mode);
  if (!op.name || static_cast<std::size_t>(len) > available) {
    std::snprintf(buf, sizeof buf, ".BYTE $%02X", b[0]);
    return {buf, 1};
  }
  const unsigned lo = len > 1 ? b[1] : 0;
  const unsigned word = len > 2 ? (lo | (static_cast<unsigned>(b[2]) << 8)) : lo;
  switch (op.mode) {
    case IMP:
      std::snprintf(buf, sizeof buf, "%s", op.name);
      break;
    case ACC:
      std::snprintf(buf, sizeof buf, "%s A", op.name);
      break;
    case IMM:
      std::snprintf(buf, sizeof buf, "%s #$%02X", op.name, lo);
      break;
    case ZP:
      std::snprintf(buf, sizeof buf, "%s $%02X", op.name, lo);
      break;
    case ZPX:
      std::snprintf(buf, sizeof buf, "%s $%02X,X", op.name, lo);
      break;
    case ZPY:
      std::snprintf(buf, sizeof buf, "%s $%02X,Y", op.name, lo);
      break;
    case ABS:
      std::snprintf(buf, sizeof buf, "%s $%04X", op.name, word);
      break;
    case ABX:
      std::snprintf(buf, sizeof buf, "%s $%04X,X", op.name, word);
      break;
    case ABY:
      std::snprintf(buf, sizeof buf, "%s $%04X,Y", op.name, word);
      break;
    case IND:
      std::snprintf(buf, sizeof buf, "%s ($%04X)", op.name, word);
      break;
    case IZX:
      std::snprintf(buf, sizeof buf, "%s ($%02X,X)", op.name, lo);
      break;
    case IZY:
      std::snprintf(buf, sizeof buf, "%s ($%02X),Y", op.name, lo);
      break;
    case REL: {
      const auto target = static_cast<std::uint16_t>(pc + 2 + static_cast<std::int8_t>(lo));
      std::snprintf(buf, sizeof buf, "%s $%04X", op.name, static_cast<unsigned>(target));
      break;
    }
    case NON:
      break;
  }
  return {buf, len};
}

}  // namespace c64
