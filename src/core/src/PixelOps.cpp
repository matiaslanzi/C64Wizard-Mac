// Pixel editing of sprite and character bitmaps (see c64core/PixelOps.hpp).

#include "c64core/PixelOps.hpp"

#include <algorithm>
#include <cstdio>
#include <utility>
#include <vector>

namespace c64 {

namespace sprites {
namespace {
bool isX16(int pm) { return pm >= 3 && pm <= 34; }
int x16Width(int pm) { return 8 << ((pm - 3) % 16 % 4); }
int x16Height(int pm) { return 8 << ((pm - 3) % 16 / 4); }
}  // namespace

int projectModeOf(int spriteMode) {
  switch (spriteMode) {
    case 0:
    case 1:
      return 0;
    case 2:
    case 4:
      return 1;
    case 3:
      return 2;
    default:
      return spriteMode >= 5 && spriteMode <= 36 ? spriteMode - 2 : 0;
  }
}

int spriteModeFor(int projectMode, bool multicolor) {
  switch (projectMode) {
    case 0:
      return multicolor ? 1 : 0;
    case 1:
      return multicolor ? 4 : 2;
    case 2:
      return 3;
    default:
      return isX16(projectMode) ? projectMode + 2 : 0;
  }
}

bool supportsMulticolor(int projectMode) { return projectMode == 0 || projectMode == 1; }
bool directColor(int projectMode) { return projectMode >= 2 && projectMode <= 34; }
int colors(int projectMode) { return projectMode >= 19 && projectMode <= 34 ? 256 : 16; }

Palette defaultPalette(int projectMode) {
  if (projectMode == 1 || projectMode == 2) return Palette::mega65();
  if (isX16(projectMode)) return Palette::commanderX16();
  return Palette::c64();
}

std::string projectModeName(int pm) {
  switch (pm) {
    case 0:
      return "C64 24x21";
    case 1:
      return "MEGA65 64x21";
    case 2:
      return "MEGA65 16x21, 16 colors";
    default:
      if (!isX16(pm)) return "unknown";
      return "Commander X16 " + std::to_string(x16Width(pm)) + "x" + std::to_string(x16Height(pm)) + ", " +
             std::to_string(colors(pm)) + " colors";
  }
}

BitmapLayout layout(const Sprite& s) {
  const int pm = projectModeOf(s.mode);
  switch (pm) {
    case 0:
      return BitmapLayout::sprite(s.mode == 1);
    case 1:
      return {64, 21, s.mode == 4};
    case 2:
      return BitmapLayout::packedBitmap(16, 21, PixelFormat::NibbleHighFirst);
    default:
      return BitmapLayout::packedBitmap(x16Width(pm), x16Height(pm),
                                        colors(pm) == 256 ? PixelFormat::Byte : PixelFormat::NibbleHighFirst);
  }
}

int usedBytes(int projectMode) {
  Sprite s;
  s.mode = spriteModeFor(projectMode, false);
  return static_cast<int>(layout(s).byteCount());
}

int stride(int projectMode) {
  const int used = usedBytes(projectMode);
  return isX16(projectMode) ? used : (used + 63) / 64 * 64;   // VIC sprite pointers count 64-byte blocks
}

void setProjectMode(SpriteProject& p, int projectMode) {
  if (projectMode < 0 || projectMode >= kProjectModes || projectMode == p.projectMode) return;
  for (auto& s : p.sprites) {
    const BitmapLayout from = layout(s);
    const bool mc = from.multicolor && supportsMulticolor(projectMode);
    Sprite n = s;
    n.mode = spriteModeFor(projectMode, mc);
    const BitmapLayout to = layout(n);
    n.width = to.widthBits;
    n.height = to.height;
    n.tileMode = to.packed() ? (projectMode == 2 ? 5 : colors(projectMode) == 256 ? 9 : 8) : (mc ? 1 : 0);
    n.data.assign(to.byteCount(), 0);
    // pixel values: bit planes become palette indexes and back
    const int color = s.color;
    for (int y = 0; y < std::min(from.height, to.height); ++y)
      for (int x = 0; x < to.width(); ++x) {
        const int fx = x * to.pixelWidth() / from.pixelWidth();   // the same image position
        if (fx >= from.width()) break;
        const int v = pixels::get(s.data, from, fx, y);
        int nv = v;
        if (v != 0 && from.packed() != to.packed()) {
          if (to.packed()) {
            const int c = from.multicolor ? (v == 1 ? p.multicolor1 : v == 3 ? p.multicolor2 : color) : color;
            nv = std::clamp(c, 1, to.maxValue());
          } else {
            nv = to.multicolor ? 2 : 1;
          }
        }
        pixels::set(n.data, to, x, y, std::min(nv, to.maxValue()));
      }
    s = n;
  }
  p.projectMode = projectMode;
}

}  // namespace sprites

namespace pixels {
namespace {

void ensureSize(Bytes& data, const BitmapLayout& l) {
  if (data.size() < l.byteCount()) data.resize(l.byteCount(), 0);
}

// Reads every logical pixel into a grid, so geometric operations stay mode-independent.
std::vector<int> toGrid(const Bytes& data, const BitmapLayout& l) {
  std::vector<int> g(static_cast<std::size_t>(l.width() * l.height));
  for (int y = 0; y < l.height; ++y)
    for (int x = 0; x < l.width(); ++x) g[static_cast<std::size_t>(y * l.width() + x)] = get(data, l, x, y);
  return g;
}

void fromGrid(Bytes& data, const BitmapLayout& l, const std::vector<int>& g) {
  for (int y = 0; y < l.height; ++y)
    for (int x = 0; x < l.width(); ++x) set(data, l, x, y, g[static_cast<std::size_t>(y * l.width() + x)]);
}

}  // namespace

int get(const Bytes& data, const BitmapLayout& l, int x, int y) {
  if (x < 0 || y < 0 || x >= l.width() || y >= l.height) return 0;
  if (l.packed()) {
    if (l.format == PixelFormat::Byte) {
      const std::size_t index = static_cast<std::size_t>(y * l.bytesPerRow() + x);
      return index < data.size() ? data[index] : 0;
    }
    const std::size_t index = static_cast<std::size_t>(y * l.bytesPerRow() + x / 2);
    if (index >= data.size()) return 0;
    const bool high = (x % 2 == 0) == (l.format == PixelFormat::NibbleHighFirst);
    return high ? data[index] >> 4 : data[index] & 0x0f;
  }
  const int bitsPerPixel = l.multicolor ? 2 : 1;
  const int bit = x * bitsPerPixel;
  const std::size_t index = static_cast<std::size_t>(y * l.bytesPerRow() + bit / 8);
  if (index >= data.size()) return 0;
  const int shift = 8 - bitsPerPixel - bit % 8;
  return (data[index] >> shift) & (l.multicolor ? 3 : 1);
}

void set(Bytes& data, const BitmapLayout& l, int x, int y, int value) {
  if (x < 0 || y < 0 || x >= l.width() || y >= l.height) return;
  ensureSize(data, l);
  if (l.packed()) {
    if (l.format == PixelFormat::Byte) {
      data[static_cast<std::size_t>(y * l.bytesPerRow() + x)] = static_cast<std::uint8_t>(value);
      return;
    }
    auto& b = data[static_cast<std::size_t>(y * l.bytesPerRow() + x / 2)];
    const bool high = (x % 2 == 0) == (l.format == PixelFormat::NibbleHighFirst);
    b = static_cast<std::uint8_t>(high ? (b & 0x0f) | ((value & 15) << 4) : (b & 0xf0) | (value & 15));
    return;
  }
  const int bitsPerPixel = l.multicolor ? 2 : 1;
  const int mask = l.multicolor ? 3 : 1;
  const int bit = x * bitsPerPixel;
  const std::size_t index = static_cast<std::size_t>(y * l.bytesPerRow() + bit / 8);
  const int shift = 8 - bitsPerPixel - bit % 8;
  data[index] = static_cast<std::uint8_t>((data[index] & ~(mask << shift)) | ((value & mask) << shift));
}

bool fill(Bytes& data, const BitmapLayout& l, int x, int y, int value) {
  if (x < 0 || y < 0 || x >= l.width() || y >= l.height) return false;
  const int target = get(data, l, x, y);
  value &= l.maxValue();
  if (target == value) return false;
  std::vector<std::pair<int, int>> todo{{x, y}};
  while (!todo.empty()) {
    auto [cx, cy] = todo.back();
    todo.pop_back();
    if (cx < 0 || cy < 0 || cx >= l.width() || cy >= l.height || get(data, l, cx, cy) != target) continue;
    set(data, l, cx, cy, value);
    todo.push_back({cx + 1, cy});
    todo.push_back({cx - 1, cy});
    todo.push_back({cx, cy + 1});
    todo.push_back({cx, cy - 1});
  }
  return true;
}

void shiftLeft(Bytes& data, const BitmapLayout& l) {
  auto g = toGrid(data, l);
  for (int y = 0; y < l.height; ++y) {
    auto row = g.begin() + y * l.width();
    std::rotate(row, row + 1, row + l.width());
  }
  fromGrid(data, l, g);
}

void shiftRight(Bytes& data, const BitmapLayout& l) {
  auto g = toGrid(data, l);
  for (int y = 0; y < l.height; ++y) {
    auto row = g.begin() + y * l.width();
    std::rotate(row, row + l.width() - 1, row + l.width());
  }
  fromGrid(data, l, g);
}

void shiftUp(Bytes& data, const BitmapLayout& l) {
  auto g = toGrid(data, l);
  std::rotate(g.begin(), g.begin() + l.width(), g.end());
  fromGrid(data, l, g);
}

void shiftDown(Bytes& data, const BitmapLayout& l) {
  auto g = toGrid(data, l);
  std::rotate(g.begin(), g.end() - l.width(), g.end());
  fromGrid(data, l, g);
}

void mirrorX(Bytes& data, const BitmapLayout& l) {
  auto g = toGrid(data, l);
  for (int y = 0; y < l.height; ++y) {
    auto row = g.begin() + y * l.width();
    std::reverse(row, row + l.width());
  }
  fromGrid(data, l, g);
}

void mirrorY(Bytes& data, const BitmapLayout& l) {
  auto g = toGrid(data, l);
  for (int y = 0; y < l.height / 2; ++y)
    std::swap_ranges(g.begin() + y * l.width(), g.begin() + (y + 1) * l.width(), g.begin() + (l.height - 1 - y) * l.width());
  fromGrid(data, l, g);
}

namespace {
void rotate(Bytes& data, const BitmapLayout& l, bool clockwise) {
  const auto g = toGrid(data, l);
  const int side = std::min(l.width(), l.height);
  std::vector<int> r(g.size(), 0);
  for (int y = 0; y < side; ++y)
    for (int x = 0; x < side; ++x) {
      // clockwise: (x, y) -> (side-1-y, x); counter-clockwise: (x, y) -> (y, side-1-x)
      const int tx = clockwise ? side - 1 - y : y;
      const int ty = clockwise ? x : side - 1 - x;
      r[static_cast<std::size_t>(ty * l.width() + tx)] = g[static_cast<std::size_t>(y * l.width() + x)];
    }
  fromGrid(data, l, r);
}
}  // namespace

void rotateLeft(Bytes& data, const BitmapLayout& l) { rotate(data, l, false); }
void rotateRight(Bytes& data, const BitmapLayout& l) { rotate(data, l, true); }

void invert(Bytes& data, const BitmapLayout& l) {
  ensureSize(data, l);
  if (l.packed()) {   // value -> max - value, pixel by pixel (an odd width keeps its padding nibble)
    for (int y = 0; y < l.height; ++y)
      for (int x = 0; x < l.width(); ++x) set(data, l, x, y, l.maxValue() - get(data, l, x, y));
    return;
  }
  for (std::size_t i = 0; i < l.byteCount(); ++i) data[i] = static_cast<std::uint8_t>(~data[i]);
}

void clear(Bytes& data, const BitmapLayout& l) {
  ensureSize(data, l);
  std::fill(data.begin(), data.begin() + static_cast<std::ptrdiff_t>(l.byteCount()), 0);
}

}  // namespace pixels

std::string kickAsmBytes(const Bytes& data, int bytesPerItem, int firstIndex, const std::string& labelPrefix,
                         const std::string& comment) {
  std::string out;
  if (!comment.empty()) out += "// " + comment + "\n";
  char buf[8];
  for (std::size_t offset = 0, item = 0; offset < data.size(); offset += static_cast<std::size_t>(bytesPerItem), ++item) {
    out += labelPrefix + "_" + std::to_string(firstIndex + static_cast<int>(item)) + ":\n";
    const std::size_t end = std::min(data.size(), offset + static_cast<std::size_t>(bytesPerItem));
    for (std::size_t i = offset; i < end; i += 8) {
      out += "  .byte ";
      for (std::size_t j = i; j < std::min(end, i + 8); ++j) {
        std::snprintf(buf, sizeof buf, "$%02x", data[j]);
        out += buf;
        if (j + 1 < std::min(end, i + 8)) out += ",";
      }
      out += "\n";
    }
  }
  return out;
}

std::string spritesKickAsm(const SpriteProject& p, int start, int count, const std::string& labelPrefix) {
  // colors as labels (they emit no bytes), so a program can use what the editor shows
  const int stride = sprites::stride(p.projectMode), used = sprites::usedBytes(p.projectMode);
  std::string out = "// " + std::to_string(count) + " sprites (" + sprites::projectModeName(p.projectMode) + "), " +
                    std::to_string(stride) + " bytes each" +
                    (stride > used ? " (" + std::to_string(used) + " bytes of pixels + padding)" : std::string()) + "\n";
  char buf[96];
  std::snprintf(buf, sizeof buf, ".label %s_background = $%02x\n.label %s_multicolor1 = $%02x\n.label %s_multicolor2 = $%02x\n",
                labelPrefix.c_str(), p.background & 15, labelPrefix.c_str(), p.multicolor1 & 15, labelPrefix.c_str(),
                p.multicolor2 & 15);
  if (sprites::supportsMulticolor(p.projectMode)) out += buf;   // the palette-indexed modes have no shared colors
  for (int i = start; i < start + count && i < static_cast<int>(p.sprites.size()) && sprites::supportsMulticolor(p.projectMode);
       ++i) {
    const Sprite& s = p.sprites[static_cast<std::size_t>(i)];
    const std::string name = labelPrefix + "_" + std::to_string(i);
    std::snprintf(buf, sizeof buf, ".label %s_color = $%02x\n.label %s_multicolor = %d\n", name.c_str(), s.color & 15,
                  name.c_str(), s.multicolor() ? 1 : 0);
    out += buf;
  }
  return out + kickAsmBytes(p.spriteData(start, count), stride, start, labelPrefix, {});
}

std::string charsetKickAsm(const CharsetProject& p, int start, int count, const std::string& labelPrefix) {
  return kickAsmBytes(p.bitmapData(start, count), charBytesForMode(p.mode), start, labelPrefix,
                      std::to_string(count) + " characters, " + std::to_string(charBytesForMode(p.mode)) + " bytes each");
}

int importRawSprites(SpriteProject& p, const Bytes& raw, int at) {
  if (at < 0) return 0;
  const std::size_t stride = static_cast<std::size_t>(sprites::stride(p.projectMode));
  const std::size_t used = static_cast<std::size_t>(sprites::usedBytes(p.projectMode));
  int n = 0;
  for (std::size_t offset = 0; offset < raw.size(); offset += stride, ++n) {
    const std::size_t index = static_cast<std::size_t>(at + n);
    if (index >= p.sprites.size()) {
      Sprite s;
      s.mode = sprites::spriteModeFor(p.projectMode, false);
      const BitmapLayout l = sprites::layout(s);
      s.width = l.widthBits;
      s.height = l.height;
      p.sprites.resize(index + 1, s);
    }
    Bytes d(used, 0);
    std::copy(raw.begin() + static_cast<std::ptrdiff_t>(offset),
              raw.begin() + static_cast<std::ptrdiff_t>(std::min(raw.size(), offset + used)), d.begin());
    p.sprites[index].data = d;
  }
  p.totalSprites = std::max(p.totalSprites, static_cast<std::int32_t>(p.sprites.size()));
  return n;
}

int importRawCharset(CharsetProject& p, const Bytes& raw, int at) {
  if (at < 0) return 0;
  const std::size_t bytes = static_cast<std::size_t>(charBytesForMode(p.mode));
  int n = 0;
  for (std::size_t offset = 0; offset < raw.size(); offset += bytes, ++n) {
    const std::size_t index = static_cast<std::size_t>(at + n);
    if (index >= p.chars.size()) break;
    Bytes d(bytes, 0);
    std::copy(raw.begin() + static_cast<std::ptrdiff_t>(offset),
              raw.begin() + static_cast<std::ptrdiff_t>(std::min(raw.size(), offset + bytes)), d.begin());
    p.chars[index].data = d;
  }
  return n;
}

}  // namespace c64
