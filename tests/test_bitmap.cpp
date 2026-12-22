// Bitmap screens: the .graphicscreen format, conversion to VIC-II data, color clashes,
// Koala / Art Studio files, RGB import and charset conversion.

#include "c64core/Bitmap.hpp"

#include <gtest/gtest.h>

#include <filesystem>
#include <set>

namespace fs = std::filesystem;
using namespace c64;

namespace {

// fills a cell (cx, cy) with color c in logical pixels
void fillCell(GraphicScreenProject& p, int cx, int cy, int c) {
  const int w = p.multicolor() ? 4 : 8;
  for (int y = 0; y < 8; ++y)
    for (int x = 0; x < w; ++x) p.setLogicalPixel(cx * w + x, cy * 8 + y, c);
}

}  // namespace

TEST(Bitmap, NewProjectHasTheCurrentLayout) {
  const auto p = GraphicScreenProject::createDefault(GraphicMode::HiresBitmap);
  const Bytes b = p.serialize();
  // info 20 + image 64788 + multicolor 8 + palette 83 + mapping 84, each with a 6 byte header
  EXPECT_EQ(b.size(), 26u + 64794u + 14u + 89u + 90u);
  const auto again = GraphicScreenProject::parse(b);
  ASSERT_TRUE(again);
  EXPECT_EQ(*again, p);
  EXPECT_EQ(again->imagePalette[2], 0x8B4131u);
}

TEST(Bitmap, HiresCellsBitsAndScreenNibbles) {
  auto p = GraphicScreenProject::createDefault(GraphicMode::HiresBitmap);
  // cell 0: white on black diagonal; cell 1: plain red (one color: all bits clear)
  fillCell(p, 0, 0, 0);
  for (int i = 0; i < 8; ++i) p.setPixel(i, i, 1);
  fillCell(p, 1, 0, 2);
  const auto c = convertToBitmap(p);
  ASSERT_TRUE(c.ok());
  // white (0,0) appears first: it takes the set bits (high nibble), black the clear ones
  EXPECT_EQ(c.data.screen[0], 0x10);
  EXPECT_EQ(c.data.bitmap[0], 0x80);
  EXPECT_EQ(c.data.bitmap[7], 0x01);
  EXPECT_EQ(c.data.screen[1] & 0x0f, 2);
  for (int i = 8; i < 16; ++i) EXPECT_EQ(c.data.bitmap[static_cast<std::size_t>(i)], 0);
  EXPECT_EQ(renderBitmap(c.data), p.pixels);
}

TEST(Bitmap, MulticolorBitsScreenColorAndBackground) {
  auto p = GraphicScreenProject::createDefault(GraphicMode::MulticolorBitmap);
  p.background = 6;
  fillCell(p, 0, 0, 6);
  // row 0 of cell 0: background, 2, 5, 7
  p.setLogicalPixel(1, 0, 2);
  p.setLogicalPixel(2, 0, 5);
  p.setLogicalPixel(3, 0, 7);
  for (int cy = 0; cy < 25; ++cy)
    for (int cx = 0; cx < 40; ++cx)
      if (cx || cy) fillCell(p, cx, cy, 6);
  const auto c = convertToBitmap(p);
  ASSERT_TRUE(c.ok());
  EXPECT_EQ(c.data.bitmap[0], 0b00011011);
  EXPECT_EQ(c.data.screen[0], 0x25);   // 01 = 2, 10 = 5
  EXPECT_EQ(c.data.color[0], 7);       // 11 = 7
  EXPECT_EQ(c.data.background, 6);
  EXPECT_EQ(renderBitmap(c.data), p.pixels);
}

TEST(Bitmap, ClashesAreReportedPerCell) {
  auto p = GraphicScreenProject::createDefault(GraphicMode::HiresBitmap);
  p.setPixel(8, 0, 1);
  p.setPixel(9, 0, 2);   // cell (1,0): black, white, red
  p.setPixel(100, 50, 20);   // cell (12,6): not a C64 color
  auto problems = findClashes(p);
  ASSERT_EQ(problems.size(), 2u);
  EXPECT_EQ(problems[0].x, 1);
  EXPECT_EQ(problems[0].y, 0);
  EXPECT_NE(problems[0].message.find("3 colors"), std::string::npos);
  EXPECT_EQ(problems[1].x, 12);
  EXPECT_EQ(problems[1].y, 6);
  // the same picture is fine in multicolor (black is the background there)
  p.mode = GraphicMode::MulticolorBitmap;
  p.setPixel(9, 0, 0);
  p.setPixel(10, 0, 2);
  p.setPixel(11, 0, 2);
  p.setPixel(8, 0, 1);
  p.setPixel(9, 0, 1);
  p.setPixel(100, 50, 0);
  p.setPixel(101, 50, 0);
  EXPECT_TRUE(findClashes(p).empty());
  // four colors plus background clash in multicolor
  for (int i = 0; i < 4; ++i) p.setLogicalPixel(i, 8, i + 2);
  problems = findClashes(p);
  ASSERT_EQ(problems.size(), 1u);
  EXPECT_EQ(problems[0].y, 1);
}

TEST(Bitmap, FixClashesKeepsTheMostUsedColors) {
  auto p = GraphicScreenProject::createDefault(GraphicMode::HiresBitmap);
  fillCell(p, 0, 0, 1);              // white
  for (int x = 0; x < 8; ++x) p.setPixel(x, 0, 0);   // a black line
  p.setPixel(3, 3, 15);              // one light gray pixel: the third color
  p.setPixel(5, 5, 99);              // not a C64 color
  EXPECT_EQ(findClashes(p).size(), 1u);
  EXPECT_EQ(fixClashes(p, false), 1);
  EXPECT_TRUE(findClashes(p).empty());
  EXPECT_EQ(p.pixel(3, 3), 1);   // light gray -> white (nearer than black)
  EXPECT_LT(p.pixel(5, 5), 16);
  EXPECT_EQ(p.pixel(0, 0), 0);
}

TEST(Bitmap, ColorMappingIsHonoured) {
  auto p = GraphicScreenProject::createDefault(GraphicMode::MulticolorBitmap);
  fillCell(p, 0, 0, 3);
  p.colorMapping[3] = {colormap::Bits11};   // cyan must come from color RAM
  const auto c = convertToBitmap(p);
  ASSERT_TRUE(c.ok());
  EXPECT_EQ(c.data.color[0], 3);
  EXPECT_EQ(c.data.bitmap[0], 0xff);
  p.colorMapping[3] = {colormap::Bits00};   // impossible: cyan is not the background
  EXPECT_FALSE(convertToBitmap(p).ok());
}

TEST(Bitmap, KoalaAndArtStudioFiles) {
  auto p = GraphicScreenProject::createDefault(GraphicMode::MulticolorBitmap);
  p.background = 11;
  for (int cy = 0; cy < 25; ++cy)
    for (int cx = 0; cx < 40; ++cx) fillCell(p, cx, cy, (cx + cy) % 16);
  const auto mc = convertToBitmap(p);
  ASSERT_TRUE(mc.ok());
  const Bytes koala = koalaFile(mc.data);
  ASSERT_EQ(koala.size(), 10003u);
  EXPECT_EQ(koala[0], 0x00);
  EXPECT_EQ(koala[1], 0x60);
  EXPECT_EQ(koala[10002], 11);
  auto k = parseKoala(koala);
  ASSERT_TRUE(k);
  EXPECT_EQ(*k, mc.data);
  EXPECT_FALSE(parseKoala(Bytes(100)));

  p.mode = GraphicMode::HiresBitmap;
  const auto hi = convertToBitmap(p);
  ASSERT_TRUE(hi.ok());
  const Bytes art = artStudioFile(hi.data, 6);
  ASSERT_EQ(art.size(), 9009u);
  EXPECT_EQ(art[1], 0x20);
  EXPECT_EQ(art[9002], 6);
  auto a = parseArtStudio(art);
  ASSERT_TRUE(a);
  EXPECT_EQ(a->bitmap, hi.data.bitmap);
  EXPECT_EQ(a->screen, hi.data.screen);
  GraphicScreenProject back = GraphicScreenProject::createDefault();
  applyBitmap(back, *a);
  EXPECT_EQ(back.mode, GraphicMode::HiresBitmap);
  EXPECT_EQ(back.pixels, p.pixels);
}

TEST(Bitmap, KickAssemblerSource) {
  auto p = GraphicScreenProject::createDefault(GraphicMode::MulticolorBitmap);
  p.background = 6;
  const std::string s = bitmapKickAsm(convertToBitmap(p).data, "pic");
  EXPECT_NE(s.find(".label pic_background = $06"), std::string::npos);
  EXPECT_NE(s.find(".label pic_multicolor = 1"), std::string::npos);
  EXPECT_NE(s.find(".label pic_cells_wide = 40"), std::string::npos);
  // color 0 is not the background (6): it uses bits 01 everywhere
  EXPECT_NE(s.find("pic_bitmap:\n  .byte $55,"), std::string::npos);
  EXPECT_NE(s.find("pic_screen:"), std::string::npos);
  EXPECT_NE(s.find("pic_colorram:"), std::string::npos);
  // 8000 + 1000 + 1000 bytes, 16 per line
  int lines = 0;
  for (std::size_t at = 0; (at = s.find(".byte", at)) != std::string::npos; ++at) ++lines;
  EXPECT_EQ(lines, 500 + 63 + 63);
}

TEST(Bitmap, RgbImportPicksColorsPerCell) {
  const Palette pal = Palette::c64();
  // left half pure C64 red, right half a gradient from black to white
  std::vector<std::uint32_t> rgb(320 * 200);
  for (int y = 0; y < 200; ++y)
    for (int x = 0; x < 320; ++x) {
      const std::uint32_t g = static_cast<std::uint32_t>(x - 160) * 255 / 159;
      rgb[static_cast<std::size_t>(y * 320 + x)] = x < 160 ? (pal.colors[2] & 0xFFFFFFu) : (g << 16) | (g << 8) | g;
    }
  for (bool mc : {false, true})
    for (bool dither : {false, true}) {
      SCOPED_TRACE(std::to_string(mc) + std::to_string(dither));
      std::uint8_t bg = 255;
      const Bytes px = quantizeImage(rgb, 320, 200, {mc, dither, -1}, pal, &bg);
      auto p = GraphicScreenProject::createDefault(mc ? GraphicMode::MulticolorBitmap : GraphicMode::HiresBitmap);
      p.pixels = px;
      p.background = bg;
      EXPECT_TRUE(findClashes(p).empty());
      EXPECT_EQ(p.pixel(10, 10), 2);   // red stays red
      EXPECT_EQ(p.pixel(319, 100), 1);   // white end
      EXPECT_EQ(p.pixel(161, 100), 0);   // black end
      if (mc) EXPECT_EQ(p.pixel(20, 20), p.pixel(21, 20));
    }
  // ordered dithering mixes two colors in the middle of the gradient
  const Bytes plain = quantizeImage(rgb, 320, 200, {false, false, -1}, pal);
  const Bytes dithered = quantizeImage(rgb, 320, 200, {false, true, -1}, pal);
  std::set<int> plainRow, ditherRows;
  for (int x = 232; x < 240; ++x) {
    plainRow.insert(plain[static_cast<std::size_t>(100 * 320 + x)]);
    for (int y = 100; y < 104; ++y) ditherRows.insert(dithered[static_cast<std::size_t>(y * 320 + x)]);
  }
  EXPECT_GT(ditherRows.size(), plainRow.size());
  EXPECT_EQ(nearestColor(0xff0000, pal), 2);
}

TEST(Bitmap, CharsetConversionSharesIdenticalCells) {
  auto p = GraphicScreenProject::createDefault(GraphicMode::HiresBitmap);
  p.background = 0;
  // a white checker in every cell of the top row, a yellow one in the second; the rest empty
  for (int cx = 0; cx < 40; ++cx) {
    for (int i = 0; i < 8; ++i) {
      p.setPixel(cx * 8 + i, i, 1);
      p.setPixel(cx * 8 + i, 8 + i, 7);
    }
  }
  auto c = convertToCharset(p, false);
  ASSERT_TRUE(c.ok()) << c.problems[0].message;
  EXPECT_EQ(c.uniqueChars, 2);   // the diagonal and the empty cell
  const auto& s = c.screen.screens[0];
  EXPECT_EQ(s.width, 40);
  EXPECT_EQ(s.charAt(0, 0), s.charAt(5, 1));   // same shape, other color
  EXPECT_EQ(s.colorAt(0, 0), 1);
  EXPECT_EQ(s.colorAt(0, 1), 7);
  EXPECT_EQ(c.charset.chars[s.charAt(0, 0)].data[0], 0x80);
  // two colors besides the background in one cell cannot be a hires char
  p.setPixel(3, 0, 2);
  c = convertToCharset(p, false);
  ASSERT_EQ(c.problems.size(), 1u);
  EXPECT_EQ(c.problems[0].x, 0);

  // multicolor: mc1/mc2 everywhere, the cell color must be 0-7
  auto m = GraphicScreenProject::createDefault(GraphicMode::MulticolorBitmap);
  m.background = 0;
  m.multicolor1 = 11;
  m.multicolor2 = 12;
  fillCell(m, 0, 0, 11);
  m.setLogicalPixel(0, 0, 5);
  m.setLogicalPixel(1, 0, 12);
  auto mcConv = convertToCharset(m, true);
  ASSERT_TRUE(mcConv.ok());
  EXPECT_EQ(mcConv.charset.chars[mcConv.screen.screens[0].charAt(0, 0)].data[0], 0b11100101);
  EXPECT_EQ(mcConv.screen.screens[0].colorAt(0, 0), 5 | 8);
  m.setLogicalPixel(2, 0, 9);   // brown is 8-15: not a multicolor cell color; and a second extra
  EXPECT_FALSE(convertToCharset(m, true).ok());
}

TEST(Bitmap, ParseRejectsOtherFiles) {
  std::string error;
  EXPECT_FALSE(GraphicScreenProject::parse(Bytes(50, 7), &error));
  EXPECT_FALSE(error.empty());
}
