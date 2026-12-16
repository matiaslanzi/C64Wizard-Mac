// Tests for links in source text: web addresses and memory addresses for Option-click.

#include "c64core/SourceLinks.hpp"

#include <gtest/gtest.h>

using namespace c64::links;

TEST(SourceLinks, FindsWebAddresses) {
  const std::string line = "// see https://theweb.dk/KickAssembler/Main.html#frame for more.";
  EXPECT_EQ(urlAt(line, 10), "https://theweb.dk/KickAssembler/Main.html#frame");
  EXPECT_EQ(urlAt(line, 7), "https://theweb.dk/KickAssembler/Main.html#frame");   // first character
  EXPECT_FALSE(urlAt(line, 3));                                                    // "see"
  EXPECT_FALSE(urlAt(line, 62));                                                   // "more."
}

TEST(SourceLinks, TrimsPunctuationAndQuotes) {
  EXPECT_EQ(urlAt("(http://a.org/x).", 5), "http://a.org/x");
  EXPECT_EQ(urlAt(".text \"https://b.net\"", 10), "https://b.net");
  EXPECT_EQ(urlAt("www.c64.org, then", 2), "https://www.c64.org");
  EXPECT_FALSE(urlAt("// https:// alone", 6));
  EXPECT_FALSE(urlAt("lda awww.x", 6));   // inside a name
}

TEST(SourceLinks, FindsSeveralAddressesOnALine) {
  const std::string line = "one http://a.org two https://b.org";
  EXPECT_EQ(urlAt(line, 6), "http://a.org");
  EXPECT_EQ(urlAt(line, 25), "https://b.org");
  EXPECT_FALSE(urlAt(line, 18));
}

TEST(SourceLinks, AssemblerAddresses) {
  EXPECT_EQ(addressAt("  sta $d020", 7, false), 0xd020);
  EXPECT_EQ(addressAt("  sta $d020", 6, false), 0xd020);    // on the "$"
  EXPECT_EQ(addressAt("  sta $d020", 11, false), 0xd020);   // just after it
  EXPECT_EQ(addressAt("  lda $d000,x", 8, false), 0xd000);
  EXPECT_EQ(addressAt("  lda 0xD021", 8, false), 0xd021);
  EXPECT_EQ(addressAt("  jsr 65490 // CHROUT", 8, false), 65490);
  EXPECT_EQ(addressAt("  sta $fb  // $0400 is the screen", 15, false), 0x0400);   // in a comment too
  EXPECT_EQ(addressAt("  lda $02", 7, false), 2);
}

TEST(SourceLinks, ThingsThatAreNotAddresses) {
  EXPECT_FALSE(addressAt("  lda #$10", 8, false));       // immediate
  EXPECT_FALSE(addressAt("  lda #53280", 8, false));
  EXPECT_FALSE(addressAt("  lda %1010", 8, false));      // binary
  EXPECT_FALSE(addressAt("loop2: dex", 4, false));       // a digit in a name
  EXPECT_FALSE(addressAt("  lda $12345", 8, false));     // more than 16 bits
  EXPECT_FALSE(addressAt("  .byte 70000", 10, false));
  EXPECT_FALSE(addressAt("  lda label", 8, false));
  EXPECT_FALSE(addressAt("  .fill 1.5, 0", 9, false));
}

TEST(SourceLinks, BasicAddresses) {
  EXPECT_EQ(addressAt("10 POKE 53280,0", 9, true), 53280);
  EXPECT_EQ(addressAt("10 POKE53280,0", 9, true), 53280);   // crunched
  EXPECT_EQ(addressAt("20 X=PEEK(197)", 11, true), 197);
  EXPECT_FALSE(addressAt("10 POKE 53280,0", 1, true));      // the line number
  EXPECT_EQ(addressAt("10 POKE 53280,0", 14, true), 0);
}

TEST(SourceLinks, MemoryMapUrl) {
  EXPECT_EQ(memoryMapUrl(0xd020), "https://commodorenavigator.com/memory-map.html#/addr/D020");
  EXPECT_EQ(memoryMapUrl(2), "https://commodorenavigator.com/memory-map.html#/addr/0002");
}

TEST(SourceLinks, Opcodes) {
  EXPECT_EQ(opcodeAt("  lda #$10", 2), "LDA");
  EXPECT_EQ(opcodeAt("  lda #$10", 4), "LDA");
  EXPECT_EQ(opcodeAt("  lda #$10", 5), "LDA");    // just after it
  EXPECT_EQ(opcodeAt("\tSTA $d020", 1), "STA");   // upper case, after a tab
  EXPECT_EQ(opcodeAt("rts", 0), "RTS");
  EXPECT_EQ(opcodeAt("loop: dex", 7), "DEX");      // after a label
  EXPECT_EQ(opcodeAt("!: inx", 4), "INX");         // Kick Assembler multi-label
  EXPECT_EQ(opcodeAt("!loop: bne !loop-", 8), "BNE");
  EXPECT_EQ(opcodeAt("  lda.z $fb", 3), "LDA");    // size suffix
  EXPECT_EQ(opcodeAt("  { nop }", 4), "NOP");
  EXPECT_EQ(opcodeAt("  rts // done", 3), "RTS");
}

TEST(SourceLinks, IllegalOpcodes) {
  EXPECT_EQ(opcodeAt("  lax $fb", 3), "LAX");
  EXPECT_EQ(opcodeAt("  sbc2 #1", 3), "SBC2");
  EXPECT_TRUE(isIllegalOpcode("DCP"));
  EXPECT_FALSE(isIllegalOpcode("LDA"));
}

TEST(SourceLinks, ThingsThatAreNotOpcodes) {
  EXPECT_FALSE(opcodeAt("  lda #$10", 7));               // the operand
  EXPECT_FALSE(opcodeAt("  lda #$10", 1));               // the indent
  EXPECT_FALSE(opcodeAt("inc: dex", 1));                 // a label named like one
  EXPECT_FALSE(opcodeAt(".label lda = 2", 8));
  EXPECT_FALSE(opcodeAt("lda = 2", 1));
  EXPECT_FALSE(opcodeAt("  .byte 1, 2", 3));             // a directive
  EXPECT_FALSE(opcodeAt("  // lda the color", 6));       // in a comment
  EXPECT_FALSE(opcodeAt("  sta $d020 // and then", 15));
  EXPECT_FALSE(opcodeAt("  ldax $fb", 3));               // not a mnemonic
  EXPECT_FALSE(opcodeAt("  jsr print", 7));
}

TEST(SourceLinks, OpcodeUrl) {
  EXPECT_EQ(opcodeUrl("LDA"), "https://commodorenavigator.com/memory-map.html#/opcodes/legal");
  EXPECT_EQ(opcodeUrl("LAX"), "https://commodorenavigator.com/memory-map.html#/opcodes/illegal");
}
