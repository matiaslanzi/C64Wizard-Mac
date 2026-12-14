#pragma once
// Toolkit-independent project model.
//
// The fields cover everything a foreign .c64 project holds, so that its import and export
// are lossless (see ForeignProject.hpp). Data we don't interpret (per-document editor state,
// breakpoints) is kept as opaque blobs in `ImportedElementData` and `ImportedProjectData`.

#include "c64core/BinaryIO.hpp"

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace c64 {

enum class ElementType : std::uint32_t {
  Invalid = 0,
  AsmSource,
  SpriteSet,
  CharacterSet,
  BasicSource,
  GraphicScreen,
  CharacterScreen,
  MapEditor,
  Folder,
  Solution,
  Project,
  Disassembler,
  BinaryFile,
  MediaManager,
  ValueTable,
  TextFile,
  PathEditor,
};

enum class AssemblerType : std::uint32_t {
  Auto = 0,
  Native,   // the .c64 projects' own ACME-like assembler; C64Wizard builds with Kick Assembler
  PDS,
  DASM,
  C64ASM,
  CBMPrgStudio,
  TASM,
  KickAssembler,
  ACME,
  TurboMacroPro,
};

enum class MachineType : std::uint32_t {
  Any = 0,
  C64,
  VIC20,
  C128,
  Plus4,
  PET,
  CBM,
  Atari2600,
  Mega65,
  NES,
  CommanderX16,
  CPC,
  ZX80,
  ZX81,
  ZXSpectrum,
  Amiga,
  Commodore116,
};

// The numeric values are the ones .c64 projects store.
enum class CompileTarget : std::uint32_t {
  None = 0,
  Plain,
  PRG,
  T64,
  Cart8kBin,
  Cart8kCrt,
  Cart16kBin,
  Cart16kCrt,
  D64,
  MagicDesk64kBin,
  MagicDesk64kCrt,
  TAP,
  EasyflashBin,
  EasyflashCrt,
  RGCDBin,
  RGCDCrt,
  GMOD2Bin,
  GMOD2Crt,
  D81,
  Ultimax4kBin,
  Ultimax4kCrt,
  Ultimax8kBin,
  Ultimax8kCrt,
  Ultimax16kBin,
  Ultimax16kCrt,
  MagicDesk32kBin,
  MagicDesk32kCrt,
  MagicDesk128kBin,
  MagicDesk128kCrt,
  MagicDesk256kBin,
  MagicDesk256kCrt,
  MagicDesk512kBin,
  MagicDesk512kCrt,
  MagicDesk1MBin,
  MagicDesk1MCrt,
  DSK,
  CartNES,
};

// Stable string names used in our JSON format. Unknown values round-trip as numbers.
std::string toString(ElementType v);
std::string toString(AssemblerType v);
std::string toString(MachineType v);
std::string toString(CompileTarget v);
std::optional<ElementType> elementTypeFromString(const std::string& s);
std::optional<AssemblerType> assemblerTypeFromString(const std::string& s);
std::optional<MachineType> machineTypeFromString(const std::string& s);
std::optional<CompileTarget> compileTargetFromString(const std::string& s);

struct BuildChainEntry {
  std::string project;
  std::string config;
  std::string documentFile;
  std::string preDefines;
  bool operator==(const BuildChainEntry&) const = default;
};

struct BuildChain {
  bool active = false;
  std::vector<BuildChainEntry> entries;
  bool operator==(const BuildChain&) const = default;
};

struct PerConfigSettings {
  std::string preBuild;
  std::string customBuild;
  std::string postBuild;
  std::string debugFile;
  std::int32_t debugFileType = 0;   // CompileTarget value
  BuildChain preBuildChain;
  BuildChain postBuildChain;
  bool operator==(const PerConfigSettings&) const = default;
};

struct Dependency {
  std::string file;
  std::string project;
  bool includeSymbols = false;
  bool operator==(const Dependency&) const = default;
};

struct ImportedElementData {
  Bytes documentData;                 // PROJECT_ELEMENT_DATA payload (editor-specific)
  std::optional<Bytes> displayData;   // PROJECT_ELEMENT_DISPLAY_DATA details, if present
  std::uint32_t obsoleteBasicVersion = 0;
  std::string freeString1, freeString2;
  bool operator==(const ImportedElementData&) const = default;
};

struct ProjectElement {
  ElementType type = ElementType::Invalid;
  std::string name;
  std::string file;                    // relative to the project folder where possible
  std::vector<std::string> folder;     // project-tree path (names of parent folders)
  std::string targetFile;
  CompileTarget targetType = CompileTarget::None;
  std::string startAddress;
  // D64/D81 targets: more files written to the disk after the program (relative paths;
  // a file's name on the disk is its base name, e.g. build/part2.prg -> "PART2")
  std::vector<std::string> diskFiles;
  AssemblerType assembler = AssemblerType::Auto;
  std::string basicDialect;
  bool basicWriteTempFileWithoutMetaData = false;
  bool open = false;                   // document was open when the project was saved
  std::vector<Dependency> dependencies;
  std::vector<std::string> externalDependencies;
  // per build configuration, in file order
  std::vector<std::pair<std::string, PerConfigSettings>> configSettings;
  std::vector<std::int32_t> bookmarks;
  std::vector<std::int32_t> collapsedFoldingBlocks;

  ImportedElementData imported;
  bool operator==(const ProjectElement&) const = default;
};

struct ProjectConfig {
  std::string name;
  std::string defines;
  std::string debugStartAddressLabel;
  bool operator==(const ProjectConfig&) const = default;
};

struct WatchEntry {
  std::string name;
  std::int32_t sizeInBytes = 1;
  std::uint32_t displayType = 0;
  bool displayMemory = false;
  bool indexedX = false;
  bool indexedY = false;
  bool literalValue = false;
  std::int32_t address = 0;
  bool bigEndian = false;
  bool operator==(const WatchEntry&) const = default;
};

// Breakpoint for the VICE debugger (native .c64proj only): on a source line, or on an address
// where there is no source (file empty, from the disassembly view).
struct SourceBreakpoint {
  std::string file;          // relative to the project folder where possible; empty: address breakpoint
  std::int32_t line = 0;     // 1-based
  bool enabled = true;
  std::string condition;     // e.g. "A == $10" or "counter == 5" (labels resolved when debugging)
  std::int32_t ignoreCount = 0;   // hits to let pass before stopping
  std::int32_t address = -1;      // address breakpoints only
  std::int32_t rasterLine = -1;   // raster-line breakpoints only (file empty, address -1)
  bool operator==(const SourceBreakpoint&) const = default;
};

// Memory watchpoint: stops when the CPU reads and/or writes an address range.
struct MemoryWatchpoint {
  std::string expression;    // "$d020", "counter", "screen+40"
  std::int32_t length = 1;   // bytes from the address
  bool onLoad = false;       // reads
  bool onStore = true;       // writes
  bool enabled = true;
  std::string condition;
  bool operator==(const MemoryWatchpoint&) const = default;
};

struct ImportedProjectData {
  std::string originalFilename;        // path as stored inside the .c64 file
  std::uint16_t obsoleteDebugStartAddress = 0;
  std::uint32_t flags = 0;
  // SETTINGS_BREAKPOINTS chunks: key -> raw breakpoint sub-chunks (kept opaque for now)
  std::vector<std::pair<std::string, Bytes>> breakpoints;
  bool operator==(const ImportedProjectData&) const = default;
};

struct Project {
  std::string name;
  MachineType machine = MachineType::C64;
  std::string memory;   // VIC-20 RAM expansion: "" (unexpanded), "3k", "8k", "16k", "24k"
  std::string model;    // the machine's model (machines::models), "" = its default; not the VIC-20's
  std::string mainDocument;
  std::string buildTool;
  std::string runTool;
  std::uint16_t debugPort = 6510;
  std::string currentConfig = "Default";
  std::string activeElement;
  std::vector<ProjectConfig> configs;
  std::vector<ProjectElement> elements;   // in project-tree order
  std::vector<WatchEntry> watches;
  std::vector<SourceBreakpoint> breakpoints;   // sorted by file, then line (address ones first)
  std::vector<MemoryWatchpoint> watchpoints;

  ImportedProjectData imported;
  bool operator==(const Project&) const = default;

  static Project createDefault(const std::string& name);
};

// New-project helpers (Kick Assembler is this app's assembler).
Project createKickAssProject(const std::string& name, const std::string& mainFile);
ProjectElement makeAsmElement(const std::string& relativeFile, const std::vector<std::string>& configNames);
std::string kickAssStarterSource(const std::string& title);
std::string kickAssEmptySource(const std::string& fileName);

}  // namespace c64
