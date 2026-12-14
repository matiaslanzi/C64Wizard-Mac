// Tests for the debugger helpers: address expressions, watch formats, conditions.

#include "c64core/DebugInfo.hpp"
#include "c64core/DebugTools.hpp"
#include "c64core/ProjectFile.hpp"

#include <gtest/gtest.h>

using namespace c64;

namespace {
DebugInfo labels() {
  DebugInfo d;
  d.addViceSymbols("al C:00fb .counter\nal C:d020 .border\nal C:0810 .start\nal C:0400 .screen\n");
  return d;
}
WatchEntry watch(int size, WatchFormat f, bool bigEndian = false, bool dump = false) {
  WatchEntry w;
  w.sizeInBytes = size;
  w.displayType = static_cast<std::uint32_t>(f);
  w.bigEndian = bigEndian;
  w.displayMemory = dump;
  return w;
}
}  // namespace

TEST(DebugTools, AddressExpressions) {
  const DebugInfo d = labels();
  EXPECT_EQ(evaluateAddress("$d020", nullptr), 0xd020);
  EXPECT_EQ(evaluateAddress("0xD020", nullptr), 0xd020);
  EXPECT_EQ(evaluateAddress("53280", nullptr), 0xd020);
  EXPECT_EQ(evaluateAddress("%101", nullptr), 5);
  EXPECT_EQ(evaluateAddress(" counter ", &d), 0xfb);
  EXPECT_EQ(evaluateAddress("counter+1", &d), 0xfc);
  EXPECT_EQ(evaluateAddress("screen + $28", &d), 0x428);
  EXPECT_EQ(evaluateAddress("start-2", &d), 0x80e);
  std::string error;
  EXPECT_FALSE(evaluateAddress("nothere", &d, &error));
  EXPECT_NE(error.find("unknown label"), std::string::npos);
  EXPECT_FALSE(evaluateAddress("counter", nullptr, &error));
  EXPECT_FALSE(evaluateAddress("$10000", nullptr));
  EXPECT_FALSE(evaluateAddress("counter+", &d));
  EXPECT_FALSE(evaluateAddress("", &d));
  EXPECT_FALSE(evaluateAddress("1 2", &d));
}

TEST(DebugTools, WatchBytes) {
  const Bytes b{0x0a};
  EXPECT_EQ(formatWatchValue(watch(1, WatchFormat::Hex), b), "$0a");
  EXPECT_EQ(formatWatchValue(watch(1, WatchFormat::Decimal), b), "10");
  EXPECT_EQ(formatWatchValue(watch(1, WatchFormat::Binary), b), "%00001010");
  EXPECT_EQ(formatWatchValue(watch(1, WatchFormat::Signed), Bytes{0xfd}), "-3");
  EXPECT_EQ(formatWatchValue(watch(1, WatchFormat::Signed), Bytes{0x7f}), "127");
  EXPECT_EQ(formatWatchValue(watch(1, WatchFormat::Petscii), Bytes{0x41}), "A");
  EXPECT_EQ(formatWatchValue(watch(1, WatchFormat::ScreenCode), Bytes{0x01}), "A");
  EXPECT_EQ(formatWatchValue(watch(1, WatchFormat::Hex), Bytes{}), "?");
}

TEST(DebugTools, WatchWords) {
  const Bytes b{0x20, 0xd0};
  EXPECT_EQ(formatWatchValue(watch(2, WatchFormat::Hex), b), "$d020");
  EXPECT_EQ(formatWatchValue(watch(2, WatchFormat::Hex, true), b), "$20d0");
  EXPECT_EQ(formatWatchValue(watch(2, WatchFormat::Decimal), b), "53280");
  EXPECT_EQ(formatWatchValue(watch(2, WatchFormat::Signed), b), "-12256");
  EXPECT_EQ(formatWatchValue(watch(2, WatchFormat::Binary), b), "%11010000 00100000");
}

TEST(DebugTools, WatchDumpsAndText) {
  const Bytes b{0x08, 0x05, 0x0c, 0x0c, 0x0f};   // "HELLO" in screen codes
  EXPECT_EQ(formatWatchValue(watch(5, WatchFormat::Hex), b), "08 05 0c 0c 0f");
  EXPECT_EQ(formatWatchValue(watch(5, WatchFormat::ScreenCode), b), "\"HELLO\"");
  EXPECT_EQ(formatWatchValue(watch(3, WatchFormat::Decimal), b), "8 5 12");
  EXPECT_EQ(formatWatchValue(watch(2, WatchFormat::Hex, false, true), b), "08 05");   // dump of 2
  EXPECT_EQ(formatWatchValue(watch(3, WatchFormat::Petscii), Bytes{0x48, 0x49, 0x21}), "\"HI!\"");
  EXPECT_EQ(watchByteCount(watch(0, WatchFormat::Hex)), 1);
  EXPECT_EQ(watchByteCount(watch(1000, WatchFormat::Hex)), 256);
}

TEST(DebugTools, BuildConditions) {
  EXPECT_EQ(buildCondition("A", CompareOp::Equal, 0x10), "A == $10");
  EXPECT_EQ(buildCondition(" counter ", CompareOp::GreaterEqual, 5), "counter >= $05");
  EXPECT_EQ(buildCondition("X", CompareOp::NotEqual, 0x1234), "X != $1234");
  EXPECT_STREQ(toString(CompareOp::Less), "<");
}

TEST(DebugTools, ConditionsInViceSyntax) {
  const DebugInfo d = labels();
  EXPECT_EQ(toViceCondition("A == $10", &d), "A == $10");
  EXPECT_EQ(toViceCondition("a==16", &d), "A==$10");                       // decimal, any case
  EXPECT_EQ(toViceCondition("counter == 5", &d), "@cpu:$00fb == $05");
  EXPECT_EQ(toViceCondition("@border == %1111", &d), "@cpu:$d020 == $0f");
  EXPECT_EQ(toViceCondition("@io:border == $f0", &d), "@io:$d020 == $f0");
  EXPECT_EQ(toViceCondition("@io:$d020 == $f0 && X > 0x3", &d), "@io:$d020 == $f0 && X > $03");
  EXPECT_EQ(toViceCondition("@cpu:(pc - $1) == $37", &d), "@cpu:(PC - $01) == $37");
  EXPECT_EQ(toViceCondition("(FL & 1) == 1 || RL > 250", &d), "(FL & $01) == $01 || RL > $fa");
  std::string error;
  EXPECT_FALSE(toViceCondition("nothere == 1", &d, &error));
  EXPECT_NE(error.find("nothere"), std::string::npos);
  EXPECT_FALSE(toViceCondition("A == 1;", &d, &error));
  EXPECT_FALSE(toViceCondition("A == 70000", &d));
  EXPECT_FALSE(toViceCondition("   ", &d));
  EXPECT_EQ(toViceCondition("A == 1", nullptr), "A == $01");                // no labels needed
}

TEST(DebugTools, DisassemblyStartsOnAnInstruction) {
  // $1000: lda #$01 / sta $d020 / inx / bne $1000 / rts
  const Bytes mem{0xa9, 0x01, 0x8d, 0x20, 0xd0, 0xe8, 0xd0, 0xf8, 0x60};
  EXPECT_EQ(disassemblyStart(mem, 0x1000, 0x1006, 6), 0x1000);
  EXPECT_EQ(disassemblyStart(mem, 0x1000, 0x1000, 6), 0x1000);   // nothing before it
  EXPECT_EQ(disassemblyStart(mem, 0x1000, 0x1002, 2), 0x1002);   // too short a path: itself
}

TEST(ProjectFile, BreakpointExtrasAndWatchpointsRoundTrip) {
  Project p = Project::createDefault("T");
  p.breakpoints.push_back({"", 0, true, "", 0, 0xc000});
  p.breakpoints.push_back({"main.asm", 12, false, "counter == 5", 3, -1});
  p.breakpoints.push_back({"", 0, true, "A == 0", 0, -1, 100});   // raster line 100
  p.watchpoints.push_back({"$d020", 1, false, true, true, ""});
  p.watchpoints.push_back({"screen", 40, true, true, false, "A == 0"});
  WatchEntry w;
  w.name = "counter";
  w.displayType = static_cast<std::uint32_t>(WatchFormat::Signed);
  p.watches.push_back(w);
  const std::string text = saveProjectToString(p);
  auto loaded = loadProjectFromString(text);
  ASSERT_TRUE(loaded.project);
  const Project* back = &*loaded.project;
  EXPECT_EQ(back->breakpoints, p.breakpoints);
  EXPECT_EQ(back->watchpoints, p.watchpoints);
  EXPECT_EQ(back->watches, p.watches);
  EXPECT_EQ(saveProjectToString(*back), text);
  // plain breakpoints stay as before: no new keys
  Project q = Project::createDefault("Q");
  q.breakpoints.push_back({"main.asm", 3, true, "", 0, -1});
  const std::string qt = saveProjectToString(q);
  EXPECT_EQ(qt.find("condition"), std::string::npos);
  EXPECT_EQ(qt.find("address"), std::string::npos);
  EXPECT_EQ(qt.find("watchpoints"), std::string::npos);
  EXPECT_EQ(qt.find("rasterLine"), std::string::npos);
  EXPECT_NE(text.find("\"rasterLine\": 100"), std::string::npos);
  // a raster line out of range is dropped
  auto bad = loadProjectFromString(std::string(text).replace(text.find("\"rasterLine\": 100"), 17, "\"rasterLine\": 900"));
  ASSERT_TRUE(bad.project);
  EXPECT_EQ(bad.project->breakpoints.size(), 2u);
}
