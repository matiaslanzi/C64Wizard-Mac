#pragma once
// Operations on grids of cells (character screens, map tiles, maps) and the Kick Assembler
// exports of character screens and maps. Used by the character screen and map editors.

#include "c64core/Graphics.hpp"

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

namespace c64 {

// A character screen cell: low 16 bits character, high 16 bits color (as CharScreen::cells).
constexpr std::uint32_t makeCell(int character, int color) {
  return (static_cast<std::uint32_t>(color & 0xFFFF) << 16) | static_cast<std::uint32_t>(character & 0xFFFF);
}
constexpr int cellChar(std::uint32_t cell) { return static_cast<int>(cell & 0xFFFF); }
constexpr int cellColor(std::uint32_t cell) { return static_cast<int>(cell >> 16); }

namespace cells {

// All functions take the cells row by row; out-of-range coordinates are clipped.

// The rectangle between two corners (in any order): outline only, or filled.
template <class T>
void rectangle(std::vector<T>& c, int w, int h, int x0, int y0, int x1, int y1, const T& value, bool filled) {
  if (x0 > x1) std::swap(x0, x1);
  if (y0 > y1) std::swap(y0, y1);
  for (int y = std::max(0, y0); y <= std::min(h - 1, y1); ++y)
    for (int x = std::max(0, x0); x <= std::min(w - 1, x1); ++x)
      if (filled || x == x0 || x == x1 || y == y0 || y == y1) c[static_cast<std::size_t>(y * w + x)] = value;
}

// Flood fill: every cell connected (4 ways) to (x, y) that equals the start cell.
template <class T>
void floodFill(std::vector<T>& c, int w, int h, int x, int y, const T& value) {
  if (x < 0 || y < 0 || x >= w || y >= h) return;
  const T from = c[static_cast<std::size_t>(y * w + x)];
  if (from == value) return;
  std::vector<int> stack{y * w + x};
  while (!stack.empty()) {
    const int i = stack.back();
    stack.pop_back();
    if (!(c[static_cast<std::size_t>(i)] == from)) continue;
    c[static_cast<std::size_t>(i)] = value;
    const int cx = i % w, cy = i / w;
    if (cx > 0) stack.push_back(i - 1);
    if (cx < w - 1) stack.push_back(i + 1);
    if (cy > 0) stack.push_back(i - w);
    if (cy < h - 1) stack.push_back(i + w);
  }
}

// Shifts everything by (dx, dy), wrapping around the edges.
template <class T>
void shift(std::vector<T>& c, int w, int h, int dx, int dy) {
  if (w <= 0 || h <= 0) return;
  std::vector<T> out(c.size());
  for (int y = 0; y < h; ++y)
    for (int x = 0; x < w; ++x) {
      const int nx = ((x + dx) % w + w) % w, ny = ((y + dy) % h + h) % h;
      out[static_cast<std::size_t>(ny * w + nx)] = c[static_cast<std::size_t>(y * w + x)];
    }
  c = std::move(out);
}

// New size, keeping the top-left part; new cells get `fill`.
template <class T>
std::vector<T> resized(const std::vector<T>& c, int w, int h, int nw, int nh, const T& fill) {
  std::vector<T> out(static_cast<std::size_t>(std::max(0, nw) * std::max(0, nh)), fill);
  for (int y = 0; y < std::min(h, nh); ++y)
    for (int x = 0; x < std::min(w, nw); ++x) out[static_cast<std::size_t>(y * nw + x)] = c[static_cast<std::size_t>(y * w + x)];
  return out;
}

// The cells of a rectangle (clipped to the grid), and pasting such a block at (x, y).
template <class T>
std::vector<T> copyRect(const std::vector<T>& c, int w, int h, int x, int y, int bw, int bh) {
  std::vector<T> out;
  for (int yy = y; yy < y + bh; ++yy)
    for (int xx = x; xx < x + bw; ++xx)
      if (xx >= 0 && yy >= 0 && xx < w && yy < h) out.push_back(c[static_cast<std::size_t>(yy * w + xx)]);
      else out.push_back(T{});
  return out;
}

template <class T>
void pasteRect(std::vector<T>& c, int w, int h, int x, int y, const std::vector<T>& block, int bw, int bh) {
  for (int yy = 0; yy < bh; ++yy)
    for (int xx = 0; xx < bw; ++xx) {
      const int tx = x + xx, ty = y + yy;
      if (tx >= 0 && ty >= 0 && tx < w && ty < h && static_cast<std::size_t>(yy * bw + xx) < block.size())
        c[static_cast<std::size_t>(ty * w + tx)] = block[static_cast<std::size_t>(yy * bw + xx)];
    }
}

}  // namespace cells

// Screen codes for text typed into a screen (the text tool): @A-Z → 0-26, the
// digits and punctuation keep their PETSCII values, lowercase is folded to uppercase.
int screenCodeForChar(char32_t ch);

// Resizes a screen, keeping the top-left part; new cells are spaces in color 1, as C64
// Studio fills them ($010020).
void resizeScreen(CharScreen& screen, int width, int height);

// ---- character screen exports

// Kick Assembler source: labels for size and colors, then <prefix>_screen (screen RAM, a
// line per row), <prefix>_colors (color RAM) and, if asked, <prefix>_charset (8 bytes a char).
std::string charScreenKickAsm(const CharScreenProject& p, std::size_t screen, const std::string& prefix, bool withCharset);
// Raw: screen RAM bytes followed by color RAM bytes.
Bytes charScreenRaw(const CharScreenProject& p, std::size_t screen);

// ---- maps

// The largest tile size (in characters), at least 1x1.
void mapTileSize(const MapProject& p, int& width, int& height);
// The whole map as character cells: (map width * tile width) x (map height * tile height).
std::vector<std::uint32_t> mapCells(const MapProject& p, std::size_t map, int& width, int& height);
// Kick Assembler source: <prefix>_width/_height (tiles), _tile_width/_tile_height/_tile_count,
// <prefix>_map (a line per row of tile numbers) and, for every character position k in a tile
// (row by row), <prefix>_tile_chars_k / <prefix>_tile_colors_k with one byte per tile, so a
// 6502 program reads them with "lda prefix_tile_chars_0,x" (x = tile number).
std::string mapKickAsm(const MapProject& p, std::size_t map, const std::string& prefix);

}  // namespace c64
