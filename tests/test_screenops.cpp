// Tests for operations on character screens and maps.

#include "c64core/ScreenOps.hpp"

#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <iterator>

using namespace c64;
namespace fs = std::filesystem;

namespace {
std::vector<int> grid(int w, int h) {
  std::vector<int> v(static_cast<std::size_t>(w * h));
  for (int i = 0; i < w * h; ++i) v[static_cast<std::size_t>(i)] = i;
  return v;
}
}  // namespace

TEST(ScreenOps, CellPacking) {
  EXPECT_EQ(makeCell(0x41, 5), 0x00050041u);
  EXPECT_EQ(cellChar(0x00050041u), 0x41);
  EXPECT_EQ(cellColor(0x00050041u), 5);
}

TEST(ScreenOps, RectangleOutlineAndFilled) {
  std::vector<int> c(5 * 4, 0);
  cells::rectangle(c, 5, 4, 3, 2, 1, 0, 7, false);   // corners in any order
  EXPECT_EQ(c, (std::vector<int>{0, 7, 7, 7, 0, 0, 7, 0, 7, 0, 0, 7, 7, 7, 0, 0, 0, 0, 0, 0}));
  cells::rectangle(c, 5, 4, 3, 3, 9, 9, 1, true);   // clipped to the grid
  EXPECT_EQ(c[15 + 3], 1);
  EXPECT_EQ(c[15 + 4], 1);
  EXPECT_EQ(c[15 + 2], 0);
}

TEST(ScreenOps, FloodFillStopsAtOtherValues) {
  std::vector<int> c{0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 0};
  cells::floodFill(c, 4, 3, 0, 0, 5);
  EXPECT_EQ(c, (std::vector<int>{5, 5, 1, 0, 5, 1, 0, 0, 1, 0, 0, 0}));
  cells::floodFill(c, 4, 3, 3, 0, 2);   // the right part, connected around the 1s
  EXPECT_EQ(c, (std::vector<int>{5, 5, 1, 2, 5, 1, 2, 2, 1, 2, 2, 2}));
  cells::floodFill(c, 4, 3, 9, 9, 3);   // outside: nothing
  EXPECT_EQ(c[0], 5);
}

TEST(ScreenOps, ShiftWrapsAround) {
  auto c = grid(3, 2);   // 0 1 2 / 3 4 5
  cells::shift(c, 3, 2, 1, 0);
  EXPECT_EQ(c, (std::vector<int>{2, 0, 1, 5, 3, 4}));
  cells::shift(c, 3, 2, -1, 1);
  EXPECT_EQ(c, (std::vector<int>{3, 4, 5, 0, 1, 2}));
}

TEST(ScreenOps, ResizeKeepsTopLeft) {
  auto c = grid(3, 2);
  EXPECT_EQ(cells::resized(c, 3, 2, 2, 3, -1), (std::vector<int>{0, 1, 3, 4, -1, -1}));
  CharScreen s;
  s.cells[1] = makeCell(1, 2);
  resizeScreen(s, 10, 2);
  EXPECT_EQ(s.width, 10);
  EXPECT_EQ(s.height, 2);
  EXPECT_EQ(s.cells.size(), 20u);
  EXPECT_EQ(s.cells[1], makeCell(1, 2));
}

TEST(ScreenOps, CopyAndPasteBlocks) {
  auto c = grid(4, 3);
  const auto block = cells::copyRect(c, 4, 3, 2, 1, 3, 2);   // reaches past the right edge
  EXPECT_EQ(block, (std::vector<int>{6, 7, 0, 10, 11, 0}));
  cells::pasteRect(c, 4, 3, 0, 0, block, 3, 2);
  EXPECT_EQ(c, (std::vector<int>{6, 7, 0, 3, 10, 11, 0, 7, 8, 9, 10, 11}));
}

TEST(ScreenOps, ScreenCodes) {
  EXPECT_EQ(screenCodeForChar('@'), 0);
  EXPECT_EQ(screenCodeForChar('A'), 1);
  EXPECT_EQ(screenCodeForChar('z'), 26);
  EXPECT_EQ(screenCodeForChar(' '), 32);
  EXPECT_EQ(screenCodeForChar('0'), 48);
  EXPECT_EQ(screenCodeForChar('!'), 33);
  EXPECT_EQ(screenCodeForChar('~'), -1);
}

TEST(ScreenOps, CharScreenExports) {
  CharScreenProject p;
  p.background = 6;
  p.multicolor1 = 2;
  CharScreen& s = p.screens[0];
  resizeScreen(s, 3, 2);
  s.cells = {makeCell(1, 1), makeCell(2, 2), makeCell(3, 3), makeCell(32, 14), makeCell(32, 14), makeCell(0xA0, 7)};
  p.charset.chars[1].data = {0x18, 0x3c, 0x66, 0x7e, 0x66, 0x66, 0x66, 0x00};

  EXPECT_EQ(charScreenRaw(p, 0), (Bytes{1, 2, 3, 32, 32, 0xA0, 1, 2, 3, 14, 14, 7}));
  const std::string src = charScreenKickAsm(p, 0, "title", true);
  EXPECT_NE(src.find(".label title_width = 3\n"), std::string::npos);
  EXPECT_NE(src.find(".label title_height = 2\n"), std::string::npos);
  EXPECT_NE(src.find(".label title_background = 6\n"), std::string::npos);
  EXPECT_NE(src.find(".label title_multicolor_mode = 0\n"), std::string::npos);
  EXPECT_NE(src.find("title_screen:\n  .byte $01,$02,$03\n  .byte $20,$20,$a0\n"), std::string::npos) << src;
  EXPECT_NE(src.find("title_colors:\n  .byte $01,$02,$03\n  .byte $0e,$0e,$07\n"), std::string::npos) << src;
  EXPECT_NE(src.find("title_charset:\n  .byte $00,$00,$00,$00,$00,$00,$00,$00\n  .byte $18,$3c,$66,$7e,$66,$66,$66,$00\n"),
            std::string::npos);
  EXPECT_EQ(charScreenKickAsm(p, 0, "t", false).find("t_charset"), std::string::npos);
  EXPECT_TRUE(charScreenKickAsm(p, 5, "t", false).empty());

  // charOffset is added to the exported characters
  p.charOffset = 64;
  EXPECT_EQ(charScreenRaw(p, 0)[0], 65);
}

namespace {
MapProject sampleMap() {
  MapProject p;
  p.background = 0;
  p.tiles.push_back(MapTile{"sky", 2, 2, {{32, 14}, {32, 14}, {32, 14}, {32, 14}}});
  p.tiles.push_back(MapTile{"brick", 2, 2, {{64, 2}, {65, 2}, {66, 10}, {67, 10}}});
  TileMap m;
  m.name = "level";
  m.width = 3;
  m.height = 2;
  m.tiles = {0, 1, 0, 1, 1, 0};
  p.maps.push_back(m);
  return p;
}
}  // namespace

TEST(ScreenOps, MapCells) {
  const MapProject p = sampleMap();
  int w = 0, h = 0;
  const auto c = mapCells(p, 0, w, h);
  ASSERT_EQ(w, 6);
  ASSERT_EQ(h, 4);
  EXPECT_EQ(c[0], makeCell(32, 14));
  EXPECT_EQ(c[2], makeCell(64, 2));       // tile 1 at map (1,0)
  EXPECT_EQ(c[3], makeCell(65, 2));
  EXPECT_EQ(c[6 + 2], makeCell(66, 10));
  EXPECT_EQ(c[2 * 6 + 0], makeCell(64, 2));   // map (0,1)
  EXPECT_TRUE(mapCells(p, 3, w, h).empty());
}

TEST(ScreenOps, MapKickAsmExport) {
  const MapProject p = sampleMap();
  const std::string src = mapKickAsm(p, 0, "level");
  EXPECT_NE(src.find(".label level_width = 3\n"), std::string::npos);
  EXPECT_NE(src.find(".label level_height = 2\n"), std::string::npos);
  EXPECT_NE(src.find(".label level_tile_width = 2\n"), std::string::npos);
  EXPECT_NE(src.find(".label level_tile_count = 2\n"), std::string::npos);
  EXPECT_NE(src.find("level_map:\n  .byte $00,$01,$00\n  .byte $01,$01,$00\n"), std::string::npos) << src;
  // one byte per tile for each character position in a tile
  EXPECT_NE(src.find("level_tile_chars_0:\n  .byte $20,$40\n"), std::string::npos) << src;
  EXPECT_NE(src.find("level_tile_colors_0:\n  .byte $0e,$02\n"), std::string::npos);
  EXPECT_NE(src.find("level_tile_chars_3:\n  .byte $20,$43\n"), std::string::npos);
  EXPECT_NE(src.find("level_tile_colors_3:\n  .byte $0e,$0a\n"), std::string::npos);
}
