#pragma once
// Graphics projects: charsets (*.charsetproject) and sprites (*.spriteproject), in the file
// formats of C64 Studio, so the files open in both IDEs. Version 2 files round-trip byte for byte; version 1 files are
// read and upgraded to version 2.

#include "c64core/BinaryIO.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace c64 {

// The numeric values are the ones the files store. CBM7x0 is C64Wizard's own (other tools can't
// open files that use it); its value is far from the others.
enum class TextCharMode : std::int32_t {
  Unknown = -1,
  Hires = 0,
  Multicolor,
  ECM,
  Mega65FCM,
  Mega65FCM16Bit,
  VIC20,
  Mega65Hires,
  Mega65ECM,
  Mega65NCM,
  X16Hires,
  C128VDCHires,
  NES,
  VIC20_8x16,
  TEDHires,
  TEDMulticolor,
  TEDECM,
  CBM7x0 = 64,   // the CBM-II 7x0's 8x14 characters, in 16-byte cells as in its ROM
};

struct Palette {
  std::string name = "Default";
  std::vector<std::uint32_t> colors;   // 0xAARRGGBB
  bool operator==(const Palette&) const = default;

  static Palette c64();            // the default C64 palette
  static Palette vic20();          // 16 colors
  static Palette mega65();         // 256 entries (the default: 0-102 set, the rest black)
  static Palette commanderX16();   // the X16's 256-color default palette
  static Palette ted();            // the Plus/4 and C16's 128 colors (luminance * 16 + color)
  static Palette c128Vdc();        // the C128 VDC's 16 RGBI colors
};

// Bytes per character bitmap for a mode (8 for C64 hires/multicolor/ECM, 16 for the VIC-20's
// 8x16 characters, 64 for the MEGA65's full-color (8x8 bytes) and nibble-color (16x8 nibbles)).
int charBytesForMode(TextCharMode mode);
// Palette entries a character's pixels can use: 16 (C64, VIC-20, X16, NCM, VDC), 128 (TED) or 256.
int colorsForMode(TextCharMode mode);
// The palette a mode is drawn with when the project carries none of that size.
Palette defaultPaletteForMode(TextCharMode mode);
const char* textCharModeName(TextCharMode mode);

struct CharsetChar {
  Bytes data;                 // bitmap, usually 8 bytes
  std::int32_t color = 0;     // per-char color (multicolor flag lives in bit 3 on the C64)
  std::int32_t category = 0;
  std::string name;
  bool operator==(const CharsetChar&) const = default;
};

struct CharsetColors {
  std::int32_t background = 0;
  std::int32_t multicolor1 = 0;
  std::int32_t multicolor2 = 0;
  std::int32_t bgColor4 = 0;
  std::int32_t activePalette = 0;
  std::vector<std::vector<std::int32_t>> paletteIndexMapping;
  std::int32_t paletteMappingIndex = 0;
  bool operator==(const CharsetColors&) const = default;
};

struct CharsetProject {
  std::string name;
  TextCharMode mode = TextCharMode::Hires;
  bool showGrid = false;
  CharsetColors colors;
  std::vector<Palette> palettes;
  std::int32_t exportStart = 0;
  std::int32_t exportCount = 256;
  std::string exportFilename;
  std::vector<CharsetChar> chars;
  std::vector<std::string> categories{"Uncategorized"};
  std::int32_t playgroundWidth = 16;
  std::int32_t playgroundHeight = 16;
  std::vector<std::uint32_t> playground;   // per cell: low 16 bits char index, high 16 bits color
  bool operator==(const CharsetProject&) const = default;

  static CharsetProject createDefault();
  static std::optional<CharsetProject> parse(const Bytes& file, std::string* error = nullptr);
  Bytes serialize() const;   // always writes version 2

  // Raw bitmap data, as a C64 program loads it (e.g. Kick Assembler's LoadBinary).
  Bytes bitmapData(int start, int count) const;
  Bytes bitmapData() const { return bitmapData(exportStart, exportCount); }
  Bytes colorData(int start, int count) const;   // one byte per char
};

struct Sprite {
  std::int32_t mode = 0;          // SpriteMode: 0 = 24x21 hires, 1 = 24x21 multicolor
  std::int32_t tileMode = 0;      // GraphicTileMode
  std::int32_t color = 1;
  std::int32_t width = 24;
  std::int32_t height = 21;
  Bytes data = Bytes(63, 0);      // 24x21 bitmap; exports pad each sprite to 64 bytes
  std::int32_t activePalette = 0;
  std::int32_t paletteOffset = 0;
  bool operator==(const Sprite&) const = default;

  bool multicolor() const { return mode == 1; }
};

struct SpriteLayerEntry {
  std::int32_t index = 0;
  std::int32_t color = 0;
  std::int32_t x = 0;
  std::int32_t y = 0;
  bool expandX = false;
  bool expandY = false;
  bool operator==(const SpriteLayerEntry&) const = default;
};

struct SpriteLayer {
  std::string name = "Default";
  std::int32_t background = 0;
  std::int32_t delayMs = 0;
  std::vector<SpriteLayerEntry> sprites;
  bool operator==(const SpriteLayer&) const = default;
};

struct SpriteProject {
  std::string name;
  std::int32_t projectMode = 0;   // SpriteProjectMode: 0 = C64 24x21
  std::int32_t totalSprites = 256;
  std::string exportFilename;
  std::int32_t exportStart = 0;
  std::int32_t exportCount = 0;
  std::int32_t background = 0;
  std::int32_t multicolor1 = 0;
  std::int32_t multicolor2 = 0;
  std::vector<Palette> palettes;
  std::vector<Sprite> sprites;
  std::vector<SpriteLayer> layers;
  bool operator==(const SpriteProject&) const = default;

  static SpriteProject createDefault();
  static std::optional<SpriteProject> parse(const Bytes& file, std::string* error = nullptr);
  Bytes serialize() const;   // always writes version 2

  // Sprites as the machine expects them in memory: C64 64 bytes per sprite (63 + a pad
  // byte), MEGA65 168 bytes padded to 192, Commander X16 exactly its pixels.
  Bytes spriteData(int start, int count) const;
};

// ======================================================================= character screens

// The numeric values are the ones the files store.
enum class TextMode : std::int32_t {
  Unknown = -1,
  C64Hires = 0,
  C64Multicolor,
  C64ECM,
  Mega65_80x25Hires,
  Mega65_80x25Multicolor,
  Mega65_80x25ECM,
  Mega65_40x25FCM,
  Mega65_40x25FCM16Bit,
  Mega65_80x25FCM,
  Mega65_80x25FCM16Bit,
  VIC20_8x8,
  Mega65_40x25ECM,
  Mega65_40x25Hires,
  Mega65_40x25Multicolor,
  Mega65_40x25NCM,
  Mega65_80x25NCM,
  X16_80x60,
  X16_80x30,
  X16_40x60,
  X16_40x30,
  X16_40x15,
  X16_20x30,
  X16_20x15,
  C128VDC_80x25,
  NES,
  VIC20_8x16,
  TEDHires,
  TEDMulticolor,
  TEDECM,
  CBM7x0_80x25 = 64,   // C64Wizard's own, like TextCharMode::CBM7x0
};

// 2 for the Mega65 16-bit character modes, otherwise 1.
int bytesPerScreenCell(TextMode mode);
TextCharMode charModeForTextMode(TextMode mode);   // how the screen's characters are drawn
const char* textModeName(TextMode mode);
int textModeColumns(TextMode mode);   // the machine's screen size in this mode (40x25 for the C64)
int textModeRows(TextMode mode);

struct CharScreen {
  std::string name = "Screen";
  std::int32_t width = 40;
  std::int32_t height = 25;
  TextMode mode = TextMode::C64Hires;
  // per cell: low 16 bits character, high 16 bits color
  std::vector<std::uint32_t> cells = std::vector<std::uint32_t>(40 * 25, 0x010020u);
  bool operator==(const CharScreen&) const = default;

  std::uint16_t charAt(int x, int y) const {
    return static_cast<std::uint16_t>(cells[static_cast<std::size_t>(y * width + x)] & 0xFFFF);
  }
  std::uint16_t colorAt(int x, int y) const {
    return static_cast<std::uint16_t>(cells[static_cast<std::size_t>(y * width + x)] >> 16);
  }
};

// *.charscreen: a charset plus one or more screens built from it.
struct CharScreenProject {
  TextMode mode = TextMode::C64Hires;
  std::int32_t screenOffsetX = 0;
  std::int32_t screenOffsetY = 0;
  std::int32_t charOffset = 0;        // added to character values on export
  std::string externalCharset;
  CharsetProject charset = CharsetProject::createDefault();
  // screen-level colors (MULTICOLOR_DATA), applied over the charset's
  std::int32_t background = 0;
  std::int32_t multicolor1 = 0;
  std::int32_t multicolor2 = 0;
  std::vector<CharScreen> screens{CharScreen{}};
  bool operator==(const CharScreenProject&) const = default;

  static std::optional<CharScreenProject> parse(const Bytes& file, std::string* error = nullptr);
  Bytes serialize() const;   // always writes project info version 1

  // Screen RAM / color RAM bytes for a screen, row by row (charOffset applied).
  Bytes screenData(std::size_t screen) const;
  Bytes colorData(std::size_t screen) const;
};

// ======================================================================= maps

struct MapTileChar {
  std::uint8_t character = 0;
  std::uint8_t color = 1;
  bool operator==(const MapTileChar&) const = default;
};

struct MapTile {
  std::string name;
  std::int32_t width = 0;
  std::int32_t height = 0;
  std::vector<MapTileChar> chars;   // row by row
  bool operator==(const MapTile&) const = default;
};

struct TileMap {
  std::string name;
  std::int32_t tileSpacingX = 2;
  std::int32_t tileSpacingY = 2;
  // -1 means "use the project setting"
  std::int32_t altMulticolor1 = -1;
  std::int32_t altMulticolor2 = -1;
  std::int32_t altBackground = -1;
  std::int32_t altBGColor4 = -1;
  std::int32_t altMode = -1;        // TextCharMode, -1 = project mode
  std::int32_t width = 0;
  std::int32_t height = 0;
  std::vector<std::int32_t> tiles;  // tile indices, row by row
  std::string extraDataText;
  Bytes extraDataOld;               // legacy binary extra data, kept as-is
  bool operator==(const TileMap&) const = default;
};

// *.mapproject: tiles built from characters, and maps built from tiles.
struct MapProject {
  std::string externalCharset;
  bool showGrid = false;
  CharsetProject charset = CharsetProject::createDefault();
  TextMode mode = TextMode::C64Hires;
  std::int32_t background = 0;
  std::int32_t multicolor1 = 0;
  std::int32_t multicolor2 = 0;
  std::int32_t bgColor4 = 0;
  std::vector<MapTile> tiles;
  std::vector<TileMap> maps;
  bool operator==(const MapProject&) const = default;

  static std::optional<MapProject> parse(const Bytes& file, std::string* error = nullptr);
  Bytes serialize() const;

  // One byte per tile index; row by row, or column by column.
  Bytes mapData(std::size_t map, bool rowByRow = true) const;
  // Tile export: for each cell position, char+color of every tile.
  Bytes tileData() const;
};

}  // namespace c64
