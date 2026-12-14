// Tests for the 6502 disassembler.

#include "c64core/Disassembler.hpp"

#include <gtest/gtest.h>

using namespace c64;

namespace {
Instruction dis(std::initializer_list<std::uint8_t> bytes, std::uint16_t pc = 0x0810) {
  const std::vector<std::uint8_t> v(bytes);
  return disassemble(v.data(), v.size(), pc);
}
}  // namespace

TEST(Disassembler, AddressingModes) {
  EXPECT_EQ(dis({0x78}).text, "SEI");
  EXPECT_EQ(dis({0xa9, 0x80}).text, "LDA #$80");
  EXPECT_EQ(dis({0xa9, 0x80}).length, 2);
  EXPECT_EQ(dis({0xcd, 0x12, 0xd0}).text, "CMP $D012");
  EXPECT_EQ(dis({0xcd, 0x12, 0xd0}).length, 3);
  EXPECT_EQ(dis({0x9d, 0x00, 0xd8}).text, "STA $D800,X");
  EXPECT_EQ(dis({0xbe, 0x00, 0x04}).text, "LDX $0400,Y");
  EXPECT_EQ(dis({0xb5, 0x10}).text, "LDA $10,X");
  EXPECT_EQ(dis({0x96, 0x10}).text, "STX $10,Y");
  EXPECT_EQ(dis({0x6c, 0xfe, 0xff}).text, "JMP ($FFFE)");
  EXPECT_EQ(dis({0xa1, 0xfb}).text, "LDA ($FB,X)");
  EXPECT_EQ(dis({0xb1, 0xfb}).text, "LDA ($FB),Y");
  EXPECT_EQ(dis({0x0a}).text, "ASL A");
  EXPECT_EQ(dis({0x60}).text, "RTS");
}

TEST(Disassembler, BranchTargets) {
  EXPECT_EQ(dis({0xd0, 0xfb}, 0x0831).text, "BNE $082E");   // !wait loop in HelloTest
  EXPECT_EQ(dis({0x10, 0x05}, 0x1000).text, "BPL $1007");
}

TEST(Disassembler, UnknownAndTruncated) {
  EXPECT_EQ(dis({0x02}).text, ".BYTE $02");
  EXPECT_EQ(dis({0x02}).length, 1);
  EXPECT_EQ(dis({0xad, 0x00}).text, ".BYTE $AD");   // 3-byte opcode cut short
  EXPECT_EQ(disassemble(nullptr, 0, 0).length, 0);
}
