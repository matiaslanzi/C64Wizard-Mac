// Tests for the charset, sprite, character screen and map file formats.

#include "c64core/Graphics.hpp"

#include <gtest/gtest.h>

#include <filesystem>

namespace fs = std::filesystem;
using namespace c64;

TEST(Charset, DefaultRoundTrip) {
  CharsetProject p = CharsetProject::createDefault();
  p.name = "font";
  p.chars[65].data = {0x18, 0x3C, 0x66, 0x7E, 0x66, 0x66, 0x66, 0x00};
  p.chars[65].name = "letter A";
  p.categories.push_back("Letters");
  p.chars[65].category = 1;
  p.colors.paletteIndexMapping = {{0, 1, 2}, {3}};

  auto back = CharsetProject::parse(p.serialize());
  ASSERT_TRUE(back);
  EXPECT_EQ(*back, p);
  EXPECT_EQ(back->serialize(), p.serialize());

  const Bytes bitmap = p.bitmapData(65, 1);
  EXPECT_EQ(bitmap, p.chars[65].data);
  EXPECT_EQ(p.bitmapData().size(), 256u * 8);
  EXPECT_TRUE(p.bitmapData(250, 10).empty());   // out of range
}

TEST(Sprites, DefaultRoundTrip) {
  SpriteProject p = SpriteProject::createDefault();
  p.sprites[3].mode = 1;
  p.sprites[3].tileMode = 1;
  p.sprites[3].data[0] = 0xFF;
  SpriteLayer layer;
  layer.name = "scene";
  layer.sprites.push_back({3, 7, 100, 50, true, false});
  p.layers.push_back(layer);

  auto back = SpriteProject::parse(p.serialize());
  ASSERT_TRUE(back);
  EXPECT_EQ(*back, p);

  const Bytes data = p.spriteData(3, 2);
  ASSERT_EQ(data.size(), 128u);
  EXPECT_EQ(data[0], 0xFF);
}

TEST(CharScreen, RoundTripAndExport) {
  CharScreenProject p;
  p.charOffset = 64;
  p.background = 6;
  p.screens[0].name = "title";
  p.screens[0].cells[0] = (5u << 16) | 1u;   // char 1, color 5
  CharScreen second;
  second.name = "level";
  second.width = 80;
  second.height = 2;
  second.cells.assign(160, 0x020041u);
  p.screens.push_back(second);

  auto back = CharScreenProject::parse(p.serialize());
  ASSERT_TRUE(back);
  EXPECT_EQ(*back, p);
  EXPECT_EQ(back->serialize(), p.serialize());

  const Bytes screen = p.screenData(0);
  ASSERT_EQ(screen.size(), 1000u);
  EXPECT_EQ(screen[0], 65);      // 1 + charOffset
  EXPECT_EQ(p.colorData(0)[0], 5);
  EXPECT_EQ(p.screens[1].charAt(3, 1), 0x41);
}

TEST(MapProject, RoundTripAndExport) {
  MapProject p;
  p.multicolor1 = 3;
  MapTile tile{"wall", 2, 2, {{1, 2}, {3, 4}, {5, 6}, {7, 8}}};
  p.tiles.push_back(tile);
  p.tiles.push_back(MapTile{"floor", 1, 1, {{9, 10}}});
  TileMap m;
  m.name = "level1";
  m.width = 3;
  m.height = 2;
  m.tiles = {0, 1, 0, 1, 0, 1};
  m.extraDataText = "enemies=3";
  m.altMode = 1;
  p.maps.push_back(m);

  auto back = MapProject::parse(p.serialize());
  ASSERT_TRUE(back);
  EXPECT_EQ(*back, p);
  EXPECT_EQ(back->serialize(), p.serialize());

  EXPECT_EQ(p.mapData(0), (Bytes{0, 1, 0, 1, 0, 1}));
  EXPECT_EQ(p.mapData(0, false), (Bytes{0, 1, 1, 0, 0, 1}));
  // 2x2 cell grid, 2 tiles, char+color each
  const Bytes tiles = p.tileData();
  ASSERT_EQ(tiles.size(), 2u * 2 * 2 * 2);
  EXPECT_EQ(tiles[0], 1);    // wall (0,0) char
  EXPECT_EQ(tiles[2], 9);    // floor (0,0) char
  EXPECT_EQ(tiles[6], 0);    // floor has no (1,0)
}
