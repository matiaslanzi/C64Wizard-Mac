#pragma once
// External toolchain: Kick Assembler (build) and VICE (run/debug).
// Pure logic only (command lines and output parsing); the app runs the processes.

#include <optional>
#include <string>
#include <vector>

namespace c64 {

struct Diagnostic {
  enum class Severity { Error, Warning, Info };
  Severity severity = Severity::Error;
  std::string file;      // as reported by the assembler (absolute or relative to the source)
  int line = 0;          // 1-based, 0 if unknown
  int column = 0;        // 1-based, 0 if unknown
  int endLine = 0;
  int endColumn = 0;
  int basicLine = 0;     // BASIC line number (petcat), when line is unknown
  std::string message;
  bool operator==(const Diagnostic&) const = default;
};

struct KickAssBuild {
  std::string java = "java";
  std::string jar;                    // path to KickAss.jar
  std::string source;                 // main .asm file (absolute)
  std::string outputDir;              // -odir (absolute); empty = next to the source
  std::string outputFile;             // -o (file name); empty = <source>.prg
  std::vector<std::string> defines;   // -define NAME (Kick Assembler defines are flags)
  std::vector<std::string> libDirs;   // -libdir
  bool viceSymbols = true;            // -vicesymbols  -> <out>.vs (labels for the monitor)
  bool debugDump = true;              // -debugdump    -> <out>.dbg (source line mapping)
  std::string asmInfoFile;            // -asminfo all -asminfofile <file>; empty = off
  std::vector<std::string> extraArgs;

  // argv, starting with the java executable
  std::vector<std::string> commandLine() const;

  // Expected output paths, derived like Kick Assembler does.
  std::string programPath() const;
  std::string viceSymbolPath() const;
  std::string debugDumpPath() const;
};

// Splits a project config's defines ("A;B=1, C") into Kick Assembler -define flags.
// Kick Assembler only supports boolean defines, so values are dropped.
std::vector<std::string> splitDefines(const std::string& defines);

// Parses Kick Assembler's console output ("(file line:col) Error: message").
std::vector<Diagnostic> parseKickAssOutput(const std::string& output);

// Parses an -asminfo file ("[errors]" section: "error;l1,c1,l2,c2,fileIdx;message",
// with file names from the "[files]" section).
std::vector<Diagnostic> parseKickAssAsmInfo(const std::string& asmInfo);

// VICE's petcat turns a text BASIC listing into a tokenized PRG.
struct PetcatBuild {
  std::string petcat;            // e.g. /Applications/vice-arm64-gtk3-3.10/bin/petcat
  std::string source;            // .bas text file
  std::string output;            // .prg
  std::string version = "2";     // -w2 = BASIC V2 (C64, VIC-20); 65 = BASIC 65 (MEGA65) ...
  int loadAddress = -1;          // -l <hex>; -1 = petcat's default for the version ($0801 for 2)

  std::vector<std::string> commandLine() const;
  // petcat next to the x64sc executable (same bin folder)
  static std::string petcatNextTo(const std::string& viceExecutable);
};

// Parses petcat's console output ("... line 20: ..." style messages) into diagnostics.
std::vector<Diagnostic> parsePetcatOutput(const std::string& output, const std::string& source);

struct ViceLaunch {
  std::string executable;            // e.g. /Applications/vice-arm64-gtk3-3.10/bin/x64sc (or xvic)
  std::string program;               // .prg / .d64 / .t64 / .crt to autostart
  std::string monitorCommands;       // -moncommands file (e.g. Kick's .vs labels)
  bool binaryMonitor = false;        // -binarymonitor (for the debugger)
  int binaryMonitorPort = 6502;
  bool warp = false;
  std::vector<std::string> extraArgs;

  std::vector<std::string> commandLine() const;
};

}  // namespace c64
