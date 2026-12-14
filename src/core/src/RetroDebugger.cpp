// Retro Debugger command lines and files (see c64core/RetroDebugger.hpp).

#include "c64core/RetroDebugger.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <set>

namespace c64::retrodebugger {

namespace {
std::string lowerExtension(const std::string& path) {
  const auto slash = path.find_last_of('/');
  const auto dot = path.find_last_of('.');
  if (dot == std::string::npos || (slash != std::string::npos && dot < slash)) return {};
  std::string e = path.substr(dot + 1);
  for (char& c : e) c = char(std::tolower(static_cast<unsigned char>(c)));
  return e;
}
bool isDiskName(const std::string& path) {
  const std::string e = lowerExtension(path);
  return e == "d64" || e == "g64";
}
}  // namespace

std::string mediaPath(const std::string& path) {
  // "image.d64:name": the image (a colon in a folder name stays: only after a disk extension)
  const auto colon = path.find_last_of(':');
  if (colon != std::string::npos && colon > 0 && isDiskName(path.substr(0, colon))) return path.substr(0, colon);
  return path;
}

std::optional<Media> mediaFor(const std::string& path) {
  const std::string e = lowerExtension(mediaPath(path));
  if (e == "prg") return Media::Program;
  if (e == "d64" || e == "g64") return Media::Disk;
  if (e == "tap") return Media::Tape;
  if (e == "crt") return Media::Cartridge;
  if (e == "vsf") return Media::Snapshot;
  return std::nullopt;
}

std::vector<std::string> arguments(const Launch& l) {
  const auto media = mediaFor(l.program);
  if (!media || l.program.empty()) return {};
  std::vector<std::string> a{"-c64", "-wait", std::to_string(std::max(0, l.waitMs))};
  // -debuginfo replaces all symbols, so the label file only when there is no .dbg
  if (!l.debugInfo.empty()) a.insert(a.end(), {"-debuginfo", l.debugInfo});
  else if (!l.symbols.empty()) a.insert(a.end(), {"-symbols", l.symbols});
  if (!l.breakpoints.empty()) a.insert(a.end(), {"-breakpoints", l.breakpoints});
  const std::string file = mediaPath(l.program);
  switch (*media) {
    case Media::Program: {
      a.insert(a.end(), {"-prg", file});
      if (l.jumpAddress) {
        char buf[8];
        std::snprintf(buf, sizeof buf, "$%04x", unsigned(*l.jumpAddress) & 0xffff);
        a.insert(a.end(), {"-jmp", buf});
      } else {
        a.push_back("-autojmp");   // runs it when it starts with a BASIC SYS line
      }
      break;
    }
    case Media::Disk:
      a.insert(a.end(), {"-d64", file, "-autorundisk"});
      break;
    case Media::Tape:
      a.insert(a.end(), {"-tap", file});
      break;
    case Media::Cartridge:
      a.insert(a.end(), {"-crt", file});
      break;
    case Media::Snapshot:
      a.insert(a.end(), {"-snapshot", file});
      break;
  }
  return a;
}

std::string breakpointsText(const std::vector<std::uint16_t>& addresses) {
  // (it ignores files shorter than 8 bytes, so the comment line is needed when there are none)
  std::string out = "# breakpoints from C64Wizard\n";
  std::set<std::uint16_t> seen;
  for (std::uint16_t a : addresses) {
    if (!seen.insert(a).second) continue;
    char buf[16];
    std::snprintf(buf, sizeof buf, "break %04X\n", unsigned(a));
    out += buf;
  }
  return out;
}

}  // namespace c64::retrodebugger
