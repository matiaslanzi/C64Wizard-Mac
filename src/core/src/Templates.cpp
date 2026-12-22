// Templates for new sources, read from a folder the user can edit (see c64core/Templates.hpp).

#include "c64core/Templates.hpp"

#include "c64core/Machine.hpp"

#include "EmbeddedFiles.hpp"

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

constexpr const char* kReadmeName = "README.txt";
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
  // the Commodore 116 is a C16 in another case
  if (m == MachineType::Commodore116) return builtIn(kind, MachineType::Plus4, "c16");
  for (const auto& name : candidateNames(kind, m, model))
    if (const auto text = embedded::templates(name); !text.empty()) return std::string(text);
  // a machine without templates of its own: the C64's
  return m == MachineType::C64 ? std::string() : builtIn(kind, MachineType::C64);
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
  std::vector<File> files{{kReadmeName, std::string(embedded::templates(kReadmeName))},
                          {"new-file.asm", builtIn(Kind::AsmFile, MachineType::C64)}};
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
