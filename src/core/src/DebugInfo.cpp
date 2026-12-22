// Kick Assembler's debug information (see c64core/DebugInfo.hpp).

#include "c64core/DebugInfo.hpp"

#include "c64core/BinaryIO.hpp"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <sstream>

namespace fs = std::filesystem;

namespace c64 {

bool isKickAssInclude(std::string_view file) { return file.starts_with("KickAss.jar:"); }

namespace {

std::string trim(const std::string& s) {
  std::size_t b = 0, e = s.size();
  while (b < e && std::isspace(static_cast<unsigned char>(s[b]))) ++b;
  while (e > b && std::isspace(static_cast<unsigned char>(s[e - 1]))) --e;
  return s.substr(b, e - b);
}

std::string decodeEntities(const std::string& s) {
  if (s.find('&') == std::string::npos) return s;
  std::string out;
  for (std::size_t i = 0; i < s.size(); ++i) {
    if (s[i] == '&') {
      static const std::pair<const char*, char> ents[] = {
          {"&amp;", '&'}, {"&lt;", '<'}, {"&gt;", '>'}, {"&quot;", '"'}, {"&apos;", '\''}};
      bool done = false;
      for (const auto& [name, ch] : ents) {
        const std::size_t n = std::char_traits<char>::length(name);
        if (s.compare(i, n, name) == 0) {
          out += ch;
          i += n - 1;
          done = true;
          break;
        }
      }
      if (done) continue;
    }
    out += s[i];
  }
  return out;
}

std::vector<std::string> splitComma(const std::string& line) {
  std::vector<std::string> out;
  std::string cur;
  for (char c : line) {
    if (c == ',') {
      out.push_back(trim(cur));
      cur.clear();
    } else {
      cur += c;
    }
  }
  out.push_back(trim(cur));
  return out;
}

std::optional<long> toNumber(const std::string& s) {
  if (s.empty()) return std::nullopt;
  try {
    std::size_t used = 0;
    long v = 0;
    if (s[0] == '$') v = std::stol(s.substr(1), &used, 16), ++used;
    else if (s.size() > 2 && s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) v = std::stol(s.substr(2), &used, 16), used += 2;
    else v = std::stol(s, &used, 10);
    if (used != s.size()) return std::nullopt;
    return v;
  } catch (...) { return std::nullopt; }
}

std::uint16_t addr(long v) { return static_cast<std::uint16_t>(v & 0xffff); }

// attribute value from the inside of a tag: name="..."
std::string attribute(const std::string& tag, const std::string& name) {
  const std::string key = name + "=\"";
  std::size_t p = tag.find(key);
  while (p != std::string::npos && p > 0 && !std::isspace(static_cast<unsigned char>(tag[p - 1]))) p = tag.find(key, p + 1);
  if (p == std::string::npos) return {};
  const std::size_t b = p + key.size();
  const std::size_t e = tag.find('"', b);
  return e == std::string::npos ? std::string() : decodeEntities(tag.substr(b, e - b));
}

std::string normalize(const std::string& path) {
  std::string p = path;
  std::replace(p.begin(), p.end(), '\\', '/');
  if (isKickAssInclude(p)) return p;
  return fs::path(p).lexically_normal().generic_string();
}

std::string fileName(const std::string& path) {
  const std::string n = normalize(path);
  const std::size_t s = n.find_last_of("/:");
  return s == std::string::npos ? n : n.substr(s + 1);
}

}  // namespace

std::optional<DebugInfo> DebugInfo::parseKickAssDebugDump(const std::string& xml, std::string* error) {
  auto fail = [&](const std::string& why) -> std::optional<DebugInfo> {
    if (error) *error = why;
    return std::nullopt;
  };
  if (xml.find("<C64debugger") == std::string::npos) return fail("not a Kick Assembler debug dump (no <C64debugger>)");

  DebugInfo info;
  std::string section, segment, block;
  std::size_t pos = 0;
  while (pos < xml.size()) {
    const std::size_t lt = xml.find('<', pos);
    const std::string text = xml.substr(pos, (lt == std::string::npos ? xml.size() : lt) - pos);
    // text content: one record per line
    if (!section.empty()) {
      std::istringstream lines(text);
      std::string raw;
      while (std::getline(lines, raw)) {
        const std::string line = decodeEntities(trim(raw));
        if (line.empty()) continue;
        if (section == "Sources") {
          const std::size_t comma = line.find(',');
          if (comma == std::string::npos) continue;
          const auto idx = toNumber(trim(line.substr(0, comma)));
          if (!idx || *idx < 0 || *idx > 100000) continue;
          if (info.m_sources.size() <= static_cast<std::size_t>(*idx)) info.m_sources.resize(static_cast<std::size_t>(*idx) + 1);
          info.m_sources[static_cast<std::size_t>(*idx)] = trim(line.substr(comma + 1));
        } else if (section == "Block") {
          // START,END,FILE_IDX,LINE1,COL1,LINE2,COL2
          const auto f = splitComma(line);
          if (f.size() < 7) continue;
          long v[7];
          bool ok = true;
          for (int i = 0; i < 7 && ok; ++i) {
            auto n = toNumber(f[static_cast<std::size_t>(i)]);
            ok = n.has_value();
            if (ok) v[i] = *n;
          }
          if (!ok) continue;
          DebugRange r;
          r.start = addr(v[0]);
          r.end = addr(v[1]);
          r.fileIndex = static_cast<int>(v[2]);
          r.line = static_cast<int>(v[3]);
          r.column = static_cast<int>(v[4]);
          r.endLine = static_cast<int>(v[5]);
          r.endColumn = static_cast<int>(v[6]);
          r.segment = segment;
          r.block = block;
          info.m_ranges.push_back(std::move(r));
        } else if (section == "Labels") {
          // SEGMENT,ADDRESS,NAME,[START,END,]FILE_IDX,LINE1,COL1,LINE2,COL2
          // (Kick Assembler 5.x writes 8 fields although the header lists 10.)
          const auto f = splitComma(line);
          if (f.size() < 3) continue;
          auto a = toNumber(f[1]);
          if (!a) continue;
          DebugLabel l;
          l.segment = f[0];
          l.address = addr(*a);
          l.name = f[2];
          if (f.size() >= 8) {
            const std::size_t base = f.size() - 5;
            l.fileIndex = static_cast<int>(toNumber(f[base]).value_or(-1));
            l.line = static_cast<int>(toNumber(f[base + 1]).value_or(0));
          }
          info.m_labels.push_back(std::move(l));
        }
      }
    }
    if (lt == std::string::npos) break;
    const std::size_t gt = xml.find('>', lt);
    if (gt == std::string::npos) break;
    const std::string tag = xml.substr(lt + 1, gt - lt - 1);
    pos = gt + 1;
    if (tag.empty() || tag[0] == '?' || tag[0] == '!') continue;
    const bool closing = tag[0] == '/';
    std::string name = closing ? tag.substr(1) : tag;
    name = name.substr(0, name.find_first_of(" \t\r\n/"));
    const bool selfClosing = !closing && tag.back() == '/';
    if (closing) {
      if (name == "Block") section.clear();
      else if (name == "Segment") segment.clear();
      else if (name == section) section.clear();
      continue;
    }
    if (selfClosing) continue;
    if (name == "Sources" || name == "Labels") section = name;
    else if (name == "Segment") segment = attribute(tag, "name");
    else if (name == "Block") {
      section = "Block";
      block = attribute(tag, "name");
    } else if (name != "C64debugger") section.clear();   // Breakpoints, Watchpoints, ...
  }
  return info;
}

void DebugInfo::addViceSymbols(const std::string& vs) {
  std::istringstream in(vs);
  std::string line;
  while (std::getline(in, line)) {
    std::istringstream w(trim(line));
    std::string cmd, address, name;
    if (!(w >> cmd >> address >> name)) continue;
    if (cmd != "al" && cmd != "add_label") continue;
    if (const std::size_t colon = address.find(':'); colon != std::string::npos) address = address.substr(colon + 1);
    long value = 0;
    try {
      std::size_t used = 0;
      value = std::stol(address, &used, 16);
      if (used != address.size()) continue;
    } catch (...) { continue; }
    if (!name.empty() && name[0] == '.') name.erase(0, 1);
    if (name.empty() || labelAddress(name)) continue;
    DebugLabel l;
    l.name = name;
    l.address = addr(value);
    m_labels.push_back(std::move(l));
  }
}

std::optional<DebugInfo> DebugInfo::loadKickAss(const std::string& dbgPath, const std::string& vsPath, std::string* error) {
  const auto dbg = readFile(dbgPath);
  if (!dbg) {
    if (error) *error = "cannot read " + dbgPath;
    return std::nullopt;
  }
  auto info = parseKickAssDebugDump(std::string(dbg->begin(), dbg->end()), error);
  if (!info) return info;
  if (!vsPath.empty())
    if (const auto vs = readFile(vsPath)) info->addViceSymbols(std::string(vs->begin(), vs->end()));
  return info;
}

std::optional<int> DebugInfo::sourceIndex(const std::string& file) const {
  const std::string want = normalize(file);
  for (std::size_t i = 0; i < m_sources.size(); ++i)
    if (normalize(m_sources[i]) == want) return static_cast<int>(i);
  // the same file reached through another path (symlink, /var -> /private/var)
  std::error_code ec;
  const fs::path canonicalWant = fs::weakly_canonical(fs::path(want), ec);
  if (!ec && !isKickAssInclude(want))
    for (std::size_t i = 0; i < m_sources.size(); ++i) {
      if (isKickAssInclude(m_sources[i])) continue;
      std::error_code ec2;
      if (fs::weakly_canonical(fs::path(normalize(m_sources[i])), ec2) == canonicalWant && !ec2) return static_cast<int>(i);
    }
  // otherwise match by file name if it is unique
  const std::string name = fileName(file);
  std::optional<int> found;
  for (std::size_t i = 0; i < m_sources.size(); ++i) {
    if (fileName(m_sources[i]) != name) continue;
    if (found) return std::nullopt;
    found = static_cast<int>(i);
  }
  return found;
}

std::optional<SourceLocation> DebugInfo::locationFor(std::uint16_t address) const {
  const DebugRange* best = nullptr;
  for (const auto& r : m_ranges) {
    if (address < r.start || address > r.end) continue;
    if (!best || (r.end - r.start) < (best->end - best->start)) best = &r;
  }
  if (!best) return std::nullopt;
  SourceLocation loc;
  if (best->fileIndex >= 0 && static_cast<std::size_t>(best->fileIndex) < m_sources.size())
    loc.file = m_sources[static_cast<std::size_t>(best->fileIndex)];
  loc.line = best->line;
  loc.column = best->column;
  loc.endLine = best->endLine;
  loc.endColumn = best->endColumn;
  return loc;
}

std::vector<std::uint16_t> DebugInfo::addressesFor(const std::string& file, int line) const {
  std::vector<std::uint16_t> out;
  const auto idx = sourceIndex(file);
  if (!idx) return out;
  for (const auto& r : m_ranges)
    if (r.fileIndex == *idx && r.line == line) out.push_back(r.start);
  std::sort(out.begin(), out.end());
  out.erase(std::unique(out.begin(), out.end()), out.end());
  return out;
}

std::optional<DebugInfo::Resolved> DebugInfo::resolveBreakpoint(const std::string& file, int line, int maxLinesForward) const {
  for (int l = line; l <= line + std::max(0, maxLinesForward); ++l) {
    auto a = addressesFor(file, l);
    if (!a.empty()) return Resolved{l, std::move(a)};
  }
  return std::nullopt;
}

std::optional<std::uint16_t> DebugInfo::labelAddress(const std::string& name) const {
  for (const auto& l : m_labels)
    if (l.name == name) return l.address;
  return std::nullopt;
}

std::vector<std::string> DebugInfo::labelsAt(std::uint16_t address) const {
  std::vector<std::string> out;
  for (const auto& l : m_labels)
    if (l.address == address) out.push_back(l.name);
  return out;
}

}  // namespace c64
