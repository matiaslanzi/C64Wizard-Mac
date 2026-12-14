// Tests for pixel editing of sprites and characters.

#include "c64core/PixelOps.hpp"

#include <gtest/gtest.h>

using namespace c64;

namespace {
const BitmapLayout kHiChar = BitmapLayout::character(false);
const BitmapLayout kMcChar = BitmapLayout::character(true);
const BitmapLayout kHiSprite = BitmapLayout::sprite(false);
const BitmapLayout kMcSprite = BitmapLayout::sprite(true);
}  // namespace

TEST(PixelOps, LayoutSizes) {
  EXPECT_EQ(kHiSprite.width(), 24);
  EXPECT_EQ(kMcSprite.width(), 12);
  EXPECT_EQ(kHiSprite.byteCount(), 63u);
  EXPECT_EQ(kMcChar.width(), 4);
  EXPECT_EQ(kHiChar.byteCount(), 8u);
  EXPECT_EQ(kMcChar.maxValue(), 3);
}

TEST(PixelOps, HiresGetSetUsesBit7ForTheLeftmostPixel) {
  Bytes d(8, 0);
  pixels::set(d, kHiChar, 0, 0, 1);
  pixels::set(d, kHiChar, 7, 1, 1);
  EXPECT_EQ(d[0], 0x80);
  EXPECT_EQ(d[1], 0x01);
  EXPECT_EQ(pixels::get(d, kHiChar, 0, 0), 1);
  EXPECT_EQ(pixels::get(d, kHiChar, 1, 0), 0);
  pixels::set(d, kHiChar, 0, 0, 0);
  EXPECT_EQ(d[0], 0x00);
  pixels::set(d, kHiChar, 8, 0, 1);   // outside: ignored
  EXPECT_EQ(pixels::get(d, kHiChar, -1, 0), 0);
}

TEST(PixelOps, MulticolorPixelsAreBitPairs) {
  Bytes d(8, 0);
  pixels::set(d, kMcChar, 0, 0, 1);   // 01......
  pixels::set(d, kMcChar, 1, 0, 2);   // ..10....
  pixels::set(d, kMcChar, 3, 0, 3);   // ......11
  EXPECT_EQ(d[0], 0b01100011);
  EXPECT_EQ(pixels::get(d, kMcChar, 2, 0), 0);
  EXPECT_EQ(pixels::get(d, kMcChar, 1, 0), 2);
  // sprite: pixel 4 is the first pair of the second byte
  Bytes s(63, 0);
  pixels::set(s, kMcSprite, 4, 2, 3);
  EXPECT_EQ(s[2 * 3 + 1], 0xC0);
  // the same byte read as hires gives two set pixels
  EXPECT_EQ(pixels::get(s, kHiSprite, 8, 2), 1);
  EXPECT_EQ(pixels::get(s, kHiSprite, 9, 2), 1);
}

TEST(PixelOps, FloodFillStopsAtOtherValues) {
  Bytes d{0b00011000, 0b00100100, 0b01000010, 0b10000001, 0b01000010, 0b00100100, 0b00011000, 0};
  Bytes inside = d;
  EXPECT_TRUE(pixels::fill(inside, kHiChar, 3, 3, 1));   // a diamond outline: fills its inside
  EXPECT_EQ(inside[3], 0xFF);
  EXPECT_EQ(inside[7], 0x00);                            // the outside is untouched
  EXPECT_FALSE(pixels::fill(inside, kHiChar, 3, 3, 1));  // no change the second time
  Bytes mc(8, 0);
  EXPECT_TRUE(pixels::fill(mc, kMcChar, 0, 0, 2));
  EXPECT_EQ(mc, Bytes(8, 0xAA));
}

TEST(PixelOps, ShiftsWrapAround) {
  Bytes d(8, 0);
  d[0] = 0x81;
  pixels::shiftLeft(d, kHiChar);
  EXPECT_EQ(d[0], 0x03);
  pixels::shiftRight(d, kHiChar);
  pixels::shiftRight(d, kHiChar);
  EXPECT_EQ(d[0], 0xC0);
  pixels::shiftUp(d, kHiChar);
  EXPECT_EQ(d[7], 0xC0);
  EXPECT_EQ(d[0], 0x00);
  pixels::shiftDown(d, kHiChar);
  EXPECT_EQ(d[0], 0xC0);
  // multicolor shifts move whole pairs
  Bytes m(8, 0);
  m[0] = 0b11000001;
  pixels::shiftLeft(m, kMcChar);
  EXPECT_EQ(m[0], 0b00000111);   // pairs 11 00 00 01 -> 00 00 01 11
  pixels::shiftRight(m, kMcChar);
  EXPECT_EQ(m[0], 0b11000001);
  // sprite rows carry pixels across byte boundaries
  Bytes s(63, 0);
  s[1] = 0x80;   // pixel 8 of row 0
  pixels::shiftLeft(s, kHiSprite);
  EXPECT_EQ(s[0], 0x01);
  EXPECT_EQ(s[1], 0x00);
}

TEST(PixelOps, MirrorsInBothModes) {
  Bytes d(8, 0);
  d[0] = 0xF0;
  d[1] = 0x01;
  pixels::mirrorX(d, kHiChar);
  EXPECT_EQ(d[0], 0x0F);
  EXPECT_EQ(d[1], 0x80);
  pixels::mirrorY(d, kHiChar);
  EXPECT_EQ(d[7], 0x0F);
  EXPECT_EQ(d[6], 0x80);
  Bytes m(8, 0);
  m[0] = 0b01101100;   // pairs 01 10 11 00
  pixels::mirrorX(m, kMcChar);
  EXPECT_EQ(m[0], 0b00111001);   // pairs 00 11 10 01: not a plain bit reversal
  Bytes s(63, 0);
  s[0] = 0x80;
  pixels::mirrorX(s, kHiSprite);
  EXPECT_EQ(s[2], 0x01);
  pixels::mirrorY(s, kHiSprite);
  EXPECT_EQ(s[20 * 3 + 2], 0x01);
}

TEST(PixelOps, RotateTurnsTheTopLeftSquare) {
  Bytes d(8, 0);
  d[0] = 0x80;   // top-left
  pixels::rotateRight(d, kHiChar);
  EXPECT_EQ(d[0], 0x01);   // clockwise: top-left goes to top-right
  pixels::rotateRight(d, kHiChar);
  EXPECT_EQ(d[7], 0x01);
  pixels::rotateLeft(d, kHiChar);
  pixels::rotateLeft(d, kHiChar);
  EXPECT_EQ(d[0], 0x80);
  EXPECT_EQ(d[7], 0x00);
  // four turns are the identity on the square
  Bytes c{1, 2, 3, 4, 5, 6, 7, 8};
  Bytes r = c;
  for (int i = 0; i < 4; ++i) pixels::rotateLeft(r, kHiChar);
  EXPECT_EQ(r, c);
  // sprite: 21x21 square, the three columns on the right are cleared
  Bytes s(63, 0xFF);
  pixels::rotateRight(s, kHiSprite);
  EXPECT_EQ(s[0], 0xFF);
  EXPECT_EQ(s[1], 0xFF);
  EXPECT_EQ(s[2], 0xF8);   // pixels 16-20 set, 21-23 cleared
  // multicolor sprite: 12x12 square of pairs
  Bytes m(63, 0);
  pixels::set(m, kMcSprite, 0, 0, 2);
  pixels::rotateRight(m, kMcSprite);
  EXPECT_EQ(pixels::get(m, kMcSprite, 11, 0), 2);
  EXPECT_EQ(pixels::get(m, kMcSprite, 0, 0), 0);
}

TEST(PixelOps, InvertAndClear) {
  Bytes d{0x0F, 0, 0, 0, 0, 0, 0, 0xFF};
  pixels::invert(d, kHiChar);
  EXPECT_EQ(d, (Bytes{0xF0, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x00}));
  pixels::clear(d, kHiChar);
  EXPECT_EQ(d, Bytes(8, 0));
  Bytes s(63, 0);
  s.push_back(0x5A);   // a pad byte beyond the bitmap stays
  pixels::invert(s, kHiSprite);
  EXPECT_EQ(s[62], 0xFF);
  EXPECT_EQ(s[63], 0x5A);
}

TEST(PixelOps, KickAsmSpriteExportHas64BytesPerSprite) {
  SpriteProject p = SpriteProject::createDefault();
  p.sprites[1].data[0] = 0xAB;
  p.sprites[1].data[62] = 0x01;
  const std::string src = spritesKickAsm(p, 1, 2, "ship");
  EXPECT_NE(src.find("ship_1:\n  .byte $ab,$00,$00,$00,$00,$00,$00,$00\n"), std::string::npos) << src;
  EXPECT_NE(src.find("ship_2:\n"), std::string::npos);
  EXPECT_EQ(src.find("ship_3:"), std::string::npos);
  // 2 sprites x 8 lines of 8 bytes
  std::size_t lines = 0;
  for (std::size_t pos = 0; (pos = src.find(".byte", pos)) != std::string::npos; ++pos) ++lines;
  EXPECT_EQ(lines, 16u);
  EXPECT_NE(src.find("  .byte $00,$00,$00,$00,$00,$00,$01,$00\n"), std::string::npos);   // last: ..., byte 62, pad
}

TEST(PixelOps, KickAsmSpriteExportHasColorLabels) {
  SpriteProject p = SpriteProject::createDefault();
  p.background = 6;
  p.multicolor1 = 10;
  p.multicolor2 = 7;
  p.sprites[0].color = 13;
  p.sprites[0].mode = 1;
  const std::string src = spritesKickAsm(p, 0, 1, "spr");
  EXPECT_NE(src.find(".label spr_background = $06\n"), std::string::npos) << src;
  EXPECT_NE(src.find(".label spr_multicolor1 = $0a\n"), std::string::npos);
  EXPECT_NE(src.find(".label spr_multicolor2 = $07\n"), std::string::npos);
  EXPECT_NE(src.find(".label spr_0_color = $0d\n.label spr_0_multicolor = 1\n"), std::string::npos);
  EXPECT_LT(src.find(".label spr_0_color"), src.find("spr_0:\n"));
}

TEST(PixelOps, KickAsmCharsetExport) {
  CharsetProject p = CharsetProject::createDefault();
  p.chars[0].data = Bytes{0x3c, 0x66, 0x6e, 0x6e, 0x60, 0x62, 0x3c, 0x00};
  const std::string src = charsetKickAsm(p, 0, 256, "chr");
  EXPECT_EQ(src.rfind("// 256 characters, 8 bytes each\n", 0), 0u);
  EXPECT_NE(src.find("chr_0:\n  .byte $3c,$66,$6e,$6e,$60,$62,$3c,$00\nchr_1:\n"), std::string::npos);
  EXPECT_NE(src.find("chr_255:\n"), std::string::npos);
  EXPECT_EQ(p.bitmapData(0, 256).size(), 2048u);
}

TEST(PixelOps, RawImports) {
  SpriteProject sp = SpriteProject::createDefault();
  sp.sprites.resize(2);
  Bytes raw(64 * 3 + 10, 0);
  raw[0] = 0x11;
  raw[63] = 0x99;          // pad byte is not pixel data
  raw[64 * 2] = 0x22;
  raw[64 * 3] = 0x33;      // partial fourth sprite
  EXPECT_EQ(importRawSprites(sp, raw, 1), 4);
  ASSERT_EQ(sp.sprites.size(), 5u);
  EXPECT_EQ(sp.sprites[1].data[0], 0x11);
  EXPECT_EQ(sp.sprites[1].data.size(), 63u);
  EXPECT_EQ(sp.sprites[3].data[0], 0x22);
  EXPECT_EQ(sp.sprites[4].data[0], 0x33);
  EXPECT_EQ(sp.spriteData(1, 1)[63], 0x00);

  CharsetProject cp = CharsetProject::createDefault();
  Bytes chars(2048 + 16, 0x55);
  EXPECT_EQ(importRawCharset(cp, chars, 254), 2);   // stops at char 255
  EXPECT_EQ(cp.chars[255].data, Bytes(8, 0x55));
  EXPECT_EQ(cp.chars[253].data, Bytes(8, 0));
  EXPECT_EQ(importRawCharset(cp, chars, 0), 256);
}

// ---- the other machines' pixel formats

TEST(PixelOps, NibblesLowFirstForMega65NcmChars) {
  const BitmapLayout l = BitmapLayout::packedBitmap(16, 8, PixelFormat::NibbleLowFirst);
  EXPECT_EQ(l.bytesPerRow(), 8);
  EXPECT_EQ(l.byteCount(), 64u);
  EXPECT_EQ(l.maxValue(), 15);
  Bytes d(64, 0);
  pixels::set(d, l, 0, 0, 0x3);
  pixels::set(d, l, 1, 0, 0xa);
  EXPECT_EQ(d[0], 0xa3);
  pixels::set(d, l, 15, 7, 0xf);
  EXPECT_EQ(d[63], 0xf0);
  EXPECT_EQ(pixels::get(d, l, 1, 0), 0xa);
}

TEST(PixelOps, NibblesHighFirstForSpritesAndVera) {
  const BitmapLayout l = BitmapLayout::packedBitmap(16, 21, PixelFormat::NibbleHighFirst);
  EXPECT_EQ(l.byteCount(), 168u);
  Bytes d;
  pixels::set(d, l, 0, 0, 0x3);
  pixels::set(d, l, 1, 0, 0xa);
  EXPECT_EQ(d[0], 0x3a);
  pixels::mirrorX(d, l);
  EXPECT_EQ(d[7], 0xa3);
  pixels::invert(d, l);   // 15 - value
  EXPECT_EQ(d[7], 0x5c);
  EXPECT_EQ(d[0], 0xff);
}

TEST(PixelOps, BytesForFullColor) {
  const BitmapLayout l = BitmapLayout::packedBitmap(8, 8, PixelFormat::Byte);
  EXPECT_EQ(l.byteCount(), 64u);
  EXPECT_EQ(l.maxValue(), 255);
  Bytes d(64, 0);
  pixels::set(d, l, 7, 1, 200);
  EXPECT_EQ(d[15], 200);
  EXPECT_TRUE(pixels::fill(d, l, 0, 0, 42));
  EXPECT_EQ(d[0], 42);
  EXPECT_EQ(d[15], 200);
  pixels::shiftLeft(d, l);
  EXPECT_EQ(d[14], 200);
}

TEST(PixelOps, SpriteModesOfTheOtherMachines) {
  Sprite s;
  s.mode = 3;   // MEGA65 16x21, 16 colors
  EXPECT_EQ(sprites::layout(s).format, PixelFormat::NibbleHighFirst);
  EXPECT_EQ(sprites::layout(s).byteCount(), 168u);
  EXPECT_EQ(sprites::stride(2), 192);
  s.mode = 4;   // MEGA65 64x21 multicolor
  EXPECT_EQ(sprites::layout(s).widthBits, 64);
  EXPECT_TRUE(sprites::layout(s).multicolor);
  EXPECT_EQ(sprites::stride(1), 192);
  // X16: 8,16,32,64 wide x 8,16,32,64 high; 4bpp then 8bpp
  EXPECT_EQ(sprites::projectModeName(3), "Commander X16 8x8, 16 colors");
  EXPECT_EQ(sprites::projectModeName(8), "Commander X16 16x16, 16 colors");
  EXPECT_EQ(sprites::projectModeName(34), "Commander X16 64x64, 256 colors");
  EXPECT_EQ(sprites::stride(13), 32 * 32 / 2);
  EXPECT_EQ(sprites::stride(34), 64 * 64);
  EXPECT_EQ(sprites::stride(0), 64);
  EXPECT_EQ(sprites::usedBytes(0), 63);
  for (int pm = 0; pm < sprites::kProjectModes; ++pm) EXPECT_EQ(sprites::projectModeOf(sprites::spriteModeFor(pm, false)), pm);
}

TEST(PixelOps, SwitchingASpriteSetConvertsItsPixels) {
  SpriteProject p = SpriteProject::createDefault();
  p.sprites.resize(2);
  p.sprites[0].color = 7;
  pixels::set(p.sprites[0].data, BitmapLayout::sprite(false), 0, 0, 1);
  sprites::setProjectMode(p, 34);   // X16 64x64 256 colors
  EXPECT_EQ(p.projectMode, 34);
  EXPECT_EQ(p.sprites[0].width, 64);
  EXPECT_EQ(p.sprites[0].data.size(), 4096u);
  EXPECT_EQ(p.sprites[0].data[0], 7);   // the sprite color became the pixel's palette index
  EXPECT_EQ(p.spriteData(0, 2).size(), 2u * 4096u);
  sprites::setProjectMode(p, 0);
  EXPECT_EQ(p.sprites[0].data.size(), 63u);
  EXPECT_EQ(p.sprites[0].data[0], 0x80);
}

TEST(PixelOps, CharModesAndPalettes) {
  EXPECT_EQ(charBytesForMode(TextCharMode::Mega65NCM), 64);
  EXPECT_EQ(charBytesForMode(TextCharMode::VIC20_8x16), 16);
  EXPECT_EQ(colorsForMode(TextCharMode::Mega65FCM), 256);
  EXPECT_EQ(colorsForMode(TextCharMode::VIC20), 16);
  EXPECT_EQ(Palette::vic20().colors.size(), 16u);
  EXPECT_EQ(Palette::mega65().colors.size(), 256u);
  EXPECT_EQ(Palette::commanderX16().colors.size(), 256u);
  EXPECT_EQ(defaultPaletteForMode(TextCharMode::X16Hires).name, "Default Commander X16");
  EXPECT_EQ(charModeForTextMode(TextMode::VIC20_8x16), TextCharMode::VIC20_8x16);
  EXPECT_EQ(charModeForTextMode(TextMode::X16_20x15), TextCharMode::X16Hires);
  EXPECT_EQ(textModeColumns(TextMode::VIC20_8x8), 22);
  EXPECT_EQ(textModeRows(TextMode::VIC20_8x8), 23);
  EXPECT_EQ(textModeColumns(TextMode::X16_80x60), 80);
  EXPECT_EQ(textModeRows(TextMode::X16_80x60), 60);
  CharsetProject cs = CharsetProject::createDefault();
  cs.mode = TextCharMode::Mega65FCM;
  for (auto& c : cs.chars) c.data.assign(64, 1);
  EXPECT_NE(charsetKickAsm(cs, 0, 1, "c").find("64 bytes each"), std::string::npos);
  EXPECT_EQ(cs.bitmapData(0, 2).size(), 128u);
}
