#pragma once
// Pixel-level editing of C64 sprite and character bitmaps.
//
// A bitmap is stored the way the VIC-II reads it: rows of bytes, bit 7 is the leftmost
// pixel. In multicolor mode two bits make one double-wide pixel (bits 7-6 leftmost), so the
// logical grid is half as wide and pixel values are 0-3. All coordinates here are logical.
// Shifts wrap around, rotation turns the top-left square of
// side min(width, height) and clears the rest, invert flips every bit.

#include "c64core/BinaryIO.hpp"
#include "c64core/Graphics.hpp"

#include <string>

namespace c64 {

// How pixels are packed. Bits: 1 or 2 bits per pixel (hires/multicolor), bit 7 leftmost.
// NibbleLowFirst: 4 bits per pixel, the even pixel in the low nibble (MEGA65 NCM characters).
// NibbleHighFirst: 4 bits per pixel, the even pixel in the high nibble (MEGA65 16-color
// sprites, Commander X16 4bpp). Byte: one byte per pixel (MEGA65 FCM, X16 8bpp).
enum class PixelFormat { Bits, NibbleLowFirst, NibbleHighFirst, Byte };

struct BitmapLayout {
  int widthBits = 24;    // pixels in hires (for nibble and byte formats: pixels)
  int height = 21;
  bool multicolor = false;   // Bits only
  PixelFormat format = PixelFormat::Bits;

  bool packed() const { return format != PixelFormat::Bits; }
  int bytesPerRow() const {
    switch (format) {
      case PixelFormat::Bits:
        return (widthBits + 7) / 8;
      case PixelFormat::Byte:
        return widthBits;
      default:
        return (widthBits + 1) / 2;
    }
  }
  int width() const { return format == PixelFormat::Bits && multicolor ? widthBits / 2 : widthBits; }   // logical width
  int pixelWidth() const { return format == PixelFormat::Bits && multicolor ? 2 : 1; }   // image pixels per logical pixel
  int maxValue() const {
    switch (format) {
      case PixelFormat::Bits:
        return multicolor ? 3 : 1;
      case PixelFormat::Byte:
        return 255;
      default:
        return 15;
    }
  }
  std::size_t byteCount() const { return static_cast<std::size_t>(bytesPerRow() * height); }

  static BitmapLayout sprite(bool multicolor) { return {24, 21, multicolor}; }
  static BitmapLayout character(bool multicolor) { return {8, 8, multicolor}; }
  static BitmapLayout packedBitmap(int width, int height, PixelFormat f) { return {width, height, false, f}; }
};

// ---- sprite formats (a mode per sprite, and one per set)
//   project mode 0: C64 24x21 hires/multicolor (sprite modes 0/1)
//   1: MEGA65 64x21 hires/multicolor (2/4); 2: MEGA65 16x21 16 colors (3)
//   3-18: Commander X16 16 colors, 19-34: 256 colors, sizes 8/16/32/64 wide x 8/16/32/64 high
//   (sprite modes 5-20 and 21-36)
namespace sprites {
constexpr int kProjectModes = 35;
BitmapLayout layout(const Sprite& s);
int projectModeOf(int spriteMode);
int spriteModeFor(int projectMode, bool multicolor);
bool supportsMulticolor(int projectMode);
bool directColor(int projectMode);          // pixel values are palette indexes
int colors(int projectMode);                // palette entries the editor offers
Palette defaultPalette(int projectMode);
std::string projectModeName(int projectMode);
int stride(int projectMode);                // bytes per sprite in raw data (C64 64, MEGA65 192)
int usedBytes(int projectMode);             // bytes of pixels (C64 63)
// Switches a whole set to another project mode, converting every sprite's pixels.
void setProjectMode(SpriteProject& p, int projectMode);
}  // namespace sprites

namespace pixels {

int get(const Bytes& data, const BitmapLayout& l, int x, int y);   // 0 outside the grid
void set(Bytes& data, const BitmapLayout& l, int x, int y, int value);
// 4-way flood fill from (x, y) with value; returns false if nothing changed
bool fill(Bytes& data, const BitmapLayout& l, int x, int y, int value);

void shiftLeft(Bytes& data, const BitmapLayout& l);
void shiftRight(Bytes& data, const BitmapLayout& l);
void shiftUp(Bytes& data, const BitmapLayout& l);
void shiftDown(Bytes& data, const BitmapLayout& l);
void mirrorX(Bytes& data, const BitmapLayout& l);   // left <-> right
void mirrorY(Bytes& data, const BitmapLayout& l);   // top <-> bottom
void rotateLeft(Bytes& data, const BitmapLayout& l);    // counter-clockwise
void rotateRight(Bytes& data, const BitmapLayout& l);   // clockwise
void invert(Bytes& data, const BitmapLayout& l);
void clear(Bytes& data, const BitmapLayout& l);

}  // namespace pixels

// ---- exports and imports

// Kick Assembler source: `.byte` lines, 8 per line, under a label per item
// ("<prefix>_<index>:"; index in decimal). Sprites are 64 bytes each (pad byte included).
std::string kickAsmBytes(const Bytes& data, int bytesPerItem, int firstIndex, const std::string& labelPrefix,
                         const std::string& comment);
std::string spritesKickAsm(const SpriteProject& p, int start, int count, const std::string& labelPrefix = "sprite");
std::string charsetKickAsm(const CharsetProject& p, int start, int count, const std::string& labelPrefix = "char");

// Raw imports: stride bytes per sprite (C64: 64, 63 used) / charBytesForMode bytes per char, written from index `at`
// onward (the project grows for sprites; charsets stop at their last char). A trailing
// partial item is padded with zeros. Returns the number of items imported.
int importRawSprites(SpriteProject& p, const Bytes& raw, int at);
int importRawCharset(CharsetProject& p, const Bytes& raw, int at);

}  // namespace c64
