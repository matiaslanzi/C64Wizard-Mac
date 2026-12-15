// Tests for the color schemes and the C64 font.

#include "c64core/C64Font.hpp"
#include "c64core/Theme.hpp"

#include <gtest/gtest.h>

#include <fstream>
#include <iterator>
#include <set>

using namespace c64::theme;

TEST(Theme, BuiltInSchemesAreComplete) {
  const auto& all = builtIns();
  ASSERT_EQ(all.size(), 6u);
  std::set<std::string> ids;
  for (const auto& s : all) {
    EXPECT_TRUE(ids.insert(s.id).second) << s.id;
    EXPECT_FALSE(s.name.empty());
    EXPECT_TRUE(s.builtIn);
    EXPECT_EQ(builtIn(s.id), &s);
    // every role has been given a color: no two roles left at the black default by accident
    int black = 0;
    for (const auto& st : s.styles) black += st.color == Rgb{0, 0, 0};
    EXPECT_LE(black, 1) << s.id;
  }
  EXPECT_EQ(all[0].id, "light");
  EXPECT_EQ(all[1].id, "dark");
  EXPECT_EQ(builtIn("c64")->font, "C64 (ROM)");
  EXPECT_EQ(builtIn("c64")->appearance, Appearance::Dark);
  // the C64 scheme uses the real blue background ($06)
  EXPECT_EQ(builtIn("c64")->styles[0].color, (Rgb{0x35, 0x28, 0x79}));
  EXPECT_EQ(builtIn("nope"), nullptr);
}

TEST(Theme, ContrastRatios) {
  EXPECT_NEAR(contrast({0, 0, 0}, {255, 255, 255}), 21.0, 1e-9);
  EXPECT_NEAR(contrast({0x77, 0x77, 0x77}, {255, 255, 255}), 4.48, 0.01);
  EXPECT_DOUBLE_EQ(contrast({10, 20, 30}, {10, 20, 30}), 1.0);
}

// Every built-in scheme must be readable: 4.5:1 for text and comments, 3:1 for syntax and marks.
TEST(Theme, BuiltInSchemesHaveEnoughContrast) {
  for (const auto& s : builtIns()) {
    const auto problems = checkContrast(s);
    for (const auto& p : problems) ADD_FAILURE() << s.id << ": " << p.message;
  }
}

TEST(Theme, ContrastCheckFindsProblems) {
  Scheme s = *builtIn("light");
  s[Role::Comment].color = {0xcc, 0xcc, 0xcc};
  s[Role::Number].color = {0xee, 0xee, 0xee};
  const auto problems = checkContrast(s);
  bool comment = false, number = false;
  for (const auto& p : problems) {
    comment |= p.foreground == Role::Comment && p.needed == 4.5;
    number |= p.foreground == Role::Number && p.needed == 3.0;
  }
  EXPECT_TRUE(comment);
  EXPECT_TRUE(number);
  EXPECT_NE(problems.front().message.find(":1, needs"), std::string::npos) << problems.front().message;
}

TEST(Theme, HexColors) {
  EXPECT_EQ(toHex({0x1e, 0x2f, 0xa0}), "#1e2fa0");
  EXPECT_EQ(parseHex("#1E2FA0"), (Rgb{0x1e, 0x2f, 0xa0}));
  EXPECT_EQ(parseHex("1e2fa0"), (Rgb{0x1e, 0x2f, 0xa0}));
  EXPECT_EQ(parseHex("#fa0"), (Rgb{0xff, 0xaa, 0x00}));
  EXPECT_FALSE(parseHex("#12345"));
  EXPECT_FALSE(parseHex("#gg0000"));
  EXPECT_FALSE(parseHex(""));
}

TEST(Theme, JsonRoundTripOfEveryBuiltIn) {
  for (const auto& s : builtIns()) {
    const std::string json = toJson(s);
    const auto r = fromJson(json);
    ASSERT_TRUE(r.scheme) << s.id << ": " << r.error;
    EXPECT_TRUE(r.warnings.empty());
    EXPECT_EQ(r.scheme->name, s.name);
    EXPECT_EQ(r.scheme->appearance, s.appearance);
    EXPECT_EQ(r.scheme->font, s.font);
    EXPECT_FALSE(r.scheme->builtIn);
    for (int i = 0; i < kRoleCount; ++i) {
      const Style& a = s.styles[std::size_t(i)];
      const Style& b = r.scheme->styles[std::size_t(i)];
      EXPECT_EQ(a.color, b.color) << s.id << " " << info(Role(i)).key;
      if (info(Role(i)).text) {   // only text colors carry bold/italic
        EXPECT_EQ(a.bold, b.bold) << s.id << " " << info(Role(i)).key;
        EXPECT_EQ(a.italic, b.italic) << s.id << " " << info(Role(i)).key;
      }
    }
  }
  EXPECT_NE(toJson(*builtIn("dark")).find("\"comment\": {\n      \"color\": \"#7fa86a\""), std::string::npos)
      << toJson(*builtIn("dark"));
}

TEST(Theme, JsonFillsMissingRolesFromItsAppearance) {
  const auto r = fromJson(R"({"format": "c64wizard-color-scheme", "version": 1, "name": "Mine",
      "appearance": "dark", "colors": {"background": "#000000", "comment": {"color": "#88aa88", "italic": false},
      "sparkles": "#ffffff"}})");
  ASSERT_TRUE(r.scheme) << r.error;
  EXPECT_EQ(r.scheme->name, "Mine");
  EXPECT_EQ((*r.scheme)[Role::Background].color, (Rgb{0, 0, 0}));
  EXPECT_EQ((*r.scheme)[Role::Comment].color, (Rgb{0x88, 0xaa, 0x88}));
  EXPECT_FALSE((*r.scheme)[Role::Comment].italic);
  EXPECT_EQ((*r.scheme)[Role::Text], (*builtIn("dark"))[Role::Text]);
  EXPECT_TRUE((*r.scheme)[Role::Mnemonic].bold);   // the dark scheme's
  ASSERT_EQ(r.warnings.size(), 1u);
  EXPECT_NE(r.warnings[0].find("sparkles"), std::string::npos);
}

TEST(Theme, BadJsonIsReportedNotCrashed) {
  for (const char* text :
       {"", "{", "[1,2]", "42", R"({"colors": 3})", R"({"name": "x"})", R"({"format": "something-else", "colors": {}})",
        R"({"colors": {"background": "blue"}})", R"({"colors": {"background": 12}})",
        R"({"colors": {"comment": {"italic": true}}})", R"({"colors": {"text": null}})"}) {
    const auto r = fromJson(text);
    EXPECT_FALSE(r.scheme) << text;
    EXPECT_FALSE(r.error.empty()) << text;
  }
  EXPECT_NE(fromJson(R"({"colors": {"background": "blue"}})").error.find("background"), std::string::npos);
  const auto odd = fromJson(R"({"appearance": "purple", "colors": {}})");
  ASSERT_TRUE(odd.scheme);
  EXPECT_EQ(odd.scheme->appearance, Appearance::Light);
  EXPECT_EQ(odd.warnings.size(), 1u);
}

// ------------------------------------------------------------------ the C64 font

namespace {
std::vector<std::uint8_t> chargen() {
  std::ifstream f(C64W_CHARGEN, std::ios::binary);
  return {std::istreambuf_iterator<char>(f), {}};
}
std::uint32_t be32(const std::vector<std::uint8_t>& d, std::size_t o) {
  return std::uint32_t(d[o]) << 24 | std::uint32_t(d[o + 1]) << 16 | std::uint32_t(d[o + 2]) << 8 | d[o + 3];
}
unsigned be16(const std::vector<std::uint8_t>& d, std::size_t o) { return unsigned(d[o]) << 8 | d[o + 1]; }
}  // namespace

TEST(C64Font, GlyphsComeFromTheLowercaseSet) {
  const auto rom = chargen();
  if (rom.empty()) GTEST_SKIP() << "no C64 character ROM (install VICE or set C64W_CHARGEN)";
  ASSERT_EQ(rom.size(), 4096u);
  auto romGlyph = [&](int code) {
    std::array<std::uint8_t, 8> g{};
    for (int i = 0; i < 8; ++i) g[std::size_t(i)] = rom[std::size_t(0x800 + code * 8 + i)];
    return g;
  };
  EXPECT_EQ(c64::font::glyph(rom, 'a'), romGlyph(1));
  EXPECT_EQ(c64::font::glyph(rom, 'A'), romGlyph(0x41));
  EXPECT_EQ(c64::font::glyph(rom, '@'), romGlyph(0));
  EXPECT_EQ(c64::font::glyph(rom, '0'), romGlyph(0x30));
  EXPECT_EQ(c64::font::glyph(rom, U'£'), romGlyph(0x1c));
  EXPECT_NE(c64::font::glyph(rom, 'a'), c64::font::glyph(rom, 'A'));
  // drawn in the same style: \ is the ROM's / mirrored
  const auto slash = *c64::font::glyph(rom, '/'), back = *c64::font::glyph(rom, '\\');
  for (int i = 0; i < 8; ++i) {
    std::uint8_t m = 0;
    for (int b = 0; b < 8; ++b)
      if (slash[std::size_t(i)] & (1 << b)) m |= std::uint8_t(0x80 >> b);
    EXPECT_EQ(back[std::size_t(i)], m);
  }
  for (char32_t c : c64::font::codePoints()) EXPECT_TRUE(c64::font::glyph(rom, c)) << unsigned(c);
  EXPECT_FALSE(c64::font::glyph(rom, U'é'));
  EXPECT_FALSE(c64::font::glyph({}, 'a'));
}

// The power-on set (first 2 KB) for BASIC listings: unshifted a-z are uppercase letters,
// shifted A-Z the graphics characters, the rest as in the other set.
TEST(C64Font, UpperGraphicsSetForBasic) {
  const auto rom = chargen();
  if (rom.empty()) GTEST_SKIP() << "no C64 character ROM (install VICE or set C64W_CHARGEN)";
  using c64::font::CharacterSet;
  auto romGlyph = [&](int code) {
    std::array<std::uint8_t, 8> g{};
    for (int i = 0; i < 8; ++i) g[std::size_t(i)] = rom[std::size_t(code * 8 + i)];
    return g;
  };
  EXPECT_EQ(c64::font::glyph(rom, 'a', CharacterSet::UpperGraphics), romGlyph(1));
  EXPECT_EQ(c64::font::glyph(rom, 'A', CharacterSet::UpperGraphics), romGlyph(0x41));
  // the C64 draws "a" here as the same uppercase A the other set has at "A"
  EXPECT_EQ(c64::font::glyph(rom, 'a', CharacterSet::UpperGraphics), c64::font::glyph(rom, 'A'));
  EXPECT_NE(c64::font::glyph(rom, 'A', CharacterSet::UpperGraphics), c64::font::glyph(rom, 'A'));   // a graphic
  EXPECT_EQ(c64::font::glyph(rom, '5', CharacterSet::UpperGraphics), c64::font::glyph(rom, '5'));
  EXPECT_EQ(c64::font::glyph(rom, '{', CharacterSet::UpperGraphics), c64::font::glyph(rom, '{'));   // drawn
  EXPECT_FALSE(c64::font::trueType(rom, "C64 ROM Graphics", CharacterSet::UpperGraphics).empty());
}

TEST(C64Font, TrueTypeFileIsWellFormed) {
  if (chargen().empty()) GTEST_SKIP() << "no C64 character ROM (install VICE or set C64W_CHARGEN)";
  const auto ttf = c64::font::trueType(chargen(), "C64 Test");
  ASSERT_GT(ttf.size(), 2000u);
  EXPECT_EQ(be32(ttf, 0), 0x00010000u);
  const unsigned n = be16(ttf, 4);
  EXPECT_EQ(n, 10u);
  std::string last;
  std::uint32_t sum = 0;
  for (std::size_t i = 0; i < ttf.size(); i += 4) sum += be32(ttf, i);
  EXPECT_EQ(ttf.size() % 4, 0u);
  EXPECT_EQ(sum, 0xB1B0AFBAu);   // with head's checkSumAdjustment
  std::size_t cmap = 0, loca = 0, glyf = 0;
  for (unsigned i = 0; i < n; ++i) {
    const std::size_t rec = 12 + i * 16;
    const std::string tag(ttf.begin() + long(rec), ttf.begin() + long(rec + 4));
    EXPECT_LT(last, tag);
    last = tag;
    const std::uint32_t off = be32(ttf, rec + 8), len = be32(ttf, rec + 12);
    EXPECT_LE(off + len, ttf.size()) << tag;
    if (tag != "head") {
      std::uint32_t cs = 0;
      for (std::uint32_t k = 0; k < len; k += 4) {
        std::uint32_t w = 0;
        for (std::uint32_t b = 0; b < 4; ++b) w = (w << 8) | (k + b < len ? ttf[off + k + b] : 0);
        cs += w;
      }
      EXPECT_EQ(cs, be32(ttf, rec + 4)) << tag;
    }
    if (tag == "cmap") cmap = off;
    if (tag == "loca") loca = off;
    if (tag == "glyf") glyf = off;
  }
  // cmap: 'A' maps to the glyph of 'A' (code point order, glyph 0 is .notdef)
  const std::size_t sub = cmap + be32(ttf, cmap + 8);
  ASSERT_EQ(be16(ttf, sub), 4u);
  const unsigned segX2 = be16(ttf, sub + 6);
  unsigned gid = 0;
  for (unsigned s = 0; s < segX2 / 2; ++s) {
    const unsigned end = be16(ttf, sub + 14 + s * 2), start = be16(ttf, sub + 16 + segX2 + s * 2);
    const unsigned delta = be16(ttf, sub + 16 + segX2 * 2 + s * 2);
    if ('A' >= start && 'A' <= end) gid = ('A' + delta) & 0xffff;
  }
  EXPECT_EQ(gid, unsigned('A' - 0x20 + 1));
  // the space has no outline, 'A' has some
  auto glyphLength = [&](unsigned g) { return be32(ttf, loca + (g + 1) * 4) - be32(ttf, loca + g * 4); };
  EXPECT_EQ(glyphLength(1), 0u);
  EXPECT_GT(glyphLength(gid), 0u);
  EXPECT_GT(glyf, 0u);
}
