#pragma once
// The machines a project can target: the ones VICE emulates (C64 with the DTV and SuperCPU,
// VIC-20 with its memory expansions, C128, Plus/4 and C16, PET, CBM-II), and the
// MEGA65 and Commander X16 of imported projects (opened, not offered). For each: where BASIC programs start, Kick Assembler's
// CPU, the BASIC version petcat tokenizes for, the emulator and its command line, and starter sources. Pure logic; the app finds
// and runs the tools.
//
// Verified facts this is built on:
// - Kick Assembler 5.25 knows the CPUs _6502NoIllegals (its default), _6502, dtv and _65c02
//   (kickass/_65xx/cpus in KickAss.jar); there is no 45GS02.
// - VICE 3.10 petcat: -w2 (C64/VIC-20/PET BASIC 2), -w65 (BASIC 65, MEGA65), -l <hex> load
//   address; no Commander X16 BASIC.
// - VICE 3.10 xvic: -memory none/3k/8k/16k/24k/all; x128 -40col/-80col; xplus4 -model
//   c16/plus4; xpet -model 2001/3032/4032/8032; xcbm2 -model 610/620/710/720; xcbm5x0 -model
//   510. petcat -w70 (C128), -w3 (BASIC 3.5), -w1p (PET BASIC 1), -w40 (BASIC 4, PET/CBM-II).
// - CBM-II: programs load into bank 1 at $0003 but the KERNAL runs in bank 15, so machine code
//   is copied by its BASIC line to bank 15 RAM at $0400 and runs there (tested in xcbm2 610).
// - Xemu xmega65: -prg <file> (C64/C65 mode from the load address), -8 <d81>, -autoload,
//   -importbas <text file> (configdb.c).
// - x16emu (r49): -prg <file>, -bas <text file>, -run, -scale 1-4, -debug [<address>],
//   -rom <rom.bin> (default: rom.bin next to the emulator).

#include "c64core/Project.hpp"

#include <cstdint>
#include <optional>
#include <map>
#include <string>
#include <vector>

namespace c64 {

// VIC-20 RAM expansion: where BASIC and the screen are.
enum class Vic20Memory { Unexpanded, Plus3K, Plus8K, Plus16K, Plus24K };

std::string toString(Vic20Memory m);                               // "", "3k", "8k", "16k", "24k"
std::optional<Vic20Memory> vic20MemoryFromString(const std::string& s);

enum class Emulator { Vice, Xemu, X16Emu };

namespace machines {

// A model of a machine: what VICE emulates for it, chosen next to the machine. For the VIC-20
// the models are its memory expansions (Project::memory), else Project::model.
struct Model {
  std::string id;     // stored in the project; "" is always the default
  std::string name;   // "Plus/4 (64K)", "+8K", "PET 8032 (80 columns, BASIC 4)" ...
};

// The machines C64Wizard supports (only machines VICE emulates), in New Project's menu order:
// C64, VIC-20, C128, Plus/4, PET, CBM-II. (The C64 DTV and the SuperCPU are C64 models.)
const std::vector<MachineType>& supported();
bool isSupported(MachineType m);   // also the Commodore 116, a Plus/4 model
std::string displayName(MachineType m);   // "Commodore 64", "VIC-20", "Plus/4", "CBM-II" ...
std::vector<Model> models(MachineType m);  // empty when it has no models
std::string normalizedModel(MachineType m, const std::string& model);   // a known id, else ""
std::string modelName(MachineType m, const std::string& model);
// The model of a project: its VIC-20 memory, or its model (normalized).
std::string projectModel(const Project& p);
std::string vic20MemoryName(Vic20Memory m);   // "Unexpanded (3.5K)", "+3K", "+8K" ...

// Where a BASIC program (and Kick Assembler's BasicUpstart) starts: $0801 (C64, X16),
// $1001 (VIC-20 unexpanded, Plus/4), $0401 (VIC-20 +3K, PET), $1201 (VIC-20 +8K and more),
// $1C01 (C128), $0003 (CBM-II, in bank 1), $2001 (MEGA65).
std::uint16_t basicStart(MachineType m, const std::string& model = {});
// Where BASIC keeps the number of the line it is running (CURLIN, low byte first; the high byte
// is $FF in direct mode): $39 (C64, VIC-20, Plus/4), $3B (C128), $36 (PET BASIC 2 and 4),
// $88 (PET 2001). Checked in VICE: each ROM stores the low byte, then the high byte with STA.
// 0 when unknown (CBM-II, whose BASIC runs in bank 15).
std::uint16_t basicLineAddress(MachineType m, const std::string& model = {});
// The BASIC line numbers of a program's source lines: source line (1-based) -> number, for
// lines that start with a number.
std::map<int, int> basicLineNumbers(const std::string& source);
// Text screen and color RAM (C64 $0400/$D800; VIC-20 $1E00/$9600, or $1000/$9400 with +8K;
// Plus/4 $0C00/$0800; PET $8000; CBM-II $D000 in bank 15; 0 = none in CPU memory).
std::uint16_t screenAddress(MachineType m, const std::string& model = {});
std::uint16_t colorAddress(MachineType m, const std::string& model = {});
int screenColumns(MachineType m, const std::string& model = {});   // 40, 22, 80 ...
int screenRows(MachineType m, const std::string& model = {});      // 25, 23, 60 ...

// Kick Assembler's .cpu for the machine ("_6502NoIllegals", "dtv", "_65c02").
std::string kickAssCpu(MachineType m, const std::string& model = {});
// Whether Kick Assembler can use all of the machine's instructions (false for the MEGA65's
// 45GS02 and the SuperCPU's 65816, of which it knows only the 6502 part).
bool kickAssSupportsFullCpu(MachineType m, const std::string& model = {});
// petcat's BASIC version: "2", "70" (C128), "3" (Plus/4), "1p", "40" (PET 4, CBM-II), "65".
std::string petcatVersion(MachineType m, const std::string& model = {});
std::string basicName(MachineType m, const std::string& model = {});   // "BASIC V2", "BASIC 7.0" ...

Emulator emulator(MachineType m);
// The VICE program for the machine ("x64sc", "x64dtv", "xscpu64", "xvic", "x128", "xplus4",
// "xpet", "xcbm2", "xcbm5x0"); empty when VICE does not emulate it.
std::string viceProgram(MachineType m, const std::string& model = {});
// Extra VICE options (xvic -memory 8k, x128 -80col, xplus4/xpet/xcbm2 -model ...).
std::vector<std::string> viceArguments(MachineType m, const std::string& model = {});
// Whether the built-in debugger (VICE's binary monitor) works for the machine.
bool viceDebugging(MachineType m);
// Folder of the VICE ROMs for the machine, under VICE's data folder ("C64", "PLUS4", "PET" ...).
std::string viceRomFolder(MachineType m, const std::string& model = {});
// The machine's character ROM in VICE's data folder (share/vice): "PET/characters-2.901447-10.bin";
// empty for the C64 (the editors find its ROM themselves: VICE's, or one set in Preferences).
std::string characterRomFile(MachineType m, const std::string& model = {});
// Its 256 characters (8 bytes each, 2048 bytes; on the CBM-II 7x0 16 bytes each, 4096 bytes, of
// which the first 14 rows show) as the screen shows them: the uppercase / graphics set, or the
// lowercase one. Machines whose ROM has 128 characters per set (TED, PET, CBM-II) get the
// reversed ones (128-255) the hardware draws. Empty if the file is missing.
std::vector<std::uint8_t> characterRom(MachineType m, const std::string& model, const std::string& viceDataDir,
                                       bool lowercase = false);
// True for the CBM-II 710 and 720, whose 8x14 characters use TextCharMode::CBM7x0.
bool hasTallCharacters(MachineType m, const std::string& model);

// Starter sources for New Project / New File.
std::string asmStarter(MachineType m, const std::string& model, const std::string& title);
std::string basicStarter(MachineType m, const std::string& title, const std::string& model = {});

}  // namespace machines

// The project's VIC-20 memory (Project::memory), unexpanded when empty or unknown.
Vic20Memory vic20Memory(const Project& p);

// Xemu's MEGA65 emulator: a PRG, a D81 (autoloads its first program) or a BASIC text file.
struct XemuLaunch {
  std::string executable;
  std::string program;
  bool basicText = false;   // program is BASIC 65 text: -importbas
  std::vector<std::string> extraArgs;
  std::vector<std::string> commandLine() const;   // empty when the file type is unknown
};

// x16emu: a PRG, or a BASIC text file it types in (so all X16 BASIC keywords work).
struct X16Launch {
  std::string executable;
  std::string program;
  bool basicText = false;   // -bas
  bool run = true;          // -run
  int scale = 2;            // 1-4, 0 = default
  bool debug = false;       // -debug (its own debugger), with an optional breakpoint
  int debugAddress = -1;
  std::string rom;          // -rom, empty = rom.bin next to the emulator
  std::vector<std::string> extraArgs;
  std::vector<std::string> commandLine() const;
};

}  // namespace c64
