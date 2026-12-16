// The machines a project can target (see c64core/Machine.hpp).

#include "c64core/Machine.hpp"

#include <cctype>

#include <cstdio>
#include <filesystem>

namespace c64 {

namespace {
std::string hex4(unsigned v) {
  char b[8];
  std::snprintf(b, sizeof b, "$%04x", v & 0xFFFFu);
  return b;
}
std::string lower(std::string s) {
  for (auto& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  return s;
}
}  // namespace

std::string toString(Vic20Memory m) {
  switch (m) {
    case Vic20Memory::Unexpanded:
      return "";
    case Vic20Memory::Plus3K:
      return "3k";
    case Vic20Memory::Plus8K:
      return "8k";
    case Vic20Memory::Plus16K:
      return "16k";
    case Vic20Memory::Plus24K:
      return "24k";
  }
  return "";
}

std::optional<Vic20Memory> vic20MemoryFromString(const std::string& s) {
  const std::string l = lower(s);
  if (l.empty() || l == "none" || l == "unexpanded") return Vic20Memory::Unexpanded;
  if (l == "3k") return Vic20Memory::Plus3K;
  if (l == "8k") return Vic20Memory::Plus8K;
  if (l == "16k") return Vic20Memory::Plus16K;
  if (l == "24k") return Vic20Memory::Plus24K;
  return std::nullopt;
}

Vic20Memory vic20Memory(const Project& p) { return vic20MemoryFromString(p.memory).value_or(Vic20Memory::Unexpanded); }

namespace machines {

namespace {
MachineType canon(MachineType m) { return m == MachineType::Commodore116 ? MachineType::Plus4 : m; }
std::string modelOf(MachineType m, const std::string& model) {
  if (m == MachineType::Commodore116 && model.empty()) return "c16";
  return normalizedModel(m, model);
}
Vic20Memory vicMem(const std::string& model) { return vic20MemoryFromString(model).value_or(Vic20Memory::Unexpanded); }
}  // namespace

const std::vector<MachineType>& supported() {
  // only machines VICE emulates; the MEGA65 and Commander X16 details below stay for imported files
  static const std::vector<MachineType> list{MachineType::C64,   MachineType::VIC20, MachineType::C128,
                                             MachineType::Plus4, MachineType::PET,   MachineType::CBM};
  return list;
}

bool isSupported(MachineType m) {
  if (m == MachineType::Commodore116) return true;
  for (auto s : supported())
    if (s == m) return true;
  return false;
}

std::string displayName(MachineType m) {
  switch (m) {
    case MachineType::C64:
      return "Commodore 64";
    case MachineType::VIC20:
      return "VIC-20";
    case MachineType::Mega65:
      return "MEGA65";
    case MachineType::CommanderX16:
      return "Commander X16";
    case MachineType::C128:
      return "Commodore 128";
    case MachineType::Plus4:
      return "Plus/4 and C16";
    case MachineType::Commodore116:
      return "Commodore 116";
    case MachineType::PET:
      return "PET";
    case MachineType::CBM:
      return "CBM-II";
    case MachineType::NES:
      return "NES";
    default:
      return toString(m);
  }
}

std::vector<Model> models(MachineType m) {
  switch (canon(m)) {
    case MachineType::C64:
      return {{"", "Commodore 64"}, {"dtv", "C64 DTV (x64dtv)"}, {"scpu", "C64 with SuperCPU (xscpu64, 6502 code only)"}};
    case MachineType::VIC20:
      return {{"", "Unexpanded (3.5K)"}, {"3k", "+3K"}, {"8k", "+8K"}, {"16k", "+16K"}, {"24k", "+24K"}};
    case MachineType::C128:
      return {{"", "40 columns (VIC-II)"}, {"80", "80 columns (VDC)"}};
    case MachineType::Plus4:
      return {{"", "Plus/4 (64K)"}, {"c16", "C16 / C116 (16K)"}};
    case MachineType::PET:
      return {{"", "PET 4032 (40 columns, BASIC 4)"},
              {"8032", "PET 8032 (80 columns, BASIC 4)"},
              {"3032", "PET 3032 (40 columns, BASIC 2)"},
              {"2001", "PET 2001 (40 columns, BASIC 1)"}};
    case MachineType::CBM:
      return {{"", "CBM 610 (128K, 80 columns)"},
              {"620", "CBM 620 (256K, 80 columns)"},
              {"710", "CBM 710 (128K, 80 columns)"},
              {"720", "CBM 720 (256K, 80 columns)"},
              {"510", "CBM 510 / P500 (64K, 40 columns, xcbm5x0)"}};
    default:
      return {};
  }
}

std::string normalizedModel(MachineType m, const std::string& model) {
  std::string l = lower(model);
  if (canon(m) == MachineType::VIC20) {
    const auto v = vic20MemoryFromString(l);
    return v ? toString(*v) : std::string();
  }
  // the default's own name is accepted too ("4032", "610", "plus4", "40")
  if ((canon(m) == MachineType::PET && l == "4032") || (canon(m) == MachineType::CBM && l == "610") ||
      (canon(m) == MachineType::Plus4 && l == "plus4") || (canon(m) == MachineType::C128 && l == "40") ||
      (canon(m) == MachineType::Plus4 && l == "c116"))
    return canon(m) == MachineType::Plus4 && l == "c116" ? "c16" : "";
  for (const auto& x : models(m))
    if (x.id == l) return x.id;
  return {};
}

std::string modelName(MachineType m, const std::string& model) {
  const std::string id = modelOf(m, model);
  for (const auto& x : models(m))
    if (x.id == id) return x.name;
  return {};
}

std::string projectModel(const Project& p) {
  if (p.machine == MachineType::VIC20) return normalizedModel(p.machine, p.memory);
  return modelOf(p.machine, p.model);
}

std::string vic20MemoryName(Vic20Memory m) {
  switch (m) {
    case Vic20Memory::Unexpanded:
      return "Unexpanded (3.5K)";
    case Vic20Memory::Plus3K:
      return "+3K";
    case Vic20Memory::Plus8K:
      return "+8K";
    case Vic20Memory::Plus16K:
      return "+16K";
    case Vic20Memory::Plus24K:
      return "+24K";
  }
  return {};
}

std::uint16_t basicLineAddress(MachineType m, const std::string& model) {
  switch (canon(m)) {
    case MachineType::C64:
    case MachineType::VIC20:
    case MachineType::Plus4:
      return 0x39;
    case MachineType::C128:
      return 0x3b;
    case MachineType::PET:
      return modelOf(m, model) == "2001" ? 0x88 : 0x36;
    default:
      return 0;
  }
}

std::map<int, int> basicLineNumbers(const std::string& source) {
  std::map<int, int> out;
  int line = 1;
  std::size_t i = 0;
  while (i <= source.size()) {
    std::size_t end = source.find('\n', i);
    if (end == std::string::npos) end = source.size();
    std::size_t p = i;
    while (p < end && (source[p] == ' ' || source[p] == '\t')) ++p;
    if (p < end && std::isdigit(static_cast<unsigned char>(source[p]))) {
      long n = 0;
      while (p < end && std::isdigit(static_cast<unsigned char>(source[p])) && n <= 65535) n = n * 10 + (source[p++] - '0');
      if (n <= 63999) out[line] = static_cast<int>(n);
    }
    ++line;
    if (end == source.size()) break;
    i = end + 1;
  }
  return out;
}

std::uint16_t basicStart(MachineType m, const std::string& model) {
  switch (canon(m)) {
    case MachineType::VIC20: {
      const Vic20Memory mem = vicMem(model);
      if (mem == Vic20Memory::Unexpanded) return 0x1001;
      if (mem == Vic20Memory::Plus3K) return 0x0401;
      return 0x1201;
    }
    case MachineType::C128:
      return 0x1C01;
    case MachineType::Plus4:
      return 0x1001;
    case MachineType::PET:
      return 0x0401;
    case MachineType::CBM:
      return 0x0003;
    case MachineType::Mega65:
      return 0x2001;
    default:
      return 0x0801;
  }
}

std::uint16_t screenAddress(MachineType m, const std::string& model) {
  switch (canon(m)) {
    case MachineType::VIC20: {
      const Vic20Memory mem = vicMem(model);
      return mem == Vic20Memory::Unexpanded || mem == Vic20Memory::Plus3K ? 0x1E00 : 0x1000;
    }
    case MachineType::C128:
      return modelOf(m, model) == "80" ? 0 : 0x0400;   // VDC: its own RAM
    case MachineType::Plus4:
      return 0x0C00;
    case MachineType::PET:
      return 0x8000;
    case MachineType::CBM:
      return 0xD000;
    case MachineType::Mega65:
      return 0x0800;
    case MachineType::CommanderX16:
      return 0;
    default:
      return 0x0400;
  }
}

std::uint16_t colorAddress(MachineType m, const std::string& model) {
  switch (canon(m)) {
    case MachineType::VIC20: {
      const Vic20Memory mem = vicMem(model);
      return mem == Vic20Memory::Unexpanded || mem == Vic20Memory::Plus3K ? 0x9600 : 0x9400;
    }
    case MachineType::C128:
      return modelOf(m, model) == "80" ? 0 : 0xD800;
    case MachineType::Plus4:
      return 0x0800;   // attributes: color (bits 0-3) and luminance (4-6)
    case MachineType::PET:
      return 0;
    case MachineType::CBM:
      return modelOf(m, model) == "510" ? 0xD400 : 0;
    case MachineType::CommanderX16:
      return 0;
    default:
      return 0xD800;
  }
}

int screenColumns(MachineType m, const std::string& model) {
  switch (canon(m)) {
    case MachineType::VIC20:
      return 22;
    case MachineType::C128:
      return modelOf(m, model) == "80" ? 80 : 40;
    case MachineType::PET:
      return modelOf(m, model) == "8032" ? 80 : 40;
    case MachineType::CBM:
      return modelOf(m, model) == "510" ? 40 : 80;
    case MachineType::Mega65:
    case MachineType::CommanderX16:
      return 80;
    default:
      return 40;
  }
}

int screenRows(MachineType m, const std::string&) {
  switch (canon(m)) {
    case MachineType::VIC20:
      return 23;
    case MachineType::CommanderX16:
      return 60;
    default:
      return 25;
  }
}

std::string kickAssCpu(MachineType m, const std::string& model) {
  if (m == MachineType::CommanderX16) return "_65c02";
  if (m == MachineType::C64 && modelOf(m, model) == "dtv") return "dtv";
  return "_6502NoIllegals";
}

bool kickAssSupportsFullCpu(MachineType m, const std::string& model) {
  if (m == MachineType::Mega65) return false;
  return !(m == MachineType::C64 && modelOf(m, model) == "scpu");
}

std::string petcatVersion(MachineType m, const std::string& model) {
  switch (canon(m)) {
    case MachineType::C128:
      return "70";
    case MachineType::Plus4:
      return "3";
    case MachineType::PET: {
      const std::string id = modelOf(m, model);
      return id == "2001" ? "1p" : id == "3032" ? "2" : "40";
    }
    case MachineType::CBM:
      return "40";
    case MachineType::Mega65:
      return "65";
    default:
      return "2";
  }
}

std::string basicName(MachineType m, const std::string& model) {
  switch (canon(m)) {
    case MachineType::C128:
      return "BASIC 7.0";
    case MachineType::Plus4:
      return "BASIC 3.5";
    case MachineType::PET: {
      const std::string v = petcatVersion(m, model);
      return v == "1p" ? "BASIC 1" : v == "2" ? "BASIC V2" : "BASIC 4.0";
    }
    case MachineType::CBM:
      return "BASIC 4.0";
    case MachineType::Mega65:
      return "BASIC 65";
    case MachineType::CommanderX16:
      return "X16 BASIC";
    default:
      return "BASIC V2";
  }
}

Emulator emulator(MachineType m) {
  switch (m) {
    case MachineType::Mega65:
      return Emulator::Xemu;
    case MachineType::CommanderX16:
      return Emulator::X16Emu;
    default:
      return Emulator::Vice;
  }
}

std::string viceProgram(MachineType m, const std::string& model) {
  switch (canon(m)) {
    case MachineType::C64: {
      const std::string id = modelOf(m, model);
      return id == "dtv" ? "x64dtv" : id == "scpu" ? "xscpu64" : "x64sc";
    }
    case MachineType::VIC20:
      return "xvic";
    case MachineType::C128:
      return "x128";
    case MachineType::Plus4:
      return "xplus4";
    case MachineType::PET:
      return "xpet";
    case MachineType::CBM:
      return modelOf(m, model) == "510" ? "xcbm5x0" : "xcbm2";
    case MachineType::Mega65:
    case MachineType::CommanderX16:
      return "";
    default:
      return "x64sc";
  }
}

std::vector<std::string> viceArguments(MachineType m, const std::string& model) {
  const std::string id = modelOf(m, model);
  switch (canon(m)) {
    case MachineType::VIC20:
      return {"-memory", id.empty() ? "none" : id};
    case MachineType::C128:
      return {id == "80" ? "-80col" : "-40col"};
    case MachineType::Plus4:
      return {"-model", id == "c16" ? "c16" : "plus4"};
    case MachineType::PET:
      return {"-model", id.empty() ? "4032" : id};
    // CBM-II: programs are put straight into bank 1 (a LOAD from the emulated disk is not
    // reliable there)
    case MachineType::CBM:
      return {"-model", id.empty() ? "610" : id, "-autostartprgmode", "1"};
    default:
      return {};
  }
}

bool viceDebugging(MachineType m) { return emulator(m) == Emulator::Vice; }

std::string viceRomFolder(MachineType m, const std::string& model) {
  switch (canon(m)) {
    case MachineType::C64: {
      const std::string id = modelOf(m, model);
      return id == "dtv" ? "C64DTV" : id == "scpu" ? "SCPU64" : "C64";
    }
    case MachineType::VIC20:
      return "VIC20";
    case MachineType::C128:
      return "C128";
    case MachineType::Plus4:
      return "PLUS4";
    case MachineType::PET:
      return "PET";
    case MachineType::CBM:
      return "CBM-II";
    default:
      return {};
  }
}

namespace {
struct RomCharset {
  const char* file = "";
  std::size_t upper = 0, lower = 0;   // where each set starts
  int chars = 256;                    // characters per set in the ROM (128: reversed by the hardware)
  int stride = 8;                     // bytes per character in the ROM (16 on the CBM-II)
  int rows = 8;                       // bytes per character read (16 for the 7x0's 8x14 characters)
};
RomCharset romCharset(MachineType m, const std::string& model) {
  const std::string id = modelOf(m, model);
  switch (canon(m)) {
    case MachineType::VIC20:
      return {"VIC20/chargen-901460-03.bin", 0, 2048, 256, 8};
    case MachineType::C128:
      return {"C128/chargen-390059-01.bin", 0, 2048, 256, 8};
    case MachineType::Plus4:
      return {"PLUS4/kernal-318004-05.bin", 0x1000, 0x1400, 128, 8};   // in the KERNAL, at $d000
    case MachineType::PET:
      if (id == "2001") return {"PET/characters-1.901447-08.bin", 0, 1024, 128, 8};
      return {"PET/characters-2.901447-10.bin", 0, 1024, 128, 8};
    case MachineType::CBM:
      if (id == "510") return {"CBM-II/chargen-901225-01.bin", 0, 2048, 256, 8};
      if (id == "710" || id == "720")   // 8 x 14 glyphs in 16-byte cells, kept whole
        return {"CBM-II/chargen-901232-01.bin", 2048, 0, 128, 16, 16};
      return {"CBM-II/chargen-901237-01.bin", 2048, 0, 128, 16};   // 8 x 8 glyphs in 16-byte cells
    default:
      return {};
  }
}
}  // namespace

std::string characterRomFile(MachineType m, const std::string& model) { return romCharset(m, model).file; }

bool hasTallCharacters(MachineType m, const std::string& model) { return romCharset(m, model).rows == 16; }

std::vector<std::uint8_t> characterRom(MachineType m, const std::string& model, const std::string& viceDataDir, bool lowercase) {
  const RomCharset r = romCharset(m, model);
  if (!*r.file || viceDataDir.empty()) return {};
  std::FILE* f = std::fopen((std::filesystem::path(viceDataDir) / r.file).string().c_str(), "rb");
  if (!f) return {};
  std::vector<std::uint8_t> rom(65536);
  rom.resize(std::fread(rom.data(), 1, rom.size(), f));
  std::fclose(f);
  const std::size_t from = lowercase ? r.lower : r.upper;
  if (rom.size() < from + static_cast<std::size_t>(r.chars * r.stride)) return {};
  std::vector<std::uint8_t> out(static_cast<std::size_t>(256 * r.rows), 0);
  for (int c = 0; c < 256; ++c)
    for (int row = 0; row < r.rows; ++row) {
      const int src = c % r.chars;
      std::uint8_t v = rom[from + static_cast<std::size_t>(src * r.stride + row)];
      if (c >= r.chars) v = static_cast<std::uint8_t>(~v);   // the reversed half
      out[static_cast<std::size_t>(c * r.rows + row)] = v;
    }
  return out;
}

namespace {
// A starter that prints with the KERNAL's CHROUT and then keeps changing something visible.
struct Starter {
  std::string title, about, run;
  std::string preamble;      // before the program (constants, .cpu)
  std::string basic;         // the BASIC part, from "* = ..."
  std::string main = "$0000";
  std::string loop;          // the body of the endless loop
  std::string after;         // subroutines, after the loop
  std::string text = "Hello World!";   // the message, in petscii_mixed
  std::string textNote;                // a comment after it
  // switches to the lowercase characters after the screen is cleared, so the text shows as written
  std::string lowercase =
      "        lda #14                // lowercase characters, so the text shows as written\n"
      "        jsr CHROUT\n";
};
std::string build(const Starter& s) {
  return "// " + s.title + "\n" + s.about + "// Cmd+B builds, Cmd+R builds and runs it in " + s.run + ".\n\n" + s.preamble +
         s.basic +
         "\n"
         "        * = " +
         s.main +
         " \"Main\"\n"
         "start:\n"
         "        lda #147               // clear the screen\n"
         "        jsr CHROUT\n" +
         s.lowercase +
         "        ldx #0\n"
         "print:\n"
         "        lda message,x          // print with the KERNAL\n"
         "        beq loop\n"
         "        jsr CHROUT\n"
         "        inx\n"
         "        jmp print\n"
         "loop:\n" +
         s.loop +
         "        ldy #0\n"
         "wait:   ldx #0\n"
         "wait2:  dex\n"
         "        bne wait2\n"
         "        dey\n"
         "        bne wait\n"
         "        jmp loop\n" +
         s.after +
         "\n"
         "        .encoding \"petscii_mixed\"\n"
         "message:\n"
         "        .text \"" +
         s.text + "\"" + s.textNote +
         "\n"
         "        .byte 13, 0\n"
         "end:\n";
}
std::string upstart(std::uint16_t basic) {
  return "        * = " + hex4(basic) +
         " \"Basic\"\n"
         "        BasicUpstart(start)    // BASIC line \"10 SYS start\" so RUN starts the program\n";
}
// C64 variants: the usual starter with a note (and the DTV's CPU) after its first lines
std::string c64Variant(const std::string& title, const std::string& note) {
  std::string src = kickAssStarterSource(title);
  const auto second = src.find('\n', src.find('\n') + 1);
  return src.insert(second + 1, note);
}
}  // namespace

std::string asmStarter(MachineType m, const std::string& model, const std::string& title) {
  const std::string id = modelOf(m, model);
  const std::uint16_t basic = basicStart(m, id);
  const std::string main = hex4((basic & 0xFF00u) | 0x10u);
  Starter st;
  st.title = title;
  st.preamble = ".const CHROUT = $ffd2\n\n";
  st.basic = upstart(basic);
  st.main = main;
  switch (canon(m)) {
    case MachineType::C64:
      if (id == "dtv")
        return c64Variant(title,
                          "// C64 DTV: runs in VICE's x64dtv. Kick Assembler knows the DTV's extra\n"
                          "// instructions (BRA, SAC, SIR) with .cpu dtv.\n\n        .cpu dtv\n");
      if (id == "scpu")
        return c64Variant(title,
                          "// C64 with a SuperCPU: runs in VICE's xscpu64. Kick Assembler has no 65816,\n"
                          "// so write 6502 code (it runs much faster there).\n");
      return kickAssStarterSource(title);
    case MachineType::C128:
      st.about = id == "80" ? "// Commodore 128 in 80 columns (VDC), built with Kick Assembler. BASIC 7.0 starts at $1C01.\n"
                            : "// Commodore 128 in 40 columns (VIC-II), built with Kick Assembler. BASIC 7.0 starts at $1C01.\n";
      st.run = "VICE (x128)";
      if (id == "80") {
        st.preamble +=
            ".const VDC_ADDR = $d600         // VDC: register number (write), status bit 7 (read)\n"
            ".const VDC_DATA = $d601         // VDC: the register's value\n\n";
        st.loop =
            "        ldx #18                // VDC update address = 79: the top right character\n"
            "        lda #0\n"
            "        jsr vdcWrite\n"
            "        ldx #19\n"
            "        lda #79\n"
            "        jsr vdcWrite\n"
            "        ldx #31                // write the next character there\n"
            "        inc counter\n"
            "        lda counter\n"
            "        jsr vdcWrite\n";
        st.after =
            "\n"
            "vdcWrite:                      // VDC register X = A\n"
            "        stx VDC_ADDR\n"
            "vdcWait: bit VDC_ADDR           // wait until the VDC is ready\n"
            "        bpl vdcWait\n"
            "        sta VDC_DATA\n"
            "        rts\n"
            "counter: .byte 0\n";
      } else {
        st.loop = "        inc $d020              // next border color (the VIC-II's; the 40-column screen)\n";
      }
      return build(st);
    case MachineType::Plus4:
      st.about = std::string("// ") + (id == "c16" ? "C16" : "Plus/4") +
                 " (TED), built with Kick Assembler. BASIC 3.5 starts at $1001.\n";
      st.run = "VICE (xplus4)";
      st.preamble += ".const BORDER = $ff19           // TED: border color (bits 0-3 color, 4-6 luminance)\n\n";
      st.loop = "        inc BORDER             // next border color\n";
      return build(st);
    case MachineType::PET: {
      const int cols = screenColumns(m, id);
      st.about = "// " + modelName(m, id) + ", built with Kick Assembler. BASIC starts at $0401.\n";
      st.run = "VICE (xpet)";
      // BASIC 1 and 2 ignore CHR$(14): set the VIA's CA2 (the character set line) on every PET
      st.lowercase =
          "        lda #14                // lowercase characters (the VIA's CA2), so the text shows as written\n"
          "        sta $e84c\n";
      // the 2001's own character ROM has the cases swapped in its lowercase set
      if (id == "2001") {
        st.text = "hELLO wORLD!";
        st.textNote = "    // shows as Hello World!: the 2001's lowercase set swaps the cases";
      }
      st.preamble += ".const SCREEN = $8000           // text screen, " + std::to_string(cols) + " x 25 (no colors)\n\n";
      st.loop = "        inc SCREEN + " + std::to_string(cols - 1) + "      // the top right character changes\n";
      return build(st);
    }
    case MachineType::CBM: {
      // BASIC programs live in bank 1 on the 6x0/7x0 and in bank 0 on the 510 (P500)
      const std::string textBank = id == "510" ? "0" : "1";
      const std::string run = id == "510" ? "VICE (xcbm5x0)" : "VICE (xcbm2)";
      return "// " + title +
             "\n"
             "// " +
             modelName(m, id) +
             ", built with Kick Assembler.\n"
             "// Cmd+B builds, Cmd+R builds and runs it in " +
             run +
             ".\n"
             "//\n"
             "// The 6509 sees one 64K bank at a time: $0000 holds the bank code runs in, $0001 the bank\n"
             "// LDA (zp),Y and STA (zp),Y use. The program loads into bank " +
             textBank +
             " at $0003 and runs there, so it\n"
             "// can be as large as the bank; the KERNAL, the screen and the I/O are in bank 15. The BASIC\n"
             "// line copies only start..stubEnd to bank 15 (the same address) and starts it there; it\n"
             "// switches to bank " +
             textBank +
             ", where the same bytes are. KERNAL calls go through chrout below.\n"
             "// Interrupts are allowed only while in bank 15, where their vectors are.\n"
             "\n"
             ".const CHROUT = $ffd2\n"
             ".const TEXT_BANK = " +
             textBank +
             "\n"
             "\n"
             "        * = $0003 \"Basic\"\n"
             "        // 10 BANK" +
             textBank + ":FORI=0TO<stub size-1>:BANK" + textBank +
             ":A=PEEK(1024+I):BANK15:POKE1024+I,A:NEXT:SYS1024\n"
             "        .word basicEnd\n"
             "        .word 10\n"
             "        .byte $dc              // BANK\n"
             "        .text \"" +
             textBank +
             ":\"\n"
             "        .byte $81              // FOR\n"
             "        .text \"I\"\n"
             "        .byte $b2              // =\n"
             "        .text \"0\"\n"
             "        .byte $a4              // TO\n"
             "        .text toIntString(stubEnd - start - 1)\n"
             "        .text \":\"\n"
             "        .byte $dc\n"
             "        .text \"" +
             textBank +
             ":A\"\n"
             "        .byte $b2, $c2         // = PEEK\n"
             "        .text \"(1024\"\n"
             "        .byte $aa              // +\n"
             "        .text \"I):\"\n"
             "        .byte $dc\n"
             "        .text \"15:\"\n"
             "        .byte $97              // POKE\n"
             "        .text \"1024\"\n"
             "        .byte $aa\n"
             "        .text \"I,A:\"\n"
             "        .byte $82              // NEXT\n"
             "        .text \":\"\n"
             "        .byte $9e              // SYS\n"
             "        .text toIntString(start)\n"
             "        .byte 0\n"
             "basicEnd:\n"
             "        .word 0\n"
             "\n"
             "        * = $0400 \"Main\"\n"
             "// ---- start..stubEnd: here and, copied, in bank 15\n"
             "start:  sei                    // (in bank 15) no interrupts while in bank " +
             textBank +
             "\n"
             "        lda #TEXT_BANK\n"
             "        sta $00                // the next instruction comes from bank " +
             textBank +
             "\n"
             "        jmp main\n"
             "chrout: stx xsave              // CHROUT in bank 15; keeps X and Y\n"
             "        ldx #15\n"
             "        stx $00\n"
             "        cli\n"
             "        jsr CHROUT\n"
             "        sei\n"
             "        ldx #TEXT_BANK\n"
             "        stx $00\n"
             "        ldx xsave\n"
             "        rts\n"
             "stubEnd:\n"
             "\n"
             "// ---- the rest runs in bank " +
             textBank +
             " only\n"
             "main:\n"
             "        lda #147               // clear the screen\n"
             "        jsr chrout\n"
             "        ldx #0\n"
             "print:\n"
             "        lda message,x          // print with the KERNAL\n"
             "        beq loop\n"
             "        jsr chrout\n"
             "        inx\n"
             "        jmp print\n"
             "loop:\n"
             "        inc counter            // something to watch in the debugger\n"
             "        ldy #0\n"
             "wait:   ldx #0\n"
             "wait2:  dex\n"
             "        bne wait2\n"
             "        dey\n"
             "        bne wait\n"
             "        jmp loop\n"
             "\n"
             "counter: .byte 0\n"
             "xsave:   .byte 0\n"
             "\n"
             "        .encoding \"petscii_mixed\"\n"
             "message:\n"
             "        .byte 14               // lowercase characters, so the text shows as written\n"
             "        .text \"Hello World!\"\n"
             "        .byte 13, 0\n"
             "end:\n";
    }
    default:
      break;
  }
  switch (m) {
    case MachineType::VIC20: {
      const Vic20Memory mem = vicMem(id);
      const std::string memName = vic20MemoryName(mem);
      return "// " + title +
             "\n"
             "// VIC-20 (" +
             memName +
             "), built with Kick Assembler.\n"
             "// Cmd+B builds, Cmd+R builds and runs it in VICE (xvic).\n"
             "\n"
             ".const SCREEN = " +
             hex4(screenAddress(m, id)) +
             "          // text screen, 22 x 23\n"
             ".const COLORS = " +
             hex4(colorAddress(m, id)) +
             "          // color RAM, colors 0-7\n"
             ".const VIC_COLORS = $900f      // bits 4-7 background, bit 3 normal video, bits 0-2 border\n"
             "\n"
             "        * = " +
             hex4(basic) +
             " \"Basic\"\n"
             "        BasicUpstart(start)    // BASIC line \"10 SYS start\" so RUN starts the program\n"
             "\n"
             "        * = " +
             main +
             " \"Main\"\n"
             "start:\n"
             "        lda #147               // clear the screen\n"
             "        jsr $ffd2\n"
             "        lda #$08               // black background and border\n"
             "        sta VIC_COLORS\n"
             "        lda $9005\n"
             "        ora #$02               // lowercase characters, so the text shows as written\n"
             "        sta $9005\n"
             "        ldx #0\n"
             "print:\n"
             "        lda message,x\n"
             "        beq loop\n"
             "        sta SCREEN + 22*11 + 2,x\n"
             "        lda #1                 // white\n"
             "        sta COLORS + 22*11 + 2,x\n"
             "        inx\n"
             "        jmp print\n"
             "loop:\n"
             "        lda VIC_COLORS         // next border color\n"
             "        clc\n"
             "        adc #1\n"
             "        and #$07\n"
             "        ora #$08\n"
             "        sta VIC_COLORS\n"
             "        ldy #0\n"
             "wait:   ldx #0\n"
             "wait2:  dex\n"
             "        bne wait2\n"
             "        dey\n"
             "        bne wait\n"
             "        jmp loop\n"
             "\n"
             "        .encoding \"screencode_mixed\"\n"
             "message:\n"
             "        .text \"Hello World!\"\n"
             "        .byte 0\n";
    }
    case MachineType::Mega65:
      return "// " + title +
             "\n"
             "// MEGA65, built with Kick Assembler. Cmd+B builds, Cmd+R builds and runs it in Xemu.\n"
             "// Kick Assembler has no 45GS02 CPU: only the 6502 instructions assemble.\n"
             "// The program starts in C65 mode (BASIC 65), where RUN calls SYS start.\n"
             "\n"
             "        * = $2001 \"Basic\"\n"
             "        BasicUpstart(start)    // BASIC line \"10 SYS start\"\n"
             "\n"
             "        * = $2010 \"Main\"\n"
             "start:\n"
             "        lda #147               // clear the screen\n"
             "        jsr $ffd2\n"
             "        ldx #0\n"
             "print:\n"
             "        lda message,x          // print with the KERNAL's CHROUT\n"
             "        beq loop\n"
             "        jsr $ffd2\n"
             "        inx\n"
             "        jmp print\n"
             "loop:\n"
             "        inc $d020              // flash the border\n"
             "        ldy #0\n"
             "wait:   ldx #0\n"
             "wait2:  dex\n"
             "        bne wait2\n"
             "        dey\n"
             "        bne wait\n"
             "        jmp loop\n"
             "\n"
             "        .encoding \"petscii_mixed\"\n"
             "message:\n"
             "        .byte 14               // lowercase characters, so the text shows as written\n"
             "        .text \"Hello World!\"\n"
             "        .byte 13, 0\n";
    case MachineType::CommanderX16:
      return "// " + title +
             "\n"
             "// Commander X16, built with Kick Assembler for the 65C02.\n"
             "// Cmd+B builds, Cmd+R builds and runs it in x16emu.\n"
             "\n"
             "        .cpu _65c02\n"
             "\n"
             ".const VERA_BORDER = $9f2c     // DC_BORDER (with DCSEL 0): the border's palette index\n"
             "\n"
             "        * = $0801 \"Basic\"\n"
             "        BasicUpstart(start)    // BASIC line \"10 SYS start\"\n"
             "\n"
             "        * = $0810 \"Main\"\n"
             "start:\n"
             "        lda #147               // clear the screen\n"
             "        jsr $ffd2\n"
             "        ldx #0\n"
             "print:\n"
             "        lda message,x          // print with the KERNAL's CHROUT\n"
             "        beq loop\n"
             "        jsr $ffd2\n"
             "        inx\n"
             "        bra print              // a 65C02 instruction\n"
             "loop:\n"
             "        inc VERA_BORDER        // next border color\n"
             "        ldx #8\n"
             "wait:   wai                    // wait for the next interrupt (60 per second)\n"
             "        dex\n"
             "        bne wait\n"
             "        bra loop\n"
             "\n"
             "        .encoding \"petscii_mixed\"\n"
             "message:\n"
             "        .byte 14               // lowercase characters, so the text shows as written\n"
             "        .text \"Hello World!\"\n"
             "        .byte 13, 0\n";
    default:
      return kickAssStarterSource(title);
  }
}

std::string basicStarter(MachineType m, const std::string& title, const std::string& model) {
  const std::string id = modelOf(m, model);
  const std::string count =
      "30 for i=1 to 10\n"
      "40 print i;\n"
      "50 next i\n"
      "60 print\n";
  const std::string head = "10 rem " + title + "\n20 print \"{clr}{swlc}Hello World!\"\n" + count;
  switch (canon(m)) {
    case MachineType::C128:
      return head +
             "70 color 4,c+1:c=(c+1) and 15\n"
             "80 sleep 1\n"
             "90 goto 70\n";
    case MachineType::Plus4:
      return head +
             "70 color 4,c+1,3:c=(c+1) and 15\n"
             "80 for d=1 to 300:next d\n"
             "90 goto 70\n";
    case MachineType::PET:
      // BASIC 1 and 2 ignore {swlc}: set the character set line (the VIA's CA2) on every PET. The
      // 2001's own lowercase set swaps the cases, so its text is written swapped.
      return "10 rem " + title + "\n20 poke 59468,14:print \"{clr}" + (id == "2001" ? "hELLO wORLD!" : "Hello World!") + "\"\n" +
             count +
             "70 print \"{home}{down}{down}\";c:c=c+1\n"   // a counter under the text
             "80 for d=1 to 300:next d\n"
             "90 goto 70\n";
    case MachineType::CBM:
      return head +
             "70 print \"{home}{down}{down}\";c:c=c+1\n"   // a counter under the text
             "80 for d=1 to 300:next d\n"
             "90 goto 70\n";
    default:
      break;
  }
  switch (m) {
    case MachineType::VIC20:
      return "10 rem " + title +
             "\n"
             "20 print \"{clr}{swlc}Hello World!\"\n"
             "30 for i=1 to 10\n"
             "40 print i;\n"
             "50 next i\n"
             "60 print\n"
             "70 poke 36879,8+c:c=(c+1) and 7\n"
             "80 for d=1 to 300:next d\n"
             "90 goto 70\n";
    case MachineType::Mega65:
      return "10 rem " + title +
             "\n"
             "20 print \"{clr}{swlc}Hello World!\"\n"
             "30 for i=1 to 10\n"
             "40 print i;\n"
             "50 next i\n"
             "60 print\n"
             "70 border c:c=(c+1) and 15\n"
             "80 sleep 1\n"
             "90 goto 70\n";
    case MachineType::CommanderX16:
      // typed in by x16emu (-bas), so no {control codes}: chr$(147) clears the screen
      return "10 rem " + title +
             "\n"
             "20 print chr$(147);chr$(14);\"Hello World!\"\n"
             "30 for i=1 to 10\n"
             "40 print i;\n"
             "50 next i\n"
             "60 print\n"
             "70 poke 40748,c:c=(c+1) and 255\n"
             "80 for d=1 to 2000:next d\n"
             "90 goto 70\n";
    default:
      return "10 rem " + title +
             "\n"
             "20 print \"{clr}{swlc}Hello World!\"\n"
             "30 for i=1 to 10\n"
             "40 print i;\n"
             "50 next i\n"
             "60 print\n"
             "70 poke 53280,c:c=c+1 and 15\n"
             "80 for d=1 to 50:next d\n"
             "90 goto 70\n";
  }
}

}  // namespace machines

std::vector<std::string> XemuLaunch::commandLine() const {
  std::vector<std::string> a{executable};
  a.insert(a.end(), extraArgs.begin(), extraArgs.end());
  const std::string ext = lower(std::filesystem::path(program).extension().string());
  if (basicText) {
    a.insert(a.end(), {"-importbas", program});
  } else if (ext == ".prg") {
    a.insert(a.end(), {"-prg", program});
  } else if (ext == ".d81") {
    a.insert(a.end(), {"-8", program, "-autoload"});
  } else if (!program.empty()) {
    return {};
  }
  return a;
}

std::vector<std::string> X16Launch::commandLine() const {
  std::vector<std::string> a{executable};
  if (!rom.empty()) a.insert(a.end(), {"-rom", rom});
  if (scale >= 1 && scale <= 4) a.insert(a.end(), {"-scale", std::to_string(scale)});
  if (debug) {
    a.push_back("-debug");
    if (debugAddress >= 0) {
      char b[8];
      std::snprintf(b, sizeof b, "%04X", static_cast<unsigned>(debugAddress) & 0xFFFFu);   // hex, no prefix
      a.push_back(b);
    }
  }
  a.insert(a.end(), extraArgs.begin(), extraArgs.end());
  if (!program.empty()) {
    a.insert(a.end(), {basicText ? "-bas" : "-prg", program});
    if (run) a.push_back("-run");
  }
  return a;
}

}  // namespace c64
