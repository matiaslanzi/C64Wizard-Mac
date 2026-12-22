// Tests for the Kick Assembler, petcat and VICE command lines and the starter templates.

#include "c64core/Toolchain.hpp"
#include "c64core/Project.hpp"
#include "c64core/Templates.hpp"

#include <gtest/gtest.h>

using namespace c64;

TEST(KickAss, CommandLine) {
  KickAssBuild b;
  b.jar = "/tools/KickAss.jar";
  b.source = "/game/main.asm";
  b.outputDir = "/game/build";
  b.defines = {"DEBUG"};
  b.asmInfoFile = "/game/build/main.info";
  const std::vector<std::string> expected{
      "java",  "-jar",         "/tools/KickAss.jar", "/game/main.asm", "-odir", "/game/build",  "-define",
      "DEBUG", "-vicesymbols", "-debugdump",         "-asminfo",       "all",   "-asminfofile", "/game/build/main.info"};
  EXPECT_EQ(b.commandLine(), expected);
  EXPECT_EQ(b.programPath(), "/game/build/main.prg");
  EXPECT_EQ(b.viceSymbolPath(), "/game/build/main.vs");
  EXPECT_EQ(b.debugDumpPath(), "/game/build/main.dbg");

  b.outputDir.clear();
  b.outputFile = "game.prg";
  EXPECT_EQ(b.programPath(), "/game/game.prg");
}

TEST(KickAss, SplitDefines) {
  EXPECT_EQ(splitDefines("DEBUG;LEVEL=2, CHEATS"), (std::vector<std::string>{"DEBUG", "LEVEL", "CHEATS"}));
  EXPECT_TRUE(splitDefines("  ").empty());
}

TEST(KickAss, ParseConsoleOutput) {
  const std::string out =
      "parsing\n"
      "flex pass 1\n"
      "Got 1 errors while executing:\n"
      "  (/Users/me/game/main.asm 12:5) Error: Unknown symbol 'foo'\n"
      "\n"
      "at line 12, column 5 in main.asm\n"
      "  (/Users/me/game/main.asm 12:5) Error: Unknown symbol 'foo'\r\n"
      "Error: Can't open file: missing.asm\n";
  auto d = parseKickAssOutput(out);
  ASSERT_EQ(d.size(), 2u);
  EXPECT_EQ(d[0].file, "/Users/me/game/main.asm");
  EXPECT_EQ(d[0].line, 12);
  EXPECT_EQ(d[0].column, 5);
  EXPECT_EQ(d[0].message, "Unknown symbol 'foo'");
  EXPECT_EQ(d[1].line, 0);
  EXPECT_EQ(d[1].message, "Can't open file: missing.asm");
}

TEST(KickAss, ParseAsmInfo) {
  const std::string info =
      "[libraries]\n"
      "Math;constant;PI\n"
      "[files]\n"
      "0;KickAss.jar:/include/autoinclude.asm\n"
      "1;/Users/me/game/main.asm\n"
      "[errors]\n"
      "Error;3,9,3,12,1;Unknown symbol 'foo'\n"
      "Warning;7,1,7,4,1;Something odd\n";
  auto d = parseKickAssAsmInfo(info);
  ASSERT_EQ(d.size(), 2u);
  EXPECT_EQ(d[0].file, "/Users/me/game/main.asm");
  EXPECT_EQ(d[0].line, 3);
  EXPECT_EQ(d[0].column, 9);
  EXPECT_EQ(d[0].endColumn, 12);
  EXPECT_EQ(d[0].message, "Unknown symbol 'foo'");
  EXPECT_EQ(d[1].severity, Diagnostic::Severity::Warning);
}

TEST(Vice, CommandLine) {
  ViceLaunch v;
  v.executable = "/Applications/vice/bin/x64sc";
  v.program = "/game/build/main.prg";
  v.monitorCommands = "/game/build/main.vs";
  const std::vector<std::string> expected{"/Applications/vice/bin/x64sc", "-moncommands", "/game/build/main.vs", "-autostart",
                                          "/game/build/main.prg"};
  EXPECT_EQ(v.commandLine(), expected);
  v.binaryMonitor = true;
  auto args = v.commandLine();
  EXPECT_NE(std::find(args.begin(), args.end(), "-binarymonitor"), args.end());
  EXPECT_EQ(args.back(), "/game/build/main.prg");
}

TEST(KickAss, ParseRealAsmInfo525) {
  // trimmed from a real Kick Assembler 5.25 run: [errors] comes before [files]
  const std::string info =
      "[version]\n5.25\n"
      "[errors]\n"
      "Error;2,12,2,25,0;Unknown symbol 'undefinedLabel'\n"
      "[syntax]\n"
      "label;2,1,2,6,0\n"
      "[files]\n"
      "0;/Users/me/smoketest/broken.asm\n"
      "1;KickAss.jar:/include/autoinclude.asm\n";
  auto d = parseKickAssAsmInfo(info);
  ASSERT_EQ(d.size(), 1u);
  EXPECT_EQ(d[0].severity, Diagnostic::Severity::Error);
  EXPECT_EQ(d[0].file, "/Users/me/smoketest/broken.asm");
  EXPECT_EQ(d[0].line, 2);
  EXPECT_EQ(d[0].column, 12);
  EXPECT_EQ(d[0].message, "Unknown symbol 'undefinedLabel'");
}

TEST(Templates, NewKickAssProject) {
  Project p = createKickAssProject("My Game", "main.asm");
  ASSERT_EQ(p.elements.size(), 1u);
  EXPECT_EQ(p.mainDocument, "main.asm");
  EXPECT_EQ(p.elements[0].assembler, AssemblerType::KickAssembler);
  EXPECT_EQ(p.elements[0].type, ElementType::AsmSource);
  const std::string src = templates::source(templates::Kind::Project, MachineType::C64, "", "My Game", "");
  EXPECT_NE(src.find("BasicUpstart2"), std::string::npos);
}

TEST(Petcat, CommandLine) {
  PetcatBuild p;
  p.petcat = PetcatBuild::petcatNextTo("/Applications/vice/bin/x64sc");
  p.source = "/game/hello.bas";
  p.output = "/game/build/hello.prg";
  const std::vector<std::string> expected{"/Applications/vice/bin/petcat", "-w2", "-o",
                                          "/game/build/hello.prg",         "--",  "/game/hello.bas"};
  EXPECT_EQ(p.commandLine(), expected);
}

TEST(Petcat, ParseOutputSkipsWorkingDirectory) {
  const std::string out =
      "/Users/me/error-tests/warnings\n"
      "error: line 30 - unknown control code: foo}\"\n"
      "\n";
  const auto diags = parsePetcatOutput(out, "/Users/me/error-tests/warnings/bad.bas");
  ASSERT_EQ(diags.size(), 1u);
  EXPECT_EQ(diags[0].severity, Diagnostic::Severity::Error);
  EXPECT_EQ(diags[0].basicLine, 30);
  EXPECT_EQ(diags[0].line, 0);
  EXPECT_EQ(diags[0].file, "/Users/me/error-tests/warnings/bad.bas");
}

TEST(Petcat, ParseCleanOutputHasNoDiagnostics) {
  EXPECT_TRUE(parsePetcatOutput("/Users/me/game\n", "/Users/me/game/hello.bas").empty());
}
