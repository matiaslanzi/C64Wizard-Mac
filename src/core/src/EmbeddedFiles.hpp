#pragma once
// The text files of src/core/data, compiled into the library by cmake/EmbedFiles.cmake.

#include <string_view>

namespace c64::embedded {

// The contents of data/<folder>/<name>, empty when there is no such file.
std::string_view templates(std::string_view name);   // C64Wizard's own New Project and New File templates
std::string_view schemes(std::string_view name);     // the built-in editor color schemes

}  // namespace c64::embedded
