// Hardware test files and their results (see c64core/HardwareTest.hpp).

#include "c64core/HardwareTest.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace c64::hwtest {

namespace fs = std::filesystem;
using nlohmann::json;

const char* toString(Action a) {
  switch (a) {
    case Action::Run:
      return "run";
    case Action::Mount:
      return "mount";
    case Action::Reset:
      return "reset";
    case Action::Wait:
      return "wait";
    case Action::WaitScreen:
      return "waitScreen";
    case Action::WaitMemory:
      return "waitMemory";
    case Action::ExpectScreen:
      return "expectScreen";
    case Action::ExpectMemory:
      return "expectMemory";
    case Action::Write:
      return "write";
    case Action::Type:
      return "type";
  }
  return "?";
}

std::string hex(const Bytes& b) {
  static const char* digits = "0123456789abcdef";
  std::string out;
  for (std::size_t i = 0; i < b.size(); ++i) {
    if (i) out += ' ';
    out += digits[b[i] >> 4];
    out += digits[b[i] & 15];
  }
  return out;
}

std::string Step::describe() const {
  switch (action) {
    case Action::Run:
    case Action::Mount:
      return std::string(toString(action)) + " " + fs::path(file).filename().string();
    case Action::Reset:
      return "reset";
    case Action::Wait:
      return "wait " + std::to_string(ms) + " ms";
    case Action::WaitScreen:
    case Action::ExpectScreen:
      return std::string(toString(action)) + " \"" + text + "\"" + (row >= 0 ? " on row " + std::to_string(row) : "");
    case Action::Type:
      return "type \"" + text + "\"";
    case Action::WaitMemory:
    case Action::ExpectMemory:
    case Action::Write: {
      std::string bytesText = hex(bytes);
      for (std::size_t i = 0; i < any.size() && i < bytes.size(); ++i)
        if (any[i]) bytesText.replace(i * 3, 2, "??");
      return std::string(toString(action)) + " " + address + " " + bytesText;
    }
  }
  return {};
}

std::optional<std::pair<Bytes, std::vector<bool>>> parseBytes(const std::string& text) {
  std::string digits;
  for (char c : text)
    if (!std::isspace(static_cast<unsigned char>(c)) && c != ',') digits += c;
  if (digits.empty() || digits.size() % 2) return std::nullopt;
  Bytes out;
  std::vector<bool> any;
  for (std::size_t i = 0; i < digits.size(); i += 2) {
    const std::string pair = digits.substr(i, 2);
    if (pair == "??") {
      out.push_back(0);
      any.push_back(true);
      continue;
    }
    if (!std::isxdigit(static_cast<unsigned char>(pair[0])) || !std::isxdigit(static_cast<unsigned char>(pair[1])))
      return std::nullopt;
    out.push_back(static_cast<std::uint8_t>(std::stoi(pair, nullptr, 16)));
    any.push_back(false);
  }
  return std::make_pair(out, any);
}

bool bytesMatch(const Bytes& actual, const Bytes& expected, const std::vector<bool>& any) {
  if (actual.size() < expected.size()) return false;
  for (std::size_t i = 0; i < expected.size(); ++i)
    if (!(i < any.size() && any[i]) && actual[i] != expected[i]) return false;
  return true;
}

namespace {

char screenChar(std::uint8_t code) {
  code &= 0x7f;   // reversed characters read as the same letter
  if (code == 0) return '@';
  if (code <= 26) return static_cast<char>('A' + code - 1);
  if (code == 27) return '[';
  if (code == 28) return '\\';   // the pound sign
  if (code == 29) return ']';
  if (code == 30) return '^';    // up arrow
  if (code == 31) return '_';    // left arrow
  if (code < 64) return static_cast<char>(code);   // space, digits and punctuation as in ASCII
  return '~';                                      // graphics
}

std::string upper(std::string s) {
  for (char& c : s) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
  return s;
}

}  // namespace

std::vector<std::string> screenLines(const Bytes& screen, int columns) {
  std::vector<std::string> lines;
  for (std::size_t at = 0; at + static_cast<std::size_t>(columns) <= screen.size() && lines.size() < 25;
       at += static_cast<std::size_t>(columns)) {
    std::string line;
    for (int c = 0; c < columns; ++c) line += screenChar(screen[at + static_cast<std::size_t>(c)]);
    lines.push_back(line);
  }
  return lines;
}

bool screenShows(const Bytes& screen, const std::string& text, int row) {
  const std::string wanted = upper(text);
  const auto lines = screenLines(screen);
  if (row >= 0)
    return row < static_cast<int>(lines.size()) && lines[static_cast<std::size_t>(row)].find(wanted) != std::string::npos;
  for (const auto& l : lines)
    if (l.find(wanted) != std::string::npos) return true;
  return false;
}

std::optional<Suite> parseSuite(const std::string& text, const std::string& baseDir, std::string* error) {
  auto fail = [error](const std::string& why) -> std::optional<Suite> {
    if (error) *error = why;
    return std::nullopt;
  };
  json j;
  try {
    j = json::parse(text);
  } catch (const std::exception& e) { return fail(std::string("not JSON: ") + e.what()); }
  if (!j.is_object()) return fail("the file must hold one JSON object");
  auto path = [&baseDir](const std::string& p) { return (fs::path(baseDir) / p).lexically_normal().string(); };
  Suite s;
  s.name = j.value("name", std::string("Hardware tests"));
  if (j.contains("symbols")) s.symbols = path(j["symbols"].get<std::string>());
  if (j.contains("screen")) {
    std::string t = j["screen"].get<std::string>();
    if (!t.empty() && t[0] == '$') t = t.substr(1);
    try {
      s.screen = static_cast<std::uint16_t>(std::stoul(t, nullptr, 16));
    } catch (...) { return fail("\"screen\" is not a hex address: " + j["screen"].get<std::string>()); }
  }
  if (!j.contains("tests") || !j["tests"].is_array() || j["tests"].empty()) return fail("no \"tests\" list");
  static const std::vector<std::pair<std::string, Action>> keys{{"run", Action::Run},
                                                                {"mount", Action::Mount},
                                                                {"reset", Action::Reset},
                                                                {"wait", Action::Wait},
                                                                {"waitScreen", Action::WaitScreen},
                                                                {"waitMemory", Action::WaitMemory},
                                                                {"expectScreen", Action::ExpectScreen},
                                                                {"expectMemory", Action::ExpectMemory},
                                                                {"write", Action::Write},
                                                                {"type", Action::Type}};
  int caseNo = 0;
  for (const auto& t : j["tests"]) {
    ++caseNo;
    TestCase c;
    c.name = t.value("name", "test " + std::to_string(caseNo));
    if (!t.contains("steps") || !t["steps"].is_array()) return fail(c.name + ": no \"steps\" list");
    int stepNo = 0;
    for (const auto& st : t["steps"]) {
      ++stepNo;
      const std::string where = c.name + ", step " + std::to_string(stepNo);
      if (!st.is_object()) return fail(where + ": not an object");
      std::vector<Action> found;
      std::string key;
      for (const auto& [k, a] : keys)
        if (st.contains(k)) {
          found.push_back(a);
          key = k;
        }
      if (found.size() != 1)
        return fail(
            where +
            ": needs exactly one of run, mount, reset, wait, waitScreen, waitMemory, expectScreen, expectMemory, write, type");
      Step step;
      step.action = found[0];
      const json& v = st[key];
      try {
        switch (step.action) {
          case Action::Run:
          case Action::Mount:
            step.file = path(v.get<std::string>());
            break;
          case Action::Reset:
            break;
          case Action::Wait:
            step.ms = v.get<int>();
            break;
          case Action::WaitScreen:
          case Action::ExpectScreen:
            step.text = v.get<std::string>();
            step.row = st.value("row", -1);
            if (step.row > 24) return fail(where + ": row must be 0-24");
            break;
          case Action::Type:
            step.text = v.get<std::string>();
            break;
          case Action::WaitMemory:
          case Action::ExpectMemory:
          case Action::Write: {
            step.address = v.is_number() ? std::to_string(v.get<int>()) : v.get<std::string>();
            const auto b = parseBytes(st.value("bytes", std::string()));
            if (!b) return fail(where + ": \"bytes\" must be hex bytes, like \"0e ff\"");
            step.bytes = b->first;
            step.any = b->second;
            if (step.action == Action::Write && std::find(step.any.begin(), step.any.end(), true) != step.any.end())
              return fail(where + ": write can't have ?? bytes");
            break;
          }
        }
      } catch (const std::exception&) { return fail(where + ": the value of \"" + key + "\" has the wrong type"); }
      step.timeoutMs = st.value("timeout", 5000);
      c.steps.push_back(std::move(step));
    }
    s.tests.push_back(std::move(c));
  }
  return s;
}

std::optional<Suite> loadSuite(const std::string& file, std::string* error) {
  std::ifstream in(file);
  if (!in) {
    if (error) *error = "can't read " + file;
    return std::nullopt;
  }
  std::stringstream ss;
  ss << in.rdbuf();
  auto s = parseSuite(ss.str(), fs::path(file).parent_path().string(), error);
  if (s) s->path = file;
  return s;
}

namespace {

std::string xmlEscape(const std::string& s) {
  std::string out;
  for (char c : s) {
    switch (c) {
      case '&':
        out += "&amp;";
        break;
      case '<':
        out += "&lt;";
        break;
      case '>':
        out += "&gt;";
        break;
      case '"':
        out += "&quot;";
        break;
      default:
        if (static_cast<unsigned char>(c) < 0x20 && c != '\n' && c != '\t') out += ' ';
        else out += c;
    }
  }
  return out;
}

std::string seconds(double s) {
  std::ostringstream o;
  o.setf(std::ios::fixed);
  o.precision(3);
  o << s;
  return o.str();
}

}  // namespace

std::string junitXml(const Suite& suite, const std::vector<CaseResult>& results, const std::string& target,
                     const std::string& timestamp) {
  int failures = 0, skipped = 0;
  double total = 0;
  for (const auto& r : results) {
    failures += !r.passed && !r.skipped;
    skipped += r.skipped;
    total += r.seconds;
  }
  std::ostringstream o;
  o << "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n";
  o << "<testsuites tests=\"" << results.size() << "\" failures=\"" << failures << "\" time=\"" << seconds(total) << "\">\n";
  o << "  <testsuite name=\"" << xmlEscape(suite.name) << "\" tests=\"" << results.size() << "\" failures=\"" << failures
    << "\" errors=\"0\" skipped=\"" << skipped << "\" time=\"" << seconds(total) << "\" timestamp=\"" << xmlEscape(timestamp)
    << "\" hostname=\"" << xmlEscape(target) << "\">\n";
  for (const auto& r : results) {
    o << "    <testcase classname=\"" << xmlEscape(suite.name) << "\" name=\"" << xmlEscape(r.name) << "\" time=\""
      << seconds(r.seconds) << "\"";
    std::string log;
    for (const auto& l : r.log) log += l + "\n";
    if (r.passed && log.empty()) {
      o << "/>\n";
      continue;
    }
    o << ">\n";
    if (r.skipped) o << "      <skipped message=\"" << xmlEscape(r.failure) << "\"/>\n";
    else if (!r.passed)
      o << "      <failure message=\"" << xmlEscape(r.failure) << "\">" << xmlEscape(r.failure) << "</failure>\n";
    if (!log.empty()) o << "      <system-out>" << xmlEscape(log) << "</system-out>\n";
    o << "    </testcase>\n";
  }
  o << "  </testsuite>\n</testsuites>\n";
  return o.str();
}

}  // namespace c64::hwtest
