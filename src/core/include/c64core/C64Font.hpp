#pragma once

// A TrueType font made from the C64 character ROM, so text editors can show source code in the
// C64's own letters. Each pixel becomes a square; at a size that is a multiple of 8 pixels (and
// without antialiasing) it draws exactly like the C64 screen.

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace c64::font {

// The 8 bytes of a character for a Unicode code point, from the ROM's upper/lower case set
// (second 2 KB): a-z, A-Z, digits, punctuation, £, ← and ↑. Characters the C64 lacks
// (\ ` { | } ~ _) get glyphs drawn in the same style. Empty if there is none.
std::optional<std::array<std::uint8_t, 8>> glyph(const std::vector<std::uint8_t>& chargen, char32_t codePoint);

// The code points the font covers, ascending.
std::vector<char32_t> codePoints();

// The whole font file (.ttf bytes). chargen must be the 4 KB character ROM.
std::vector<std::uint8_t> trueType(const std::vector<std::uint8_t>& chargen, const std::string& family);

}  // namespace c64::font
