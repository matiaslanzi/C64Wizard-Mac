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

// The ROM's two character sets.
// UpperLower (second 2 KB): a-z are lowercase letters, A-Z uppercase, as in a text editor.
// UpperGraphics (first 2 KB, the C64's power-on set): a-z show as uppercase letters and A-Z as
// the shifted graphics characters, which is how the C64 shows a BASIC listing whose text is in
// petcat's format (unshifted letters typed lowercase, shifted ones uppercase).
enum class CharacterSet { UpperLower, UpperGraphics };

// The 8 bytes of a character for a Unicode code point: a-z, A-Z, digits, punctuation, £, ←
// and ↑. Characters the C64 lacks (\ ` { | } ~ _) get glyphs drawn in the same style. Empty
// if there is none.
std::optional<std::array<std::uint8_t, 8>> glyph(const std::vector<std::uint8_t>& chargen, char32_t codePoint,
                                                 CharacterSet set = CharacterSet::UpperLower);

// The code points the font covers, ascending.
std::vector<char32_t> codePoints();

// The whole font file (.ttf bytes). chargen must be the 4 KB character ROM.
std::vector<std::uint8_t> trueType(const std::vector<std::uint8_t>& chargen, const std::string& family,
                                   CharacterSet set = CharacterSet::UpperLower);

}  // namespace c64::font
