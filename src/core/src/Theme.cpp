// Editor color schemes (see c64core/Theme.hpp).

#include "c64core/Theme.hpp"

#include "EmbeddedFiles.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <functional>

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

// The built-in schemes, in the order the app lists them: data/schemes/<id>.json.
constexpr const char* kBuiltInIds[] = {"light", "dark", "c64", "solarizedLight", "solarizedDark", "monokai"};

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

namespace {
using Styles = decltype(Scheme::styles);
// Reads a scheme; defaults gives the styles of the roles it leaves out.
LoadResult readScheme(std::string_view text, const std::function<Styles(Appearance)>& defaults) {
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
  s.styles = defaults(s.appearance);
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
}  // namespace

const std::vector<Scheme>& builtIns() {
  static const std::vector<Scheme> all = [] {
    std::vector<Scheme> list;
    for (const char* id : kBuiltInIds) {
      LoadResult r = readScheme(embedded::schemes(std::string(id) + ".json"), [](Appearance) { return Styles{}; });
      assert(r.scheme && r.warnings.empty());
      if (!r.scheme) continue;
      r.scheme->id = id;
      r.scheme->builtIn = true;
      list.push_back(std::move(*r.scheme));
    }
    return list;
  }();
  return all;
}

const Scheme* builtIn(std::string_view id) {
  for (const auto& s : builtIns())
    if (s.id == id) return &s;
  return nullptr;
}

LoadResult fromJson(std::string_view text) {
  // roles left out: from the built-in scheme of the same appearance
  return readScheme(text, [](Appearance a) { return builtIn(a == Appearance::Dark ? "dark" : "light")->styles; });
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
