// Operations on grids of cells and their exports (see c64core/ScreenOps.hpp).

#include "c64core/ScreenOps.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio>

namespace c64 {

namespace {

std::string hexByte(int v) {
  char buf[8];
  std::snprintf(buf, sizeof buf, "$%02x", v & 0xFF);
  return buf;
}

// ".byte" lines of at most `perLine` values.
void byteLines(std::string& out, const Bytes& data, std::size_t perLine) {
  for (std::size_t i = 0; i < data.size(); i += perLine) {
    out += "  .byte ";
    for (std::size_t k = i; k < std::min(data.size(), i + perLine); ++k) {
      if (k > i) out += ',';
      out += hexByte(data[k]);
    }
    out += '\n';
  }
}

void label(std::string& out, const std::string& name, int value) {
  out += ".label " + name + " = " + std::to_string(value) + "\n";
}

}  // namespace

int screenCodeForChar(char32_t ch) {
  if (ch >= 'a' && ch <= 'z') ch = ch - 'a' + 'A';
  if (ch == '@') return 0;
  if (ch >= 'A' && ch <= 'Z') return static_cast<int>(ch - 'A' + 1);
  if (ch == '[') return 27;
  if (ch == U'£') return 28;
  if (ch == ']') return 29;
  if (ch >= ' ' && ch <= '?') return static_cast<int>(ch);   // space, punctuation, digits
  return -1;
}

void resizeScreen(CharScreen& screen, int width, int height) {
  width = std::clamp(width, 1, 1024);
  height = std::clamp(height, 1, 1024);
  screen.cells = cells::resized(screen.cells, screen.width, screen.height, width, height, makeCell(32, 1));
  screen.width = width;
  screen.height = height;
}

std::string charScreenKickAsm(const CharScreenProject& p, std::size_t index, const std::string& prefix, bool withCharset) {
  std::string out;
  if (index >= p.screens.size()) return out;
  const CharScreen& s = p.screens[index];
  out +=
      "// " + s.name + ", " + std::to_string(s.width) + "x" + std::to_string(s.height) + " characters, exported by C64Wizard\n";
  label(out, prefix + "_width", s.width);
  label(out, prefix + "_height", s.height);
  label(out, prefix + "_background", p.background);
  label(out, prefix + "_multicolor1", p.multicolor1);
  label(out, prefix + "_multicolor2", p.multicolor2);
  label(out, prefix + "_multicolor_mode", s.mode == TextMode::C64Multicolor ? 1 : 0);
  out += "\n" + prefix + "_screen:\n";
  byteLines(out, p.screenData(index), static_cast<std::size_t>(std::max(1, s.width)));
  out += "\n" + prefix + "_colors:\n";
  byteLines(out, p.colorData(index), static_cast<std::size_t>(std::max(1, s.width)));
  if (withCharset) {
    out += "\n" + prefix + "_charset:\n";
    byteLines(out, p.charset.bitmapData(0, static_cast<int>(p.charset.chars.size())), 8);
  }
  return out;
}

Bytes charScreenRaw(const CharScreenProject& p, std::size_t index) {
  Bytes out = p.screenData(index);
  const Bytes colors = p.colorData(index);
  out.insert(out.end(), colors.begin(), colors.end());
  return out;
}

void mapTileSize(const MapProject& p, int& width, int& height) {
  width = height = 1;
  for (const auto& t : p.tiles) {
    width = std::max(width, t.width);
    height = std::max(height, t.height);
  }
}

std::vector<std::uint32_t> mapCells(const MapProject& p, std::size_t index, int& width, int& height) {
  width = height = 0;
  if (index >= p.maps.size()) return {};
  const TileMap& m = p.maps[index];
  int tw = 1, th = 1;
  mapTileSize(p, tw, th);
  width = m.width * tw;
  height = m.height * th;
  std::vector<std::uint32_t> out(static_cast<std::size_t>(std::max(0, width * height)), makeCell(32, 0));
  for (int my = 0; my < m.height; ++my)
    for (int mx = 0; mx < m.width; ++mx) {
      const std::size_t mi = static_cast<std::size_t>(my * m.width + mx);
      if (mi >= m.tiles.size()) continue;
      const int ti = m.tiles[mi];
      if (ti < 0 || ti >= static_cast<int>(p.tiles.size())) continue;
      const MapTile& t = p.tiles[static_cast<std::size_t>(ti)];
      for (int y = 0; y < t.height; ++y)
        for (int x = 0; x < t.width; ++x) {
          const std::size_t ci = static_cast<std::size_t>(y * t.width + x);
          if (ci >= t.chars.size()) continue;
          out[static_cast<std::size_t>((my * th + y) * width + mx * tw + x)] = makeCell(t.chars[ci].character, t.chars[ci].color);
        }
    }
  return out;
}

std::string mapKickAsm(const MapProject& p, std::size_t index, const std::string& prefix) {
  std::string out;
  if (index >= p.maps.size()) return out;
  const TileMap& m = p.maps[index];
  int tw = 1, th = 1;
  mapTileSize(p, tw, th);
  out += "// " + m.name + ", " + std::to_string(m.width) + "x" + std::to_string(m.height) + " tiles of " + std::to_string(tw) +
         "x" + std::to_string(th) + " characters, exported by C64Wizard\n";
  label(out, prefix + "_width", m.width);
  label(out, prefix + "_height", m.height);
  label(out, prefix + "_tile_width", tw);
  label(out, prefix + "_tile_height", th);
  label(out, prefix + "_tile_count", static_cast<int>(p.tiles.size()));
  label(out, prefix + "_background", p.background);
  label(out, prefix + "_multicolor1", p.multicolor1);
  label(out, prefix + "_multicolor2", p.multicolor2);
  if (p.mode == TextMode::C64ECM || p.mode == TextMode::TEDECM) label(out, prefix + "_background4", p.bgColor4);
  // named tiles get a label with their number
  std::vector<std::string> used;
  for (std::size_t i = 0; i < p.tiles.size(); ++i) {
    std::string n;
    for (char c : p.tiles[i].name)
      n += std::isalnum(static_cast<unsigned char>(c)) ? static_cast<char>(std::tolower(static_cast<unsigned char>(c))) : '_';
    if (n.empty() || std::find(used.begin(), used.end(), n) != used.end()) continue;
    used.push_back(n);
    label(out, prefix + "_tile_" + n, static_cast<int>(i));
  }
  out += "\n" + prefix + "_map:\n";
  byteLines(out, p.mapData(index), static_cast<std::size_t>(std::max(1, m.width)));
  for (int y = 0; y < th; ++y)
    for (int x = 0; x < tw; ++x) {
      Bytes chars, colors;
      for (const auto& t : p.tiles) {
        const bool in = x < t.width && y < t.height && static_cast<std::size_t>(y * t.width + x) < t.chars.size();
        const MapTileChar c = in ? t.chars[static_cast<std::size_t>(y * t.width + x)] : MapTileChar{32, 0};
        chars.push_back(c.character);
        colors.push_back(c.color);
      }
      const std::string k = std::to_string(y * tw + x);
      out += "\n" + prefix + "_tile_chars_" + k + ":\n";
      byteLines(out, chars, 16);
      out += prefix + "_tile_colors_" + k + ":\n";
      byteLines(out, colors, 16);
    }
  return out;
}

}  // namespace c64
