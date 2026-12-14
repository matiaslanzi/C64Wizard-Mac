// Editor color schemes (see c64core/Theme.hpp).

#include "c64core/Theme.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace c64::theme {

namespace {
constexpr RoleInfo kRoles[kRoleCount] = {
    {"background", "Background", "Editor", false},
    {"text", "Text", "Editor", true},
    {"currentLine", "Current line", "Editor", false},
    {"selection", "Selection", "Editor", false},
    {"selectionText", "Selected text", "Editor", true},
    {"lineNumber", "Line numbers", "Editor", true},
    {"currentLineNumber", "Current line number", "Editor", true},
    {"gutter", "Gutter", "Editor", false},
    {"breakpoint", "Breakpoint", "Markers", false},
    {"debuggerLine", "Debugger line", "Markers", false},
    {"debuggerMarker", "Debugger arrow", "Markers", false},
    {"errorLine", "Error line", "Markers", false},
    {"errorMarker", "Error mark", "Markers", false},
    {"searchHit", "Search hit", "Markers", false},
    {"searchMarker", "Search mark", "Markers", false},
    {"mnemonic", "Mnemonics", "Assembler", true},
    {"illegal", "Undocumented opcodes", "Assembler", true},
    {"directive", "Directives (.byte, .macro)", "Assembler", true},
    {"preprocessor", "Preprocessor (#import)", "Assembler", true},
    {"function", "Macros and functions", "Assembler", true},
    {"number", "Numbers", "Assembler", true},
    {"string", "Strings", "Assembler", true},
    {"comment", "Comments", "Assembler", true},
    {"label", "Labels", "Assembler", true},
    {"basicKeyword", "BASIC keywords", "BASIC", true},
    {"basicLineNumber", "BASIC line numbers", "BASIC", true},
    {"controlCode", "Control codes {clr}", "BASIC", true},
};

std::vector<Scheme> makeBuiltIns() {
  std::vector<Scheme> v;
  {
    Scheme s{"light", "Light", Appearance::Light, "", {}, true};
    s[Role::Background] = {{0xFF, 0xFF, 0xFF}, false, false};
    s[Role::Text] = {{0x1E, 0x1E, 0x1E}, false, false};
    s[Role::CurrentLine] = {{0xEE, 0xF2, 0xF8}, false, false};
    s[Role::Selection] = {{0xB4, 0xD5, 0xFE}, false, false};
    s[Role::SelectionText] = {{0x00, 0x00, 0x00}, false, false};
    s[Role::LineNumber] = {{0x7A, 0x7A, 0x7A}, false, false};
    s[Role::CurrentLineNumber] = {{0x1E, 0x1E, 0x1E}, false, false};
    s[Role::Gutter] = {{0xF3, 0xF3, 0xF3}, false, false};
    s[Role::Breakpoint] = {{0xD2, 0x1E, 0x1E}, false, false};
    s[Role::DebuggerLine] = {{0xFF, 0xE6, 0x80}, false, false};
    s[Role::DebuggerMarker] = {{0x9A, 0x6A, 0x00}, false, false};
    s[Role::ErrorLine] = {{0xFF, 0xE0, 0xE0}, false, false};
    s[Role::ErrorMarker] = {{0xD2, 0x1E, 0x1E}, false, false};
    s[Role::SearchHit] = {{0xFF, 0xD9, 0x66}, false, false};
    s[Role::SearchMarker] = {{0xB8, 0x5C, 0x00}, false, false};
    s[Role::Mnemonic] = {{0x1F, 0x5F, 0xBF}, true, false};
    s[Role::Illegal] = {{0xB8, 0x33, 0x6A}, true, false};
    s[Role::Directive] = {{0x8A, 0x2B, 0xB8}, false, false};
    s[Role::Preprocessor] = {{0x9A, 0x4A, 0x22}, false, false};
    s[Role::Function] = {{0x00, 0x75, 0x75}, false, false};
    s[Role::Number] = {{0xA8, 0x43, 0x00}, false, false};
    s[Role::String] = {{0xB0, 0x20, 0x20}, false, false};
    s[Role::Comment] = {{0x6E, 0x6E, 0x6E}, false, true};
    s[Role::Label] = {{0x00, 0x70, 0x30}, true, false};
    s[Role::BasicKeyword] = {{0x1F, 0x5F, 0xBF}, true, false};
    s[Role::BasicLineNumber] = {{0x6E, 0x6E, 0x6E}, true, false};
    s[Role::ControlCode] = {{0x8A, 0x2B, 0xB8}, true, false};
    v.push_back(s);
  }
  {
    Scheme s{"dark", "Dark", Appearance::Dark, "", {}, true};
    s[Role::Background] = {{0x1E, 0x1E, 0x1E}, false, false};
    s[Role::Text] = {{0xD4, 0xD4, 0xD4}, false, false};
    s[Role::CurrentLine] = {{0x2A, 0x2D, 0x2E}, false, false};
    s[Role::Selection] = {{0x26, 0x4F, 0x78}, false, false};
    s[Role::SelectionText] = {{0xFF, 0xFF, 0xFF}, false, false};
    s[Role::LineNumber] = {{0x85, 0x85, 0x85}, false, false};
    s[Role::CurrentLineNumber] = {{0xC6, 0xC6, 0xC6}, false, false};
    s[Role::Gutter] = {{0x25, 0x25, 0x26}, false, false};
    s[Role::Breakpoint] = {{0xF1, 0x4C, 0x4C}, false, false};
    s[Role::DebuggerLine] = {{0x3F, 0x37, 0x12}, false, false};
    s[Role::DebuggerMarker] = {{0xFF, 0xCC, 0x00}, false, false};
    s[Role::ErrorLine] = {{0x4B, 0x1F, 0x1F}, false, false};
    s[Role::ErrorMarker] = {{0xF1, 0x4C, 0x4C}, false, false};
    s[Role::SearchHit] = {{0x4A, 0x30, 0x10}, false, false};
    s[Role::SearchMarker] = {{0xFF, 0x96, 0x32}, false, false};
    s[Role::Mnemonic] = {{0x56, 0x9C, 0xD6}, true, false};
    s[Role::Illegal] = {{0xE0, 0x7A, 0x7A}, true, false};
    s[Role::Directive] = {{0xC5, 0x86, 0xC0}, false, false};
    s[Role::Preprocessor] = {{0xD7, 0xBA, 0x7D}, false, false};
    s[Role::Function] = {{0x4E, 0xC9, 0xB0}, false, false};
    s[Role::Number] = {{0xB5, 0xCE, 0xA8}, false, false};
    s[Role::String] = {{0xCE, 0x91, 0x78}, false, false};
    s[Role::Comment] = {{0x7F, 0xA8, 0x6A}, false, true};
    s[Role::Label] = {{0xDC, 0xDC, 0xAA}, true, false};
    s[Role::BasicKeyword] = {{0x56, 0x9C, 0xD6}, true, false};
    s[Role::BasicLineNumber] = {{0x9A, 0x9A, 0x9A}, true, false};
    s[Role::ControlCode] = {{0xC5, 0x86, 0xC0}, true, false};
    v.push_back(s);
  }
  {
    Scheme s{"c64", "C64", Appearance::Dark, "C64 (ROM)", {}, true};
    s[Role::Background] = {{0x35, 0x28, 0x79}, false, false};
    s[Role::Text] = {{0xB4, 0xAC, 0xF6}, false, false};
    s[Role::CurrentLine] = {{0x3F, 0x33, 0x88}, false, false};
    s[Role::Selection] = {{0x6C, 0x5E, 0xB5}, false, false};
    s[Role::SelectionText] = {{0xFF, 0xFF, 0xFF}, false, false};
    s[Role::LineNumber] = {{0x9A, 0x92, 0xD8}, false, false};
    s[Role::CurrentLineNumber] = {{0xFF, 0xFF, 0xFF}, false, false};
    s[Role::Gutter] = {{0x2C, 0x21, 0x6A}, false, false};
    s[Role::Breakpoint] = {{0xFF, 0x70, 0x70}, false, false};
    s[Role::DebuggerLine] = {{0x4A, 0x42, 0x10}, false, false};
    s[Role::DebuggerMarker] = {{0xB8, 0xC7, 0x6F}, false, false};
    s[Role::ErrorLine] = {{0x6A, 0x2A, 0x40}, false, false};
    s[Role::ErrorMarker] = {{0xFF, 0x70, 0x70}, false, false};
    s[Role::SearchHit] = {{0x1F, 0x16, 0x50}, false, false};
    s[Role::SearchMarker] = {{0xB8, 0xC7, 0x6F}, false, false};
    s[Role::Mnemonic] = {{0xFF, 0xFF, 0xFF}, true, false};
    s[Role::Illegal] = {{0xFF, 0x9A, 0x8A}, true, false};
    s[Role::Directive] = {{0x9A, 0xD2, 0x84}, false, false};
    s[Role::Preprocessor] = {{0x70, 0xD0, 0xE0}, false, false};
    s[Role::Function] = {{0x70, 0xD0, 0xE0}, false, false};
    s[Role::Number] = {{0xB8, 0xC7, 0x6F}, false, false};
    s[Role::String] = {{0x9A, 0xD2, 0x84}, false, false};
    s[Role::Comment] = {{0xC0, 0xC0, 0xD8}, false, false};
    s[Role::Label] = {{0x70, 0xD0, 0xE0}, true, false};
    s[Role::BasicKeyword] = {{0xFF, 0xFF, 0xFF}, true, false};
    s[Role::BasicLineNumber] = {{0xB4, 0xAC, 0xF6}, true, false};
    s[Role::ControlCode] = {{0xB8, 0xC7, 0x6F}, true, false};
    v.push_back(s);
  }
  {
    Scheme s{"solarizedLight", "Solarized Light", Appearance::Light, "", {}, true};
    s[Role::Background] = {{0xFD, 0xF6, 0xE3}, false, false};
    s[Role::Text] = {{0x07, 0x36, 0x42}, false, false};
    s[Role::CurrentLine] = {{0xEE, 0xE8, 0xD5}, false, false};
    s[Role::Selection] = {{0xD3, 0xCB, 0xB4}, false, false};
    s[Role::SelectionText] = {{0x00, 0x2B, 0x36}, false, false};
    s[Role::LineNumber] = {{0x65, 0x7B, 0x83}, false, false};
    s[Role::CurrentLineNumber] = {{0x07, 0x36, 0x42}, false, false};
    s[Role::Gutter] = {{0xEE, 0xE8, 0xD5}, false, false};
    s[Role::Breakpoint] = {{0xDC, 0x32, 0x2F}, false, false};
    s[Role::DebuggerLine] = {{0xF5, 0xE2, 0xA8}, false, false};
    s[Role::DebuggerMarker] = {{0x8A, 0x68, 0x00}, false, false};
    s[Role::ErrorLine] = {{0xF8, 0xDC, 0xD2}, false, false};
    s[Role::ErrorMarker] = {{0xDC, 0x32, 0x2F}, false, false};
    s[Role::SearchHit] = {{0xF0, 0xD8, 0x90}, false, false};
    s[Role::SearchMarker] = {{0xB0, 0x3F, 0x10}, false, false};
    s[Role::Mnemonic] = {{0x1F, 0x6F, 0xAF}, true, false};
    s[Role::Illegal] = {{0xC0, 0x2C, 0x6A}, true, false};
    s[Role::Directive] = {{0x5C, 0x61, 0xB4}, false, false};
    s[Role::Preprocessor] = {{0xA8, 0x40, 0x12}, false, false};
    s[Role::Function] = {{0x1A, 0x7F, 0x78}, false, false};
    s[Role::Number] = {{0x8A, 0x68, 0x00}, false, false};
    s[Role::String] = {{0x1A, 0x7F, 0x78}, false, false};
    s[Role::Comment] = {{0x52, 0x66, 0x6C}, false, true};
    s[Role::Label] = {{0x5F, 0x73, 0x00}, true, false};
    s[Role::BasicKeyword] = {{0x1F, 0x6F, 0xAF}, true, false};
    s[Role::BasicLineNumber] = {{0x65, 0x7B, 0x83}, true, false};
    s[Role::ControlCode] = {{0x5C, 0x61, 0xB4}, true, false};
    v.push_back(s);
  }
  {
    Scheme s{"solarizedDark", "Solarized Dark", Appearance::Dark, "", {}, true};
    s[Role::Background] = {{0x00, 0x2B, 0x36}, false, false};
    s[Role::Text] = {{0x93, 0xA1, 0xA1}, false, false};
    s[Role::CurrentLine] = {{0x07, 0x36, 0x42}, false, false};
    s[Role::Selection] = {{0x27, 0x4F, 0x5A}, false, false};
    s[Role::SelectionText] = {{0xFD, 0xF6, 0xE3}, false, false};
    s[Role::LineNumber] = {{0x70, 0x83, 0x87}, false, false};
    s[Role::CurrentLineNumber] = {{0x93, 0xA1, 0xA1}, false, false};
    s[Role::Gutter] = {{0x07, 0x36, 0x42}, false, false};
    s[Role::Breakpoint] = {{0xF0, 0x52, 0x4F}, false, false};
    s[Role::DebuggerLine] = {{0x33, 0x30, 0x0E}, false, false};
    s[Role::DebuggerMarker] = {{0xB5, 0x89, 0x00}, false, false};
    s[Role::ErrorLine] = {{0x4A, 0x1F, 0x24}, false, false};
    s[Role::ErrorMarker] = {{0xF0, 0x52, 0x4F}, false, false};
    s[Role::SearchHit] = {{0x3A, 0x2E, 0x08}, false, false};
    s[Role::SearchMarker] = {{0xCB, 0x4B, 0x16}, false, false};
    s[Role::Mnemonic] = {{0x3A, 0x9A, 0xE0}, true, false};
    s[Role::Illegal] = {{0xE8, 0x60, 0x9A}, true, false};
    s[Role::Directive] = {{0x8A, 0x8F, 0xE0}, false, false};
    s[Role::Preprocessor] = {{0xE0, 0x6A, 0x30}, false, false};
    s[Role::Function] = {{0x2A, 0xA1, 0x98}, false, false};
    s[Role::Number] = {{0xC2, 0x9A, 0x10}, false, false};
    s[Role::String] = {{0x2A, 0xA1, 0x98}, false, false};
    s[Role::Comment] = {{0x8F, 0xA0, 0xA0}, false, true};
    s[Role::Label] = {{0x85, 0x99, 0x00}, true, false};
    s[Role::BasicKeyword] = {{0x3A, 0x9A, 0xE0}, true, false};
    s[Role::BasicLineNumber] = {{0x7E, 0x90, 0x94}, true, false};
    s[Role::ControlCode] = {{0x8A, 0x8F, 0xE0}, true, false};
    v.push_back(s);
  }
  {
    Scheme s{"monokai", "Monokai", Appearance::Dark, "", {}, true};
    s[Role::Background] = {{0x27, 0x28, 0x22}, false, false};
    s[Role::Text] = {{0xF8, 0xF8, 0xF2}, false, false};
    s[Role::CurrentLine] = {{0x33, 0x34, 0x2C}, false, false};
    s[Role::Selection] = {{0x49, 0x48, 0x3E}, false, false};
    s[Role::SelectionText] = {{0xF8, 0xF8, 0xF2}, false, false};
    s[Role::LineNumber] = {{0x90, 0x90, 0x8A}, false, false};
    s[Role::CurrentLineNumber] = {{0xF8, 0xF8, 0xF2}, false, false};
    s[Role::Gutter] = {{0x2E, 0x2F, 0x28}, false, false};
    s[Role::Breakpoint] = {{0xF9, 0x26, 0x72}, false, false};
    s[Role::DebuggerLine] = {{0x41, 0x3A, 0x18}, false, false};
    s[Role::DebuggerMarker] = {{0xE6, 0xDB, 0x74}, false, false};
    s[Role::ErrorLine] = {{0x4F, 0x22, 0x30}, false, false};
    s[Role::ErrorMarker] = {{0xF9, 0x26, 0x72}, false, false};
    s[Role::SearchHit] = {{0x4A, 0x3E, 0x14}, false, false};
    s[Role::SearchMarker] = {{0xFD, 0x97, 0x1F}, false, false};
    s[Role::Mnemonic] = {{0xFF, 0x4F, 0x8B}, true, false};
    s[Role::Illegal] = {{0xFD, 0x5F, 0xF0}, true, false};
    s[Role::Directive] = {{0x66, 0xD9, 0xEF}, false, false};
    s[Role::Preprocessor] = {{0xFD, 0x97, 0x1F}, false, false};
    s[Role::Function] = {{0xA6, 0xE2, 0x2E}, false, false};
    s[Role::Number] = {{0xAE, 0x81, 0xFF}, false, false};
    s[Role::String] = {{0xE6, 0xDB, 0x74}, false, false};
    s[Role::Comment] = {{0xAA, 0xA4, 0x8A}, false, true};
    s[Role::Label] = {{0xA6, 0xE2, 0x2E}, true, false};
    s[Role::BasicKeyword] = {{0xFF, 0x4F, 0x8B}, true, false};
    s[Role::BasicLineNumber] = {{0x9C, 0x9C, 0x96}, true, false};
    s[Role::ControlCode] = {{0xAE, 0x81, 0xFF}, true, false};
    v.push_back(s);
  }
  return v;
}

double luminance(Rgb c) {
  auto ch = [](std::uint8_t v) {
    const double s = v / 255.0;
    return s <= 0.03928 ? s / 12.92 : std::pow((s + 0.055) / 1.055, 2.4);
  };
  return 0.2126 * ch(c.r) + 0.7152 * ch(c.g) + 0.0722 * ch(c.b);
}

int hexDigit(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}
}  // namespace

const RoleInfo& info(Role role) { return kRoles[std::clamp(static_cast<int>(role), 0, kRoleCount - 1)]; }

std::optional<Role> roleFromKey(std::string_view key) {
  for (int i = 0; i < kRoleCount; ++i)
    if (key == kRoles[i].key) return static_cast<Role>(i);
  return std::nullopt;
}

std::string toHex(Rgb c) {
  char buf[8];
  std::snprintf(buf, sizeof buf, "#%02x%02x%02x", c.r, c.g, c.b);
  return buf;
}

std::optional<Rgb> parseHex(std::string_view t) {
  if (!t.empty() && t.front() == '#') t.remove_prefix(1);
  if (t.size() != 3 && t.size() != 6) return std::nullopt;
  int d[6];
  for (std::size_t i = 0; i < t.size(); ++i)
    if ((d[i] = hexDigit(t[i])) < 0) return std::nullopt;
  if (t.size() == 3) return Rgb{std::uint8_t(d[0] * 17), std::uint8_t(d[1] * 17), std::uint8_t(d[2] * 17)};
  return Rgb{std::uint8_t(d[0] * 16 + d[1]), std::uint8_t(d[2] * 16 + d[3]), std::uint8_t(d[4] * 16 + d[5])};
}

const std::vector<Scheme>& builtIns() {
  static const std::vector<Scheme> v = makeBuiltIns();
  return v;
}

const Scheme* builtIn(std::string_view id) {
  for (const auto& s : builtIns())
    if (s.id == id) return &s;
  return nullptr;
}

LoadResult fromJson(std::string_view text) {
  LoadResult r;
  nlohmann::json j;
  try {
    j = nlohmann::json::parse(text);
  } catch (const nlohmann::json::parse_error& e) {
    r.error = std::string("not valid JSON: ") + e.what();
    return r;
  }
  if (!j.is_object()) {
    r.error = "not a color scheme (the file isn't a JSON object)";
    return r;
  }
  if (j.contains("format") && j["format"] != "c64wizard-color-scheme") {
    r.error = "not a color scheme (format is " + j["format"].dump() + ")";
    return r;
  }
  if (!j.contains("colors") || !j["colors"].is_object()) {
    r.error = "not a color scheme (no \"colors\" object)";
    return r;
  }
  Scheme s;
  const std::string app = j.value("appearance", std::string("light"));
  if (app != "light" && app != "dark") r.warnings.push_back("appearance \"" + app + "\" isn't light or dark; using light");
  s.appearance = app == "dark" ? Appearance::Dark : Appearance::Light;
  // roles left out: from the built-in scheme of the same appearance
  s.styles = builtIn(s.appearance == Appearance::Dark ? "dark" : "light")->styles;
  if (j.contains("name") && j["name"].is_string()) s.name = j["name"].get<std::string>();
  if (j.contains("font") && j["font"].is_string()) s.font = j["font"].get<std::string>();
  for (const auto& [key, value] : j["colors"].items()) {
    const auto role = roleFromKey(key);
    if (!role) {
      r.warnings.push_back("unknown color \"" + key + "\" (ignored)");
      continue;
    }
    Style& st = s[*role];
    const nlohmann::json* color = &value;
    if (value.is_object()) {
      if (!value.contains("color")) {
        r.error = "\"" + key + "\" has no \"color\"";
        return r;
      }
      color = &value["color"];
      if (value.contains("bold")) st.bold = value["bold"].is_boolean() && value["bold"].get<bool>();
      if (value.contains("italic")) st.italic = value["italic"].is_boolean() && value["italic"].get<bool>();
    }
    const auto rgb = color->is_string() ? parseHex(color->get<std::string>()) : std::nullopt;
    if (!rgb) {
      r.error = "\"" + key + "\" is not a color like \"#1e1e1e\" (" + color->dump() + ")";
      return r;
    }
    st.color = *rgb;
  }
  r.scheme = std::move(s);
  return r;
}

std::string toJson(const Scheme& s) {
  nlohmann::ordered_json j;
  j["format"] = "c64wizard-color-scheme";
  j["version"] = 1;
  j["name"] = s.name;
  j["appearance"] = s.appearance == Appearance::Dark ? "dark" : "light";
  j["font"] = s.font;
  nlohmann::ordered_json colors = nlohmann::ordered_json::object();
  for (int i = 0; i < kRoleCount; ++i) {
    const Style& st = s.styles[static_cast<std::size_t>(i)];
    if (kRoles[i].text) colors[kRoles[i].key] = {{"color", toHex(st.color)}, {"bold", st.bold}, {"italic", st.italic}};
    else colors[kRoles[i].key] = toHex(st.color);
  }
  j["colors"] = colors;
  return j.dump(2) + "\n";
}

double contrast(Rgb a, Rgb b) {
  const double la = luminance(a), lb = luminance(b);
  return (std::max(la, lb) + 0.05) / (std::min(la, lb) + 0.05);
}

std::vector<ContrastProblem> checkContrast(const Scheme& s) {
  std::vector<ContrastProblem> out;
  auto check = [&](Role fg, Role bg, double needed) {
    const double r = contrast(s[fg].color, s[bg].color);
    if (r + 1e-9 >= needed) return;
    char buf[160];
    std::snprintf(buf, sizeof buf, "%s on %s: %.1f:1, needs %.1f:1", info(fg).key, info(bg).key, r, needed);
    out.push_back({fg, bg, r, needed, buf});
  };
  using R = Role;
  for (R bg : {R::Background, R::CurrentLine, R::SearchHit, R::DebuggerLine, R::ErrorLine}) check(R::Text, bg, 4.5);
  check(R::Comment, R::Background, 4.5);
  check(R::Comment, R::CurrentLine, 4.5);
  check(R::SelectionText, R::Selection, 4.5);
  check(R::CurrentLineNumber, R::Gutter, 4.5);
  for (R fg : {R::Mnemonic, R::Illegal, R::Directive, R::Preprocessor, R::Function, R::Number, R::String, R::Label,
               R::BasicKeyword, R::BasicLineNumber, R::ControlCode})
    for (R bg : {R::Background, R::CurrentLine, R::SearchHit, R::DebuggerLine, R::ErrorLine}) check(fg, bg, 3.0);
  check(R::LineNumber, R::Gutter, 3.0);
  check(R::Breakpoint, R::Gutter, 3.0);
  check(R::DebuggerMarker, R::Gutter, 3.0);
  check(R::ErrorMarker, R::Background, 3.0);
  check(R::SearchMarker, R::Background, 3.0);
  return out;
}

}  // namespace c64::theme
