// Links in source text (see c64core/SourceLinks.hpp).

#include "c64core/SourceLinks.hpp"

#include <cctype>
#include <cstdio>
#include <string_view>

namespace c64::links {

namespace {
bool isHex(char c) { return std::isxdigit(static_cast<unsigned char>(c)) != 0; }
bool isDigit(char c) { return std::isdigit(static_cast<unsigned char>(c)) != 0; }
bool isNameChar(char c) { return std::isalnum(static_cast<unsigned char>(c)) != 0 || c == '_'; }
}  // namespace

std::optional<std::string> urlAt(const std::string& line, int column) {
  const int n = static_cast<int>(line.size());
  for (int start = 0; start < n; ++start) {
    const std::string_view rest(line.data() + start, static_cast<std::size_t>(n - start));
    const bool web = rest.starts_with("http://") || rest.starts_with("https://");
    const bool www = rest.starts_with("www.");
    if (!web && !www) continue;
    if (start > 0 && (isNameChar(line[static_cast<std::size_t>(start - 1)]))) continue;   // "xhttp://", "awww."
    int end = start;
    // an address ends at a space, a quote or an angle bracket
    while (end < n && !std::isspace(static_cast<unsigned char>(line[static_cast<std::size_t>(end)])) &&
           std::string_view("\"'<>`").find(line[static_cast<std::size_t>(end)]) == std::string_view::npos)
      ++end;
    // punctuation that ends a sentence or closes a bracket around the address is not part of it
    while (end > start && std::string_view(".,;:!?)]}").find(line[static_cast<std::size_t>(end - 1)]) != std::string_view::npos)
      --end;
    const std::string url = line.substr(static_cast<std::size_t>(start), static_cast<std::size_t>(end - start));
    const bool bare = url == "http://" || url == "https://" || url == "www.";
    if (!bare && column >= start && column <= end) return www ? "https://" + url : url;
    start = end;
  }
  return std::nullopt;
}

std::optional<int> addressAt(const std::string& line, int column, bool basic) {
  const int n = static_cast<int>(line.size());
  auto at = [&](int i) { return i >= 0 && i < n ? line[static_cast<std::size_t>(i)] : '\0'; };
  int i = 0;
  if (basic) {   // the line number is not an address
    while (i < n && at(i) == ' ') ++i;
    while (i < n && isDigit(at(i))) ++i;
  }
  while (i < n) {
    int start = i, end = i, value = -1;
    const char prev = at(i - 1);
    if (at(i) == '$' && isHex(at(i + 1))) {
      end = i + 1;
      while (isHex(at(end))) ++end;
      if (end - start - 1 <= 4)
        value =
            std::stoi(line.substr(static_cast<std::size_t>(start + 1), static_cast<std::size_t>(end - start - 1)), nullptr, 16);
    } else if (at(i) == '0' && (at(i + 1) == 'x' || at(i + 1) == 'X') && isHex(at(i + 2)) && !isNameChar(prev)) {
      end = i + 2;
      while (isHex(at(end))) ++end;
      if (end - start - 2 <= 4)
        value =
            std::stoi(line.substr(static_cast<std::size_t>(start + 2), static_cast<std::size_t>(end - start - 2)), nullptr, 16);
    } else if (isDigit(at(i)) && (basic ? !isDigit(prev) && prev != '.' : !isNameChar(prev) && prev != '.' && prev != '%')) {
      end = i;
      while (isDigit(at(end))) ++end;
      if (end - start <= 5)
        value = std::stoi(line.substr(static_cast<std::size_t>(start), static_cast<std::size_t>(end - start)));
    } else {
      ++i;
      continue;
    }
    // "2x" or "$d020zz": part of a name, not a number; "#$10" is an immediate value
    if (isNameChar(at(end)) && !basic) value = -1;
    if (at(end) == '.' && isDigit(at(end + 1))) value = -1;   // 1.5
    if (prev == '#') value = -1;
    if (column >= start && column <= end) {
      if (value >= 0 && value <= 0xFFFF) return value;
      return std::nullopt;
    }
    i = end;
  }
  return std::nullopt;
}

std::string memoryMapUrl(int address) {
  char hex[8];
  std::snprintf(hex, sizeof hex, "%04X", static_cast<unsigned>(address) & 0xFFFFu);
  return std::string(kMemoryMapUrl) + "#/addr/" + hex;
}

}  // namespace c64::links
