#pragma once
// Templates for new sources: the main.asm of New Project and the .asm and .bas files of New
// File. Each is a text file in a templates folder the user can edit (the repository's
// templates/, which the app reads), with {{title}} where the project's or file's name goes. A file missing
// from the folder falls back to the built-in default, so an empty folder gives the same sources
// as before. Pure logic: the app picks the folder and shows it.
//
// File names, most specific first (the first one present is used):
//   project-<machine>-<model>.asm   project-<machine>.asm   project.asm     (New Project)
//   new-file-<machine>-<model>.asm  new-file-<machine>.asm  new-file.asm    (New File, assembler)
//   new-file-<machine>-<model>.bas  new-file-<machine>.bas  new-file.bas    (New File, BASIC)
// <machine> is c64, vic20, c128, plus4, pet, cbm2, mega65 or x16, and <model> the model's id
// (dtv, scpu, 3k, 8k, 80, c16, 8032, 510 ...).

#include "c64core/Project.hpp"

#include <string>
#include <vector>

namespace c64::templates {

enum class Kind { Project, AsmFile, BasicFile };

// What a template has where the name goes.
inline constexpr const char* kTitlePlaceholder = "{{title}}";

// The machine's part of a file name: "c64", "vic20", "c128", "plus4", "pet", "cbm2", "mega65",
// "x16"; "" for a machine without starters.
std::string machineKey(MachineType m);

// The file names to look for, most specific first (see above). The model is normalized.
std::vector<std::string> candidateNames(Kind kind, MachineType m, const std::string& model = {});

// The built-in template (with {{title}}) for the machine and model.
std::string builtIn(Kind kind, MachineType m, const std::string& model = {});

// Puts the title in for each {{title}}.
std::string render(const std::string& tmpl, const std::string& title);

// The source for a new file: the first template of candidateNames() in the folder, else the
// built-in one, with the title put in. An empty folder means the built-in ones only.
std::string source(Kind kind, MachineType m, const std::string& model, const std::string& title, const std::string& folder);

struct File {
  std::string name;
  std::string content;
};

// The files a fresh templates folder gets: a README.txt, new-file.asm, and for each machine
// project-<machine>.asm and new-file-<machine>.bas, plus a <model> file where a model's
// default differs from the machine's.
std::vector<File> defaultFiles();

// Writes defaultFiles() into the folder (made if missing). With overwrite false only missing
// files are written (the user's edits stay); with true each of them is put back to its
// default. Other files in the folder are left alone. False with a message on an error.
bool writeDefaults(const std::string& folder, bool overwrite, std::string* error = nullptr);

}  // namespace c64::templates
