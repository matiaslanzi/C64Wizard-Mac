#pragma once
// C64 bitmap screens: the *.graphicscreen format,
// conversion to VIC-II bitmap data with color-clash checks, Koala / Art Studio files,
// RGB image import with per-cell color choice, and conversion to a charset + screen.
//
// The picture is an 8-bit image of C64 color indices (0-15). In
// multicolor mode a pixel is two image pixels wide: both hold the same color and the
// conversion reads the left one. Files keep the chunks they had, so an unchanged file is
// written back byte for byte.

#include "c64core/BinaryIO.hpp"
#include "c64core/Graphics.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace c64 {

// The numeric values are the ones the file format stores.
enum class GraphicMode : std::uint32_t {
  HiresBitmap = 0,
  MulticolorBitmap,
  Mega65Bitmap,
  HiresCharset,
  MulticolorCharset,
  Mega65FcmCharset,
  Mega65Fcm16BitCharset,
  Vic20Charset,
  Vic20Charset8x16,
};
const char* toString(GraphicMode m);
bool isMulticolor(GraphicMode m);   // multicolor bitmap or charset: double-wide pixels

// Color mapping targets (as stored in the file): which bits a color must use in a cell.
namespace colormap {
constexpr std::uint8_t Bits00 = 0, Bits01 = 1, Bits10 = 2, Bits11 = 3, Any = 4, Set = 5, Clear = 6;
}

struct GraphicScreenProject {
  static constexpr std::int32_t kFormat8bppIndexed = 198659;   // GR.Drawing.PixelFormat value

  GraphicMode mode = GraphicMode::MulticolorBitmap;
  std::int32_t offsetX = 0;
  std::int32_t offsetY = 0;
  std::int32_t width = 320;    // the area converted to bitmap data, in image pixels
  std::int32_t height = 200;

  std::int32_t imageWidth = 320;
  std::int32_t imageHeight = 200;
  std::int32_t pixelFormat = kFormat8bppIndexed;
  std::vector<std::uint32_t> imagePalette;   // 0xRRGGBB, as stored (usually 256 entries)
  Bytes pixels;                              // imageWidth * imageHeight color indices

  bool multicolorFlag = false;   // legacy flag in MULTICOLOR_DATA; the mode decides
  std::uint8_t background = 0;
  std::uint8_t multicolor1 = 0;
  std::uint8_t multicolor2 = 0;
  std::int32_t activePalette = 0;
  bool hasActivePalette = true;   // older files store 4 bytes of MULTICOLOR_DATA
  std::vector<Palette> palettes;  // PALETTE chunks (older files have none)
  bool hasColorMapping = true;
  std::vector<std::vector<std::uint8_t>> colorMapping;   // per color: allowed colormap entries
  bool operator==(const GraphicScreenProject&) const = default;

  static GraphicScreenProject createDefault(GraphicMode mode = GraphicMode::MulticolorBitmap);
  static std::optional<GraphicScreenProject> parse(const Bytes& file, std::string* error = nullptr);
  Bytes serialize() const;

  int cellsWide() const { return (width + 7) / 8; }
  int cellsHigh() const { return (height + 7) / 8; }
  bool multicolor() const { return isMulticolor(mode); }
  // logical pixel grid: 160 wide in multicolor, 320 in hires
  int logicalWidth() const { return multicolor() ? imageWidth / 2 : imageWidth; }

  int pixel(int x, int y) const;   // image pixel; 0 outside
  void setPixel(int x, int y, int color);
  int logicalPixel(int x, int y) const;   // in multicolor x is a double-wide pixel
  void setLogicalPixel(int x, int y, int color);   // writes both image pixels in multicolor
  const Palette& displayPalette() const;   // the active palette, or the default C64 one
};

// ---- conversion to VIC-II data

struct C64Bitmap {
  bool multicolor = false;
  int cellsWide = 40;
  int cellsHigh = 25;
  Bytes bitmap;   // 8 bytes per cell, cell by cell, row by row (8000 for a full screen)
  Bytes screen;   // one byte per cell: high nibble = color of bits 01 (mc) / set bits (hires)
  Bytes color;    // color RAM, bits 11 (multicolor only; zeros in hires)
  std::uint8_t background = 0;
  bool operator==(const C64Bitmap&) const = default;
};

struct CellProblem {
  int x = 0;   // cell column and row
  int y = 0;
  std::string message;
  bool operator==(const CellProblem&) const = default;
};

struct BitmapConversion {
  C64Bitmap data;
  std::vector<CellProblem> problems;   // cells with too many colors and the like
  bool ok() const { return problems.empty(); }
};

BitmapConversion convertToBitmap(const GraphicScreenProject& p, bool multicolor);
inline BitmapConversion convertToBitmap(const GraphicScreenProject& p) { return convertToBitmap(p, p.multicolor()); }
std::vector<CellProblem> findClashes(const GraphicScreenProject& p, bool multicolor);
inline std::vector<CellProblem> findClashes(const GraphicScreenProject& p) { return findClashes(p, p.multicolor()); }

// Reduces every cell to the colors it may have, replacing the least used colors by the
// nearest kept one (and color indices above 15 by the nearest C64 color). Returns the
// number of cells changed.
int fixClashes(GraphicScreenProject& p, bool multicolor);

// The picture a VIC-II shows for this data, as color indices (8 * cellsWide wide; multicolor
// pixels doubled).
Bytes renderBitmap(const C64Bitmap& b);
// Replaces the picture of p with b (sizes and mode follow b; the background too).
void applyBitmap(GraphicScreenProject& p, const C64Bitmap& b);

// ---- files

// Kick Assembler source: labels <prefix>_bitmap, _screen, _colorram (multicolor) over
// .byte lines; <prefix>_background, _multicolor (1/0), _cells_wide and _cells_high as labels.
std::string bitmapKickAsm(const C64Bitmap& b, const std::string& prefix = "picture");
// Koala Painter (multicolor): load address $6000, bitmap, screen, color RAM, background = 10003 bytes.
Bytes koalaFile(const C64Bitmap& b);
// OCP Art Studio (hires): load address $2000, bitmap, screen, border, padding = 9009 bytes.
Bytes artStudioFile(const C64Bitmap& b, std::uint8_t border = 0);
std::optional<C64Bitmap> parseKoala(const Bytes& file, std::string* error = nullptr);
std::optional<C64Bitmap> parseArtStudio(const Bytes& file, std::string* error = nullptr);

// ---- RGB images

struct QuantizeOptions {
  bool multicolor = true;
  bool dither = false;         // 4x4 ordered (Bayer) dithering
  int background = -1;         // multicolor background; -1 picks the most common color
};
// rgb: width * height pixels as 0xRRGGBB (width a multiple of 8; usually 320 x 200).
// Returns C64 color indices in the same layout, every cell within the color limit.
Bytes quantizeImage(const std::vector<std::uint32_t>& rgb, int width, int height, const QuantizeOptions& options,
                    const Palette& palette, std::uint8_t* chosenBackground = nullptr);
int nearestColor(std::uint32_t rgb, const Palette& palette, int count = 16);

// ---- charset + screen

struct CharsetConversion {
  CharsetProject charset;
  CharScreenProject screen;   // embeds the same charset
  int uniqueChars = 0;
  std::vector<CellProblem> problems;
  bool ok() const { return problems.empty(); }
};
// Hires: each cell may use the background and one other color. Multicolor: background,
// multicolor 1 and 2 for the whole screen and one color 0-7 per cell. Identical cells
// share a character; at most 256.
CharsetConversion convertToCharset(const GraphicScreenProject& p, bool multicolor);

}  // namespace c64
