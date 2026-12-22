// Machines: BASIC start addresses, CPUs, petcat versions, emulator command lines, starters.
#include "c64core/Machine.hpp"
#include "c64core/ProjectFile.hpp"
#include "c64core/Templates.hpp"
#include "c64core/Toolchain.hpp"

#include <gtest/gtest.h>

using namespace c64;
using V = std::vector<std::string>;

namespace {
std::string asmStarter(MachineType m, const std::string& model, const std::string& title) {
  return templates::source(templates::Kind::Project, m, model, title, "");
}
std::string basicStarter(MachineType m, const std::string& title, const std::string& model = {}) {
  return templates::source(templates::Kind::BasicFile, m, model, title, "");
}
}  // namespace

TEST(Machine, BasicStartAndScreens) {
  EXPECT_EQ(machines::basicStart(MachineType::C64), 0x0801);
  EXPECT_EQ(machines::basicStart(MachineType::VIC20, ""), 0x1001);
  EXPECT_EQ(machines::basicStart(MachineType::VIC20, "3k"), 0x0401);
  for (const char* m : {"8k", "16k", "24k"}) EXPECT_EQ(machines::basicStart(MachineType::VIC20, m), 0x1201);
  EXPECT_EQ(machines::basicStart(MachineType::Mega65), 0x2001);
  EXPECT_EQ(machines::basicStart(MachineType::CommanderX16), 0x0801);
  EXPECT_EQ(machines::screenAddress(MachineType::VIC20, ""), 0x1E00);
  EXPECT_EQ(machines::colorAddress(MachineType::VIC20, ""), 0x9600);
  EXPECT_EQ(machines::screenAddress(MachineType::VIC20, "8k"), 0x1000);
  EXPECT_EQ(machines::colorAddress(MachineType::VIC20, "8k"), 0x9400);
  EXPECT_EQ(machines::screenColumns(MachineType::VIC20), 22);
  EXPECT_EQ(machines::screenRows(MachineType::VIC20), 23);
}

TEST(Machine, ToolsPerMachine) {
  EXPECT_EQ(machines::kickAssCpu(MachineType::CommanderX16), "_65c02");
  EXPECT_EQ(machines::kickAssCpu(MachineType::VIC20), "_6502NoIllegals");
  EXPECT_FALSE(machines::kickAssSupportsFullCpu(MachineType::Mega65));
  EXPECT_EQ(machines::petcatVersion(MachineType::Mega65), "65");
  EXPECT_EQ(machines::petcatVersion(MachineType::VIC20), "2");
  EXPECT_EQ(machines::emulator(MachineType::VIC20), Emulator::Vice);
  EXPECT_EQ(machines::emulator(MachineType::Mega65), Emulator::Xemu);
  EXPECT_EQ(machines::emulator(MachineType::CommanderX16), Emulator::X16Emu);
  EXPECT_EQ(machines::viceProgram(MachineType::VIC20), "xvic");
  EXPECT_EQ(machines::viceProgram(MachineType::C64), "x64sc");
  EXPECT_EQ(machines::viceArguments(MachineType::VIC20, ""), (V{"-memory", "none"}));
  EXPECT_EQ(machines::viceArguments(MachineType::VIC20, "8k"), (V{"-memory", "8k"}));
  EXPECT_TRUE(machines::viceArguments(MachineType::C64, "8k").empty());
  EXPECT_TRUE(machines::viceDebugging(MachineType::VIC20));
  EXPECT_FALSE(machines::viceDebugging(MachineType::CommanderX16));
}

TEST(Machine, Vic20MemoryNames) {
  for (auto m : {Vic20Memory::Unexpanded, Vic20Memory::Plus3K, Vic20Memory::Plus8K, Vic20Memory::Plus16K, Vic20Memory::Plus24K})
    EXPECT_EQ(vic20MemoryFromString(toString(m)), m);
  EXPECT_EQ(vic20MemoryFromString("8K"), Vic20Memory::Plus8K);
  EXPECT_FALSE(vic20MemoryFromString("5k"));
  Project p;
  p.memory = "16k";
  EXPECT_EQ(vic20Memory(p), Vic20Memory::Plus16K);
  p.memory = "bad";
  EXPECT_EQ(vic20Memory(p), Vic20Memory::Unexpanded);
}

TEST(Machine, ProjectKeepsMachineAndMemory) {
  Project p = createKickAssProject("Vic", "main.asm");
  p.machine = MachineType::VIC20;
  p.memory = "8k";
  const std::string json = saveProjectToString(p);
  EXPECT_NE(json.find("\"memory\""), std::string::npos);
  auto back = loadProjectFromString(json);
  ASSERT_TRUE(back.project);
  EXPECT_EQ(back.project->machine, MachineType::VIC20);
  EXPECT_EQ(back.project->memory, "8k");
  // a C64 project has no memory key (files stay as they were)
  EXPECT_EQ(saveProjectToString(createKickAssProject("C", "main.asm")).find("\"memory\""), std::string::npos);
}

TEST(Machine, Starters) {
  EXPECT_NE(asmStarter(MachineType::VIC20, "", "T").find("* = $1001 \"Basic\""), std::string::npos);
  EXPECT_NE(asmStarter(MachineType::VIC20, "", "T").find(".const SCREEN = $1e00"), std::string::npos);
  EXPECT_NE(asmStarter(MachineType::VIC20, "3k", "T").find("* = $0401 \"Basic\""), std::string::npos);
  EXPECT_NE(asmStarter(MachineType::VIC20, "8k", "T").find("* = $1201 \"Basic\""), std::string::npos);
  EXPECT_NE(asmStarter(MachineType::VIC20, "8k", "T").find(".const SCREEN = $1000"), std::string::npos);
  EXPECT_NE(asmStarter(MachineType::Mega65, "", "T").find("* = $2001 \"Basic\""), std::string::npos);
  const std::string x16 = asmStarter(MachineType::CommanderX16, "", "T");
  EXPECT_NE(x16.find(".cpu _65c02"), std::string::npos);
  EXPECT_NE(x16.find("* = $0801 \"Basic\""), std::string::npos);
  EXPECT_NE(asmStarter(MachineType::C64, "", "T").find("BasicUpstart2"), std::string::npos);
  EXPECT_NE(basicStarter(MachineType::VIC20, "T").find("poke 36879"), std::string::npos);
  EXPECT_NE(basicStarter(MachineType::Mega65, "T").find("border"), std::string::npos);
  EXPECT_EQ(basicStarter(MachineType::CommanderX16, "T").find('{'), std::string::npos);
}

TEST(Machine, PetcatLoadAddress) {
  PetcatBuild b{"/v/petcat", "/p/a.bas", "/p/a.prg"};
  EXPECT_EQ(b.commandLine(), (V{"/v/petcat", "-w2", "-o", "/p/a.prg", "--", "/p/a.bas"}));
  b.loadAddress = 0x1001;
  EXPECT_EQ(b.commandLine(), (V{"/v/petcat", "-w2", "-l", "1001", "-o", "/p/a.prg", "--", "/p/a.bas"}));
  b.version = "65";
  b.loadAddress = -1;
  EXPECT_EQ(b.commandLine()[1], "-w65");
}

TEST(Machine, XemuCommandLines) {
  XemuLaunch x{"/x/xmega65", "/p/main.prg"};
  EXPECT_EQ(x.commandLine(), (V{"/x/xmega65", "-prg", "/p/main.prg"}));
  x.program = "/p/disk.d81";
  EXPECT_EQ(x.commandLine(), (V{"/x/xmega65", "-8", "/p/disk.d81", "-autoload"}));
  x.program = "/p/main.bas";
  x.basicText = true;
  EXPECT_EQ(x.commandLine(), (V{"/x/xmega65", "-importbas", "/p/main.bas"}));
  x.basicText = false;
  x.program = "/p/disk.d64";
  EXPECT_TRUE(x.commandLine().empty());
}

TEST(Machine, X16CommandLines) {
  X16Launch x;
  x.executable = "/x/x16emu";
  x.program = "/p/main.prg";
  EXPECT_EQ(x.commandLine(), (V{"/x/x16emu", "-scale", "2", "-prg", "/p/main.prg", "-run"}));
  x.debug = true;
  x.debugAddress = 0x0810;
  x.rom = "/x/rom.bin";
  x.scale = 0;
  EXPECT_EQ(x.commandLine(), (V{"/x/x16emu", "-rom", "/x/rom.bin", "-debug", "0810", "-prg", "/p/main.prg", "-run"}));
  x.debug = false;
  x.rom.clear();
  x.basicText = true;
  x.program = "/p/main.bas";
  EXPECT_EQ(x.commandLine(), (V{"/x/x16emu", "-bas", "/p/main.bas", "-run"}));
}

// The machines VICE emulates beyond the C64 and VIC-20 (facts from VICE 3.10's -help and petcat)
TEST(Machine, ViceMachines) {
  EXPECT_EQ(machines::supported(), (std::vector<MachineType>{MachineType::C64, MachineType::VIC20, MachineType::C128,
                                                             MachineType::Plus4, MachineType::PET, MachineType::CBM}));
  EXPECT_FALSE(machines::isSupported(MachineType::Mega65));
  EXPECT_TRUE(machines::isSupported(MachineType::Commodore116));
  struct Case {
    MachineType m;
    std::string model;
    std::uint16_t basic, screen;
    int cols;
    std::string petcat, vice;
    V args;
  } cases[] = {
      {MachineType::C64, "", 0x0801, 0x0400, 40, "2", "x64sc", {}},
      {MachineType::C64, "dtv", 0x0801, 0x0400, 40, "2", "x64dtv", {}},
      {MachineType::C64, "scpu", 0x0801, 0x0400, 40, "2", "xscpu64", {}},
      {MachineType::C128, "", 0x1C01, 0x0400, 40, "70", "x128", {"-40col"}},
      {MachineType::C128, "80", 0x1C01, 0, 80, "70", "x128", {"-80col"}},
      {MachineType::Plus4, "", 0x1001, 0x0C00, 40, "3", "xplus4", {"-model", "plus4"}},
      {MachineType::Plus4, "c16", 0x1001, 0x0C00, 40, "3", "xplus4", {"-model", "c16"}},
      {MachineType::Commodore116, "", 0x1001, 0x0C00, 40, "3", "xplus4", {"-model", "c16"}},
      {MachineType::PET, "", 0x0401, 0x8000, 40, "40", "xpet", {"-model", "4032"}},
      {MachineType::PET, "8032", 0x0401, 0x8000, 80, "40", "xpet", {"-model", "8032"}},
      {MachineType::PET, "3032", 0x0401, 0x8000, 40, "2", "xpet", {"-model", "3032"}},
      {MachineType::PET, "2001", 0x0401, 0x8000, 40, "1p", "xpet", {"-model", "2001"}},
      {MachineType::CBM, "", 0x0003, 0xD000, 80, "40", "xcbm2", {"-model", "610", "-autostartprgmode", "1"}},
      {MachineType::CBM, "720", 0x0003, 0xD000, 80, "40", "xcbm2", {"-model", "720", "-autostartprgmode", "1"}},
      {MachineType::CBM, "510", 0x0003, 0xD000, 40, "40", "xcbm5x0", {"-model", "510", "-autostartprgmode", "1"}},
  };
  for (const auto& c : cases) {
    SCOPED_TRACE(machines::displayName(c.m) + " " + c.model);
    EXPECT_EQ(machines::basicStart(c.m, c.model), c.basic);
    EXPECT_EQ(machines::screenAddress(c.m, c.model), c.screen);
    EXPECT_EQ(machines::screenColumns(c.m, c.model), c.cols);
    EXPECT_EQ(machines::petcatVersion(c.m, c.model), c.petcat);
    EXPECT_EQ(machines::viceProgram(c.m, c.model), c.vice);
    EXPECT_EQ(machines::viceArguments(c.m, c.model), c.args);
    EXPECT_TRUE(machines::viceDebugging(c.m));
    const std::string src = asmStarter(c.m, c.model, "T");
    if (c.m != MachineType::C64 && c.m != MachineType::CBM)
      EXPECT_NE(src.find("* = " + std::string(c.basic == 0x1C01   ? "$1c01"
                                              : c.basic == 0x1001 ? "$1001"
                                                                  : "$0401")),
                std::string::npos);
    EXPECT_FALSE(basicStarter(c.m, "T", c.model).empty());
  }
  EXPECT_EQ(machines::kickAssCpu(MachineType::C64, "dtv"), "dtv");
  EXPECT_NE(asmStarter(MachineType::C64, "dtv", "T").find(".cpu dtv"), std::string::npos);
  EXPECT_FALSE(machines::kickAssSupportsFullCpu(MachineType::C64, "scpu"));
  EXPECT_NE(asmStarter(MachineType::C64, "scpu", "T").find("no 65816"), std::string::npos);
  EXPECT_EQ(machines::colorAddress(MachineType::Plus4), 0x0800);
  EXPECT_EQ(machines::colorAddress(MachineType::PET), 0);
  EXPECT_EQ(machines::colorAddress(MachineType::CBM, "510"), 0xD400);
  EXPECT_EQ(machines::basicName(MachineType::C128), "BASIC 7.0");
  EXPECT_EQ(machines::basicName(MachineType::PET, "2001"), "BASIC 1");
  EXPECT_EQ(machines::viceRomFolder(MachineType::Plus4), "PLUS4");
  EXPECT_EQ(machines::viceRomFolder(MachineType::CBM), "CBM-II");
  // the CBM-II starter copies a few bytes to bank 15, which switch to bank 1 where it runs
  const std::string cbm = asmStarter(MachineType::CBM, "", "T");
  EXPECT_NE(cbm.find("toIntString(stubEnd - start - 1)"), std::string::npos);
  EXPECT_NE(cbm.find("        sta $00 "), std::string::npos);
  EXPECT_NE(cbm.find(".const TEXT_BANK = 1"), std::string::npos);
  EXPECT_NE(asmStarter(MachineType::CBM, "510", "T").find(".const TEXT_BANK = 0"), std::string::npos);
  EXPECT_NE(cbm.find("* = $0003 \"Basic\""), std::string::npos);
  EXPECT_NE(cbm.find("* = $0400 \"Main\""), std::string::npos);
  EXPECT_NE(cbm.find(".byte $dc              // BANK"), std::string::npos);
}

TEST(Machine, Models) {
  EXPECT_EQ(machines::models(MachineType::PET).size(), 4u);
  EXPECT_EQ(machines::models(MachineType::PET).front().id, "");
  EXPECT_EQ(machines::normalizedModel(MachineType::PET, "8032"), "8032");
  EXPECT_EQ(machines::normalizedModel(MachineType::PET, "4032"), "");
  EXPECT_EQ(machines::normalizedModel(MachineType::PET, "9000"), "");
  EXPECT_EQ(machines::normalizedModel(MachineType::Plus4, "C116"), "c16");
  EXPECT_EQ(machines::normalizedModel(MachineType::VIC20, "8K"), "8k");
  EXPECT_EQ(machines::modelName(MachineType::CBM, "510"), "CBM 510 / P500 (64K, 40 columns, xcbm5x0)");
  Project p = createKickAssProject("P", "main.asm");
  p.machine = MachineType::PET;
  p.model = "8032";
  const std::string json = saveProjectToString(p);
  EXPECT_NE(json.find("\"model\": \"8032\""), std::string::npos);
  auto back = loadProjectFromString(json);
  ASSERT_TRUE(back.project);
  EXPECT_EQ(back.project->model, "8032");
  EXPECT_EQ(machines::projectModel(*back.project), "8032");
  p.machine = MachineType::VIC20;
  p.memory = "16k";
  EXPECT_EQ(machines::projectModel(p), "16k");
  EXPECT_EQ(saveProjectToString(createKickAssProject("C", "main.asm")).find("\"model\""), std::string::npos);
}

// Where BASIC keeps its current line number (checked in VICE on each ROM).
TEST(Machine, BasicLineAddress) {
  EXPECT_EQ(machines::basicLineAddress(MachineType::C64), 0x39);
  EXPECT_EQ(machines::basicLineAddress(MachineType::C64, "dtv"), 0x39);
  EXPECT_EQ(machines::basicLineAddress(MachineType::VIC20, "8k"), 0x39);
  EXPECT_EQ(machines::basicLineAddress(MachineType::Plus4, "c16"), 0x39);
  EXPECT_EQ(machines::basicLineAddress(MachineType::C128, "80"), 0x3b);
  EXPECT_EQ(machines::basicLineAddress(MachineType::PET), 0x36);
  EXPECT_EQ(machines::basicLineAddress(MachineType::PET, "3032"), 0x36);
  EXPECT_EQ(machines::basicLineAddress(MachineType::PET, "2001"), 0x88);
  EXPECT_EQ(machines::basicLineAddress(MachineType::CBM), 0);
}

TEST(Machine, BasicLineNumbers) {
  const auto n = machines::basicLineNumbers("10 print \"hi\"\n\n  20 goto 10\nrem no number\n63999 end\n64000 x\n");
  const std::map<int, int> want{{1, 10}, {3, 20}, {5, 63999}};
  EXPECT_EQ(n, want);
  EXPECT_TRUE(machines::basicLineNumbers("").empty());
}
