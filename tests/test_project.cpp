// Tests for the project model, the .c64proj format and .c64 import/export.

#include "c64core/ForeignProject.hpp"
#include "c64core/ProjectFile.hpp"

#include <gtest/gtest.h>

using namespace c64;

namespace {

Project sampleProject() {
  Project p = Project::createDefault("Demo");
  p.mainDocument = "main.asm";
  p.configs[0].debugStartAddressLabel = "0";   // an empty label loads as "0"
  p.configs.push_back({"Release", "RELEASE=1", "start"});
  p.currentConfig = "Release";

  ProjectElement folder;
  folder.type = ElementType::Folder;
  folder.name = "gfx";
  p.elements.push_back(folder);

  ProjectElement asmEl;
  asmEl.type = ElementType::AsmSource;
  asmEl.name = "main.asm";
  asmEl.file = "main.asm";
  asmEl.assembler = AssemblerType::KickAssembler;
  asmEl.targetType = CompileTarget::D64;
  asmEl.targetFile = "demo.d64";
  asmEl.dependencies.push_back({"sprites.spriteproject", "Demo", true});
  asmEl.bookmarks = {3, 10};
  PerConfigSettings s;
  s.postBuild = "echo done";
  s.preBuildChain.active = true;
  s.preBuildChain.entries.push_back({"Other", "Default", "lib.asm", "X=1"});
  asmEl.configSettings.emplace_back("Release", s);
  asmEl.configSettings.emplace_back("Default", PerConfigSettings{});
  asmEl.imported.documentData = {0x30, 0x13, 0, 0, 0, 0};
  asmEl.imported.displayData = Bytes{9, 8, 7};
  p.elements.push_back(asmEl);

  ProjectElement spr;
  spr.type = ElementType::SpriteSet;
  spr.name = "sprites";
  spr.file = "gfx/sprites.spriteproject";
  spr.folder = {"gfx"};
  p.elements.push_back(spr);

  p.watches.push_back({"lives", 1, 2, true, false, false, false, 0x0400, false});
  p.imported.breakpoints.push_back({"C64", Bytes{1, 2, 3, 4, 5}});
  return p;
}

}  // namespace

TEST(Project, ForeignProjectRoundTrip) {
  const Project p = sampleProject();
  const Bytes data = exportForeignProject(p, "C:\\demo\\Demo.c64");
  auto r = importForeignProject(data);
  ASSERT_TRUE(r.project) << r.error;
  Project back = *r.project;
  EXPECT_EQ(back.imported.originalFilename, "C:\\demo\\Demo.c64");
  back.imported.originalFilename.clear();
  EXPECT_EQ(saveProjectToString(back), saveProjectToString(p));
  EXPECT_EQ(back, p);
  EXPECT_EQ(exportForeignProject(back, "C:\\demo\\Demo.c64"), data);
}

// The model (CBM-II 720, C128 80 columns ...) has no place in the .c64 header: it goes in a
// chunk of C64Wizard's own, which other loaders skip.
TEST(Project, ForeignProjectKeepsTheModel) {
  Project p = sampleProject();
  p.machine = MachineType::CBM;
  p.model = "720";
  const Bytes data = exportForeignProject(p, "C:\\demo\\Demo.c64");
  auto r = importForeignProject(data);
  ASSERT_TRUE(r.project) << r.error;
  EXPECT_EQ(r.project->model, "720");
  EXPECT_EQ(r.project->machine, MachineType::CBM);
  EXPECT_TRUE(r.warnings.empty());
  // read as a .c64 loader reads chunks (type, size, data; unknown types are skipped): every
  // chunk it knows is still reached, and the header is unchanged
  std::vector<std::uint16_t> types;
  std::size_t pos = 0;
  while (pos + 6 < data.size()) {
    const std::uint16_t type = static_cast<std::uint16_t>(data[pos] | data[pos + 1] << 8);
    const std::uint32_t size = static_cast<std::uint32_t>(data[pos + 2] | data[pos + 3] << 8 | data[pos + 4] << 16 |
                                                          static_cast<std::uint32_t>(data[pos + 5]) << 24);
    ASSERT_LE(pos + 6 + size, data.size());
    types.push_back(type);
    pos += 6 + size;
  }
  EXPECT_EQ(pos, data.size());
  ASSERT_GE(types.size(), 3u);
  EXPECT_EQ(types[0], chunk_id::Project);
  EXPECT_EQ(types[1], chunk_id::C64WizardExtension);
  EXPECT_NE(types.back(), chunk_id::C64WizardExtension);
  // without the chunk: the same file as before (imported projects round-trip unchanged)
  Project plain = sampleProject();
  const Bytes before = exportForeignProject(plain, "x.c64");
  plain.model.clear();
  EXPECT_EQ(exportForeignProject(plain, "x.c64"), before);
  // the model is the only difference
  Project noModel = p;
  noModel.model.clear();
  EXPECT_EQ(data.size(), exportForeignProject(noModel, "C:\\demo\\Demo.c64").size() + 6 + 4 + 4 + 3 + 4);
  // the VIC-20's RAM expansion too, also without a model
  Project vic = sampleProject();
  vic.machine = MachineType::VIC20;
  vic.memory = "8k";
  auto v = importForeignProject(exportForeignProject(vic, "v.c64"));
  ASSERT_TRUE(v.project) << v.error;
  EXPECT_EQ(v.project->memory, "8k");
  EXPECT_EQ(v.project->model, "");
}

TEST(Project, JsonRoundTrip) {
  const Project p = sampleProject();
  const std::string json = saveProjectToString(p);
  auto r = loadProjectFromString(json);
  ASSERT_TRUE(r.project) << r.error;
  EXPECT_EQ(*r.project, p);
  EXPECT_NE(json.find("\"kickassembler\""), std::string::npos);
}

TEST(Project, JsonRejectsForeignFiles) {
  EXPECT_FALSE(loadProjectFromString("{}").project);
  EXPECT_FALSE(loadProjectFromString("not json").project);
  EXPECT_FALSE(loadProjectFromString(R"({"format":"c64wizard-project","version":99})").project);
}

TEST(Project, ImportRejectsGarbage) { EXPECT_FALSE(importForeignProject(Bytes{1, 2, 3, 4, 5, 6, 7, 8}).project); }

TEST(Base64, RoundTrip) {
  for (std::size_t n = 0; n < 10; ++n) {
    Bytes b;
    for (std::size_t i = 0; i < n; ++i) b.push_back(static_cast<std::uint8_t>(i * 37 + 1));
    auto back = base64Decode(base64Encode(b));
    ASSERT_TRUE(back);
    EXPECT_EQ(*back, b);
  }
  EXPECT_EQ(base64Encode(Bytes{'M', 'a', 'n'}), "TWFu");
}

TEST(Project, JsonBreakpointsRoundTrip) {
  Project p = Project::createDefault("Debug");
  p.breakpoints.push_back({"main.asm", 37, true});
  p.breakpoints.push_back({"lib/util.asm", 4, false});
  const std::string json = saveProjectToString(p);
  EXPECT_NE(json.find("\"breakpoints\""), std::string::npos);
  EXPECT_NE(json.find("\"enabled\": false"), std::string::npos);
  auto r = loadProjectFromString(json);
  ASSERT_TRUE(r.project) << r.error;
  EXPECT_EQ(r.project->breakpoints, p.breakpoints);
  EXPECT_EQ(*r.project, p);
}

TEST(Project, JsonWithoutBreakpointsHasNoKeyAndOldFilesLoad) {
  const Project p = Project::createDefault("Plain");
  EXPECT_EQ(saveProjectToString(p).find("\"breakpoints\""), std::string::npos);
  // a hand-edited file with a bad entry: invalid ones are dropped, valid ones kept
  const std::string json = R"({"format":"c64wizard-project","version":1,"name":"X",
    "breakpoints":[{"file":"a.asm","line":3},{"file":"","line":5},{"file":"b.asm","line":0}]})";
  auto r = loadProjectFromString(json);
  ASSERT_TRUE(r.project) << r.error;
  ASSERT_EQ(r.project->breakpoints.size(), 1u);
  EXPECT_EQ(r.project->breakpoints[0], (SourceBreakpoint{"a.asm", 3, true}));
}

TEST(Project, JsonDiskTargetRoundTrip) {
  Project p = createKickAssProject("Disk", "main.asm");
  p.elements[0].targetType = CompileTarget::D64;
  p.elements[0].targetFile = "build/disk.d64";
  p.elements[0].diskFiles = {"build/part2.prg", "data/notes.seq"};
  const std::string json = saveProjectToString(p);
  EXPECT_NE(json.find("\"diskFiles\""), std::string::npos);
  auto r = loadProjectFromString(json);
  ASSERT_TRUE(r.project) << r.error;
  EXPECT_EQ(*r.project, p);
}
