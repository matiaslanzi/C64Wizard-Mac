// Bitmap screens and their conversions (see c64core/Bitmap.hpp).

#include "c64core/Bitmap.hpp"

#include <algorithm>
#include <array>
#include <cstdio>
#include <functional>
#include <limits>
#include <map>

namespace c64 {

namespace {

namespace id {
constexpr std::uint16_t ScreenInfo = 0x1310;
constexpr std::uint16_t GraphicData = 0x1311;
constexpr std::uint16_t ColorMapping = 0x1312;
constexpr std::uint16_t MulticolorData = 0x1500;
constexpr std::uint16_t Palette = 0x1502;
}  // namespace id

Palette readPalette(ByteReader& r) {
  Palette p;
  const std::int32_t n = r.i32();
  for (std::int32_t i = 0; i < n && !r.atEnd(); ++i) p.colors.push_back(r.u32());
  p.name = r.str();
  return p;
}

void writePalette(ByteWriter& out, const Palette& p) {
  ByteWriter w;
  w.i32(static_cast<std::int32_t>(p.colors.size()));
  for (auto c : p.colors) w.u32(c);
  w.str(p.name);
  appendChunk(out, id::Palette, w.data());
}

// color distance weighted for the eye ("redmean")
int distance(std::uint32_t a, std::uint32_t b) {
  const int r1 = (a >> 16) & 255, g1 = (a >> 8) & 255, b1 = a & 255;
  const int r2 = (b >> 16) & 255, g2 = (b >> 8) & 255, b2 = b & 255;
  const int rm = (r1 + r2) / 2;
  const int dr = r1 - r2, dg = g1 - g2, db = b1 - b2;
  return (((512 + rm) * dr * dr) >> 8) + 4 * dg * dg + (((767 - rm) * db * db) >> 8);
}

std::uint32_t rgbOf(const Palette& pal, int index) {
  if (index < 0 || index >= static_cast<int>(pal.colors.size())) return 0;
  return pal.colors[static_cast<std::size_t>(index)] & 0xFFFFFFu;
}

std::string hex2(int v) {
  char buf[8];
  std::snprintf(buf, sizeof buf, "$%02x", v & 0xFF);
  return buf;
}

std::string byteLines(const Bytes& data) {
  std::string out;
  for (std::size_t i = 0; i < data.size(); i += 16) {
    out += "  .byte ";
    for (std::size_t j = i; j < std::min(data.size(), i + 16); ++j) {
      out += hex2(data[j]);
      if (j + 1 < std::min(data.size(), i + 16)) out += ",";
    }
    out += "\n";
  }
  return out;
}

bool allowed(const GraphicScreenProject& p, int color, std::uint8_t target) {
  if (color < 0 || color >= static_cast<int>(p.colorMapping.size())) return true;
  const auto& m = p.colorMapping[static_cast<std::size_t>(color)];
  if (m.empty()) return true;
  return std::find(m.begin(), m.end(), colormap::Any) != m.end() || std::find(m.begin(), m.end(), target) != m.end();
}

// colors of a cell in order of first appearance; multicolor reads the left pixel of each pair
std::vector<int> cellColors(const GraphicScreenProject& p, int cx, int cy, bool mc, int skip, bool* bad) {
  std::vector<int> colors;
  const int step = mc ? 2 : 1;
  for (int y = 0; y < 8; ++y)
    for (int x = 0; x < 8; x += step) {
      const int c = p.pixel(cx * 8 + x, cy * 8 + y);
      if (c >= 16 && bad) *bad = true;
      if (c == skip) continue;
      if (std::find(colors.begin(), colors.end(), c) == colors.end()) colors.push_back(c);
    }
  return colors;
}

std::string colorList(const std::vector<int>& colors) {
  std::string s;
  for (std::size_t i = 0; i < colors.size(); ++i) s += (i ? ", " : "") + std::to_string(colors[i]);
  return s;
}

}  // namespace

const char* toString(GraphicMode m) {
  switch (m) {
    case GraphicMode::HiresBitmap:
      return "Hires Bitmap";
    case GraphicMode::MulticolorBitmap:
      return "Multicolor Bitmap";
    case GraphicMode::Mega65Bitmap:
      return "Mega65 Bitmap";
    case GraphicMode::HiresCharset:
      return "Hires Charset";
    case GraphicMode::MulticolorCharset:
      return "Multicolor Charset";
    case GraphicMode::Mega65FcmCharset:
      return "Mega65 FCM Charset";
    case GraphicMode::Mega65Fcm16BitCharset:
      return "Mega65 FCM 16bit Charset";
    case GraphicMode::Vic20Charset:
      return "VIC20 Charset";
    case GraphicMode::Vic20Charset8x16:
      return "VIC20 Charset 8x16";
  }
  return "Unknown";
}

bool isMulticolor(GraphicMode m) { return m == GraphicMode::MulticolorBitmap || m == GraphicMode::MulticolorCharset; }

// ======================================================================= project file

GraphicScreenProject GraphicScreenProject::createDefault(GraphicMode mode) {
  GraphicScreenProject p;
  p.mode = mode;
  p.multicolorFlag = isMulticolor(mode);
  const Palette c64 = Palette::c64();
  p.imagePalette.assign(256, 0);
  for (int i = 0; i < 16; ++i) p.imagePalette[static_cast<std::size_t>(i)] = c64.colors[static_cast<std::size_t>(i)] & 0xFFFFFFu;
  p.pixels.assign(static_cast<std::size_t>(p.imageWidth * p.imageHeight), 0);
  Palette pal = c64;
  pal.colors.resize(16);
  p.palettes.push_back(pal);
  p.colorMapping.assign(16, {colormap::Any});
  return p;
}

std::optional<GraphicScreenProject> GraphicScreenProject::parse(const Bytes& file, std::string* error) {
  GraphicScreenProject p;
  p.hasActivePalette = false;
  p.hasColorMapping = false;
  p.imagePalette.clear();
  p.pixels.clear();
  bool sawImage = false;
  ByteReader in(file);
  while (auto chunk = readChunk(in)) {
    ByteReader r(chunk->data);
    switch (chunk->type) {
      case id::ScreenInfo:
        p.mode = static_cast<GraphicMode>(r.u32());
        p.offsetX = r.i32();
        p.offsetY = r.i32();
        p.width = r.i32();
        p.height = r.i32();
        if (p.width <= 0 || p.height <= 0) {
          p.width = 320;
          p.height = 200;
        }
        break;
      case id::GraphicData: {
        p.imageWidth = r.i32();
        p.imageHeight = r.i32();
        p.pixelFormat = r.i32();
        const std::int32_t n = r.i32();
        if (n < 0 || n > 65536) {
          if (error) *error = "bad palette size in the image";
          return std::nullopt;
        }
        for (std::int32_t i = 0; i < n; ++i) {
          const std::uint32_t red = r.u8(), green = r.u8(), blue = r.u8();
          p.imagePalette.push_back((red << 16) | (green << 8) | blue);
        }
        const std::uint32_t size = r.u32();
        p.pixels = r.block(size);
        if (p.imageWidth <= 0 || p.imageHeight <= 0 ||
            p.pixels.size() != static_cast<std::size_t>(p.imageWidth) * static_cast<std::size_t>(p.imageHeight)) {
          if (error) *error = "the image is not 8 bits per pixel or is cut short";
          return std::nullopt;
        }
        sawImage = true;
        break;
      }
      case id::MulticolorData:
        p.multicolorFlag = r.u8() == 1;
        p.background = r.u8();
        p.multicolor1 = r.u8();
        p.multicolor2 = r.u8();
        if (chunk->data.size() >= 8) {
          p.activePalette = r.i32();
          p.hasActivePalette = true;
        }
        break;
      case id::Palette:
        p.palettes.push_back(readPalette(r));
        break;
      case id::ColorMapping: {
        p.hasColorMapping = true;
        p.colorMapping.clear();
        const std::int32_t n = r.i32();
        for (std::int32_t i = 0; i < n && !r.atEnd(); ++i) {
          std::vector<std::uint8_t> m;
          const std::int32_t count = r.i32();
          for (std::int32_t j = 0; j < count && !r.atEnd(); ++j) m.push_back(r.u8());
          p.colorMapping.push_back(std::move(m));
        }
        break;
      }
      default:
        break;
    }
  }
  if (!sawImage) {
    if (error) *error = "not a graphic screen file (no image)";
    return std::nullopt;
  }
  return p;
}

Bytes GraphicScreenProject::serialize() const {
  ByteWriter out;
  {
    ByteWriter w;
    w.u32(static_cast<std::uint32_t>(mode));
    w.i32(offsetX);
    w.i32(offsetY);
    w.i32(width);
    w.i32(height);
    appendChunk(out, id::ScreenInfo, w.data());
  }
  {
    ByteWriter w;
    w.i32(imageWidth);
    w.i32(imageHeight);
    w.i32(pixelFormat);
    w.i32(static_cast<std::int32_t>(imagePalette.size()));
    for (auto c : imagePalette) {
      w.u8(static_cast<std::uint8_t>(c >> 16));
      w.u8(static_cast<std::uint8_t>(c >> 8));
      w.u8(static_cast<std::uint8_t>(c));
    }
    w.u32(static_cast<std::uint32_t>(pixels.size()));
    w.bytes(pixels);
    appendChunk(out, id::GraphicData, w.data());
  }
  {
    ByteWriter w;
    w.u8(multicolorFlag ? 1 : 0);
    w.u8(background);
    w.u8(multicolor1);
    w.u8(multicolor2);
    if (hasActivePalette) w.i32(activePalette);
    appendChunk(out, id::MulticolorData, w.data());
  }
  for (const auto& pal : palettes) writePalette(out, pal);
  if (hasColorMapping) {
    ByteWriter w;
    w.i32(static_cast<std::int32_t>(colorMapping.size()));
    for (const auto& m : colorMapping) {
      w.i32(static_cast<std::int32_t>(m.size()));
      for (auto t : m) w.u8(t);
    }
    appendChunk(out, id::ColorMapping, w.data());
  }
  return out.take();
}

int GraphicScreenProject::pixel(int x, int y) const {
  if (x < 0 || y < 0 || x >= imageWidth || y >= imageHeight) return 0;
  return pixels[static_cast<std::size_t>(y * imageWidth + x)];
}

void GraphicScreenProject::setPixel(int x, int y, int color) {
  if (x < 0 || y < 0 || x >= imageWidth || y >= imageHeight) return;
  pixels[static_cast<std::size_t>(y * imageWidth + x)] = static_cast<std::uint8_t>(color);
}

int GraphicScreenProject::logicalPixel(int x, int y) const { return multicolor() ? pixel(2 * x, y) : pixel(x, y); }

void GraphicScreenProject::setLogicalPixel(int x, int y, int color) {
  if (multicolor()) {
    setPixel(2 * x, y, color);
    setPixel(2 * x + 1, y, color);
  } else {
    setPixel(x, y, color);
  }
}

const Palette& GraphicScreenProject::displayPalette() const {
  static const Palette fallback = Palette::c64();
  if (activePalette >= 0 && activePalette < static_cast<int>(palettes.size()) &&
      palettes[static_cast<std::size_t>(activePalette)].colors.size() >= 16)
    return palettes[static_cast<std::size_t>(activePalette)];
  return fallback;
}

// ======================================================================= conversion

BitmapConversion convertToBitmap(const GraphicScreenProject& p, bool mc) {
  BitmapConversion out;
  C64Bitmap& b = out.data;
  b.multicolor = mc;
  b.cellsWide = p.cellsWide();
  b.cellsHigh = p.cellsHigh();
  b.background = static_cast<std::uint8_t>(p.background & 15);
  const std::size_t cells = static_cast<std::size_t>(b.cellsWide * b.cellsHigh);
  b.bitmap.assign(cells * 8, 0);
  b.screen.assign(cells, 0);
  b.color.assign(cells, 0);
  std::map<int, std::uint8_t> previous;   // hires: the bit a color used in earlier cells

  for (int cy = 0; cy < b.cellsHigh; ++cy)
    for (int cx = 0; cx < b.cellsWide; ++cx) {
      const std::size_t cell = static_cast<std::size_t>(cy * b.cellsWide + cx);
      bool bad = false;
      const std::vector<int> colors = cellColors(p, cx, cy, mc, mc ? p.background : -1, &bad);
      if (bad) {
        out.problems.push_back({cx, cy, "uses a color that is not one of the 16 C64 colors"});
        continue;
      }
      const std::size_t limit = mc ? 3 : 2;
      if (colors.size() > limit) {
        out.problems.push_back({cx, cy,
                                std::to_string(colors.size()) + " colors (" + colorList(colors) + "); " +
                                    (mc ? "multicolor allows 3 plus the background" : "hires allows 2")});
        continue;
      }
      // choose a target for each color: the first assignment that meets the color mapping
      std::vector<std::uint8_t> targets(colors.size(), 0);
      bool found = false;
      if (mc) {
        std::array<std::uint8_t, 3> t{colormap::Bits01, colormap::Bits10, colormap::Bits11};
        std::vector<std::uint8_t> pick;
        // lexicographic over distinct targets, lowest first
        std::function<bool(std::size_t, unsigned)> search = [&](std::size_t i, unsigned used) -> bool {
          if (i == colors.size()) return true;
          for (std::size_t k = 0; k < 3; ++k) {
            if (used & (1u << k) || !allowed(p, colors[i], t[k])) continue;
            targets[i] = t[k];
            if (search(i + 1, used | (1u << k))) return true;
          }
          return false;
        };
        found = search(0, 0);
      } else {
        std::vector<std::vector<std::uint8_t>> options;
        if (colors.size() == 1) {
          options = {{colormap::Clear}, {colormap::Set}};
        } else if (colors.size() == 2) {
          options = {{colormap::Set, colormap::Clear}, {colormap::Clear, colormap::Set}};
        } else {
          options = {{}};
        }
        // keep the bit a color had in earlier cells when possible
        auto score = [&](const std::vector<std::uint8_t>& o) {
          int s = 0;
          for (std::size_t i = 0; i < o.size(); ++i)
            if (auto it = previous.find(colors[i]); it != previous.end() && it->second == o[i]) ++s;
          return s;
        };
        std::stable_sort(options.begin(), options.end(), [&](const auto& a, const auto& c) { return score(a) > score(c); });
        for (const auto& o : options) {
          bool ok = true;
          for (std::size_t i = 0; i < o.size(); ++i) ok = ok && allowed(p, colors[i], o[i]);
          if (ok) {
            targets = o;
            found = true;
            break;
          }
        }
      }
      if (!found) {
        out.problems.push_back({cx, cy, "the color mapping cannot be met (colors " + colorList(colors) + ")"});
        continue;
      }
      std::map<int, std::uint8_t> bitsOf;
      for (std::size_t i = 0; i < colors.size(); ++i) {
        const int c = colors[i];
        const std::uint8_t t = targets[i];
        bitsOf[c] = t;
        if (!mc) previous.emplace(c, t);
        switch (t) {
          case colormap::Bits01:
          case colormap::Set:
            b.screen[cell] = static_cast<std::uint8_t>((b.screen[cell] & 0x0F) | (c << 4));
            break;
          case colormap::Bits10:
          case colormap::Clear:
            b.screen[cell] = static_cast<std::uint8_t>((b.screen[cell] & 0xF0) | c);
            break;
          case colormap::Bits11:
            b.color[cell] = static_cast<std::uint8_t>(c);
            break;
          default:
            break;
        }
      }
      for (int y = 0; y < 8; ++y) {
        std::uint8_t v = 0;
        if (mc) {
          for (int x = 0; x < 4; ++x) {
            const int c = p.pixel(cx * 8 + 2 * x, cy * 8 + y);
            const std::uint8_t bits = c == p.background ? 0 : bitsOf[c];
            v = static_cast<std::uint8_t>(v | (bits << (6 - 2 * x)));
          }
        } else {
          for (int x = 0; x < 8; ++x)
            if (bitsOf.count(p.pixel(cx * 8 + x, cy * 8 + y)) && bitsOf[p.pixel(cx * 8 + x, cy * 8 + y)] == colormap::Set)
              v = static_cast<std::uint8_t>(v | (0x80 >> x));
        }
        b.bitmap[cell * 8 + static_cast<std::size_t>(y)] = v;
      }
    }
  return out;
}

std::vector<CellProblem> findClashes(const GraphicScreenProject& p, bool mc) { return convertToBitmap(p, mc).problems; }

int fixClashes(GraphicScreenProject& p, bool mc) {
  const Palette& pal = p.displayPalette();
  int changed = 0;
  const int step = mc ? 2 : 1;
  for (int cy = 0; cy < p.cellsHigh(); ++cy)
    for (int cx = 0; cx < p.cellsWide(); ++cx) {
      // colors >= 16 become the nearest C64 color
      bool touched = false;
      std::map<int, int> count;
      for (int y = 0; y < 8; ++y)
        for (int x = 0; x < 8; x += step) {
          const int px = cx * 8 + x, py = cy * 8 + y;
          if (px >= p.imageWidth || py >= p.imageHeight) continue;
          int c = p.pixel(px, py);
          if (c >= 16) {
            const std::uint32_t rgb =
                c < static_cast<int>(p.imagePalette.size()) ? p.imagePalette[static_cast<std::size_t>(c)] : 0;
            c = nearestColor(rgb, pal);
            p.setPixel(px, py, c);
            if (mc) p.setPixel(px + 1, py, c);
            touched = true;
          }
          if (!(mc && c == p.background)) ++count[c];
        }
      const std::size_t limit = mc ? 3 : 2;
      if (count.size() > limit) {
        std::vector<std::pair<int, int>> byUse(count.begin(), count.end());
        std::stable_sort(byUse.begin(), byUse.end(), [](const auto& a, const auto& b) { return a.second > b.second; });
        std::vector<int> keep;
        for (std::size_t i = 0; i < limit; ++i) keep.push_back(byUse[i].first);
        if (mc) keep.push_back(p.background);
        for (int y = 0; y < 8; ++y)
          for (int x = 0; x < 8; x += step) {
            const int px = cx * 8 + x, py = cy * 8 + y;
            const int c = p.pixel(px, py);
            if (std::find(keep.begin(), keep.end(), c) != keep.end()) continue;
            int best = keep.front(), bestD = std::numeric_limits<int>::max();
            for (int k : keep) {
              const int d = distance(rgbOf(pal, c), rgbOf(pal, k));
              if (d < bestD) {
                bestD = d;
                best = k;
              }
            }
            p.setPixel(px, py, best);
            if (mc) p.setPixel(px + 1, py, best);
          }
        touched = true;
      }
      if (touched) ++changed;
    }
  return changed;
}

Bytes renderBitmap(const C64Bitmap& b) {
  const int w = b.cellsWide * 8, h = b.cellsHigh * 8;
  Bytes px(static_cast<std::size_t>(w * h), b.background);
  for (int cy = 0; cy < b.cellsHigh; ++cy)
    for (int cx = 0; cx < b.cellsWide; ++cx) {
      const std::size_t cell = static_cast<std::size_t>(cy * b.cellsWide + cx);
      const std::uint8_t scr = cell < b.screen.size() ? b.screen[cell] : 0;
      const std::uint8_t col = cell < b.color.size() ? b.color[cell] : 0;
      for (int y = 0; y < 8; ++y) {
        const std::uint8_t v =
            cell * 8 + static_cast<std::size_t>(y) < b.bitmap.size() ? b.bitmap[cell * 8 + static_cast<std::size_t>(y)] : 0;
        for (int x = 0; x < 8; ++x) {
          int c;
          if (b.multicolor) {
            const int bits = (v >> (6 - 2 * (x / 2))) & 3;
            c = bits == 0 ? b.background : bits == 1 ? scr >> 4 : bits == 2 ? scr & 15 : col & 15;
          } else {
            c = (v & (0x80 >> x)) ? scr >> 4 : scr & 15;
          }
          px[static_cast<std::size_t>((cy * 8 + y) * w + cx * 8 + x)] = static_cast<std::uint8_t>(c);
        }
      }
    }
  return px;
}

void applyBitmap(GraphicScreenProject& p, const C64Bitmap& b) {
  p.mode = b.multicolor ? GraphicMode::MulticolorBitmap : GraphicMode::HiresBitmap;
  p.multicolorFlag = b.multicolor;
  p.background = b.background;
  p.imageWidth = p.width = b.cellsWide * 8;
  p.imageHeight = p.height = b.cellsHigh * 8;
  p.pixels = renderBitmap(b);
}

// ======================================================================= files

std::string bitmapKickAsm(const C64Bitmap& b, const std::string& prefix) {
  const int cells = b.cellsWide * b.cellsHigh;
  std::string out = "// " + std::to_string(b.cellsWide) + "x" + std::to_string(b.cellsHigh) + " cells, " +
                    (b.multicolor ? "multicolor" : "hires") + " bitmap: " + std::to_string(cells * 8) + " bytes of bitmap, " +
                    std::to_string(cells) + " of screen" +
                    (b.multicolor ? ", " + std::to_string(cells) + " of color RAM" : std::string()) + "\n";
  out += ".label " + prefix + "_background = " + hex2(b.background) + "\n";
  out += ".label " + prefix + "_multicolor = " + (b.multicolor ? "1" : "0") + "\n";
  out += ".label " + prefix + "_cells_wide = " + std::to_string(b.cellsWide) + "\n";
  out += ".label " + prefix + "_cells_high = " + std::to_string(b.cellsHigh) + "\n";
  out += prefix + "_bitmap:\n" + byteLines(b.bitmap);
  out += prefix + "_screen:\n" + byteLines(b.screen);
  if (b.multicolor) out += prefix + "_colorram:\n" + byteLines(b.color);
  return out;
}

Bytes koalaFile(const C64Bitmap& b) {
  ByteWriter w;
  w.u16(0x6000);
  Bytes bitmap = b.bitmap, screen = b.screen, color = b.color;
  bitmap.resize(8000, 0);
  screen.resize(1000, 0);
  color.resize(1000, 0);
  w.bytes(bitmap);
  w.bytes(screen);
  w.bytes(color);
  w.u8(b.background);
  return w.take();
}

Bytes artStudioFile(const C64Bitmap& b, std::uint8_t border) {
  ByteWriter w;
  w.u16(0x2000);
  Bytes bitmap = b.bitmap, screen = b.screen;
  bitmap.resize(8000, 0);
  screen.resize(1000, 0);
  w.bytes(bitmap);
  w.bytes(screen);
  w.u8(border);
  for (int i = 0; i < 6; ++i) w.u8(0);
  return w.take();
}

std::optional<C64Bitmap> parseKoala(const Bytes& file, std::string* error) {
  // 10003 bytes with the load address; 10001 without; some tools pad a little
  std::size_t at = 2;
  if (file.size() == 10001) at = 0;
  else if (file.size() < 10003) {
    if (error) *error = "a Koala file has 10003 bytes; this one has " + std::to_string(file.size());
    return std::nullopt;
  }
  C64Bitmap b;
  b.multicolor = true;
  b.bitmap.assign(file.begin() + static_cast<std::ptrdiff_t>(at), file.begin() + static_cast<std::ptrdiff_t>(at + 8000));
  b.screen.assign(file.begin() + static_cast<std::ptrdiff_t>(at + 8000), file.begin() + static_cast<std::ptrdiff_t>(at + 9000));
  b.color.assign(file.begin() + static_cast<std::ptrdiff_t>(at + 9000), file.begin() + static_cast<std::ptrdiff_t>(at + 10000));
  for (auto& c : b.color) c &= 15;
  b.background = file[at + 10000] & 15;
  return b;
}

std::optional<C64Bitmap> parseArtStudio(const Bytes& file, std::string* error) {
  if (file.size() < 9002) {
    if (error) *error = "an Art Studio file has 9009 bytes; this one has " + std::to_string(file.size());
    return std::nullopt;
  }
  C64Bitmap b;
  b.multicolor = false;
  b.bitmap.assign(file.begin() + 2, file.begin() + 8002);
  b.screen.assign(file.begin() + 8002, file.begin() + 9002);
  b.color.assign(1000, 0);
  return b;
}

// ======================================================================= RGB images

int nearestColor(std::uint32_t rgb, const Palette& palette, int count) {
  int best = 0, bestD = std::numeric_limits<int>::max();
  for (int i = 0; i < std::min(count, static_cast<int>(palette.colors.size())); ++i) {
    const int d = distance(rgb & 0xFFFFFFu, rgbOf(palette, i));
    if (d < bestD) {
      bestD = d;
      best = i;
    }
  }
  return best;
}

Bytes quantizeImage(const std::vector<std::uint32_t>& rgb, int width, int height, const QuantizeOptions& o,
                    const Palette& palette, std::uint8_t* chosenBackground) {
  Bytes out(static_cast<std::size_t>(width * height), 0);
  if (rgb.size() < out.size() || width <= 0 || height <= 0) return out;
  const bool mc = o.multicolor;
  const int lw = mc ? width / 2 : width;   // logical pixels
  // logical pixel colors (multicolor: the average of the pair)
  std::vector<std::uint32_t> logical(static_cast<std::size_t>(lw * height));
  for (int y = 0; y < height; ++y)
    for (int x = 0; x < lw; ++x) {
      if (!mc) {
        logical[static_cast<std::size_t>(y * lw + x)] = rgb[static_cast<std::size_t>(y * width + x)] & 0xFFFFFFu;
        continue;
      }
      const std::uint32_t a = rgb[static_cast<std::size_t>(y * width + 2 * x)],
                          b = rgb[static_cast<std::size_t>(y * width + 2 * x + 1)];
      const std::uint32_t r = (((a >> 16) & 255) + ((b >> 16) & 255)) / 2, g = (((a >> 8) & 255) + ((b >> 8) & 255)) / 2,
                          bl = ((a & 255) + (b & 255)) / 2;
      logical[static_cast<std::size_t>(y * lw + x)] = (r << 16) | (g << 8) | bl;
    }
  static constexpr int kBayer[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
  // distance of every logical pixel to the 16 colors
  std::vector<std::array<int, 16>> dist(logical.size());
  std::array<int, 16> histogram{};
  for (std::size_t i = 0; i < logical.size(); ++i) {
    int best = 0;
    for (int c = 0; c < 16; ++c) {
      dist[i][static_cast<std::size_t>(c)] = distance(logical[i], rgbOf(palette, c));
      if (dist[i][static_cast<std::size_t>(c)] < dist[i][static_cast<std::size_t>(best)]) best = c;
    }
    ++histogram[static_cast<std::size_t>(best)];
  }
  int background = o.background;
  if (background < 0 || background > 15)
    background = static_cast<int>(std::max_element(histogram.begin(), histogram.end()) - histogram.begin());
  if (chosenBackground) *chosenBackground = static_cast<std::uint8_t>(background);

  const int cellW = mc ? 4 : 8;
  for (int cy = 0; cy * 8 < height; ++cy)
    for (int cx = 0; cx * cellW < lw; ++cx) {
      // the color set with the smallest error for this cell
      std::vector<std::size_t> idx;
      for (int y = cy * 8; y < std::min(height, cy * 8 + 8); ++y)
        for (int x = cx * cellW; x < std::min(lw, cx * cellW + cellW); ++x) idx.push_back(static_cast<std::size_t>(y * lw + x));
      std::vector<int> bestSet;
      long long bestErr = std::numeric_limits<long long>::max();
      auto tryset = [&](const std::vector<int>& set) {
        long long err = 0;
        for (std::size_t i : idx) {
          int m = std::numeric_limits<int>::max();
          for (int c : set) m = std::min(m, dist[i][static_cast<std::size_t>(c)]);
          err += m;
          if (err >= bestErr) return;
        }
        bestErr = err;
        bestSet = set;
      };
      if (mc) {
        for (int a = 0; a < 16; ++a)
          for (int b = a + 1; b < 16; ++b)
            for (int c = b + 1; c < 16; ++c)
              if (a != background && b != background && c != background) tryset({background, a, b, c});
      } else {
        for (int a = 0; a < 16; ++a)
          for (int b = a + 1; b < 16; ++b) tryset({a, b});
      }
      for (std::size_t i : idx) {
        const int y = static_cast<int>(i) / lw, x = static_cast<int>(i) % lw;
        int pick = bestSet.front();
        for (int s : bestSet)
          if (dist[i][static_cast<std::size_t>(s)] < dist[i][static_cast<std::size_t>(pick)]) pick = s;
        if (o.dither) {
          // ordered dithering between the two cell colors the pixel lies between: project it
          // onto each pair's segment in RGB and mix by the Bayer threshold (exact colors stay)
          const std::uint32_t v = logical[i];
          const double pr = (v >> 16) & 255, pg = (v >> 8) & 255, pb = v & 255;
          double bestErr = 1e18, bestT = 0;
          int c1 = pick, c2 = pick;
          for (std::size_t a = 0; a < bestSet.size(); ++a)
            for (std::size_t b = a + 1; b < bestSet.size(); ++b) {
              const std::uint32_t ca = rgbOf(palette, bestSet[a]), cb = rgbOf(palette, bestSet[b]);
              const double ar = (ca >> 16) & 255, ag = (ca >> 8) & 255, ab = ca & 255;
              const double dr = double((cb >> 16) & 255) - ar, dg = double((cb >> 8) & 255) - ag, db = double(cb & 255) - ab;
              const double len = dr * dr + dg * dg + db * db;
              if (len <= 0) continue;
              const double t = std::clamp(((pr - ar) * dr + (pg - ag) * dg + (pb - ab) * db) / len, 0.0, 1.0);
              const double er = ar + t * dr - pr, eg = ag + t * dg - pg, eb = ab + t * db - pb;
              const double err = er * er + eg * eg + eb * eb;
              if (err < bestErr) {
                bestErr = err;
                bestT = t;
                c1 = bestSet[a];
                c2 = bestSet[b];
              }
            }
          // only dither when the mix is closer than the nearest single color
          if (c1 != c2 && bestErr < dist[i][static_cast<std::size_t>(pick)] / 3.0)
            pick = bestT * 16.0 > kBayer[y & 3][x & 3] + 0.5 ? c2 : c1;
        }
        if (mc) {
          out[static_cast<std::size_t>(y * width + 2 * x)] = static_cast<std::uint8_t>(pick);
          out[static_cast<std::size_t>(y * width + 2 * x + 1)] = static_cast<std::uint8_t>(pick);
        } else {
          out[static_cast<std::size_t>(y * width + x)] = static_cast<std::uint8_t>(pick);
        }
      }
    }
  return out;
}

// ======================================================================= charset

CharsetConversion convertToCharset(const GraphicScreenProject& p, bool mc) {
  CharsetConversion out;
  const int cw = p.cellsWide(), ch = p.cellsHigh();
  std::map<Bytes, int> index;
  std::vector<Bytes> chars;
  std::vector<int> charColor;
  CharScreen screen;
  screen.width = cw;
  screen.height = ch;
  screen.mode = mc ? TextMode::C64Multicolor : TextMode::C64Hires;
  screen.cells.assign(static_cast<std::size_t>(cw * ch), 0);
  bool full = false;
  for (int cy = 0; cy < ch; ++cy)
    for (int cx = 0; cx < cw; ++cx) {
      bool bad = false;
      Bytes data(8, 0);
      int other = -1;
      std::vector<int> extra;
      const int step = mc ? 2 : 1;
      for (int y = 0; y < 8; ++y)
        for (int x = 0; x < 8; x += step) {
          const int c = p.pixel(cx * 8 + x, cy * 8 + y);
          if (c >= 16) bad = true;
          int bits;
          if (c == p.background) bits = 0;
          else if (mc && c == p.multicolor1) bits = 1;
          else if (mc && c == p.multicolor2) bits = 2;
          else {
            bits = mc ? 3 : 1;
            if (other < 0) other = c;
            else if (c != other && std::find(extra.begin(), extra.end(), c) == extra.end()) extra.push_back(c);
          }
          if (mc)
            data[static_cast<std::size_t>(y)] = static_cast<std::uint8_t>(data[static_cast<std::size_t>(y)] | (bits << (6 - x)));
          else if (bits)
            data[static_cast<std::size_t>(y)] = static_cast<std::uint8_t>(data[static_cast<std::size_t>(y)] | (0x80 >> x));
        }
      if (bad) {
        out.problems.push_back({cx, cy, "uses a color that is not one of the 16 C64 colors"});
        continue;
      }
      if (!extra.empty()) {
        extra.insert(extra.begin(), other);
        out.problems.push_back({cx, cy,
                                std::string(mc ? "more than one color besides background and multicolor 1/2 ("
                                               : "more than one color besides the background (") +
                                    colorList(extra) + ")"});
        continue;
      }
      if (mc && other >= 8) {
        out.problems.push_back({cx, cy, "color " + std::to_string(other) + " cannot be a cell color in multicolor (0-7 only)"});
        continue;
      }
      int number;
      if (auto it = index.find(data); it != index.end()) {
        number = it->second;
      } else {
        if (chars.size() >= 256) {
          if (!full) out.problems.push_back({cx, cy, "more than 256 different characters"});
          full = true;
          continue;
        }
        number = static_cast<int>(chars.size());
        index.emplace(data, number);
        chars.push_back(data);
        charColor.push_back(other < 0 ? (mc ? 0 : 1) : other);
      }
      const int color = mc ? ((other < 0 ? 0 : other) | 8) : (other < 0 ? 1 : other);
      screen.cells[static_cast<std::size_t>(cy * cw + cx)] =
          (static_cast<std::uint32_t>(color) << 16) | static_cast<std::uint32_t>(number);
    }
  out.uniqueChars = static_cast<int>(chars.size());
  CharsetProject cs = CharsetProject::createDefault();
  cs.mode = mc ? TextCharMode::Multicolor : TextCharMode::Hires;
  cs.colors.background = p.background;
  cs.colors.multicolor1 = p.multicolor1;
  cs.colors.multicolor2 = p.multicolor2;
  for (std::size_t i = 0; i < chars.size(); ++i) {
    cs.chars[i].data = chars[i];
    cs.chars[i].color = mc ? (charColor[i] | 8) : charColor[i];
  }
  out.charset = cs;
  out.screen.mode = screen.mode;
  out.screen.charset = cs;
  out.screen.background = p.background;
  out.screen.multicolor1 = p.multicolor1;
  out.screen.multicolor2 = p.multicolor2;
  out.screen.screens = {screen};
  return out;
}

}  // namespace c64
