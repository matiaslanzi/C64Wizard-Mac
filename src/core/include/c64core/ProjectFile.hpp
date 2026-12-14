#pragma once
// Native project format: human-readable, diff-friendly JSON (*.c64proj).

#include "c64core/Project.hpp"

#include <string>

namespace c64 {

inline constexpr const char* kProjectFileExtension = ".c64proj";
inline constexpr int kProjectFormatVersion = 1;

struct LoadResult {
  std::optional<Project> project;
  std::string error;
};

std::string saveProjectToString(const Project& project);
LoadResult loadProjectFromString(const std::string& json);

bool saveProjectFile(const Project& project, const std::string& path);
LoadResult loadProjectFile(const std::string& path);

std::string base64Encode(const Bytes& data);
std::optional<Bytes> base64Decode(const std::string& text);

}  // namespace c64
