// Links in source text (see c64core/SourceLinks.hpp).

#include "c64core/SourceLinks.hpp"

#include <cctype>
#include <algorithm>
#include <array>
#include <cstdio>
#include <string_view>

namespace c64::links {

namespace {
bool isHex(char c) { return std::isxdigit(static_cast<unsigned char>(c)) != 0; }
bool isDigit(char c) { return std::isdigit(static_cast<unsigned char>(c)) != 0; }
bool isNameChar(char c) { return std::isalnum(static_cast<unsigned char>(c)) != 0 || c == '_'; }

// the 56 documented 6502 mnemonics
constexpr std::array<std::string_view, 56> kLegal = {"ADC", "AND", "ASL", "BCC", "BCS", "BEQ", "BIT", "BMI", "BNE", "BPL",
                                                     "BRK", "BVC", "BVS", "CLC", "CLD", "CLI", "CLV", "CMP", "CPX", "CPY",
                                                     "DEC", "DEX", "DEY", "EOR", "INC", "INX", "INY", "JMP", "JSR", "LDA",
                                                     "LDX", "LDY", "LSR", "NOP", "ORA", "PHA", "PHP", "PLA", "PLP", "ROL",
                                                     "ROR", "RTI", "RTS", "SBC", "SEC", "SED", "SEI", "STA", "STX", "STY",
                                                     "TAX", "TAY", "TSX", "TXA", "TXS", "TYA"};
// the undocumented ones, under the names assemblers use for them (Kick Assembler's first)
constexpr std::array<std::string_view, 37> kIllegal = {"AHX", "ALR", "ANC", "ANC2", "ARR",  "AXS", "DCP", "ISC", "LAS",
                                                       "LAX", "RLA", "RRA", "SAX",  "SBC2", "SHX", "SHY", "SLO", "SRE",
                                                       "TAS", "XAA",   // Kick Assembler
                                                       "ANE", "ASO", "ASR", "DCM",  "HLT",  "INS", "ISB", "JAM", "KIL",
                                                       "LAE", "LSE", "LXA", "SBX",  "SHA",  "SHS", "SXA", "SYA"};

bool isLegalOpcode(const std::string& m) { return std::find(kLegal.begin(), kLegal.end(), m) != kLegal.end(); }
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

bool isIllegalOpcode(const std::string& mnemonic) {
  return std::find(kIllegal.begin(), kIllegal.end(), mnemonic) != kIllegal.end();
}

std::optional<std::string> opcodeAt(const std::string& line, int column) {
  const int n = static_cast<int>(line.size());
  auto at = [&](int i) { return i >= 0 && i < n ? line[static_cast<std::size_t>(i)] : '\0'; };
  auto isLetter = [](char c) { return std::isalpha(static_cast<unsigned char>(c)) != 0; };
  int i = 0;
  // the start of the statement: spaces, braces and labels ("loop:", "!loop:", "!:")
  for (;;) {
    while (at(i) == ' ' || at(i) == '\t' || at(i) == '{' || at(i) == '}') ++i;
    int e = i;
    if (at(e) == '!') ++e;
    while (isNameChar(at(e)) || (e > i && at(e) == '.')) ++e;
    if (e > i && at(e) == ':') {
      i = e + 1;
      continue;
    }
    break;
  }
  if (!isLetter(at(i))) return std::nullopt;
  int end = i;
  while (isNameChar(at(end))) ++end;
  // what follows a mnemonic: the end, a space, a size suffix ("lda.z"), a comment;
  // "inc:" is a label and "lda = 2" a symbol
  int next = end;
  while (at(next) == ' ' || at(next) == '\t') ++next;
  if (at(end) == ':' || at(next) == '=') return std::nullopt;
  if (column < i || column > end) return std::nullopt;
  std::string word = line.substr(static_cast<std::size_t>(i), static_cast<std::size_t>(end - i));
  for (char& c : word) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
  if (isLegalOpcode(word) || isIllegalOpcode(word)) return word;
  return std::nullopt;
}

std::string opcodeUrl(const std::string& mnemonic) {
  return std::string(kMemoryMapUrl) + (isIllegalOpcode(mnemonic) ? "#/opcodes/illegal" : "#/opcodes/legal");
}

}  // namespace c64::links
