// Debugger helpers without a UI (see c64core/DebugTools.hpp).

#include "c64core/DebugTools.hpp"

#include "c64core/DebugInfo.hpp"
#include "c64core/Disassembler.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio>

namespace c64 {

namespace {

bool isIdentStart(char c) { return std::isalpha(static_cast<unsigned char>(c)) || c == '_'; }
bool isIdentChar(char c) { return std::isalnum(static_cast<unsigned char>(c)) || c == '_' || c == '.'; }

std::string hex(unsigned value, int digits) {
  char buf[16];
  std::snprintf(buf, sizeof buf, "$%0*x", digits, value);
  return buf;
}

// A number at s[i]: $hex, 0xhex, %binary or decimal. Advances i.
std::optional<long> parseNumber(const std::string& s, std::size_t& i) {
  int base = 10;
  if (s[i] == '$') {
    base = 16;
    ++i;
  } else if (s[i] == '%') {
    base = 2;
    ++i;
  } else if (s[i] == '0' && i + 1 < s.size() && (s[i + 1] == 'x' || s[i + 1] == 'X')) {
    base = 16;
    i += 2;
  }
  const std::size_t start = i;
  long v = 0;
  while (i < s.size()) {
    const char c = static_cast<char>(std::tolower(static_cast<unsigned char>(s[i])));
    int d = -1;
    if (c >= '0' && c <= '9') d = c - '0';
    else if (c >= 'a' && c <= 'f') d = c - 'a' + 10;
    if (d < 0 || d >= base) break;
    v = v * base + d;
    if (v > 0xffffff) return std::nullopt;
    ++i;
  }
  if (i == start) return std::nullopt;
  return v;
}

std::string trim(const std::string& s) {
  const auto b = s.find_first_not_of(" \t");
  if (b == std::string::npos) return {};
  return s.substr(b, s.find_last_not_of(" \t") - b + 1);
}

}  // namespace

// ------------------------------------------------------------------ address expressions

std::optional<std::uint16_t> evaluateAddress(const std::string& text, const DebugInfo* info, std::string* error) {
  const std::string s = trim(text);
  auto fail = [&](const std::string& why) -> std::optional<std::uint16_t> {
    if (error) *error = why;
    return std::nullopt;
  };
  if (s.empty()) return fail("empty");
  std::size_t i = 0;
  long total = 0;
  int sign = 1;
  bool expectTerm = true;
  while (i < s.size()) {
    const char c = s[i];
    if (c == ' ' || c == '\t') {
      ++i;
      continue;
    }
    if (expectTerm) {
      long term = 0;
      if (isIdentStart(c)) {
        const std::size_t start = i;
        while (i < s.size() && isIdentChar(s[i])) ++i;
        const std::string name = s.substr(start, i - start);
        const auto a = info ? info->labelAddress(name) : std::nullopt;
        if (!a) return fail(info ? "unknown label \"" + name + "\"" : "no debug info for label \"" + name + "\"");
        term = *a;
      } else {
        auto n = parseNumber(s, i);
        if (!n) return fail("expected a number or a label at \"" + s.substr(i) + "\"");
        term = *n;
      }
      total += sign * term;
      expectTerm = false;
    } else {
      if (c != '+' && c != '-') return fail(std::string("unexpected \"") + c + "\"");
      sign = c == '+' ? 1 : -1;
      ++i;
      expectTerm = true;
    }
  }
  if (expectTerm) return fail("incomplete expression");
  if (total < 0 || total > 0xffff) return fail("address out of range");
  return static_cast<std::uint16_t>(total);
}

// ------------------------------------------------------------------ watches

const char* toString(WatchFormat f) {
  switch (f) {
    case WatchFormat::Hex:
      return "Hex";
    case WatchFormat::Petscii:
      return "PETSCII";
    case WatchFormat::Decimal:
      return "Decimal";
    case WatchFormat::Binary:
      return "Binary";
    case WatchFormat::Signed:
      return "Signed";
    case WatchFormat::ScreenCode:
      return "Screen code";
  }
  return "Hex";
}

int watchByteCount(const WatchEntry& w) { return std::clamp(w.sizeInBytes, 1, 256); }

char petsciiToAscii(std::uint8_t c) {
  if (c >= 0x20 && c <= 0x3f) return static_cast<char>(c);     // space, digits, punctuation
  if (c == 0x40) return '@';
  if (c >= 0x41 && c <= 0x5a) return static_cast<char>(c);     // A-Z (unshifted)
  if (c == 0x5b) return '[';
  if (c == 0x5d) return ']';
  if (c >= 0xc1 && c <= 0xda) return static_cast<char>(c - 0x80);   // shifted A-Z show as capitals
  return '.';
}

char screenCodeToAscii(std::uint8_t c) {
  c &= 0x7f;   // reverse video
  if (c == 0) return '@';
  if (c >= 1 && c <= 26) return static_cast<char>('A' + c - 1);
  if (c == 27) return '[';
  if (c == 29) return ']';
  if (c >= 0x20 && c <= 0x3f) return static_cast<char>(c);
  return '.';
}

std::string formatWatchValue(const WatchEntry& w, const Bytes& memory) {
  const auto format = static_cast<WatchFormat>(w.displayType);
  const int n = std::min<int>(watchByteCount(w), static_cast<int>(memory.size()));
  if (n <= 0) return "?";
  if (format == WatchFormat::Petscii || format == WatchFormat::ScreenCode) {
    std::string s;
    for (int i = 0; i < n; ++i)
      s += format == WatchFormat::Petscii ? petsciiToAscii(memory[static_cast<std::size_t>(i)])
                                          : screenCodeToAscii(memory[static_cast<std::size_t>(i)]);
    return n == 1 ? s : "\"" + s + "\"";
  }
  if (n <= 2 && !w.displayMemory) {
    unsigned v = memory[0];
    if (n == 2) v = w.bigEndian ? (memory[0] << 8 | memory[1]) : (memory[1] << 8 | memory[0]);
    const int bits = n * 8;
    switch (format) {
      case WatchFormat::Decimal:
        return std::to_string(v);
      case WatchFormat::Signed: {
        const int sv = static_cast<int>(v) - ((v & (1u << (bits - 1))) ? (1 << bits) : 0);
        return std::to_string(sv);
      }
      case WatchFormat::Binary: {
        std::string s = "%";
        for (int b = bits - 1; b >= 0; --b) {
          s += (v >> b) & 1 ? '1' : '0';
          if (b == 8) s += ' ';
        }
        return s;
      }
      default:
        return hex(v, n * 2);
    }
  }
  // a dump of all bytes
  std::string s;
  for (int i = 0; i < n; ++i) {
    if (i) s += ' ';
    const unsigned b = memory[static_cast<std::size_t>(i)];
    switch (format) {
      case WatchFormat::Decimal:
        s += std::to_string(b);
        break;
      case WatchFormat::Signed:
        s += std::to_string(static_cast<int>(static_cast<std::int8_t>(b)));
        break;
      case WatchFormat::Binary: {
        for (int bit = 7; bit >= 0; --bit) s += (b >> bit) & 1 ? '1' : '0';
        break;
      }
      default: {
        char buf[4];
        std::snprintf(buf, sizeof buf, "%02x", b);
        s += buf;
      }
    }
  }
  return s;
}

// ------------------------------------------------------------------ conditions

const char* toString(CompareOp op) {
  switch (op) {
    case CompareOp::Equal:
      return "==";
    case CompareOp::NotEqual:
      return "!=";
    case CompareOp::Less:
      return "<";
    case CompareOp::Greater:
      return ">";
    case CompareOp::LessEqual:
      return "<=";
    case CompareOp::GreaterEqual:
      return ">=";
  }
  return "==";
}

std::string buildCondition(const std::string& left, CompareOp op, int value) {
  const unsigned v = static_cast<unsigned>(std::clamp(value, 0, 0xffff));
  return trim(left) + " " + toString(op) + " " + hex(v, v > 0xff ? 4 : 2);
}

std::optional<std::string> toViceCondition(const std::string& condition, const DebugInfo* info, std::string* error) {
  static const char* kRegisters[] = {"A", "X", "Y", "PC", "SP", "FL", "RL", "CY"};
  auto fail = [&](const std::string& why) -> std::optional<std::string> {
    if (error) *error = why;
    return std::nullopt;
  };
  const std::string& s = condition;
  std::string out;
  std::size_t i = 0;
  while (i < s.size()) {
    const char c = s[i];
    if (c == ' ' || c == '\t') {
      out += ' ';
      ++i;
      continue;
    }
    if (c == '@') {   // memory read: @label, @$addr, @bank:label, @bank:$addr, @bank:(expr)
      ++i;
      std::string bank = "cpu";
      const std::size_t colon = s.find(':', i);
      if (colon != std::string::npos) {
        bool word = colon > i;
        for (std::size_t k = i; k < colon; ++k) word = word && std::isalnum(static_cast<unsigned char>(s[k]));
        if (word) {
          bank = s.substr(i, colon - i);
          i = colon + 1;
        }
      }
      out += "@" + bank + ":";
      if (i < s.size() && s[i] == '(') continue;   // dereference: the expression follows as usual
      if (i < s.size() && isIdentStart(s[i])) {
        const std::size_t start = i;
        while (i < s.size() && isIdentChar(s[i])) ++i;
        const std::string name = s.substr(start, i - start);
        const auto a = info ? info->labelAddress(name) : std::nullopt;
        if (!a) return fail("unknown label \"" + name + "\"");
        out += hex(*a, 4);
        continue;
      }
      auto n = i < s.size() ? parseNumber(s, i) : std::nullopt;
      if (!n || *n > 0xffff) return fail("expected an address after @");
      out += hex(static_cast<unsigned>(*n), 4);
      continue;
    }
    if (isIdentStart(c)) {
      const std::size_t start = i;
      while (i < s.size() && isIdentChar(s[i])) ++i;
      std::string name = s.substr(start, i - start);
      // "0x.." never gets here: it starts with a digit
      if (const auto a = info ? info->labelAddress(name) : std::nullopt) {
        out += "@cpu:" + hex(*a, 4);
        continue;
      }
      std::string upper = name;
      std::transform(upper.begin(), upper.end(), upper.begin(), [](unsigned char ch) { return std::toupper(ch); });
      if (std::find(std::begin(kRegisters), std::end(kRegisters), upper) != std::end(kRegisters)) {
        out += upper;
        continue;
      }
      return fail("unknown label or register \"" + name + "\"");
    }
    if (c == '$' || c == '%' || std::isdigit(static_cast<unsigned char>(c))) {
      auto n = parseNumber(s, i);
      if (!n || *n > 0xffff) return fail("bad number at \"" + s.substr(i) + "\"");
      out += hex(static_cast<unsigned>(*n), *n > 0xff ? 4 : 2);
      continue;
    }
    if (std::string("=!<>&|+-*/()").find(c) != std::string::npos) {
      out += c;
      ++i;
      continue;
    }
    return fail(std::string("VICE conditions cannot contain \"") + c + "\"");
  }
  // collapse doubled spaces
  std::string tidy;
  for (char ch : out)
    if (!(ch == ' ' && !tidy.empty() && tidy.back() == ' ')) tidy += ch;
  tidy = trim(tidy);
  if (tidy.empty()) return fail("empty condition");
  return tidy;
}

// ------------------------------------------------------------------ disassembly

std::uint16_t disassemblyStart(const Bytes& memory, std::uint16_t memStart, std::uint16_t target, int maxBack,
                               const DebugInfo* info) {
  // a debug-info code range that ends just before target gives a reliable boundary
  if (info) {
    std::optional<std::uint16_t> best;
    for (const auto& r : info->ranges()) {
      if (r.start >= target || target - r.start > maxBack) continue;
      if (r.start < memStart) continue;
      if (!best || r.start < *best) {
        // only if decoding from there lands on target
        std::uint32_t pc = r.start;
        while (pc < target) {
          const std::size_t off = pc - memStart;
          if (off >= memory.size()) break;
          pc += static_cast<std::uint32_t>(
              disassemble(memory.data() + off, memory.size() - off, static_cast<std::uint16_t>(pc)).length);
        }
        if (pc == target) best = r.start;
      }
    }
    if (best) return *best;
  }
  // otherwise the earliest start whose decoding lands exactly on target
  for (int back = maxBack; back > 0; --back) {
    const int start = target - back;
    if (start < memStart) continue;
    std::uint32_t pc = static_cast<std::uint32_t>(start);
    int count = 0;
    while (pc < target) {
      const std::size_t off = pc - memStart;
      if (off >= memory.size()) break;
      const auto ins = disassemble(memory.data() + off, memory.size() - off, static_cast<std::uint16_t>(pc));
      if (ins.text.rfind(".BYTE", 0) == 0) break;   // unknown opcode: not a plausible path
      pc += static_cast<std::uint32_t>(ins.length);
      ++count;
    }
    if (pc == target && count >= 3) return static_cast<std::uint16_t>(start);
  }
  return target;
}

}  // namespace c64
