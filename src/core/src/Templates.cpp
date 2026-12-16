// Templates for new sources, read from a folder the user can edit (see c64core/Templates.hpp).

#include "c64core/Templates.hpp"

#include "c64core/Machine.hpp"

#include <filesystem>
#include <fstream>
#include <sstream>
#include <system_error>

namespace c64::templates {

namespace fs = std::filesystem;

namespace {
const char* stem(Kind kind) { return kind == Kind::Project ? "project" : "new-file"; }
const char* extension(Kind kind) { return kind == Kind::BasicFile ? ".bas" : ".asm"; }

// The machines with starters: the ones New Project offers, then the imported MEGA65 and X16.
std::vector<MachineType> starterMachines() {
  std::vector<MachineType> list = machines::supported();
  list.push_back(MachineType::Mega65);
  list.push_back(MachineType::CommanderX16);
  return list;
}

bool readFile(const fs::path& p, std::string& out) {
  std::ifstream in(p, std::ios::binary);
  if (!in) return false;
  std::ostringstream ss;
  ss << in.rdbuf();
  out = ss.str();
  return true;
}

const char* kReadme =
    "C64Wizard templates\n"
    "===================\n"
    "\n"
    "New Project and New File start their sources from the files in this folder. Edit one and\n"
    "the next new project or file uses it; no restart is needed. {{title}} is replaced with the\n"
    "project's name (New Project) or the file's name (New File).\n"
    "\n"
    "Names, most specific first (the first file that is here is used):\n"
    "\n"
    "  project-<machine>-<model>.asm   project-<machine>.asm   project.asm     New Project\n"
    "  new-file-<machine>-<model>.asm  new-file-<machine>.asm  new-file.asm    New File, assembler\n"
    "  new-file-<machine>-<model>.bas  new-file-<machine>.bas  new-file.bas    New File, BASIC\n"
    "\n"
    "<machine> is c64, vic20, c128, plus4, pet, cbm2, mega65 or x16; <model> is the model chosen\n"
    "in New Project or Project Settings (dtv, scpu, 3k, 8k, 16k, 24k, 80, c16, 8032, 3032, 2001,\n"
    "620, 710, 720, 510). Delete a file to use the next name in its row, or C64Wizard's own\n"
    "template when none is here. Preferences > General > Reset Templates puts every file C64Wizard\n"
    "made back as it was; files you added yourself are kept.\n";
}  // namespace

std::string machineKey(MachineType m) {
  switch (m) {
    case MachineType::C64:
      return "c64";
    case MachineType::VIC20:
      return "vic20";
    case MachineType::C128:
      return "c128";
    case MachineType::Plus4:
      return "plus4";
    case MachineType::PET:
      return "pet";
    case MachineType::CBM:
      return "cbm2";
    case MachineType::Mega65:
      return "mega65";
    case MachineType::CommanderX16:
      return "x16";
    default:
      return "";
  }
}

std::vector<std::string> candidateNames(Kind kind, MachineType m, const std::string& model) {
  const std::string base = stem(kind);
  const std::string ext = extension(kind);
  const std::string key = machineKey(m);
  const std::string id = machines::normalizedModel(m, model);
  std::vector<std::string> names;
  if (!key.empty()) {
    if (!id.empty()) names.push_back(base + "-" + key + "-" + id + ext);
    names.push_back(base + "-" + key + ext);
  }
  names.push_back(base + ext);
  return names;
}

std::string builtIn(Kind kind, MachineType m, const std::string& model) {
  const std::string id = machines::normalizedModel(m, model);
  switch (kind) {
    case Kind::Project:
      return machines::asmStarter(m, id, kTitlePlaceholder);
    case Kind::AsmFile:
      return kickAssEmptySource(kTitlePlaceholder);
    case Kind::BasicFile:
      return machines::basicStarter(m, kTitlePlaceholder, id);
  }
  return {};
}

std::string render(const std::string& tmpl, const std::string& title) {
  const std::string key = kTitlePlaceholder;
  std::string out;
  out.reserve(tmpl.size() + title.size());
  std::size_t pos = 0;
  for (std::size_t hit; (hit = tmpl.find(key, pos)) != std::string::npos; pos = hit + key.size())
    out.append(tmpl, pos, hit - pos).append(title);
  out.append(tmpl, pos, std::string::npos);
  return out;
}

std::string source(Kind kind, MachineType m, const std::string& model, const std::string& title, const std::string& folder) {
  if (!folder.empty()) {
    std::string text;
    for (const auto& name : candidateNames(kind, m, model))
      if (readFile(fs::path(folder) / name, text)) return render(text, title);
  }
  return render(builtIn(kind, m, model), title);
}

std::vector<File> defaultFiles() {
  std::vector<File> files{{"README.txt", kReadme}, {"new-file.asm", builtIn(Kind::AsmFile, MachineType::C64)}};
  for (MachineType m : starterMachines()) {
    const std::string key = machineKey(m);
    for (Kind kind : {Kind::Project, Kind::BasicFile}) {
      const std::string machineDefault = builtIn(kind, m);
      files.push_back({std::string(stem(kind)) + "-" + key + extension(kind), machineDefault});
      // a model file only where the model's starter differs, so one edit covers the machine
      for (const auto& model : machines::models(m)) {
        if (model.id.empty()) continue;
        std::string t = builtIn(kind, m, model.id);
        if (t != machineDefault)
          files.push_back({std::string(stem(kind)) + "-" + key + "-" + model.id + extension(kind), std::move(t)});
      }
    }
  }
  return files;
}

bool writeDefaults(const std::string& folder, bool overwrite, std::string* error) {
  std::error_code ec;
  fs::create_directories(folder, ec);
  if (ec || !fs::is_directory(folder)) {
    if (error) *error = "Could not create " + folder;
    return false;
  }
  for (const auto& f : defaultFiles()) {
    const fs::path p = fs::path(folder) / f.name;
    if (!overwrite && fs::exists(p)) continue;
    std::ofstream out(p, std::ios::binary | std::ios::trunc);
    out << f.content;
    if (!out) {
      if (error) *error = "Could not write " + p.string();
      return false;
    }
  }
  return true;
}

}  // namespace c64::templates
