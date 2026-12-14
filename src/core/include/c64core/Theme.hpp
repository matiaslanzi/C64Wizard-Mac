#pragma once

// Editor color schemes: the color roles, the built-in schemes, the JSON format of custom
// schemes and a contrast check (WCAG 2 ratios). Qt-free, so it is tested on its own.

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace c64::theme {

enum class Role : int {
  // the editor
  Background,
  Text,
  CurrentLine,
  Selection,
  SelectionText,
  LineNumber,
  CurrentLineNumber,
  Gutter,
  Breakpoint,
  DebuggerLine,
  DebuggerMarker,
  ErrorLine,
  ErrorMarker,
  SearchHit,
  SearchMarker,
  // Kick Assembler
  Mnemonic,
  Illegal,
  Directive,
  Preprocessor,
  Function,
  Number,
  String,
  Comment,
  Label,
  // BASIC (strings, numbers and REM use String, Number and Comment)
  BasicKeyword,
  BasicLineNumber,
  ControlCode,
  Count
};
constexpr int kRoleCount = static_cast<int>(Role::Count);

struct RoleInfo {
  const char* key;     // JSON key: "background", "basicKeyword", ...
  const char* label;   // shown in Preferences
  const char* group;   // "Editor", "Markers", "Assembler", "BASIC"
  bool text;           // a text color (bold / italic apply); false: a background or a mark
};
const RoleInfo& info(Role role);
std::optional<Role> roleFromKey(std::string_view key);

struct Rgb {
  std::uint8_t r = 0, g = 0, b = 0;
  bool operator==(const Rgb&) const = default;
};
std::string toHex(Rgb c);                              // "#1e1e1e"
std::optional<Rgb> parseHex(std::string_view text);    // "#1e1e1e" or "1E1E1E" (also "#abc")

struct Style {
  Rgb color;
  bool bold = false;
  bool italic = false;
  bool operator==(const Style&) const = default;
};

enum class Appearance { Light, Dark };   // the app appearance a scheme is made for

struct Scheme {
  std::string id;      // built-in key or the file's name without .json
  std::string name;    // shown in Preferences
  Appearance appearance = Appearance::Light;
  std::string font;    // suggested editor font ("C64 (ROM)"), empty: the system's fixed font
  std::array<Style, kRoleCount> styles{};
  bool builtIn = false;

  Style& operator[](Role r) { return styles[static_cast<std::size_t>(r)]; }
  const Style& operator[](Role r) const { return styles[static_cast<std::size_t>(r)]; }
};

// Light, Dark, C64, Solarized Light, Solarized Dark, Monokai, in that order
const std::vector<Scheme>& builtIns();
const Scheme* builtIn(std::string_view id);

// A custom scheme file:
//   {"format": "c64wizard-color-scheme", "version": 1, "name": "...", "appearance": "dark",
//    "font": "", "colors": {"background": "#1e1e1e", "comment": {"color": "#6a9955", "italic": true}}}
// Roles left out come from the built-in Light or Dark scheme (by "appearance").
struct LoadResult {
  std::optional<Scheme> scheme;          // empty when the file can't be used
  std::string error;                     // why not
  std::vector<std::string> warnings;     // unknown roles and the like, still loaded
};
LoadResult fromJson(std::string_view text);
std::string toJson(const Scheme& scheme);

// WCAG 2 contrast ratio, 1 (same) to 21 (black on white)
double contrast(Rgb a, Rgb b);

// Text and comments need 4.5:1 on the background, current line and marked lines; syntax colors
// and marks need 3:1. Returns every pair that falls short.
struct ContrastProblem {
  Role foreground, background;
  double ratio, needed;
  std::string message;   // "comment on currentLine: 3.9:1, needs 4.5:1"
};
std::vector<ContrastProblem> checkContrast(const Scheme& scheme);

}  // namespace c64::theme
