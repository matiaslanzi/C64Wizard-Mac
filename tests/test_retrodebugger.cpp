// Tests for Retro Debugger command lines and files.

#include "c64core/RetroDebugger.hpp"

#include <gtest/gtest.h>

using namespace c64::retrodebugger;
using V = std::vector<std::string>;

TEST(RetroDebugger, MediaByExtension) {
  EXPECT_EQ(mediaFor("/a/b/game.prg"), Media::Program);
  EXPECT_EQ(mediaFor("/a/b/GAME.PRG"), Media::Program);
  EXPECT_EQ(mediaFor("/a/disk.d64"), Media::Disk);
  EXPECT_EQ(mediaFor("/a/disk.g64"), Media::Disk);
  EXPECT_EQ(mediaFor("/a/disk.d64:part2"), Media::Disk);
  EXPECT_EQ(mediaFor("/a/tape.tap"), Media::Tape);
  EXPECT_EQ(mediaFor("/a/cart.crt"), Media::Cartridge);
  EXPECT_EQ(mediaFor("/a/state.vsf"), Media::Snapshot);
  EXPECT_FALSE(mediaFor("/a/music.sid"));
  EXPECT_FALSE(mediaFor("/a.d64/noextension"));
  EXPECT_EQ(mediaPath("/a/disk.d64:part2"), "/a/disk.d64");
  EXPECT_EQ(mediaPath("/odd:folder/game.prg"), "/odd:folder/game.prg");
}

TEST(RetroDebugger, ProgramWithDebugInfoAndBreakpoints) {
  Launch l;
  l.program = "/p/build/main.prg";
  l.debugInfo = "/p/build/main.dbg";
  l.symbols = "/p/build/main.vs";
  l.breakpoints = "/tmp/bp.txt";
  EXPECT_EQ(arguments(l), (V{"-c64", "-wait", "700", "-debuginfo", "/p/build/main.dbg", "-breakpoints", "/tmp/bp.txt", "-prg",
                             "/p/build/main.prg", "-autojmp"}));
  l.debugInfo.clear();   // labels only
  l.breakpoints.clear();
  l.jumpAddress = 0x0810;
  l.waitMs = 0;
  EXPECT_EQ(arguments(l),
            (V{"-c64", "-wait", "0", "-symbols", "/p/build/main.vs", "-prg", "/p/build/main.prg", "-jmp", "$0810"}));
}

TEST(RetroDebugger, OtherMedia) {
  Launch l;
  l.program = "/p/disk.d64:part2";
  EXPECT_EQ(arguments(l), (V{"-c64", "-wait", "700", "-d64", "/p/disk.d64", "-autorundisk"}));
  l.program = "/p/game.tap";
  EXPECT_EQ(arguments(l), (V{"-c64", "-wait", "700", "-tap", "/p/game.tap"}));
  l.program = "/p/game.crt";
  EXPECT_EQ(arguments(l), (V{"-c64", "-wait", "700", "-crt", "/p/game.crt"}));
  l.program = "/p/song.sid";
  EXPECT_TRUE(arguments(l).empty());
  l.program.clear();
  EXPECT_TRUE(arguments(l).empty());
}

TEST(RetroDebugger, BreakpointsFile) {
  EXPECT_EQ(breakpointsText({0x0810, 0xc000, 0x0810, 0x0001}),
            "# breakpoints from C64Wizard\nbreak 0810\nbreak C000\nbreak 0001\n");
  // never shorter than 8 bytes (it ignores such files)
  EXPECT_GE(breakpointsText({}).size(), 8u);
}
