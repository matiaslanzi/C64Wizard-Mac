#pragma once
// Import/export of .c64 project files, the binary chunk format of C64 Studio (the Windows IDE
// C64Wizard is based on), so projects move between the two.

#include "c64core/Project.hpp"

#include <string>

namespace c64 {

struct ImportResult {
  std::optional<Project> project;
  std::string error;
  std::vector<std::string> warnings;
};

namespace chunk_id {
inline constexpr std::uint16_t Project = 0x1000;
inline constexpr std::uint16_t ProjectElement = 0x1001;
inline constexpr std::uint16_t ProjectElementData = 0x1002;
inline constexpr std::uint16_t ProjectElementDisplayData = 0x1003;
inline constexpr std::uint16_t ProjectElementPerConfig = 0x1004;
inline constexpr std::uint16_t ProjectConfig = 0x1100;
inline constexpr std::uint16_t ProjectWatchEntry = 0x1101;
inline constexpr std::uint16_t SettingsBreakpoints = 0x2020;
// C64Wizard's own: what .c64 files have no place for (the machine's model, the VIC-20's RAM
// expansion). Loaders skip chunks they don't know, so the file still opens elsewhere.
inline constexpr std::uint16_t C64WizardExtension = 0x7C00;
}  // namespace chunk_id

ImportResult importForeignProject(const Bytes& data);
ImportResult importForeignProjectFile(const std::string& path);

// `storedFilename` is written into the project header (the file's own path, as Windows saved it).
Bytes exportForeignProject(const Project& project, const std::string& storedFilename);
bool exportForeignProjectFile(const Project& project, const std::string& path);

}  // namespace c64
