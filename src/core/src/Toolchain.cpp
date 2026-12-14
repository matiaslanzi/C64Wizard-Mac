// Kick Assembler and petcat builds, and VICE command lines (see c64core/Toolchain.hpp).

#include "c64core/Toolchain.hpp"

#include <cstdio>

#include <cctype>
#include <filesystem>
#include <regex>
#include <sstream>

namespace c64 {
namespace fs = std::filesystem;

namespace {
std::string trim(const std::string& s) {
  const auto b = s.find_first_not_of(" \t\r\n");
  if (b == std::string::npos) return {};
  const auto e = s.find_last_not_of(" \t\r\n");
  return s.substr(b, e - b + 1);
}

int toInt(const std::string& s) {
  try {
    return std::stoi(s);
  } catch (...) { return 0; }
}
}  // namespace

std::vector<std::string> KickAssBuild::commandLine() const {
  std::vector<std::string> a{java, "-jar", jar, source};
  if (!outputDir.empty()) {
    a.push_back("-odir");
    a.push_back(outputDir);
  }
  if (!outputFile.empty()) {
    a.push_back("-o");
    a.push_back(outputFile);
  }
  for (const auto& d : defines) {
    a.push_back("-define");
    a.push_back(d);
  }
  for (const auto& l : libDirs) {
    a.push_back("-libdir");
    a.push_back(l);
  }
  if (viceSymbols) a.push_back("-vicesymbols");
  if (debugDump) a.push_back("-debugdump");
  if (!asmInfoFile.empty()) {
    a.push_back("-asminfo");
    a.push_back("all");
    a.push_back("-asminfofile");
    a.push_back(asmInfoFile);
  }
  a.insert(a.end(), extraArgs.begin(), extraArgs.end());
  return a;
}

std::string KickAssBuild::programPath() const {
  const fs::path src(source);
  const fs::path dir = outputDir.empty() ? src.parent_path() : fs::path(outputDir);
  const fs::path name = outputFile.empty() ? fs::path(src.stem().string() + ".prg") : fs::path(outputFile);
  return (dir / name).string();
}

std::string KickAssBuild::viceSymbolPath() const { return fs::path(programPath()).replace_extension(".vs").string(); }

std::string KickAssBuild::debugDumpPath() const { return fs::path(programPath()).replace_extension(".dbg").string(); }

std::vector<std::string> splitDefines(const std::string& defines) {
  std::vector<std::string> out;
  std::string cur;
  auto flush = [&] {
    std::string d = trim(cur);
    cur.clear();
    if (d.empty()) return;
    if (auto eq = d.find('='); eq != std::string::npos) d = trim(d.substr(0, eq));
    if (!d.empty()) out.push_back(d);
  };
  for (char c : defines) {
    if (c == ';' || c == ',' || c == '\n' || c == ' ') flush();
    else cur += c;
  }
  flush();
  return out;
}

std::vector<Diagnostic> parseKickAssOutput(const std::string& output) {
  // e.g. "  (/Users/me/game/main.asm 12:5) Error: Unknown symbol 'foo'"
  static const std::regex located(R"(\((.+?) (\d+):(\d+)\)\s*(Error|Warning):\s*(.*))");
  // e.g. "Error: Can't open file: foo.asm" (no location)
  static const std::regex bare(R"(^\s*(Error|Warning):\s*(.*)$)");

  std::vector<Diagnostic> out;
  std::istringstream in(output);
  std::string line;
  while (std::getline(in, line)) {
    if (!line.empty() && line.back() == '\r') line.pop_back();
    std::smatch m;
    if (std::regex_search(line, m, located)) {
      Diagnostic d;
      d.file = m[1];
      d.line = toInt(m[2]);
      d.column = toInt(m[3]);
      d.severity = m[4] == "Warning" ? Diagnostic::Severity::Warning : Diagnostic::Severity::Error;
      d.message = trim(m[5]);
      // Kick Assembler prints the first error twice (summary + detail); keep one.
      bool dup = false;
      for (const auto& o : out) dup |= o == d;
      if (!dup) out.push_back(std::move(d));
    } else if (std::regex_match(line, m, bare)) {
      Diagnostic d;
      d.severity = m[1] == "Warning" ? Diagnostic::Severity::Warning : Diagnostic::Severity::Error;
      d.message = trim(m[2]);
      bool dup = false;
      for (const auto& o : out) dup |= o.message == d.message;
      if (!dup) out.push_back(std::move(d));
    }
  }
  return out;
}

std::vector<Diagnostic> parseKickAssAsmInfo(const std::string& asmInfo) {
  std::vector<Diagnostic> out;
  std::vector<std::pair<int, std::string>> files;
  std::string section;
  std::istringstream in(asmInfo);
  std::string line;
  std::vector<std::string> pending;   // error lines may precede [files]

  while (std::getline(in, line)) {
    if (!line.empty() && line.back() == '\r') line.pop_back();
    if (line.empty()) continue;
    if (line.front() == '[') {
      section = line;
      continue;
    }
    if (section == "[files]") {
      const auto semi = line.find(';');
      if (semi != std::string::npos) files.emplace_back(toInt(line.substr(0, semi)), line.substr(semi + 1));
    } else if (section == "[errors]") {
      pending.push_back(line);
    }
  }

  for (const auto& e : pending) {
    // "error;3,9,3,12,1;Unknown symbol 'foo'"
    const auto s1 = e.find(';');
    if (s1 == std::string::npos) continue;
    const auto s2 = e.find(';', s1 + 1);
    if (s2 == std::string::npos) continue;
    Diagnostic d;
    std::string kind = e.substr(0, s1);
    for (auto& ch : kind) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    // Kick Assembler 5.25 writes "Error"; be lenient about case
    d.severity = kind == "warning" ? Diagnostic::Severity::Warning : Diagnostic::Severity::Error;
    std::vector<int> nums;
    std::istringstream range(e.substr(s1 + 1, s2 - s1 - 1));
    std::string n;
    while (std::getline(range, n, ',')) nums.push_back(toInt(n));
    if (nums.size() >= 5) {
      d.line = nums[0];
      d.column = nums[1];
      d.endLine = nums[2];
      d.endColumn = nums[3];
      for (const auto& [idx, name] : files)
        if (idx == nums[4]) d.file = name;
    }
    d.message = e.substr(s2 + 1);
    out.push_back(std::move(d));
  }
  return out;
}

std::vector<std::string> PetcatBuild::commandLine() const {
  // -w<n>: write (tokenize) for BASIC version n, -o output, -- then the input file
  std::vector<std::string> a{petcat, "-w" + version};
  if (loadAddress >= 0) {
    char b[8];
    std::snprintf(b, sizeof b, "%04x", static_cast<unsigned>(loadAddress) & 0xFFFFu);   // hex, no prefix
    a.insert(a.end(), {"-l", b});
  }
  a.insert(a.end(), {"-o", output, "--", source});
  return a;
}

std::string PetcatBuild::petcatNextTo(const std::string& viceExecutable) {
  return (fs::path(viceExecutable).parent_path() / "petcat").string();
}

std::vector<Diagnostic> parsePetcatOutput(const std::string& output, const std::string& source) {
  std::vector<Diagnostic> out;
  static const std::regex lineRef(R"([Ll]ine\s+(\d+))");
  std::istringstream in(output);
  std::string line;
  while (std::getline(in, line)) {
    if (!line.empty() && line.back() == '\r') line.pop_back();
    // petcat echoes its working directory; a path is never a diagnostic, even if it contains "error"
    if (const std::string t = trim(line); !t.empty() && t.front() == '/') continue;
    std::string lower = line;
    for (auto& ch : lower) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    const bool err = lower.find("error") != std::string::npos;
    const bool warn = lower.find("warning") != std::string::npos;
    if (!err && !warn) continue;
    Diagnostic d;
    d.severity = err ? Diagnostic::Severity::Error : Diagnostic::Severity::Warning;
    d.file = source;
    d.message = trim(line);
    std::smatch m;
    // petcat reports BASIC line numbers, not file lines; the app maps them to file lines
    if (std::regex_search(line, m, lineRef)) d.basicLine = toInt(m[1]);
    out.push_back(std::move(d));
  }
  return out;
}

std::vector<std::string> ViceLaunch::commandLine() const {
  std::vector<std::string> a{executable};
  if (!monitorCommands.empty()) {
    a.push_back("-moncommands");
    a.push_back(monitorCommands);
  }
  if (binaryMonitor) {
    a.push_back("-binarymonitor");
    a.push_back("-binarymonitoraddress");
    a.push_back("ip4://127.0.0.1:" + std::to_string(binaryMonitorPort));
  }
  if (warp) a.push_back("-warp");
  a.insert(a.end(), extraArgs.begin(), extraArgs.end());
  if (!program.empty()) {
    a.push_back("-autostart");
    a.push_back(program);
  }
  return a;
}

}  // namespace c64
