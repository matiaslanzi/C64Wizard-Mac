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
