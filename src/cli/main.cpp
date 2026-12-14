// c64w-build: headless build of a Kick Assembler source, printing diagnostics.
// Usage: c64w-build --jar KickAss.jar [--java java] [--define NAME]... source.asm
//        c64w-build --hwtest tests.hwtest.json [--target ultimate|vice] ... (see HwTestMain.cpp)
// Uses the same command line and error parsing as the IDE.

#include "c64core/Toolchain.hpp"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

namespace fs = std::filesystem;

static std::string quote(const std::string& s) {
  std::string q = "'";
  for (char c : s) {
    if (c == '\'') q += "'\\''";
    else q += c;
  }
  return q + "'";
}

#ifdef C64W_HWTEST
int runHardwareTests(int argc, char** argv);
#endif

int main(int argc, char** argv) {
#ifdef C64W_HWTEST
  for (int i = 1; i < argc; ++i)
    if (std::string(argv[i]) == "--hwtest") return runHardwareTests(argc, argv);
#endif
  c64::KickAssBuild b;
  for (int i = 1; i < argc; ++i) {
    const std::string a = argv[i];
    if (a == "--jar" && i + 1 < argc) b.jar = argv[++i];
    else if (a == "--java" && i + 1 < argc) b.java = argv[++i];
    else if (a == "--define" && i + 1 < argc) b.defines.push_back(argv[++i]);
    else b.source = fs::absolute(a).string();
  }
  if (b.jar.empty() || b.source.empty()) {
    std::cerr << "usage: c64w-build --jar KickAss.jar [--java java] [--define NAME]... source.asm\n";
    return 2;
  }
  const fs::path outDir = fs::path(b.source).parent_path() / "build";
  fs::create_directories(outDir);
  b.outputDir = outDir.string();
  b.asmInfoFile = (outDir / (fs::path(b.source).stem().string() + ".info")).string();
  fs::remove(b.asmInfoFile);
  fs::remove(b.programPath());

  std::string cmd;
  for (const auto& part : b.commandLine()) cmd += quote(part) + " ";
  cmd += "2>&1";
  std::cout << "$ " << cmd << "\n";

  std::string console;
  if (FILE* p = popen(cmd.c_str(), "r")) {
    char buf[4096];
    std::size_t n;
    while ((n = fread(buf, 1, sizeof buf, p)) > 0) console.append(buf, n);
    const int status = pclose(p);
    std::cout << console;
    std::cout << "exit status " << status << "\n";
  } else {
    std::cerr << "could not run java\n";
    return 1;
  }

  std::vector<c64::Diagnostic> diags;
  std::string source = "console";
  if (std::ifstream info(b.asmInfoFile); info) {
    std::stringstream ss;
    ss << info.rdbuf();
    diags = c64::parseKickAssAsmInfo(ss.str());
    source = "asminfo";
  }
  if (diags.empty()) {
    diags = c64::parseKickAssOutput(console);
    source = "console";
  }
  std::cout << "--- " << diags.size() << " diagnostic(s) from " << source << "\n";
  for (const auto& d : diags)
    std::cout << (d.severity == c64::Diagnostic::Severity::Error ? "error" : "warning") << ": " << d.file << ":" << d.line << ":"
              << d.column << ": " << d.message << "\n";
  const bool ok = fs::exists(b.programPath()) && diags.empty();
  std::cout << (ok ? "OK " + b.programPath() : std::string("FAILED")) << "\n";
  return ok ? 0 : 1;
}
