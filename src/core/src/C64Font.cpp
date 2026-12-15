// A TrueType font made from the C64 character ROM (see c64core/C64Font.hpp).

#include "c64core/C64Font.hpp"

#include <algorithm>
#include <map>

namespace c64::font {

namespace {
using Glyph = std::array<std::uint8_t, 8>;

// screen code in the upper/lower case set, or -1
int screenCode(char32_t cp) {
  if (cp >= 0x20 && cp <= 0x3f) return int(cp);
  if (cp == '@') return 0x00;
  if (cp >= 'a' && cp <= 'z') return int(cp - 'a' + 1);
  if (cp >= 'A' && cp <= 'Z') return int(cp - 'A' + 0x41);
  switch (cp) {
    case '[':
      return 0x1b;
    case U'£':
      return 0x1c;   // £
    case ']':
      return 0x1d;
    case '^':
    case U'↑':
      return 0x1e;   // ↑
    case U'←':
      return 0x1f;   // ←
    default:
      return -1;
  }
}

std::uint8_t mirror(std::uint8_t b) {
  std::uint8_t r = 0;
  for (int i = 0; i < 8; ++i)
    if (b & (1 << i)) r |= std::uint8_t(0x80 >> i);
  return r;
}

const std::map<char32_t, Glyph>& drawn() {
  static const std::map<char32_t, Glyph> m = {
      {'_', {0, 0, 0, 0, 0, 0, 0, 0xff}},
      {'|', {0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18}},
      {'`', {0x30, 0x18, 0x0c, 0, 0, 0, 0, 0}},
      {'~', {0, 0, 0x76, 0xdc, 0, 0, 0, 0}},
      {'{', {0x0e, 0x18, 0x18, 0x70, 0x18, 0x18, 0x0e, 0}},
      {'}', {0x70, 0x18, 0x18, 0x0e, 0x18, 0x18, 0x70, 0}},
  };
  return m;
}

struct Out {
  std::vector<std::uint8_t> b;
  void u8(unsigned v) { b.push_back(std::uint8_t(v)); }
  void u16(unsigned v) { u8(v >> 8), u8(v); }
  void i16(int v) { u16(unsigned(std::uint16_t(std::int16_t(v)))); }
  void u32(std::uint32_t v) { u16(v >> 16), u16(v & 0xffff); }
  void pad4() {
    while (b.size() % 4) u8(0);
  }
};

std::uint32_t checksum(const std::vector<std::uint8_t>& d) {
  std::uint32_t sum = 0;
  for (std::size_t i = 0; i < d.size(); i += 4) {
    std::uint32_t w = 0;
    for (std::size_t k = 0; k < 4; ++k) w = (w << 8) | (i + k < d.size() ? d[i + k] : 0);
    sum += w;
  }
  return sum;
}

constexpr int kEm = 1024, kPx = kEm / 8, kAscent = 7 * kPx, kDescent = kPx;

struct Rect {
  int x0, y0, x1, y1;
};   // font units, y up

std::vector<Rect> rects(const Glyph& g) {
  // runs per row, merged downwards while the next row has the same run
  std::vector<Rect> out;
  bool used[8][8] = {};
  for (int row = 0; row < 8; ++row)
    for (int x = 0; x < 8; ++x) {
      if (used[row][x] || !(g[std::size_t(row)] & (0x80 >> x))) continue;
      int x1 = x;
      while (x1 < 8 && !used[row][x1] && (g[std::size_t(row)] & (0x80 >> x1))) ++x1;
      auto sameRun = [&](int r) {
        if (r >= 8) return false;
        for (int c = x; c < x1; ++c)
          if (used[r][c] || !(g[std::size_t(r)] & (0x80 >> c))) return false;
        // only a run of exactly this extent
        if (x > 0 && (g[std::size_t(r)] & (0x80 >> (x - 1))) && !used[r][x - 1]) return false;
        if (x1 < 8 && (g[std::size_t(r)] & (0x80 >> x1)) && !used[r][x1]) return false;
        return true;
      };
      int row1 = row + 1;
      while (sameRun(row1)) ++row1;
      for (int r = row; r < row1; ++r)
        for (int c = x; c < x1; ++c) used[r][c] = true;
      out.push_back({x * kPx, (7 - row1) * kPx, x1 * kPx, (7 - row) * kPx});
    }
  return out;
}
}  // namespace

std::vector<char32_t> codePoints() {
  std::vector<char32_t> v;
  for (char32_t c = 0x20; c <= 0x7e; ++c) v.push_back(c);
  for (char32_t c : {U'£', U'←', U'↑'}) v.push_back(c);
  return v;
}

std::optional<Glyph> glyph(const std::vector<std::uint8_t>& chargen, char32_t cp, CharacterSet set) {
  if (chargen.size() < 4096) return std::nullopt;
  const std::size_t base = set == CharacterSet::UpperGraphics ? 0x000 : 0x800;
  auto rom = [&](int code) {
    Glyph g{};
    for (int i = 0; i < 8; ++i) g[std::size_t(i)] = chargen[base + std::size_t(code * 8 + i)];
    return g;
  };
  if (auto it = drawn().find(cp); it != drawn().end()) return it->second;
  if (cp == '\\') {   // the ROM's slash, mirrored
    Glyph g = rom(0x2f);
    for (auto& b : g) b = mirror(b);
    return g;
  }
  const int code = screenCode(cp);
  if (code < 0) return std::nullopt;
  return rom(code);
}

std::vector<std::uint8_t> trueType(const std::vector<std::uint8_t>& chargen, const std::string& family, CharacterSet set) {
  const std::vector<char32_t> cps = codePoints();
  const unsigned numGlyphs = unsigned(cps.size() + 1);

  // glyf and loca (glyph 0: an empty box)
  Out glyf;
  std::vector<std::uint32_t> loca{0};
  int maxPoints = 0, maxContours = 0;
  std::vector<int> lsb{kPx};
  auto addGlyph = [&](const std::vector<Rect>& rs) {
    if (!rs.empty()) {
      int xMin = kEm, yMin = kEm, xMax = -kEm, yMax = -kEm;
      for (const Rect& r : rs) {
        xMin = std::min(xMin, r.x0), yMin = std::min(yMin, r.y0);
        xMax = std::max(xMax, r.x1), yMax = std::max(yMax, r.y1);
      }
      glyf.i16(int(rs.size()));
      glyf.i16(xMin), glyf.i16(yMin), glyf.i16(xMax), glyf.i16(yMax);
      for (std::size_t i = 0; i < rs.size(); ++i) glyf.u16(unsigned(i * 4 + 3));
      glyf.u16(0);   // no instructions
      for (std::size_t i = 0; i < rs.size() * 4; ++i) glyf.u8(0x01);   // on-curve, 16-bit deltas
      int px = 0, py = 0;
      std::vector<std::pair<int, int>> pts;
      for (const Rect& r : rs)   // clockwise (y up): top-left, top-right, bottom-right, bottom-left
        for (auto p : {std::pair{r.x0, r.y1}, std::pair{r.x1, r.y1}, std::pair{r.x1, r.y0}, std::pair{r.x0, r.y0}})
          pts.push_back(p);
      for (auto [x, y] : pts) glyf.i16(x - px), px = x;
      for (auto [x, y] : pts) glyf.i16(y - py), py = y;
      glyf.pad4();
      maxPoints = std::max(maxPoints, int(rs.size() * 4));
      maxContours = std::max(maxContours, int(rs.size()));
      lsb.push_back(xMin);
    } else {
      lsb.push_back(0);
    }
    loca.push_back(std::uint32_t(glyf.b.size()));
  };
  {   // .notdef: a hollow box
    lsb.clear();
    std::vector<Rect> box{{kPx, 0, 7 * kPx, kPx},
                          {kPx, 5 * kPx, 7 * kPx, 6 * kPx},
                          {kPx, kPx, 2 * kPx, 5 * kPx},
                          {6 * kPx, kPx, 7 * kPx, 5 * kPx}};
    addGlyph(box);
  }
  for (char32_t cp : cps) addGlyph(rects(glyph(chargen, cp, set).value_or(Glyph{})));

  std::map<std::string, std::vector<std::uint8_t>> tables;

  {   // head
    Out t;
    t.u32(0x00010000), t.u32(0x00010000), t.u32(0), t.u32(0x5F0F3CF5);
    t.u16(0x000B), t.u16(kEm);
    for (int i = 0; i < 4; ++i) t.u32(0);   // created, modified
    t.i16(0), t.i16(-kDescent), t.i16(kEm), t.i16(kAscent);
    t.u16(0), t.u16(8), t.i16(2), t.i16(1), t.i16(0);
    tables["head"] = t.b;
  }
  {   // hhea
    Out t;
    t.u32(0x00010000), t.i16(kAscent), t.i16(-kDescent), t.i16(0), t.u16(kEm);
    t.i16(0), t.i16(0), t.i16(kEm), t.i16(1), t.i16(0), t.i16(0);
    for (int i = 0; i < 4; ++i) t.i16(0);
    t.i16(0), t.u16(numGlyphs);
    tables["hhea"] = t.b;
  }
  {   // maxp
    Out t;
    t.u32(0x00010000), t.u16(numGlyphs), t.u16(unsigned(maxPoints)), t.u16(unsigned(maxContours));
    t.u16(0), t.u16(0), t.u16(2);
    for (int i = 0; i < 8; ++i) t.u16(0);
    tables["maxp"] = t.b;
  }
  {   // OS/2, version 4
    Out t;
    t.u16(4), t.i16(kEm), t.u16(400), t.u16(5), t.u16(0);
    for (int v : {kEm / 2, kEm / 2, 0, kPx, kEm / 2, kEm / 2, 0, 3 * kPx, kPx, 4 * kPx}) t.i16(v);
    t.i16(0);   // sFamilyClass
    for (int v : {2, 0, 5, 9, 0, 0, 0, 0, 0, 0}) t.u8(unsigned(v));   // panose: monospaced
    t.u32(0x00000003), t.u32(0), t.u32(0), t.u32(0);   // Basic Latin, Latin-1
    for (char c : std::string("C64W")) t.u8(unsigned(c));
    t.u16(0x00C0);   // REGULAR | USE_TYPO_METRICS
    t.u16(0x20), t.u16(0x2191);
    t.i16(kAscent), t.i16(-kDescent), t.i16(0), t.u16(kAscent), t.u16(kDescent);
    t.u32(1), t.u32(0);
    t.i16(5 * kPx), t.i16(7 * kPx), t.u16(0), t.u16(0x20), t.u16(1);
    tables["OS/2"] = t.b;
  }
  {   // hmtx
    Out t;
    for (unsigned i = 0; i < numGlyphs; ++i) t.u16(kEm), t.i16(lsb[i]);
    tables["hmtx"] = t.b;
  }
  {   // cmap: format 4, one segment per run of consecutive code points
    struct Seg {
      unsigned start, end;
      int delta;
    };
    std::vector<Seg> segs;
    for (std::size_t i = 0; i < cps.size(); ++i) {
      const unsigned cp = unsigned(cps[i]), gid = unsigned(i + 1);
      if (!segs.empty() && segs.back().end + 1 == cp) segs.back().end = cp;
      else segs.push_back({cp, cp, int(gid) - int(cp)});
    }
    segs.push_back({0xffff, 0xffff, 1});
    const unsigned n = unsigned(segs.size());
    unsigned pow2 = 1, log2 = 0;
    while (pow2 * 2 <= n) pow2 *= 2, ++log2;
    Out sub;
    sub.u16(4), sub.u16(16 + n * 8), sub.u16(0);
    sub.u16(n * 2), sub.u16(pow2 * 2), sub.u16(log2), sub.u16(n * 2 - pow2 * 2);
    for (const Seg& s : segs) sub.u16(s.end);
    sub.u16(0);
    for (const Seg& s : segs) sub.u16(s.start);
    for (const Seg& s : segs) sub.u16(unsigned(std::uint16_t(s.delta)));
    for (std::size_t i = 0; i < n; ++i) sub.u16(0);
    Out t;
    t.u16(0), t.u16(1), t.u16(3), t.u16(1), t.u32(12);
    t.b.insert(t.b.end(), sub.b.begin(), sub.b.end());
    tables["cmap"] = t.b;
  }
  {   // name: Windows (UTF-16BE) and Mac (Roman) records
    const std::string ps = [&] {
      std::string s;
      for (char c : family)
        if (c != ' ' && c != '(' && c != ')') s += c;
      return s;
    }();
    const std::vector<std::pair<unsigned, std::string>> names = {
        {1, family}, {2, "Regular"}, {3, family + " Regular"}, {4, family}, {6, ps + "-Regular"}};
    Out strings;
    struct Rec {
      unsigned platform, encoding, language, id, length, offset;
    };
    std::vector<Rec> recs;
    for (auto [platform, encoding, language] : {std::tuple{1u, 0u, 0u}, std::tuple{3u, 1u, 0x409u}})
      for (const auto& [id, text] : names) {
        const unsigned off = unsigned(strings.b.size());
        for (char c : text) {
          if (platform == 3) strings.u8(0);
          strings.u8(unsigned(static_cast<unsigned char>(c)));
        }
        recs.push_back({platform, encoding, language, id, unsigned(strings.b.size()) - off, off});
      }
    Out t;
    t.u16(0), t.u16(unsigned(recs.size())), t.u16(unsigned(6 + recs.size() * 12));
    for (const Rec& r : recs)
      t.u16(r.platform), t.u16(r.encoding), t.u16(r.language), t.u16(r.id), t.u16(r.length), t.u16(r.offset);
    t.b.insert(t.b.end(), strings.b.begin(), strings.b.end());
    tables["name"] = t.b;
  }
  {   // post, version 3 (no glyph names), fixed pitch
    Out t;
    t.u32(0x00030000), t.u32(0), t.i16(-kPx), t.i16(kPx / 2), t.u32(1);
    for (int i = 0; i < 4; ++i) t.u32(0);
    tables["post"] = t.b;
  }
  {
    Out t;
    for (std::uint32_t o : loca) t.u32(o);
    tables["loca"] = t.b;
  }
  tables["glyf"] = glyf.b;

  // the file: offset table, table records (sorted by tag; std::map sorts by byte value), tables
  Out f;
  const unsigned n = unsigned(tables.size());
  unsigned pow2 = 1, log2 = 0;
  while (pow2 * 2 <= n) pow2 *= 2, ++log2;
  f.u32(0x00010000), f.u16(n), f.u16(pow2 * 16), f.u16(log2), f.u16(n * 16 - pow2 * 16);
  std::uint32_t offset = 12 + 16 * n;
  std::size_t headOffset = 0;
  for (const auto& [tag, data] : tables) {
    for (char c : tag) f.u8(unsigned(c));
    f.u32(checksum(data)), f.u32(offset), f.u32(std::uint32_t(data.size()));
    if (tag == "head") headOffset = offset;
    offset += std::uint32_t((data.size() + 3) / 4 * 4);
  }
  for (const auto& [tag, data] : tables) {
    f.b.insert(f.b.end(), data.begin(), data.end());
    f.pad4();
  }
  const std::uint32_t adjust = 0xB1B0AFBA - checksum(f.b);
  for (int i = 0; i < 4; ++i) f.b[headOffset + 8 + std::size_t(i)] = std::uint8_t(adjust >> (24 - 8 * i));
  return f.b;
}

}  // namespace c64::font
