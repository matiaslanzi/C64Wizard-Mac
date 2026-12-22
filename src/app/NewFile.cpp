// The starting contents of File > New File's types (see NewFile.hpp).

#include "NewFile.hpp"

#include "ByteOps.hpp"
#include "CharsetEditor.hpp"
#include "FileTypes.hpp"
#include "QtConversions.hpp"
#include "TemplateFolder.hpp"
#include "ToolPaths.hpp"

#include "c64core/Bitmap.hpp"
#include "c64core/Gcr.hpp"
#include "c64core/Graphics.hpp"
#include "c64core/Media.hpp"
#include "c64core/ScreenOps.hpp"
#include "c64core/Tape.hpp"

#include <QCoreApplication>
#include <QFileInfo>

#include <algorithm>

namespace newfile {

namespace {
constexpr int kC64Blue = 6, kC64LightBlue = 14;
constexpr std::uint8_t kSpace = 32;                  // its screen code
constexpr std::size_t kC64CharsetBytes = 256 * 8;    // one of the two character sets
constexpr std::size_t kC64CharacterRomBytes = 2 * kC64CharsetBytes;
constexpr int kNewSprites = 8;   // a handful to start with; Add makes more
constexpr const char* kDiskId = "01";
constexpr int kDiskNameLength = 16;
constexpr int kTapeNameLength = 24;
constexpr int kMapWidth = 20, kMapHeight = 12;

QString tr(const char* text) { return QCoreApplication::translate("newfile", text); }

// New graphics in another machine's project start in its mode, palette, colors and (from the
// VICE installed, when there is one) its own characters.
void charsetForMachine(c64::CharsetProject& p, c64::MachineType m, const std::string& model, bool keepChars = false) {
  const std::string id = c64::machines::normalizedModel(m, model);
  auto colors = [&p](int background, int charColor) {
    p.colors.background = background;
    for (auto& ch : p.chars) ch.color = charColor;
  };
  c64::TextCharMode mode = p.mode;
  const bool tall = c64::machines::hasTallCharacters(m, id);   // the CBM-II 7x0's 8x14 characters
  if (tall) {
    // switching to 16-byte characters: their 8 rows first (kept when there's no ROM)
    for (auto& ch : p.chars) ch.data.resize(16, 0);
    mode = p.mode = c64::TextCharMode::CBM7x0;
    p.palettes.insert(p.palettes.begin(), c64::defaultPaletteForMode(mode));
  }
  if (!keepChars) {
    const std::vector<std::uint8_t> rom =
        c64::machines::characterRom(m, id, ToolPaths::load().viceDataDir().toStdString(), false);
    if (rom.size() == static_cast<std::size_t>(256 * c64::charBytesForMode(p.mode))) c64::importRawCharset(p, rom, 0);
  }
  switch (m == c64::MachineType::Commodore116 ? c64::MachineType::Plus4 : m) {
    case c64::MachineType::VIC20:
      mode = c64::TextCharMode::VIC20;
      colors(1, 6);               // blue on white, as the VIC-20 starts
      p.colors.multicolor1 = 3;   // the border (cyan)
      break;
    case c64::MachineType::Plus4:
      mode = c64::TextCharMode::TEDHires;
      colors(0x71, 0x00);   // black on white, as BASIC 3.5 starts
      p.colors.multicolor1 = 0x32;
      p.colors.multicolor2 = 0x55;
      break;
    case c64::MachineType::C128:
      if (id == "80") {
        mode = c64::TextCharMode::C128VDCHires;
        colors(0, 7);   // light cyan on black, as the 80-column screen starts
      } else {
        colors(11, 13);   // light green on dark gray, as the C128 starts
      }
      break;
    case c64::MachineType::PET:
      colors(0, 5);
      break;   // green on black
    case c64::MachineType::CBM:
      if (id == "510") colors(1, 6);
      else colors(0, 5);
      break;
    default:
      return;
  }
  if (mode != p.mode) {
    p.mode = mode;
    p.palettes.insert(p.palettes.begin(), c64::defaultPaletteForMode(mode));
  }
}

// The C64's own characters (the ROM from VICE), when they are found.
void useC64Characters(c64::CharsetProject& p, bool lowercase = false) {
  const c64::Bytes rom = CharsetEditor::characterRom();
  if (rom.size() != kC64CharacterRomBytes) return;
  const auto from = rom.begin() + (lowercase ? kC64CharsetBytes : 0);
  c64::importRawCharset(p, c64::Bytes(from, from + kC64CharsetBytes), 0);
}

c64::Bytes newSpriteSet(const std::string& name) {
  c64::SpriteProject p = c64::SpriteProject::createDefault();
  p.sprites.resize(kNewSprites);
  p.totalSprites = kNewSprites;
  p.name = name;
  return p.serialize();
}

c64::Bytes newCharset(const std::string& name, c64::MachineType machine, const std::string& model, CharsetStart start) {
  c64::CharsetProject p = c64::CharsetProject::createDefault();
  p.name = name;
  p.colors.background = kC64Blue;
  if (start != CharsetStart::Empty) useC64Characters(p, start == CharsetStart::RomLowercase);
  charsetForMachine(p, machine, model, start == CharsetStart::Empty);
  return p.serialize();
}

c64::TextMode textModeFor(c64::TextCharMode mode) {
  switch (mode) {
    case c64::TextCharMode::VIC20:
      return c64::TextMode::VIC20_8x8;
    case c64::TextCharMode::TEDHires:
      return c64::TextMode::TEDHires;
    case c64::TextCharMode::C128VDCHires:
      return c64::TextMode::C128VDC_80x25;
    case c64::TextCharMode::CBM7x0:
      return c64::TextMode::CBM7x0_80x25;
    default:
      return c64::TextMode::C64Hires;
  }
}

// An empty screen in the machine's text mode, size and colors.
c64::Bytes newCharScreen(c64::MachineType machine, const std::string& model) {
  c64::CharScreenProject p;
  p.charset = c64::CharsetProject::createDefault();
  useC64Characters(p.charset);
  p.background = p.charset.colors.background = kC64Blue;
  auto& screen = p.screens[0];
  screen.cells.assign(40 * 25, c64::makeCell(kSpace, kC64LightBlue));
  if (machine != c64::MachineType::C64) {
    charsetForMachine(p.charset, machine, model);
    const c64::TextMode mode = textModeFor(p.charset.mode);
    p.mode = screen.mode = mode;
    p.background = p.charset.colors.background;
    p.multicolor1 = p.charset.colors.multicolor1;
    p.multicolor2 = p.charset.colors.multicolor2;
    // the machine's screen: 22 x 23 on the VIC-20, 80 columns on the PET 8032, CBM 6x0, VDC
    const bool likeC64 = mode == c64::TextMode::C64Hires;
    const int cols = likeC64 ? c64::machines::screenColumns(machine, model) : c64::textModeColumns(mode);
    const int rows = likeC64 ? 25 : c64::textModeRows(mode);
    c64::resizeScreen(screen, cols, rows);
    std::fill(screen.cells.begin(), screen.cells.end(),
              c64::makeCell(kSpace, p.charset.chars.empty() ? 1 : p.charset.chars[0].color));
  }
  return p.serialize();
}

// One empty map with one empty tile.
c64::Bytes newMap() {
  c64::MapProject p;
  p.charset = c64::CharsetProject::createDefault();
  useC64Characters(p.charset);
  p.background = p.charset.colors.background = 0;
  p.tiles.push_back({"Tile 0", 2, 2, std::vector<c64::MapTileChar>(4, c64::MapTileChar{kSpace, 1})});
  c64::TileMap m;
  m.name = "Map 0";
  m.width = kMapWidth;
  m.height = kMapHeight;
  m.tiles.assign(kMapWidth * kMapHeight, 0);
  p.maps.push_back(m);
  return p.serialize();
}

c64::Bytes newTape(const QString& name) {
  c64::T64 t;
  t.tapeName = name.toUpper().left(kTapeNameLength).toStdString();
  return t.serialize();
}

c64::Bytes newSource(c64::templates::Kind kind, c64::MachineType machine, const std::string& model, const QString& fileName) {
  return toBytes(QByteArray::fromStdString(templatefolder::source(kind, machine, model, fileName.toStdString())));
}
}  // namespace

std::vector<Type> types() {
  const QString charsets = tr("Character set (*.charsetproject)");
  const QString disks = tr("Disk image (*.%1)");
  return {
      {tr("Kick Assembler source (.asm)"), "untitled.asm", filetypes::assemblerFilter()},
      {tr("BASIC V2 program (.bas)"), "program.bas", tr("BASIC program (*.bas)")},
      {tr("Sprite set (.spriteproject)"), "sprites.spriteproject", tr("Sprite set (*.spriteproject)")},
      {tr("Character set, C64 upper case / graphics (.charsetproject)"), "charset.charsetproject", charsets,
       CharsetStart::RomUppercase},
      {tr("Character set, C64 lower case / upper case (.charsetproject)"), "charset.charsetproject", charsets,
       CharsetStart::RomLowercase},
      {tr("Character set, empty (.charsetproject)"), "charset.charsetproject", charsets, CharsetStart::Empty},
      {tr("Character screen (.charscreen)"), "screen.charscreen", tr("Character screen (*.charscreen)")},
      {tr("Map (.mapproject)"), "level.mapproject", tr("Map (*.mapproject)")},
      {tr("Bitmap screen (.graphicscreen)"), "picture.graphicscreen", tr("Bitmap screen (*.graphicscreen)")},
      {tr("Disk image, 1541 (.d64)"), "disk.d64", disks.arg("d64")},
      {tr("Disk image, 1541 GCR (.g64)"), "disk.g64", tr("GCR disk image (*.g64)")},
      {tr("Disk image, 1571 (.d71)"), "disk.d71", disks.arg("d71")},
      {tr("Disk image, 1581 (.d81)"), "disk.d81", disks.arg("d81")},
      {tr("Tape image (.t64)"), "tape.t64", tr("Tape image (*.t64)")},
      {tr("Datasette tape (.tap)"), "tape.tap", tr("Datasette tape (*.tap)")},
      {tr("Binary file (.bin)"), "data.bin", tr("Binary file (*.bin)")},
  };
}

bool create(const QString& path, c64::MachineType machine, const std::string& model, CharsetStart start, QString* error) {
  const QString suffix = filetypes::suffixOf(path);
  const QString baseName = QFileInfo(path).completeBaseName();
  const std::string diskName = baseName.toUpper().left(kDiskNameLength).toStdString();
  c64::Bytes bytes;
  if (suffix == "spriteproject") bytes = newSpriteSet(baseName.toStdString());
  else if (suffix == "charsetproject") bytes = newCharset(baseName.toStdString(), machine, model, start);
  else if (suffix == "charscreen") bytes = newCharScreen(machine, model);
  else if (suffix == "mapproject") bytes = newMap();
  else if (suffix == "graphicscreen")
    bytes = c64::GraphicScreenProject::createDefault(c64::GraphicMode::MulticolorBitmap).serialize();
  else if (suffix == "d64" || suffix == "d71" || suffix == "d81")
    bytes = c64::CbmDisk::create(c64::diskFormatForPath(path.toStdString()), diskName, kDiskId).serialize();
  else if (suffix == "g64") bytes = c64::encodeG64(c64::CbmDisk::create(diskName, kDiskId))->serialize();
  else if (suffix == "tap") bytes = c64::Tap{}.serialize();   // a blank tape
  else if (suffix == "t64") bytes = newTape(baseName);
  else {
    const auto kind = suffix == "bas" ? c64::templates::Kind::BasicFile : c64::templates::Kind::AsmFile;
    bytes = newSource(kind, machine, model, QFileInfo(path).fileName());
  }
  return writeFileBytes(path, toQByteArray(bytes), error);
}

bool createBinary(const QString& path, int size, const QString& fill, QString* error) {
  bool ok = false;
  const qint64 v = bytes::parseNumber(fill.isEmpty() ? "0" : fill, &ok);
  if (!ok || v < 0 || v > 255) {
    if (error) *error = tr("%1 is not a byte value ($00-$ff)").arg(fill);
    return false;
  }
  return writeFileBytes(path, QByteArray(std::max(0, size), char(v)), error);
}

}  // namespace newfile
