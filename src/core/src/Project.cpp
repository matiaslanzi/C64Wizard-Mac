// The project model (see c64core/Project.hpp).

#include "c64core/Project.hpp"

#include <array>

namespace c64 {
namespace {

template <typename E, std::size_t N>
std::string enumName(E v, const std::array<const char*, N>& names) {
  const auto i = static_cast<std::size_t>(v);
  return i < N ? names[i] : std::to_string(i);
}

template <typename E, std::size_t N>
std::optional<E> enumFromName(const std::string& s, const std::array<const char*, N>& names) {
  for (std::size_t i = 0; i < N; ++i)
    if (s == names[i]) return static_cast<E>(i);
  // numeric fallback for values newer than this table
  if (!s.empty() && s.find_first_not_of("0123456789") == std::string::npos) return static_cast<E>(std::stoul(s));
  return std::nullopt;
}

constexpr std::array<const char*, 17> kElementTypes = {"invalid",       "asm",         "spriteset", "charset", "basic",
                                                       "graphicscreen", "charscreen",  "map",       "folder",  "solution",
                                                       "project",       "disassembly", "binary",    "media",   "valuetable",
                                                       "text",          "path"};

constexpr std::array<const char*, 10> kAssemblers = {"auto",         "native", "pds",           "dasm", "c64asm",
                                                     "cbmprgstudio", "tasm",   "kickassembler", "acme", "turbomacropro"};

constexpr std::array<const char*, 17> kMachines = {"any",  "c64",       "vic20",      "c128",  "plus4", "pet",
                                                   "cbm",  "atari2600", "mega65",     "nes",   "x16",   "cpc",
                                                   "zx80", "zx81",      "zxspectrum", "amiga", "c116"};

constexpr std::array<const char*, 37> kTargets = {"none",
                                                  "plain",
                                                  "prg",
                                                  "t64",
                                                  "cart8k.bin",
                                                  "cart8k.crt",
                                                  "cart16k.bin",
                                                  "cart16k.crt",
                                                  "d64",
                                                  "magicdesk64k.bin",
                                                  "magicdesk64k.crt",
                                                  "tap",
                                                  "easyflash.bin",
                                                  "easyflash.crt",
                                                  "rgcd.bin",
                                                  "rgcd.crt",
                                                  "gmod2.bin",
                                                  "gmod2.crt",
                                                  "d81",
                                                  "ultimax4k.bin",
                                                  "ultimax4k.crt",
                                                  "ultimax8k.bin",
                                                  "ultimax8k.crt",
                                                  "ultimax16k.bin",
                                                  "ultimax16k.crt",
                                                  "magicdesk32k.bin",
                                                  "magicdesk32k.crt",
                                                  "magicdesk128k.bin",
                                                  "magicdesk128k.crt",
                                                  "magicdesk256k.bin",
                                                  "magicdesk256k.crt",
                                                  "magicdesk512k.bin",
                                                  "magicdesk512k.crt",
                                                  "magicdesk1m.bin",
                                                  "magicdesk1m.crt",
                                                  "dsk",
                                                  "nes"};

}  // namespace

std::string toString(ElementType v) { return enumName(v, kElementTypes); }
std::string toString(AssemblerType v) { return enumName(v, kAssemblers); }
std::string toString(MachineType v) { return enumName(v, kMachines); }
std::string toString(CompileTarget v) { return enumName(v, kTargets); }

std::optional<ElementType> elementTypeFromString(const std::string& s) { return enumFromName<ElementType>(s, kElementTypes); }
std::optional<AssemblerType> assemblerTypeFromString(const std::string& s) { return enumFromName<AssemblerType>(s, kAssemblers); }
std::optional<MachineType> machineTypeFromString(const std::string& s) { return enumFromName<MachineType>(s, kMachines); }
std::optional<CompileTarget> compileTargetFromString(const std::string& s) { return enumFromName<CompileTarget>(s, kTargets); }

Project Project::createDefault(const std::string& name) {
  Project p;
  p.name = name;
  p.configs.push_back({"Default", "", ""});
  return p;
}

ProjectElement makeAsmElement(const std::string& relativeFile, const std::vector<std::string>& configNames) {
  ProjectElement el;
  el.type = ElementType::AsmSource;
  el.file = relativeFile;
  const auto slash = relativeFile.find_last_of('/');
  el.name = slash == std::string::npos ? relativeFile : relativeFile.substr(slash + 1);
  el.assembler = AssemblerType::KickAssembler;
  el.targetType = CompileTarget::PRG;
  for (const auto& c : configNames) el.configSettings.emplace_back(c, PerConfigSettings{});
  return el;
}

Project createKickAssProject(const std::string& name, const std::string& mainFile) {
  Project p = Project::createDefault(name);
  p.mainDocument = mainFile;
  ProjectElement el = makeAsmElement(mainFile, {"Default"});
  el.open = true;
  p.elements.push_back(std::move(el));
  return p;
}

std::string kickAssStarterSource(const std::string& title) {
  return "// " + title +
         "\n"
         "// Built with Kick Assembler. Cmd+B builds, Cmd+R builds and runs in VICE.\n"
         "\n"
         "BasicUpstart2(start)          // BASIC line \"10 SYS start\" so RUN starts the program\n"
         "\n"
         "        * = $0810 \"Main\"\n"
         "start:\n"
         "        lda #$00\n"
         "        sta $d020             // border black\n"
         "        sta $d021             // background black\n"
         "        lda #$17\n"
         "        sta $d018             // lowercase characters, so the text shows as written\n"
         "        ldx #$00\n"
         "print:\n"
         "        lda message,x\n"
         "        beq loop\n"
         "        sta $0400 + 40*12 + 10,x\n"
         "        lda #$01\n"
         "        sta $d800 + 40*12 + 10,x\n"
         "        inx\n"
         "        jmp print\n"
         "loop:\n"
         "        inc $d020             // flash the border\n"
         "        jmp loop\n"
         "\n"
         "        .encoding \"screencode_mixed\"\n"
         "message:\n"
         "        .text \"Hello World!\"\n"
         "        .byte 0\n";
}

std::string kickAssEmptySource(const std::string& fileName) { return "// " + fileName + "\n\n"; }

}  // namespace c64
