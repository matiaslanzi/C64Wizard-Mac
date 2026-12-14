// Tests for reading Kick Assembler's debug information (.dbg and .vs).

#include "c64core/DebugInfo.hpp"

#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>

using namespace c64;
namespace fs = std::filesystem;

namespace {
// Real Kick Assembler 5.25 output for samples/HelloTest/main.asm (-debugdump -vicesymbols)
const fs::path kData = fs::path(C64W_TEST_DATA_DIR) / "HelloTest";

DebugInfo load() {
  std::string error;
  auto info = DebugInfo::loadKickAss((kData / "main.dbg").string(), (kData / "main.vs").string(), &error);
  EXPECT_TRUE(info) << error;
  return info ? *info : DebugInfo{};
}
}  // namespace

TEST(DebugInfo, ParsesSources) {
  const DebugInfo d = load();
  ASSERT_EQ(d.sources().size(), 2u);
  EXPECT_EQ(d.sources()[0], "KickAss.jar:/include/autoinclude.asm");
  EXPECT_TRUE(d.sources()[1].ends_with("samples/HelloTest/main.asm"));
  EXPECT_EQ(d.sourceIndex(d.sources()[1]), 1);
  EXPECT_EQ(d.sourceIndex("/somewhere/else/main.asm"), 1);   // unique file name
  EXPECT_FALSE(d.sourceIndex("other.asm"));
}

TEST(DebugInfo, ParsesRangesFromBothBlocks) {
  const DebugInfo d = load();
  ASSERT_EQ(d.ranges().size(), 55u);
  const auto& first = d.ranges().front();
  EXPECT_EQ(first.start, 0x0801);
  EXPECT_EQ(first.end, 0x0802);
  EXPECT_EQ(first.fileIndex, 0);
  EXPECT_EQ(first.block, "Basic");
  EXPECT_EQ(first.segment, "Default");
  const auto& last = d.ranges().back();
  EXPECT_EQ(last.start, 0x089a);
  EXPECT_EQ(last.line, 81);
  EXPECT_EQ(last.block, "Main");
}

TEST(DebugInfo, AddressToLine) {
  const DebugInfo d = load();
  auto loc = d.locationFor(0x0810);   // start: sei
  ASSERT_TRUE(loc);
  EXPECT_TRUE(loc->file.ends_with("main.asm"));
  EXPECT_EQ(loc->line, 23);
  EXPECT_EQ(loc->column, 9);
  loc = d.locationFor(0x0812);        // operand byte of the macro's lda #border
  ASSERT_TRUE(loc);
  EXPECT_EQ(loc->line, 15);
  loc = d.locationFor(0x082c);        // mainLoop: lda #$80
  ASSERT_TRUE(loc);
  EXPECT_EQ(loc->line, 37);
  loc = d.locationFor(0x0890);        // inside the .text message
  ASSERT_TRUE(loc);
  EXPECT_EQ(loc->line, 80);
  loc = d.locationFor(0x0801);        // BasicUpstart2, in Kick's autoinclude
  ASSERT_TRUE(loc);
  EXPECT_EQ(loc->file, "KickAss.jar:/include/autoinclude.asm");
  EXPECT_FALSE(d.locationFor(0x0400));
  EXPECT_FALSE(d.locationFor(0x080e));   // gap between upstart and code
}

TEST(DebugInfo, LineToAddresses) {
  const DebugInfo d = load();
  const std::string src = d.sources()[1];
  EXPECT_EQ(d.addressesFor(src, 37), std::vector<std::uint16_t>{0x082c});
  EXPECT_EQ(d.addressesFor(src, 38), std::vector<std::uint16_t>{0x082e});
  EXPECT_EQ(d.addressesFor(src, 15), std::vector<std::uint16_t>{0x0811});   // macro body
  EXPECT_TRUE(d.addressesFor(src, 36).empty());   // "mainLoop:" label only
  EXPECT_TRUE(d.addressesFor("nope.asm", 37).empty());
}

TEST(DebugInfo, ResolveBreakpointMovesToNextCodeLine) {
  const DebugInfo d = load();
  const std::string src = d.sources()[1];
  auto r = d.resolveBreakpoint(src, 36);   // label line -> lda #$80 below it
  ASSERT_TRUE(r);
  EXPECT_EQ(r->line, 37);
  EXPECT_EQ(r->addresses, std::vector<std::uint16_t>{0x082c});
  r = d.resolveBreakpoint(src, 37);
  ASSERT_TRUE(r);
  EXPECT_EQ(r->line, 37);
  EXPECT_FALSE(d.resolveBreakpoint(src, 1, 3));   // comment header
  EXPECT_FALSE(d.resolveBreakpoint(src, 500));
}

TEST(DebugInfo, Labels) {
  const DebugInfo d = load();
  EXPECT_EQ(d.labelAddress("mainLoop"), 0x082c);
  EXPECT_EQ(d.labelAddress("clearScreen"), 0x0864);
  EXPECT_EQ(d.labelAddress("upstartEnd"), 0x080b);
  EXPECT_FALSE(d.labelAddress("missing"));
  EXPECT_EQ(d.labelsAt(0x0810), std::vector<std::string>{"start"});
  // 8 labels in both files: the .vs ones are not added twice
  EXPECT_EQ(d.labels().size(), 8u);
  for (const auto& l : d.labels())
    if (l.name == "mainLoop") {
      EXPECT_EQ(l.fileIndex, 1);
      EXPECT_EQ(l.line, 36);
    }
}

TEST(DebugInfo, ViceSymbolsAlone) {
  DebugInfo d;
  d.addViceSymbols("al C:82c .mainLoop\nal C:0810 .start\nbreak 0810\ngarbage\nal C:zz .bad\n");
  EXPECT_EQ(d.labelAddress("mainLoop"), 0x082c);
  EXPECT_EQ(d.labelAddress("start"), 0x0810);
  EXPECT_EQ(d.labels().size(), 2u);
}

TEST(DebugInfo, RejectsOtherFiles) {
  std::string error;
  EXPECT_FALSE(DebugInfo::parseKickAssDebugDump("<html></html>", &error));
  EXPECT_FALSE(error.empty());
  EXPECT_FALSE(DebugInfo::loadKickAss("/no/such/file.dbg"));
}

TEST(DebugInfo, DecodesEntitiesAndSkipsOtherSections) {
  const std::string xml = R"(<C64debugger version="1.0">
   <Sources values="INDEX,FILE">
      0,/tmp/a&amp;b.asm
   </Sources>
   <Segment name="Code" dest="" values="START,END,FILE_IDX,LINE1,COL1,LINE2,COL2">
      <Block name="One">
         $1000,$1002,0,4,1,4,10
      </Block>
   </Segment>
   <Breakpoints values="SEGMENT,ADDRESS,ARGUMENT">
      Code,$1000,
   </Breakpoints>
</C64debugger>)";
  auto d = DebugInfo::parseKickAssDebugDump(xml);
  ASSERT_TRUE(d);
  ASSERT_EQ(d->sources().size(), 1u);
  EXPECT_EQ(d->sources()[0], "/tmp/a&b.asm");
  ASSERT_EQ(d->ranges().size(), 1u);
  EXPECT_EQ(d->ranges()[0].segment, "Code");
  EXPECT_EQ(d->addressesFor("/tmp/a&b.asm", 4), std::vector<std::uint16_t>{0x1000});
  EXPECT_TRUE(d->labels().empty());
}

TEST(DebugInfo, MatchesSourcesThroughSymlinks) {
  // Kick Assembler writes canonical paths (/private/var/... for /var/...): two files with the
  // same name must still be told apart by their real location.
  const fs::path dir = fs::temp_directory_path() / "c64w_dbg_symlink_test";
  fs::remove_all(dir);
  fs::create_directories(dir / "real/a");
  fs::create_directories(dir / "real/b");
  { std::ofstream(dir / "real/a/main.asm") << "nop\n"; }
  { std::ofstream(dir / "real/b/main.asm") << "nop\n"; }
  fs::create_directory_symlink(dir / "real", dir / "link");
  const std::string a = fs::canonical(dir / "real/a/main.asm").string();
  const std::string b = fs::canonical(dir / "real/b/main.asm").string();
  const std::string xml =
      "<C64debugger version=\"1.0\"><Sources values=\"INDEX,FILE\">\n0," + a + "\n1," + b + "\n</Sources></C64debugger>";
  auto d = DebugInfo::parseKickAssDebugDump(xml);
  ASSERT_TRUE(d);
  EXPECT_EQ(d->sourceIndex((dir / "link/a/main.asm").string()), 0);
  EXPECT_EQ(d->sourceIndex((dir / "link/b/main.asm").string()), 1);
  EXPECT_FALSE(d->sourceIndex("/elsewhere/main.asm"));   // name alone is ambiguous here
  fs::remove_all(dir);
}
