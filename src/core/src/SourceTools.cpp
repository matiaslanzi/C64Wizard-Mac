// Editing tools for BASIC and Kick Assembler sources (see c64core/SourceTools.hpp).

#include "c64core/SourceTools.hpp"

#include <algorithm>
#include <cctype>
#include <map>
#include <set>
#include <unordered_set>

namespace c64 {

std::vector<std::string> splitLines(const std::string& text) {
  std::vector<std::string> out;
  std::string::size_type start = 0;
  while (true) {
    const auto nl = text.find('\n', start);
    if (nl == std::string::npos) {
      out.push_back(text.substr(start));
      break;
    }
    out.push_back(text.substr(start, nl - start));
    start = nl + 1;
  }
  return out;
}

std::string joinLines(const std::vector<std::string>& lines) {
  std::string out;
  for (std::size_t i = 0; i < lines.size(); ++i) {
    if (i) out += '\n';
    out += lines[i];
  }
  return out;
}

namespace {

int len(const std::string& s) { return static_cast<int>(s.size()); }
char lower(char c) { return static_cast<char>(std::tolower(static_cast<unsigned char>(c))); }
char upper(char c) { return static_cast<char>(std::toupper(static_cast<unsigned char>(c))); }
bool isDigit(char c) { return c >= '0' && c <= '9'; }
bool isAlpha(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
bool isIdentChar(char c) { return isAlpha(c) || isDigit(c) || c == '_'; }
bool isBlank(const std::string& s) {
  return std::all_of(s.begin(), s.end(), [](char c) { return c == ' ' || c == '\t' || c == '\r'; });
}
std::string lowerString(std::string s) {
  for (char& c : s) c = lower(c);
  return s;
}
std::string trimRight(std::string s) {
  while (!s.empty() && (s.back() == ' ' || s.back() == '\t' || s.back() == '\r')) s.pop_back();
  return s;
}
// "\r" at the end of a line (CRLF files) is kept apart and put back
std::string takeCr(std::string& line) {
  if (!line.empty() && line.back() == '\r') {
    line.pop_back();
    return "\r";
  }
  return {};
}

}  // namespace

// ---------------------------------------------------------------------------------------
// BASIC
// ---------------------------------------------------------------------------------------
namespace basic {

const std::vector<std::string>& keywords() {
  // the order of the BASIC V2 ROM's keyword table: the first that matches wins
  static const std::vector<std::string> k = {"end",   "for",    "next", "data",    "input#", "input",  "dim",    "read",  "let",
                                             "goto",  "run",    "if",   "restore", "gosub",  "return", "rem",    "stop",  "on",
                                             "wait",  "load",   "save", "verify",  "def",    "poke",   "print#", "print", "cont",
                                             "list",  "clr",    "cmd",  "sys",     "open",   "close",  "get",    "new",   "tab(",
                                             "to",    "fn",     "spc(", "then",    "not",    "step",   "+",      "-",     "*",
                                             "/",     "^",      "and",  "or",      ">",      "=",      "<",      "sgn",   "int",
                                             "abs",   "usr",    "fre",  "pos",     "sqr",    "rnd",    "log",    "exp",   "cos",
                                             "sin",   "tan",    "atn",  "peek",    "len",    "str$",   "val",    "asc",   "chr$",
                                             "left$", "right$", "mid$", "go"};
  return k;
}

namespace {
int keywordIndex(const char* name) {
  const auto& k = keywords();
  for (std::size_t i = 0; i < k.size(); ++i)
    if (k[i] == name) return static_cast<int>(i);
  return -1;
}
const int kwData = keywordIndex("data");
const int kwRem = keywordIndex("rem");
const int kwGoto = keywordIndex("goto");
const int kwGosub = keywordIndex("gosub");
const int kwThen = keywordIndex("then");
const int kwRun = keywordIndex("run");
const int kwRestore = keywordIndex("restore");
const int kwList = keywordIndex("list");
const int kwGo = keywordIndex("go");
const int kwTo = keywordIndex("to");
const int kwMinus = keywordIndex("-");

bool alphaKeyword(int k) { return k >= 0 && isAlpha(keywords()[static_cast<std::size_t>(k)][0]); }
}  // namespace

std::vector<Token> scan(const std::string& body) {
  std::vector<Token> out;
  const auto& kw = keywords();
  const int n = len(body);
  int i = 0;
  while (i < n) {
    const char c = body[i];
    if (c == '"') {
      int j = i + 1;
      while (j < n && body[j] != '"') ++j;
      if (j < n) ++j;  // the closing quote
      out.push_back({Token::Kind::String, i, j - i, -1});
      i = j;
      continue;
    }
    if (c == '{') {
      int j = i + 1;
      while (j < n && body[j] != '}') ++j;
      if (j < n) ++j;
      out.push_back({Token::Kind::ControlCode, i, j - i, -1});
      i = j;
      continue;
    }
    if (c == ' ') {
      out.push_back({Token::Kind::Space, i, 1, -1});
      ++i;
      continue;
    }
    int match = -1;
    for (std::size_t k = 0; k < kw.size(); ++k) {
      const std::string& w = kw[k];
      if (i + len(w) > n) continue;
      bool same = true;
      for (std::size_t m = 0; m < w.size() && same; ++m) same = lower(body[static_cast<std::size_t>(i) + m]) == w[m];
      if (same) {
        match = static_cast<int>(k);
        break;
      }
    }
    if (match < 0) {
      out.push_back({Token::Kind::Char, i, 1, -1});
      ++i;
      continue;
    }
    const int kl = len(kw[static_cast<std::size_t>(match)]);
    out.push_back({Token::Kind::Keyword, i, kl, match});
    i += kl;
    if (match == kwRem) {
      if (i < n) out.push_back({Token::Kind::Rem, i, n - i, -1});
      break;
    }
    if (match == kwData) {
      int j = i;
      bool quote = false;
      while (j < n && (quote || body[j] != ':')) {
        if (body[j] == '"') quote = !quote;
        ++j;
      }
      if (j > i) out.push_back({Token::Kind::Data, i, j - i, -1});
      i = j;
    }
  }
  return out;
}

LineInfo lineInfo(const std::string& line) {
  LineInfo info;
  int i = 0;
  while (i < len(line) && (line[i] == ' ' || line[i] == '\t')) ++i;
  int j = i;
  while (j < len(line) && isDigit(line[j]) && j - i < 9) ++j;
  if (j == i) return info;
  info.numbered = true;
  info.number = std::stoi(line.substr(static_cast<std::size_t>(i), static_cast<std::size_t>(j - i)));
  info.numberPos = i;
  info.numberLength = j - i;
  info.bodyPos = j;
  return info;
}

std::vector<LineRef> lineReferences(const std::string& line) {
  std::vector<LineRef> refs;
  const LineInfo info = lineInfo(line);
  const std::string body = line.substr(static_cast<std::size_t>(info.bodyPos));
  const std::vector<Token> t = scan(body);
  const int n = static_cast<int>(t.size());
  auto skipSpaces = [&](int j) {
    while (j < n && t[j].kind == Token::Kind::Space) ++j;
    return j;
  };
  auto isChar = [&](int j, char c) { return j < n && t[j].kind == Token::Kind::Char && body[t[j].pos] == c; };
  // a run of digits starting at token j: adds a reference, returns the token after it (or -1)
  auto number = [&](int j, const std::string& keyword) {
    if (j >= n || t[j].kind != Token::Kind::Char || !isDigit(body[t[j].pos])) return -1;
    int k = j;
    std::string digits;
    while (k < n && t[k].kind == Token::Kind::Char && isDigit(body[t[k].pos]) && digits.size() < 9) digits += body[t[k++].pos];
    refs.push_back({info.bodyPos + t[j].pos, len(digits), std::stoi(digits), keyword});
    return k;
  };
  for (int i = 0; i < n; ++i) {
    if (t[i].kind != Token::Kind::Keyword) continue;
    int k = t[i].keyword;
    int j = i + 1;
    if (k == kwGo) {  // GO TO
      j = skipSpaces(j);
      if (j >= n || t[j].kind != Token::Kind::Keyword || t[j].keyword != kwTo) continue;
      k = kwGoto;
      ++j;
    }
    if (k == kwGoto || k == kwGosub) {
      const std::string name = k == kwGoto ? "goto" : "gosub";
      while (true) {  // ON X GOTO a, b, c
        const int after = number(skipSpaces(j), name);
        if (after < 0) break;
        j = skipSpaces(after);
        if (!isChar(j, ',')) break;
        ++j;
      }
    } else if (k == kwThen || k == kwRun || k == kwRestore) {
      number(skipSpaces(j), keywords()[static_cast<std::size_t>(k)]);
    } else if (k == kwList) {  // LIST 10-20, LIST -20, LIST 10-
      j = skipSpaces(j);
      const int after = number(j, "list");
      if (after >= 0) j = skipSpaces(after);
      if (j < n && t[j].kind == Token::Kind::Keyword && t[j].keyword == kwMinus) number(skipSpaces(j + 1), "list");
    }
  }
  return refs;
}

bool inOrder(const std::string& text, int* firstBad) {
  const auto lines = splitLines(text);
  int last = -1;
  for (int i = 0; i < static_cast<int>(lines.size()); ++i) {
    const LineInfo info = lineInfo(lines[static_cast<std::size_t>(i)]);
    if (!info.numbered) continue;
    if (info.number <= last) {
      if (firstBad) *firstBad = i;
      return false;
    }
    last = info.number;
  }
  return true;
}

std::string sortByNumber(const std::string& text) {
  const auto lines = splitLines(text);
  std::vector<std::string> head;
  struct Group {
    int number;
    std::vector<std::string> lines;
  };
  std::vector<Group> groups;
  for (const auto& l : lines) {
    const LineInfo info = lineInfo(l);
    if (info.numbered) groups.push_back({info.number, {l}});
    else if (groups.empty()) head.push_back(l);
    else groups.back().lines.push_back(l);
  }
  std::stable_sort(groups.begin(), groups.end(), [](const Group& a, const Group& b) { return a.number < b.number; });
  std::vector<std::string> out = head;
  for (const auto& g : groups) out.insert(out.end(), g.lines.begin(), g.lines.end());
  return joinLines(out);
}

int findLine(const std::string& text, int number) {
  const auto lines = splitLines(text);
  int best = -1, bestNumber = 0;
  for (int i = 0; i < static_cast<int>(lines.size()); ++i) {
    const LineInfo info = lineInfo(lines[static_cast<std::size_t>(i)]);
    if (!info.numbered || info.number < number) continue;
    if (info.number == number) return i;
    if (best < 0 || info.number < bestNumber) {
      best = i;
      bestNumber = info.number;
    }
  }
  return best;
}

RenumberResult renumber(const std::string& text, const RenumberOptions& o) {
  RenumberResult r;
  using S = RenumberResult::Status;
  auto fail = [&](S s, std::string message) {
    r.status = s;
    r.error = std::move(message);
    return r;
  };
  if (o.step < 1 || o.start < 0 || o.start > 63999 || o.from > o.to)
    return fail(S::BadValues, "The start must be 0-63999, the step at least 1, and the range from..to in order.");
  std::vector<std::string> lines = splitLines(text);
  const int count = static_cast<int>(lines.size());
  std::vector<LineInfo> info(static_cast<std::size_t>(count));
  std::map<int, int> seen;  // number -> text line
  int lastNumber = -1, lastLine = -1;
  for (int i = 0; i < count; ++i) {
    info[static_cast<std::size_t>(i)] = lineInfo(lines[static_cast<std::size_t>(i)]);
    const LineInfo& li = info[static_cast<std::size_t>(i)];
    if (!li.numbered) continue;
    if (auto it = seen.find(li.number); it != seen.end())
      return fail(S::Duplicate, "Line " + std::to_string(li.number) + " is there twice (text lines " +
                                    std::to_string(it->second + 1) + " and " + std::to_string(i + 1) + ").");
    if (li.number < lastNumber)
      return fail(S::OutOfOrder, "The lines are not in order: " + std::to_string(li.number) + " (text line " +
                                     std::to_string(i + 1) + ") comes after " + std::to_string(lastNumber) + " (text line " +
                                     std::to_string(lastLine + 1) + ").");
    seen[li.number] = i;
    lastNumber = li.number;
    lastLine = i;
  }
  std::vector<int> targets;
  for (int i = 0; i < count; ++i) {
    const LineInfo& li = info[static_cast<std::size_t>(i)];
    if (li.numbered && li.number >= o.from && li.number <= o.to) targets.push_back(i);
  }
  if (targets.empty())
    return fail(S::NothingToDo, seen.empty()
                                    ? "There are no numbered lines."
                                    : "There are no lines from " + std::to_string(o.from) + " to " + std::to_string(o.to) + ".");
  const long long newLast = o.start + static_cast<long long>(targets.size() - 1) * o.step;
  if (newLast > 63999)
    return fail(S::Overflow, "Renumbering " + std::to_string(targets.size()) + " lines from " + std::to_string(o.start) +
                                 " in steps of " + std::to_string(o.step) + " would end at line " + std::to_string(newLast) +
                                 ", past 63999 (the highest BASIC line number).");
  for (int i = targets.front() - 1; i >= 0; --i)
    if (info[static_cast<std::size_t>(i)].numbered) {
      if (info[static_cast<std::size_t>(i)].number >= o.start)
        return fail(S::Overlap, "Line " + std::to_string(info[static_cast<std::size_t>(i)].number) +
                                    " comes before the renumbered lines, so they have to start above it (not at " +
                                    std::to_string(o.start) + ").");
      break;
    }
  for (int i = targets.back() + 1; i < count; ++i)
    if (info[static_cast<std::size_t>(i)].numbered) {
      if (info[static_cast<std::size_t>(i)].number <= newLast)
        return fail(S::Overlap, "Line " + std::to_string(info[static_cast<std::size_t>(i)].number) +
                                    " comes after the renumbered lines, but they would go up to " + std::to_string(newLast) +
                                    ". Use a smaller start or step.");
      break;
    }
  std::map<int, int> newNumber;
  for (std::size_t k = 0; k < targets.size(); ++k)
    newNumber[info[static_cast<std::size_t>(targets[k])].number] = o.start + static_cast<int>(k) * o.step;

  for (int i = 0; i < count; ++i) {
    std::string& line = lines[static_cast<std::size_t>(i)];
    const LineInfo& li = info[static_cast<std::size_t>(i)];
    struct Edit {
      int pos, length;
      std::string text;
    };
    std::vector<Edit> edits;
    if (li.numbered) {
      if (auto it = newNumber.find(li.number); it != newNumber.end()) {
        if (it->second != li.number) ++r.renumbered;
        edits.push_back({li.numberPos, li.numberLength, std::to_string(it->second)});
      }
    }
    for (const LineRef& ref : lineReferences(line)) {
      if (auto it = newNumber.find(ref.target); it != newNumber.end()) {
        const std::string to = std::to_string(it->second);
        if (to != line.substr(static_cast<std::size_t>(ref.pos), static_cast<std::size_t>(ref.length))) ++r.referencesChanged;
        edits.push_back({ref.pos, ref.length, to});
      } else if (!seen.count(ref.target)) {
        std::string kw = ref.keyword;
        for (char& c : kw) c = upper(c);
        int shown = li.number;  // the line's new number
        if (auto own = newNumber.find(li.number); li.numbered && own != newNumber.end()) shown = own->second;
        r.problems.push_back({i, (li.numbered ? "Line " + std::to_string(shown) + ": " : std::string()) + kw + " " +
                                     std::to_string(ref.target) + " goes to a line that isn't there (kept as it is)"});
      }
    }
    std::sort(edits.begin(), edits.end(), [](const Edit& a, const Edit& b) { return a.pos > b.pos; });
    for (const Edit& e : edits) line.replace(static_cast<std::size_t>(e.pos), static_cast<std::size_t>(e.length), e.text);
  }
  r.text = joinLines(lines);
  return r;
}

std::string toggleRem(const std::string& text) {
  auto lines = splitLines(text);
  auto contentStart = [](const std::string& l) {
    const LineInfo info = lineInfo(l);
    int p = info.bodyPos;
    while (p < len(l) && (l[p] == ' ' || l[p] == '\t')) ++p;
    return p;
  };
  auto hasRem = [&](const std::string& l) {
    const int p = contentStart(l);
    return lowerString(l.substr(static_cast<std::size_t>(p), 3)) == "rem";
  };
  bool all = true, any = false;
  for (const auto& l : lines) {
    if (isBlank(l)) continue;
    any = true;
    if (!hasRem(l)) all = false;
  }
  if (!any) return text;
  for (auto& l : lines) {
    if (isBlank(l)) continue;
    const std::string cr = takeCr(l);
    const int p = contentStart(l);
    if (all) {
      int e = p + 3;
      if (e < len(l) && l[e] == ' ') ++e;
      l.erase(static_cast<std::size_t>(p), static_cast<std::size_t>(e - p));
      l = trimRight(l);
    } else {
      const LineInfo info = lineInfo(l);
      l.insert(static_cast<std::size_t>(p), info.numbered && p == info.bodyPos ? " rem " : "rem ");
      l = trimRight(l);
    }
    l += cr;
  }
  return joinLines(lines);
}

namespace {
// what the C64 sees in a line: keywords and characters, spaces left out
std::vector<std::string> signature(const std::string& body) {
  std::vector<std::string> s;
  for (const Token& t : scan(body)) {
    std::string piece = body.substr(static_cast<std::size_t>(t.pos), static_cast<std::size_t>(t.length));
    switch (t.kind) {
      case Token::Kind::Space:
        continue;
      case Token::Kind::Keyword:
        s.push_back("K" + std::to_string(t.keyword));
        break;
      case Token::Kind::Rem:
      case Token::Kind::Data:
        piece.erase(0, piece.find_first_not_of(' ') == std::string::npos ? piece.size() : piece.find_first_not_of(' '));
        s.push_back("T" + piece);
        break;
      default:
        s.push_back("C" + piece);
        break;
    }
  }
  return s;
}
}  // namespace

std::string crunch(const std::string& text) {
  auto lines = splitLines(text);
  for (auto& l : lines) {
    if (isBlank(l)) continue;
    const std::string cr = takeCr(l);
    const LineInfo info = lineInfo(l);
    const std::string number =
        info.numbered ? l.substr(static_cast<std::size_t>(info.numberPos), static_cast<std::size_t>(info.numberLength)) : "";
    std::string body = l.substr(static_cast<std::size_t>(info.bodyPos));
    if (!info.numbered)
      body.erase(0, body.find_first_not_of(" \t") == std::string::npos ? body.size() : body.find_first_not_of(" \t"));
    const auto want = signature(body);
    // take the spaces away one by one, from the right, keeping only removals that leave the
    // keywords as they were
    for (int i = len(body) - 1; i >= 0; --i) {
      const auto tokens = scan(body);
      bool isSpace = false;
      for (const Token& t : tokens)
        if (t.pos == i && t.kind == Token::Kind::Space) isSpace = true;
      if (!isSpace) continue;
      std::string tryBody = body;
      tryBody.erase(static_cast<std::size_t>(i), 1);
      if (signature(tryBody) == want) body = tryBody;
    }
    l = number + trimRight(body) + cr;
  }
  return joinLines(lines);
}

std::string addSpaces(const std::string& text) {
  auto lines = splitLines(text);
  for (auto& l : lines) {
    if (isBlank(l)) continue;
    const std::string cr = takeCr(l);
    const LineInfo info = lineInfo(l);
    std::string body = l.substr(static_cast<std::size_t>(info.bodyPos));
    const auto tokens = scan(body);
    const int n = static_cast<int>(tokens.size());
    auto wordish = [&](int j) {  // a name, number, string or keyword word: wants a space next to a keyword
      if (j < 0 || j >= n) return false;
      const Token& t = tokens[j];
      if (t.kind == Token::Kind::String || t.kind == Token::Kind::ControlCode) return true;
      if (t.kind == Token::Kind::Keyword) return alphaKeyword(t.keyword);
      if (t.kind == Token::Kind::Char) {
        const char c = body[t.pos];
        return isAlpha(c) || isDigit(c) || c == '$' || c == '%' || c == '.' || c == '"' || c == ')';
      }
      return false;
    };
    std::string out;
    for (int j = 0; j < n; ++j) {
      const Token& t = tokens[j];
      const bool kw = t.kind == Token::Kind::Keyword && alphaKeyword(t.keyword);
      const std::string& word = kw ? keywords()[static_cast<std::size_t>(t.keyword)] : std::string();
      if (kw && wordish(j - 1) && !(tokens[j - 1].kind == Token::Kind::Char && body[tokens[j - 1].pos] == '(')) out += ' ';
      out += body.substr(static_cast<std::size_t>(t.pos), static_cast<std::size_t>(t.length));
      if (kw && word.back() != '(' && j + 1 < n) {
        const Token& next = tokens[j + 1];
        const bool after = wordish(j + 1) || next.kind == Token::Kind::Rem || next.kind == Token::Kind::Data ||
                           (next.kind == Token::Kind::Keyword && next.keyword == kwMinus);
        // functions are followed by their "(" (chr$(65)); the "$" of a name like "str$" is part of the keyword
        if (after && !(next.kind == Token::Kind::Char && body[next.pos] == '(')) {
          // only if there's no space already
          out += ' ';
        }
      }
    }
    // collapse the doubled spaces this can make next to existing ones
    std::string clean;
    for (std::size_t i = 0; i < out.size(); ++i) {
      if (out[i] == ' ' && !clean.empty() && clean.back() == ' ') {
        // keep the original double spaces of strings/REM: only spaces we added can double,
        // and they are never inside strings (a string is one token)
        bool inString = false;
        for (char c : clean)
          if (c == '"') inString = !inString;
        if (!inString) continue;
      }
      clean += out[i];
    }
    if (signature(clean) != signature(body)) {
      l += cr;
      continue;
    }
    std::string head = info.numbered ? l.substr(0, static_cast<std::size_t>(info.bodyPos)) : std::string();
    std::string rest = clean;
    if (info.numbered) {
      rest.erase(0, rest.find_first_not_of(' ') == std::string::npos ? rest.size() : rest.find_first_not_of(' '));
      if (!rest.empty()) head += ' ';
    }
    l = head + rest + cr;
  }
  return joinLines(lines);
}

std::string lowercase(const std::string& text, bool stringsToo) {
  auto lines = splitLines(text);
  auto lowerOutsideBraces = [](std::string& s, int from, int to) {
    bool brace = false;
    for (int i = from; i < to; ++i) {
      if (s[i] == '{') brace = true;
      else if (s[i] == '}') brace = false;
      else if (!brace) s[i] = lower(s[i]);
    }
  };
  for (auto& l : lines) {
    const LineInfo info = lineInfo(l);
    const std::string body = l.substr(static_cast<std::size_t>(info.bodyPos));
    for (const Token& t : scan(body)) {
      const int a = info.bodyPos + t.pos, b = a + t.length;
      switch (t.kind) {
        case Token::Kind::Keyword:
        case Token::Kind::Char:
          for (int i = a; i < b; ++i) l[i] = lower(l[i]);
          break;
        case Token::Kind::String:
        case Token::Kind::Rem:
        case Token::Kind::Data:
          if (stringsToo) lowerOutsideBraces(l, a, b);
          break;
        default:
          break;
      }
    }
  }
  return joinLines(lines);
}

NumberingResult insertLineNumbers(const std::string& text, int start, int step) {
  NumberingResult r;
  auto lines = splitLines(text);
  int number = start;
  if (start < 0 || step < 1) {
    r.ok = false;
    r.error = "The start must be 0 or more and the step at least 1.";
    return r;
  }
  for (int i = 0; i < static_cast<int>(lines.size()); ++i) {
    std::string& l = lines[static_cast<std::size_t>(i)];
    if (isBlank(l)) continue;
    const LineInfo info = lineInfo(l);
    if (info.numbered) {
      r.ok = false;
      r.error = "Text line " + std::to_string(i + 1) + " already starts with a number (" + std::to_string(info.number) +
                "). Select only the lines without numbers, or use Renumber Lines.";
      return r;
    }
    if (number > 63999) {
      r.ok = false;
      r.error = "The numbers would go past 63999 (the highest BASIC line number).";
      return r;
    }
    l.erase(0, l.find_first_not_of(" \t"));
    l = std::to_string(number) + " " + l;
    number += step;
  }
  r.text = joinLines(lines);
  return r;
}

}  // namespace basic

// ---------------------------------------------------------------------------------------
// Kick Assembler
// ---------------------------------------------------------------------------------------
namespace kickass {

bool isMnemonic(const std::string& word) {
  static const std::unordered_set<std::string> m = {      // 6502
                                                    "adc", "and", "asl", "bcc", "bcs", "beq", "bit", "bmi", "bne", "bpl", "brk",
                                                    "bvc", "bvs", "clc", "cld", "cli", "clv", "cmp", "cpx", "cpy", "dec", "dex",
                                                    "dey", "eor", "inc", "inx", "iny", "jmp", "jsr", "lda", "ldx", "ldy", "lsr",
                                                    "nop", "ora", "pha", "php", "pla", "plp", "rol", "ror", "rti", "rts", "sbc",
                                                    "sec", "sed", "sei", "sta", "stx", "sty", "tax", "tay", "tsx", "txa", "txs",
                                                    "tya",
      // undocumented opcodes, as Kick Assembler and others name them
                                                    "ahx", "alr", "anc", "anc2", "ane", "arr", "asr", "axs", "dcp", "dop", "isb",
                                                    "isc", "jam", "kil", "las", "lae", "lax", "lxa", "rla", "rra", "sax", "sbc2",
                                                    "sbx", "sha", "shs", "shx", "shy", "slo", "sre", "tas", "top", "xaa",
      // 65C02
                                                    "bra", "phx", "phy", "plx", "ply", "stz", "trb", "tsb"};
  std::string w = lowerString(word);
  if (const auto dot = w.find('.'); dot != std::string::npos) w.resize(dot);  // lda.abs, jmp.z
  return m.count(w) > 0;
}

namespace {

const std::unordered_set<std::string> kDeclarations = {
    ".label",  ".const",  ".var",        ".function", ".macro",   ".pseudocommand", ".namespace",  ".filenamespace", ".struct",
    ".enum",   ".define", ".importonce", ".encoding", ".segment", ".segmentdef",    ".segmentout", ".file",          ".disk",
    ".plugin", ".modify", ".filemodify", ".cpu"};
const std::unordered_set<std::string> kData = {".byte", ".by", ".word", ".wo",       ".dword",    ".dw",
                                               ".text", ".te", ".fill", ".fillword", ".lohifill", ".import"};

enum class Kind { Blank, Verbatim, Comment, Labels, Instruction, Data, ColonCall, Declaration, Preprocessor, Close, Other };

struct Parsed {
  Kind kind = Kind::Blank;
  int indentCol = 0;                 // visual column of the first character
  std::vector<std::string> labels;   // "start:", "!loop:"
  std::string word;                  // mnemonic / directive (Instruction, Data)
  int wordPos = -1;                  // offset of word in the line (for mnemonic case)
  std::string statement;             // the rest of the code (operands, or the whole statement)
  std::string comment;               // "// ..." (end of line or whole line)
  std::string gap;                   // the original whitespace before the end-of-line comment
  std::vector<char> braces;          // '{' and '}' in the code, in order
  int leadingCloses = 0;             // '}' at the start of the statement
};

int visualColumn(const std::string& s, int upto, int tabWidth) {
  int col = 0;
  for (int i = 0; i < upto && i < len(s); ++i) col = s[i] == '\t' ? (col / tabWidth + 1) * tabWidth : col + 1;
  return col;
}

// Finds the end of the code in a line (start of a // comment, or of a /* comment that goes on
// to the next line), skipping strings and /* */ comments closed on the line.
struct CodeSpan {
  int end = 0;              // code is [0, end)
  bool lineComment = false; // // at end
  bool opensBlock = false;  // /* without */ at end
};
CodeSpan codeSpan(const std::string& l) {
  CodeSpan s;
  const int n = len(l);
  int i = 0;
  while (i < n) {
    const char c = l[i];
    if (c == '"') {
      ++i;
      while (i < n && l[i] != '"') {
        if (l[i] == '\\' && i + 1 < n) ++i;
        ++i;
      }
      ++i;
      continue;
    }
    if (c == '\'' && i + 2 < n && l[i + 2] == '\'') {  // 'a'
      i += 3;
      continue;
    }
    if (c == '/' && i + 1 < n && l[i + 1] == '/') {
      s.end = i;
      s.lineComment = true;
      return s;
    }
    if (c == '/' && i + 1 < n && l[i + 1] == '*') {
      const auto close = l.find("*/", static_cast<std::size_t>(i + 2));
      if (close == std::string::npos) {
        s.end = i;
        s.opensBlock = true;
        return s;
      }
      i = static_cast<int>(close) + 2;
      continue;
    }
    ++i;
  }
  s.end = std::min(i, n);
  return s;
}

// '{' and '}' of code, outside strings, chars and /* */
std::vector<char> bracesIn(const std::string& code) {
  std::vector<char> b;
  const int n = len(code);
  for (int i = 0; i < n; ++i) {
    const char c = code[i];
    if (c == '"') {
      ++i;
      while (i < n && code[i] != '"') {
        if (code[i] == '\\') ++i;
        ++i;
      }
    } else if (c == '\'' && i + 2 < n && code[i + 2] == '\'') {
      i += 2;
    } else if (c == '/' && i + 1 < n && code[i + 1] == '*') {
      const auto close = code.find("*/", static_cast<std::size_t>(i + 2));
      i = close == std::string::npos ? n : static_cast<int>(close) + 1;
    } else if (c == '{' || c == '}') {
      b.push_back(c);
    }
  }
  return b;
}

// parses the labels at the start of code: "start:", "!loop:", "!:", several in a row
int labelsAt(const std::string& code, int p, std::vector<std::string>& labels) {
  const int n = len(code);
  while (p < n) {
    int i = p;
    if (code[i] == '!') ++i;
    const int nameStart = i;
    if (i < n && (isAlpha(code[i]) || code[i] == '_')) {
      while (i < n && isIdentChar(code[i])) ++i;
    }
    if (i == nameStart && code[p] != '!') break;  // no name and no '!'
    int j = i;
    while (j < n && (code[j] == ' ' || code[j] == '\t')) ++j;
    if (j >= n || code[j] != ':' || (j + 1 < n && code[j + 1] == ':')) break;
    labels.push_back(code.substr(static_cast<std::size_t>(p), static_cast<std::size_t>(i - p)) + ":");
    p = j + 1;
    while (p < n && (code[p] == ' ' || code[p] == '\t')) ++p;
  }
  return p;
}

Parsed parseLine(const std::string& raw, bool& inBlockComment, int tabWidth) {
  Parsed r;
  std::string l = raw;
  if (!l.empty() && l.back() == '\r') l.pop_back();
  if (inBlockComment) {
    r.kind = Kind::Verbatim;
    if (l.find("*/") != std::string::npos) inBlockComment = false;
    return r;
  }
  if (isBlank(l)) {
    r.kind = Kind::Blank;
    return r;
  }
  int p = 0;
  while (p < len(l) && (l[p] == ' ' || l[p] == '\t')) ++p;
  r.indentCol = visualColumn(l, p, tabWidth);
  const CodeSpan span = codeSpan(l);
  const std::string code = trimRight(l.substr(0, static_cast<std::size_t>(span.end)));
  r.braces = bracesIn(code);
  if (span.opensBlock) {
    inBlockComment = true;
    r.kind = Kind::Verbatim;
    return r;
  }
  if (span.lineComment) {
    r.comment = trimRight(l.substr(static_cast<std::size_t>(span.end)));
    r.gap = l.substr(static_cast<std::size_t>(len(code)), static_cast<std::size_t>(span.end - len(code)));
  }
  if (len(code) <= p) {
    r.kind = Kind::Comment;
    return r;
  }
  if (code.compare(static_cast<std::size_t>(p), 2, "/*") == 0) {  // a closed /* */ starts the line: leave it
    r.kind = Kind::Verbatim;
    return r;
  }
  int s = labelsAt(code, p, r.labels);
  if (s >= len(code)) {
    r.kind = Kind::Labels;
    return r;
  }
  const std::string stmt = code.substr(static_cast<std::size_t>(s));
  r.statement = stmt;
  const char c0 = stmt[0];
  if (c0 == '}') {
    r.kind = Kind::Close;
    for (char c : stmt) {
      if (c == '}') ++r.leadingCloses;
      else if (c != ' ' && c != '\t') break;
    }
    return r;
  }
  if (c0 == '#') {
    r.kind = Kind::Preprocessor;
    return r;
  }
  if (c0 == ':') {
    r.kind = Kind::ColonCall;
    return r;
  }
  // first word
  int w = 0;
  if (c0 == '.') ++w;
  while (w < len(stmt) && (isIdentChar(stmt[w]) || (c0 != '.' && stmt[w] == '.' && w > 0))) ++w;
  const std::string word = stmt.substr(0, static_cast<std::size_t>(w));
  const std::string lw = lowerString(word);
  auto splitWord = [&](Kind k) {
    r.kind = k;
    r.word = word;
    r.wordPos = s;
    std::string rest = stmt.substr(static_cast<std::size_t>(w));
    rest.erase(0, rest.find_first_not_of(" \t") == std::string::npos ? rest.size() : rest.find_first_not_of(" \t"));
    r.statement = rest;
  };
  if (c0 == '.') {
    if (kDeclarations.count(lw)) r.kind = Kind::Declaration;
    else if (kData.count(lw)) splitWord(Kind::Data);
    else r.kind = Kind::Other;
    return r;
  }
  if (w > 0 && isMnemonic(word) && (w == len(stmt) || !isIdentChar(stmt[w]))) {
    // not "lda = 5" or a macro call "nop()"
    std::string rest = stmt.substr(static_cast<std::size_t>(w));
    rest.erase(0, rest.find_first_not_of(" \t") == std::string::npos ? rest.size() : rest.find_first_not_of(" \t"));
    if (rest.empty() || rest[0] != '=') {
      splitWord(Kind::Instruction);
      return r;
    }
  }
  r.kind = Kind::Other;
  return r;
}

std::string padTo(int from, int to, const FormatOptions& o) {
  std::string s;
  int col = from;
  if (o.useTabs && o.tabWidth > 0) {
    while ((col / o.tabWidth + 1) * o.tabWidth <= to) {
      s += '\t';
      col = (col / o.tabWidth + 1) * o.tabWidth;
    }
  }
  while (col < to) {
    s += ' ';
    ++col;
  }
  return s;
}

int widthOf(const std::string& s, int startCol, int tabWidth) {
  int col = startCol;
  for (char c : s) col = c == '\t' ? (col / tabWidth + 1) * tabWidth : col + 1;
  return col;
}

std::string applyCase(const std::string& word, MnemonicCase c) {
  std::string w = word;
  if (c == MnemonicCase::Lower)
    for (char& ch : w) ch = lower(ch);
  if (c == MnemonicCase::Upper)
    for (char& ch : w) ch = upper(ch);
  return w;
}

}  // namespace

std::string format(const std::string& text, const FormatOptions& o) {
  auto lines = splitLines(text);
  struct Block {
    int openerCol;
    int bodyCol;
  };
  std::vector<Block> stack;
  bool inBlock = false;
  const int tw = std::max(1, o.tabWidth);
  for (auto& raw : lines) {
    const std::string cr = (!raw.empty() && raw.back() == '\r') ? "\r" : "";
    Parsed p = parseLine(raw, inBlock, tw);
    const int body = stack.empty() ? 0 : stack.back().bodyCol;
    const int code = std::max(o.codeColumn, body);
    auto ambiguous = [&](int col) { return col < o.codeColumn ? body : code; };
    int col = 0;     // where the statement starts
    std::string out;
    switch (p.kind) {
      case Kind::Blank:
        raw = cr;
        break;
      case Kind::Verbatim:
        break;
      case Kind::Comment:
        col = p.indentCol == 0 ? 0 : ambiguous(p.indentCol);
        raw = padTo(0, col, o) + p.comment + cr;
        break;
      default: {
        // labels at column 0
        int cur = 0;
        for (std::size_t i = 0; i < p.labels.size(); ++i) {
          if (i) {
            out += ' ';
            ++cur;
          }
          out += p.labels[i];
          cur += len(p.labels[i]);
        }
        const bool labelled = !p.labels.empty();
        switch (p.kind) {
          case Kind::Labels:
            col = cur;
            break;
          case Kind::Preprocessor:
            col = 0;
            break;
          case Kind::Declaration:
            col = labelled ? code : body;
            break;
          case Kind::Instruction:
          case Kind::Data:
          case Kind::ColonCall:
            col = code;
            break;
          case Kind::Close: {
            const int k = std::min<int>(p.leadingCloses, static_cast<int>(stack.size()));
            col = k > 0 ? stack[stack.size() - static_cast<std::size_t>(k)].openerCol : 0;
            break;
          }
          default:  // Other
            col = labelled ? (p.statement == "{" ? cur + 1 : code) : ambiguous(p.indentCol);
            break;
        }
        if (p.kind != Kind::Labels) {
          if (labelled && col <= cur) col = cur + 1;
          out += padTo(cur, col, o);
          cur = col;
          if (p.kind == Kind::Instruction || p.kind == Kind::Data) {
            const std::string w = p.kind == Kind::Instruction ? applyCase(p.word, o.mnemonicCase) : p.word;
            out += w;
            cur += len(w);
            if (!p.statement.empty()) {
              const int opCol = std::max(col + o.mnemonicWidth, cur + 1);
              out += padTo(cur, opCol, o) + p.statement;
            }
          } else {
            out += p.statement;
          }
        }
        if (!p.comment.empty()) {
          const int end = widthOf(out, 0, tw);
          if (o.commentColumn > 0) out += padTo(end, std::max(o.commentColumn, end + 1), o);
          else out += p.gap.empty() ? " " : p.gap;
          out += p.comment;
        }
        raw = out + cr;
        // the block a "name: {" line opens starts at the line's column
        if (labelled && p.kind == Kind::Other && p.statement.rfind('{', 0) == 0) col = 0;
        break;
      }
    }
    // braces open and close blocks
    for (char b : p.braces) {
      if (b == '}') {
        if (!stack.empty()) stack.pop_back();
      } else {
        const int opener = p.kind == Kind::Close ? col : (p.kind == Kind::Labels ? 0 : col);
        stack.push_back({opener, opener + o.blockIndent});
      }
    }
  }
  return joinLines(lines);
}

std::string setMnemonicCase(const std::string& text, MnemonicCase c) {
  auto lines = splitLines(text);
  bool inBlock = false;
  for (auto& l : lines) {
    const Parsed p = parseLine(l, inBlock, 4);
    if (p.kind != Kind::Instruction || p.wordPos < 0) continue;
    const std::string w = applyCase(p.word, c);
    l.replace(static_cast<std::size_t>(p.wordPos), p.word.size(), w);
  }
  return joinLines(lines);
}

std::string toggleLineComment(const std::string& text) {
  auto lines = splitLines(text);
  bool all = true, any = false;
  std::size_t minIndent = std::string::npos;
  for (const auto& l : lines) {
    if (isBlank(l)) continue;
    any = true;
    const auto p = l.find_first_not_of(" \t");
    minIndent = std::min(minIndent, p);
    if (l.compare(p, 2, "//") != 0) all = false;
  }
  if (!any) return text;
  for (auto& l : lines) {
    if (isBlank(l)) continue;
    if (all) {
      const auto p = l.find_first_not_of(" \t");
      std::size_t e = p + 2;
      if (e < l.size() && l[e] == ' ') ++e;
      l.erase(p, e - p);
    } else {
      l.insert(minIndent, "// ");
    }
  }
  return joinLines(lines);
}

namespace {
struct Literal {
  int pos, length;
};
// number literals in a line, outside strings and comments; tracks /* */ across lines
std::vector<Literal> literals(const std::string& l, bool& inBlock) {
  std::vector<Literal> out;
  const int n = len(l);
  int i = 0;
  auto prevIsName = [&](int k) {
    return k > 0 && (isIdentChar(l[k - 1]) || l[k - 1] == '.' || l[k - 1] == '$' || l[k - 1] == '%');
  };
  while (i < n) {
    if (inBlock) {
      const auto close = l.find("*/", static_cast<std::size_t>(i));
      if (close == std::string::npos) return out;
      inBlock = false;
      i = static_cast<int>(close) + 2;
      continue;
    }
    const char c = l[i];
    if (c == '"') {
      ++i;
      while (i < n && l[i] != '"') {
        if (l[i] == '\\') ++i;
        ++i;
      }
      ++i;
      continue;
    }
    if (c == '\'' && i + 2 < n && l[i + 2] == '\'') {
      i += 3;
      continue;
    }
    if (c == '/' && i + 1 < n && l[i + 1] == '/') break;
    if (c == '/' && i + 1 < n && l[i + 1] == '*') {
      inBlock = true;
      i += 2;
      continue;
    }
    if (c == '$' && i + 1 < n && std::isxdigit(static_cast<unsigned char>(l[i + 1])) && !prevIsName(i)) {
      int j = i + 1;
      while (j < n && std::isxdigit(static_cast<unsigned char>(l[j]))) ++j;
      if (j >= n || !isIdentChar(l[j])) out.push_back({i, j - i});
      i = j;
      continue;
    }
    if (c == '%' && i + 1 < n && (l[i + 1] == '0' || l[i + 1] == '1') && !prevIsName(i)) {
      int j = i + 1;
      while (j < n && (l[j] == '0' || l[j] == '1')) ++j;
      if (j >= n || !isIdentChar(l[j])) out.push_back({i, j - i});
      i = j;
      continue;
    }
    if (isDigit(c)) {
      int j = i;
      while (j < n && isDigit(l[j])) ++j;
      const bool isFloat = j + 1 < n && l[j] == '.' && isDigit(l[j + 1]);
      if (!prevIsName(i) && !isFloat && (j >= n || !isIdentChar(l[j]))) out.push_back({i, j - i});
      if (isFloat) {
        ++j;
        while (j < n && isDigit(l[j])) ++j;
      }
      i = j;
      continue;
    }
    if (isIdentChar(c)) {
      while (i < n && isIdentChar(l[i])) ++i;
      continue;
    }
    ++i;
  }
  return out;
}
}  // namespace

std::optional<std::string> convertNumber(const std::string& lit, NumberBase to) {
  if (lit.empty()) return std::nullopt;
  unsigned long long v = 0;
  bool upperHex = false;
  auto parse = [&](std::size_t from, int base, auto valid) -> bool {
    if (from >= lit.size() || lit.size() - from > 32) return false;
    for (std::size_t i = from; i < lit.size(); ++i) {
      const char c = lit[i];
      if (!valid(c)) return false;
      const int d = isDigit(c) ? c - '0' : lower(c) - 'a' + 10;
      v = v * static_cast<unsigned>(base) + static_cast<unsigned>(d);
      if (c >= 'A' && c <= 'F') upperHex = true;
    }
    return v <= 0xffffffffULL;
  };
  bool ok;
  if (lit[0] == '$') ok = parse(1, 16, [](char c) { return std::isxdigit(static_cast<unsigned char>(c)) != 0; });
  else if (lit[0] == '%') ok = parse(1, 2, [](char c) { return c == '0' || c == '1'; });
  else ok = parse(0, 10, [](char c) { return isDigit(c); });
  if (!ok) return std::nullopt;
  std::string s;
  switch (to) {
    case NumberBase::Decimal:
      return std::to_string(v);
    case NumberBase::Hex: {
      const int digits = v <= 0xff ? 2 : v <= 0xffff ? 4 : v <= 0xffffff ? 6 : 8;
      const char* hex = upperHex ? "0123456789ABCDEF" : "0123456789abcdef";
      for (int d = digits - 1; d >= 0; --d) s += hex[(v >> (4 * d)) & 0xf];
      return "$" + s;
    }
    case NumberBase::Binary: {
      const int bits = v <= 0xff ? 8 : v <= 0xffff ? 16 : 32;
      for (int b = bits - 1; b >= 0; --b) s += ((v >> b) & 1) ? '1' : '0';
      return "%" + s;
    }
  }
  return std::nullopt;
}

std::string convertNumbers(const std::string& text, NumberBase to, int* count) {
  auto lines = splitLines(text);
  bool inBlock = false;
  int changed = 0;
  for (auto& l : lines) {
    auto lits = literals(l, inBlock);
    for (auto it = lits.rbegin(); it != lits.rend(); ++it) {
      const std::string old = l.substr(static_cast<std::size_t>(it->pos), static_cast<std::size_t>(it->length));
      const auto conv = convertNumber(old, to);
      if (!conv || *conv == old) continue;
      l.replace(static_cast<std::size_t>(it->pos), static_cast<std::size_t>(it->length), *conv);
      ++changed;
    }
  }
  if (count) *count = changed;
  return joinLines(lines);
}

std::optional<std::pair<int, int>> numberAt(const std::string& line, int column) {
  bool inBlock = false;
  for (const Literal& l : literals(line, inBlock))
    if (column >= l.pos && column <= l.pos + l.length) return std::make_pair(l.pos, l.length);
  return std::nullopt;
}

}  // namespace kickass

namespace lines {

std::string indent(const std::string& text, const std::string& unit) {
  auto ls = splitLines(text);
  for (auto& l : ls)
    if (!isBlank(l)) l = unit + l;
  return joinLines(ls);
}

std::string outdent(const std::string& text, int width) {
  auto ls = splitLines(text);
  for (auto& l : ls) {
    if (!l.empty() && l[0] == '\t') {
      l.erase(0, 1);
      continue;
    }
    int k = 0;
    while (k < width && k < len(l) && l[k] == ' ') ++k;
    l.erase(0, static_cast<std::size_t>(k));
  }
  return joinLines(ls);
}

std::string sort(const std::string& text) {
  auto ls = splitLines(text);
  std::stable_sort(ls.begin(), ls.end(),
                   [](const std::string& a, const std::string& b) { return lowerString(a) < lowerString(b); });
  return joinLines(ls);
}

}  // namespace lines

}  // namespace c64
