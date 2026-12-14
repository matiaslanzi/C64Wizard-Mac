#pragma once

// Command lines for Retro Debugger / "C64 65XE NES Debugger" by Marcin Skoczylas (Slajerek),
// an external emulator with its own debugger windows. The options are the ones its
// C64CommandLine.cpp parses: -c64, -wait <ms>, -prg/-d64/-tap/-crt/-snapshot <file>, -autojmp,
// -jmp <addr>, -autorundisk, -debuginfo <file.dbg> (Kick Assembler's -debugdump),
// -symbols <file> (VICE labels) and -breakpoints <file>.

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace c64::retrodebugger {

enum class Media { Program, Disk, Tape, Cartridge, Snapshot };

// What a build target is, by its extension (.prg, .d64/.g64, .tap, .crt, .vsf); "disk.d64:file"
// counts as the disk. Empty for anything it can't load.
std::optional<Media> mediaFor(const std::string& path);
// "disk.d64:file" -> "disk.d64" (it starts the first program of a disk), anything else as it is.
std::string mediaPath(const std::string& path);

struct Launch {
  std::string program;      // what was built
  std::string debugInfo;    // Kick Assembler .dbg: source lines and labels
  std::string symbols;      // VICE label file, used when there is no .dbg
  std::string breakpoints;  // a file from breakpointsText()
  std::optional<int> jumpAddress;   // start here instead of the BASIC SYS line
  int waitMs = 700;         // the emulator has to be up before loading (its own default for PRGs)
};

// The arguments after the executable; empty if the program can't be loaded.
std::vector<std::string> arguments(const Launch& launch);

// Its breakpoints file: "break 0810" per address.
std::string breakpointsText(const std::vector<std::uint16_t>& addresses);

}  // namespace c64::retrodebugger
