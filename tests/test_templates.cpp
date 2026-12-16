// Templates for new sources: file names, the built-in defaults, the user's folder overriding
// them, and writing and resetting the folder.
#include "c64core/Machine.hpp"
#include "c64core/Templates.hpp"

#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <random>
#include <set>
#include <sstream>

using namespace c64;
using namespace c64::templates;
namespace fs = std::filesystem;

namespace {
// A fresh, empty folder that is removed again.
struct TempFolder {
  fs::path path;
  TempFolder() {
    path = fs::temp_directory_path() / ("c64w-templates-" + std::to_string(std::random_device{}()));
    fs::create_directories(path);
  }
  ~TempFolder() {
    std::error_code ec;
    fs::remove_all(path, ec);
  }
  std::string str() const { return path.string(); }
};
void writeFile(const fs::path& p, const std::string& text) { std::ofstream(p, std::ios::binary) << text; }
std::string readFile(const fs::path& p) {
  std::ifstream in(p, std::ios::binary);
  std::ostringstream ss;
  ss << in.rdbuf();
  return ss.str();
}
std::vector<MachineType> starterMachines() {
  auto list = machines::supported();
  list.push_back(MachineType::Mega65);
  list.push_back(MachineType::CommanderX16);
  return list;
}
}  // namespace

TEST(Templates, CandidateNames) {
  using V = std::vector<std::string>;
  EXPECT_EQ(candidateNames(Kind::Project, MachineType::C64), (V{"project-c64.asm", "project.asm"}));
  EXPECT_EQ(candidateNames(Kind::Project, MachineType::C64, "DTV"), (V{"project-c64-dtv.asm", "project-c64.asm", "project.asm"}));
  EXPECT_EQ(candidateNames(Kind::BasicFile, MachineType::VIC20, "8k"),
            (V{"new-file-vic20-8k.bas", "new-file-vic20.bas", "new-file.bas"}));
  EXPECT_EQ(candidateNames(Kind::AsmFile, MachineType::CBM, "510"),
            (V{"new-file-cbm2-510.asm", "new-file-cbm2.asm", "new-file.asm"}));
  EXPECT_EQ(candidateNames(Kind::Project, MachineType::CommanderX16), (V{"project-x16.asm", "project.asm"}));
  // an unknown model counts as the default one
  EXPECT_EQ(candidateNames(Kind::Project, MachineType::C128, "nonsense"), (V{"project-c128.asm", "project.asm"}));
}

TEST(Templates, Render) {
  EXPECT_EQ(render("// {{title}}\n10 rem {{title}}\n", "Game"), "// Game\n10 rem Game\n");
  EXPECT_EQ(render("no placeholder {clr} {{x}}", "Game"), "no placeholder {clr} {{x}}");
  EXPECT_EQ(render("{{title}}", ""), "");
}

// With no user templates, every machine and model gets exactly the sources it got before.
TEST(Templates, BuiltInsMatchTheStarters) {
  TempFolder empty;
  for (MachineType m : starterMachines()) {
    auto models = machines::models(m);
    if (models.empty()) models.push_back({"", ""});
    for (const auto& model : models) {
      SCOPED_TRACE(machines::displayName(m) + " " + model.id);
      EXPECT_EQ(source(Kind::Project, m, model.id, "My Game", ""), machines::asmStarter(m, model.id, "My Game"));
      EXPECT_EQ(source(Kind::Project, m, model.id, "My Game", empty.str()), machines::asmStarter(m, model.id, "My Game"));
      EXPECT_EQ(source(Kind::BasicFile, m, model.id, "x.bas", empty.str()), machines::basicStarter(m, "x.bas", model.id));
      EXPECT_EQ(source(Kind::AsmFile, m, model.id, "x.asm", empty.str()), kickAssEmptySource("x.asm"));
    }
  }
}

TEST(Templates, UserFolderWinsMostSpecificFirst) {
  TempFolder dir;
  writeFile(dir.path / "project.asm", "// any {{title}}\n");
  EXPECT_EQ(source(Kind::Project, MachineType::VIC20, "8k", "G", dir.str()), "// any G\n");
  writeFile(dir.path / "project-vic20.asm", "// vic {{title}}\n");
  EXPECT_EQ(source(Kind::Project, MachineType::VIC20, "8k", "G", dir.str()), "// vic G\n");
  writeFile(dir.path / "project-vic20-8k.asm", "// vic 8k {{title}}\n");
  EXPECT_EQ(source(Kind::Project, MachineType::VIC20, "8k", "G", dir.str()), "// vic 8k G\n");
  EXPECT_EQ(source(Kind::Project, MachineType::VIC20, "3k", "G", dir.str()), "// vic G\n");
  // other kinds are not touched
  EXPECT_EQ(source(Kind::BasicFile, MachineType::VIC20, "8k", "b", dir.str()),
            machines::basicStarter(MachineType::VIC20, "b", "8k"));
  writeFile(dir.path / "new-file.bas", "10 rem {{title}}\n20 print \"{clr}\"\n");
  EXPECT_EQ(source(Kind::BasicFile, MachineType::C64, "", "b.bas", dir.str()), "10 rem b.bas\n20 print \"{clr}\"\n");
}

TEST(Templates, DefaultFiles) {
  const auto files = defaultFiles();
  std::set<std::string> names;
  for (const auto& f : files) {
    EXPECT_TRUE(names.insert(f.name).second) << f.name;
    EXPECT_FALSE(f.content.empty()) << f.name;
    if (f.name != "README.txt") EXPECT_NE(f.content.find(kTitlePlaceholder), std::string::npos) << f.name;
  }
  for (const char* n :
       {"README.txt", "new-file.asm", "project-c64.asm", "project-c64-dtv.asm", "project-c64-scpu.asm", "project-vic20-8k.asm",
        "project-c128-80.asm", "new-file-c64.bas", "new-file-vic20.bas", "new-file-x16.bas", "project-mega65.asm"})
    EXPECT_TRUE(names.count(n)) << n;
  // a model's file only where it differs from the machine's (the VIC-20's BASIC starter doesn't)
  EXPECT_FALSE(names.count("new-file-vic20-8k.bas"));
}

TEST(Templates, WriteAndResetDefaults) {
  TempFolder dir;
  const fs::path folder = dir.path / "Templates";
  std::string error;
  ASSERT_TRUE(writeDefaults(folder.string(), false, &error)) << error;
  for (const auto& f : defaultFiles()) EXPECT_EQ(readFile(folder / f.name), f.content) << f.name;
  // the written defaults give the same sources as the built-in ones
  EXPECT_EQ(source(Kind::Project, MachineType::C128, "80", "T", folder.string()),
            machines::asmStarter(MachineType::C128, "80", "T"));
  EXPECT_EQ(source(Kind::Project, MachineType::C64, "dtv", "T", folder.string()),
            machines::asmStarter(MachineType::C64, "dtv", "T"));

  // the user's edits and own files stay when missing ones are filled in...
  writeFile(folder / "project-c64.asm", "// mine {{title}}\n");
  writeFile(folder / "project.asm", "// my own\n");
  fs::remove(folder / "new-file-c64.bas");
  ASSERT_TRUE(writeDefaults(folder.string(), false));
  EXPECT_EQ(readFile(folder / "project-c64.asm"), "// mine {{title}}\n");
  EXPECT_EQ(readFile(folder / "new-file-c64.bas"), builtIn(Kind::BasicFile, MachineType::C64));
  EXPECT_EQ(source(Kind::Project, MachineType::C64, "", "T", folder.string()), "// mine T\n");
  // ...and a reset puts the defaults back, keeping the user's own files
  ASSERT_TRUE(writeDefaults(folder.string(), true));
  EXPECT_EQ(readFile(folder / "project-c64.asm"), builtIn(Kind::Project, MachineType::C64));
  EXPECT_EQ(readFile(folder / "project.asm"), "// my own\n");
}

TEST(Templates, WriteDefaultsFailsWhereNoFolderCanBe) {
  TempFolder dir;
  writeFile(dir.path / "file", "x");
  std::string error;
  EXPECT_FALSE(writeDefaults((dir.path / "file" / "Templates").string(), false, &error));
  EXPECT_FALSE(error.empty());
}

// Every starter shows only "Hello World!" (the PET 2001's lowercase set swaps the cases, so it
// is written swapped there), in the lowercase characters so it shows as written.
TEST(Templates, StartersSayHelloWorld) {
  for (MachineType m : starterMachines()) {
    auto models = machines::models(m);
    if (models.empty()) models.push_back({"", ""});
    for (const auto& model : models) {
      SCOPED_TRACE(machines::displayName(m) + " " + model.id);
      const bool pet2001 = m == MachineType::PET && model.id == "2001";
      const std::string text = pet2001 ? "hELLO wORLD!" : "Hello World!";
      const std::string src = machines::asmStarter(m, model.id, "T");
      EXPECT_NE(src.find(".text \"" + text + "\""), std::string::npos);
      EXPECT_EQ(src.find("hello from"), std::string::npos);
      const std::string bas = machines::basicStarter(m, "T", model.id);
      EXPECT_NE(bas.find(text + "\""), std::string::npos);
      EXPECT_EQ(bas.find("hello from"), std::string::npos);
    }
  }
}
