// Reads and writes .c64 project files (see ForeignProject.hpp): a header, then chunks for the project
// settings, each element (its file, type, targets and build chains) and the per-file settings.

#include "c64core/ForeignProject.hpp"

#include <cstdio>

namespace c64 {
namespace {

void writeBuildChain(ByteWriter& w, const BuildChain& chain) {
  w.i32(chain.active ? 1 : 0);
  w.i32(static_cast<std::int32_t>(chain.entries.size()));
  for (const auto& e : chain.entries) {
    w.str(e.project);
    w.str(e.config);
    w.str(e.documentFile);
    w.str(e.preDefines);
  }
}

BuildChain readBuildChain(ByteReader& r) {
  BuildChain chain;
  chain.active = r.i32() == 1;
  const std::int32_t n = r.i32();
  for (std::int32_t i = 0; i < n && !r.atEnd(); ++i) {
    BuildChainEntry e;
    e.project = r.str();
    e.config = r.str();
    e.documentFile = r.str();
    e.preDefines = r.str();
    chain.entries.push_back(std::move(e));
  }
  return chain;
}

bool readElement(ByteReader& r, Project& project, ImportResult& result) {
  ProjectElement el;
  r.u32();  // element version (always 1)
  el.type = static_cast<ElementType>(r.u32());
  el.name = r.str();
  el.file = r.str();

  auto data = readChunk(r);
  if (!data || data->type != chunk_id::ProjectElementData) {
    result.error = "Element '" + el.name + "' has no data chunk";
    return false;
  }
  el.imported.documentData = std::move(data->data);

  el.targetFile = r.str();
  el.targetType = static_cast<CompileTarget>(r.u32());
  std::int32_t depCount = r.i32();
  for (std::int32_t i = 0; i < depCount && !r.atEnd(); ++i) {
    Dependency d;
    d.file = r.str();
    d.project = project.name;   // the format defaults this to the owning project
    d.includeSymbols = true;
    el.dependencies.push_back(std::move(d));
  }
  el.startAddress = r.str();
  el.imported.freeString1 = r.str();
  el.imported.freeString2 = r.str();

  const std::int32_t perConfigCount = r.i32();
  for (std::int32_t i = 0; i < perConfigCount; ++i) {
    auto c = readChunk(r);
    if (!c) break;
    if (c->type != chunk_id::ProjectElementPerConfig) continue;
    ByteReader cr(c->data);
    std::string configName = cr.str();
    PerConfigSettings s;
    s.preBuild = cr.str();
    s.customBuild = cr.str();
    s.postBuild = cr.str();
    s.debugFile = cr.str();
    s.debugFileType = cr.i32();
    s.preBuildChain = readBuildChain(cr);
    s.postBuildChain = readBuildChain(cr);
    // Dictionary semantics: a repeated key overwrites.
    bool replaced = false;
    for (auto& [k, v] : el.configSettings)
      if (k == configName) {
        v = s;
        replaced = true;
      }
    if (!replaced) el.configSettings.emplace_back(std::move(configName), std::move(s));
  }

  el.open = (r.u32() & 1) != 0;
  el.assembler = static_cast<AssemblerType>(r.u32());

  const std::int32_t hierarchyCount = r.i32();
  for (std::int32_t i = 0; i < hierarchyCount && !r.atEnd(); ++i) el.folder.push_back(r.str());

  depCount = r.i32();
  for (std::int32_t i = 0; i < depCount; ++i) {
    const bool inc = r.i32() != 0;
    if (i < static_cast<std::int32_t>(el.dependencies.size())) el.dependencies[i].includeSymbols = inc;
  }

  const std::int32_t foldCount = r.i32();
  for (std::int32_t i = 0; i < foldCount && !r.atEnd(); ++i) el.collapsedFoldingBlocks.push_back(r.i32());

  const std::int32_t extCount = r.i32();
  for (std::int32_t i = 0; i < extCount && !r.atEnd(); ++i) el.externalDependencies.push_back(r.str());

  el.imported.obsoleteBasicVersion = r.u32();

  depCount = r.i32();
  for (std::int32_t i = 0; i < depCount; ++i) {
    std::string proj = r.str();
    if (i < static_cast<std::int32_t>(el.dependencies.size())) el.dependencies[i].project = std::move(proj);
  }

  el.basicDialect = r.str();

  const std::int32_t bookmarkCount = r.i32();
  for (std::int32_t i = 0; i < bookmarkCount && !r.atEnd(); ++i) el.bookmarks.push_back(r.i32());

  el.basicWriteTempFileWithoutMetaData = (r.u32() & 1) != 0;

  if (el.file.empty() && el.type != ElementType::Folder) {
    result.warnings.push_back("Element '" + el.name + "' has an empty filename");
  }
  project.elements.push_back(std::move(el));
  return true;
}

void writeElement(ByteWriter& out, const ProjectElement& el) {
  ByteWriter w;
  w.u32(1);
  w.u32(static_cast<std::uint32_t>(el.type));
  w.str(el.name);
  w.str(el.file);
  appendChunk(w, chunk_id::ProjectElementData, el.imported.documentData);
  w.str(el.targetFile);
  w.u32(static_cast<std::uint32_t>(el.targetType));
  w.i32(static_cast<std::int32_t>(el.dependencies.size()));
  for (const auto& d : el.dependencies) w.str(d.file);
  w.str(el.startAddress);
  w.str(el.imported.freeString1);
  w.str(el.imported.freeString2);

  w.i32(static_cast<std::int32_t>(el.configSettings.size()));
  for (const auto& [name, s] : el.configSettings) {
    ByteWriter cw;
    cw.str(name);
    cw.str(s.preBuild);
    cw.str(s.customBuild);
    cw.str(s.postBuild);
    cw.str(s.debugFile);
    cw.i32(s.debugFileType);
    writeBuildChain(cw, s.preBuildChain);
    writeBuildChain(cw, s.postBuildChain);
    appendChunk(w, chunk_id::ProjectElementPerConfig, cw.data());
  }

  w.u32(el.open ? 1u : 0u);
  w.u32(static_cast<std::uint32_t>(el.assembler));
  w.i32(static_cast<std::int32_t>(el.folder.size()));
  for (const auto& part : el.folder) w.str(part);
  w.i32(static_cast<std::int32_t>(el.dependencies.size()));
  for (const auto& d : el.dependencies) w.i32(d.includeSymbols ? 1 : 0);
  w.i32(static_cast<std::int32_t>(el.collapsedFoldingBlocks.size()));
  for (auto line : el.collapsedFoldingBlocks) w.i32(line);
  w.i32(static_cast<std::int32_t>(el.externalDependencies.size()));
  for (const auto& f : el.externalDependencies) w.str(f);
  w.u32(el.imported.obsoleteBasicVersion);
  w.i32(static_cast<std::int32_t>(el.dependencies.size()));
  for (const auto& d : el.dependencies) w.str(d.project);
  w.str(el.basicDialect);
  w.i32(static_cast<std::int32_t>(el.bookmarks.size()));
  for (auto line : el.bookmarks) w.i32(line);
  w.u32(el.basicWriteTempFileWithoutMetaData ? 1u : 0u);

  appendChunk(out, chunk_id::ProjectElement, w.data());

  if (el.imported.displayData) {
    ByteWriter dw;
    dw.str(el.file);
    dw.u32(static_cast<std::uint32_t>(el.imported.displayData->size()));
    dw.bytes(*el.imported.displayData);
    appendChunk(out, chunk_id::ProjectElementDisplayData, dw.data());
  }
}

}  // namespace

ImportResult importForeignProject(const Bytes& data) {
  ImportResult result;
  Project project;
  ByteReader in(data);
  bool sawHeader = false;

  while (auto chunk = readChunk(in)) {
    ByteReader r(chunk->data);
    switch (chunk->type) {
      case chunk_id::Project: {
        sawHeader = true;
        const std::uint32_t version = r.u32();
        project.name = r.str();
        project.imported.originalFilename = r.str();
        project.debugPort = r.u16();
        project.imported.obsoleteDebugStartAddress = r.u16();
        project.buildTool = r.str();
        project.runTool = r.str();
        project.mainDocument = r.str();
        project.currentConfig = r.str();
        project.activeElement = r.str();
        project.imported.flags = r.u32();
        project.machine = static_cast<MachineType>(r.u32());
        if (project.machine == MachineType::Any) project.machine = MachineType::C64;
        (void)version;  // v1 only differs in the obsolete debug start address
        break;
      }
      case chunk_id::ProjectElement:
        if (!readElement(r, project, result)) return result;
        break;
      case chunk_id::ProjectElementDisplayData: {
        const std::string file = r.str();
        const std::uint32_t n = r.u32();
        Bytes details = r.block(n);
        // it belongs to the matching element; we keep it with the latest match.
        for (auto it = project.elements.rbegin(); it != project.elements.rend(); ++it) {
          if (it->file == file) {
            it->imported.displayData = std::move(details);
            break;
          }
        }
        break;
      }
      case chunk_id::ProjectConfig: {
        ProjectConfig cfg;
        cfg.name = r.str();
        cfg.defines = r.str();
        const std::int32_t unused = r.i32();
        cfg.debugStartAddressLabel = r.str();
        if (cfg.debugStartAddressLabel.empty()) cfg.debugStartAddressLabel = std::to_string(unused);
        bool replaced = false;
        for (auto& c : project.configs)
          if (c.name == cfg.name) {
            c = cfg;
            replaced = true;
          }
        if (!replaced) project.configs.push_back(std::move(cfg));
        break;
      }
      case chunk_id::ProjectWatchEntry: {
        WatchEntry w;
        w.name = r.str();
        w.sizeInBytes = r.i32();
        w.displayType = r.u32();
        w.displayMemory = r.u8() != 0;
        w.indexedX = r.u8() != 0;
        w.indexedY = r.u8() != 0;
        w.literalValue = r.u8() != 0;
        w.address = r.i32();
        w.bigEndian = r.u8() != 0;
        project.watches.push_back(std::move(w));
        break;
      }
      case chunk_id::SettingsBreakpoints: {
        std::string key = r.str();
        Bytes rest = r.block(chunk->data.size());
        project.imported.breakpoints.emplace_back(std::move(key), std::move(rest));
        break;
      }
      case chunk_id::C64WizardExtension: {
        const std::uint32_t version = r.u32();
        if (version >= 1) project.model = r.str();
        if (version >= 2) project.memory = r.str();
        break;
      }
      default: {
        char buf[64];
        std::snprintf(buf, sizeof buf, "Skipped unknown chunk 0x%04X", chunk->type);
        result.warnings.emplace_back(buf);
      } break;
    }
  }

  if (!sawHeader) {
    result.error = "Not a .c64 project (no project header)";
    return result;
  }

  if (project.configs.empty()) {
    project.configs.push_back({"Default", "", ""});
    project.currentConfig = "Default";
  } else {
    bool found = false;
    for (const auto& c : project.configs) found |= c.name == project.currentConfig;
    if (!found) project.currentConfig = project.configs.front().name;
  }

  result.project = std::move(project);
  return result;
}

ImportResult importForeignProjectFile(const std::string& path) {
  auto data = readFile(path);
  if (!data) {
    ImportResult r;
    r.error = "Cannot read " + path;
    return r;
  }
  return importForeignProject(*data);
}

Bytes exportForeignProject(const Project& project, const std::string& storedFilename) {
  ByteWriter out;

  ByteWriter h;
  h.u32(2);   // version 2: debug start address lives in the configs
  h.str(project.name);
  h.str(storedFilename);
  h.u16(project.debugPort);
  h.u16(project.imported.obsoleteDebugStartAddress);   // always 0; kept for lossless round trips
  h.str(project.buildTool);
  h.str(project.runTool);
  h.str(project.mainDocument);
  h.str(project.currentConfig);
  h.str(project.activeElement);
  h.u32(project.imported.flags);
  h.u32(static_cast<std::uint32_t>(project.machine));
  appendChunk(out, chunk_id::Project, h.data());

  if (!project.model.empty() || !project.memory.empty()) {   // after the header (never last: see the loader's size check)
    ByteWriter x;
    x.u32(2);   // 1: the model; 2: and the VIC-20 RAM expansion
    x.str(project.model);
    x.str(project.memory);
    appendChunk(out, chunk_id::C64WizardExtension, x.data());
  }

  for (const auto& el : project.elements) writeElement(out, el);

  for (const auto& cfg : project.configs) {
    ByteWriter c;
    c.str(cfg.name);
    c.str(cfg.defines);
    c.i32(0);
    c.str(cfg.debugStartAddressLabel);
    appendChunk(out, chunk_id::ProjectConfig, c.data());
  }

  for (const auto& w : project.watches) {
    ByteWriter c;
    c.str(w.name);
    c.i32(w.sizeInBytes);
    c.u32(w.displayType);
    c.u8(w.displayMemory);
    c.u8(w.indexedX);
    c.u8(w.indexedY);
    c.u8(w.literalValue);
    c.i32(w.address);
    c.u8(w.bigEndian);
    appendChunk(out, chunk_id::ProjectWatchEntry, c.data());
  }

  for (const auto& [key, raw] : project.imported.breakpoints) {
    ByteWriter c;
    c.str(key);
    c.bytes(raw);
    appendChunk(out, chunk_id::SettingsBreakpoints, c.data());
  }
  return out.take();
}

bool exportForeignProjectFile(const Project& project, const std::string& path) {
  return writeFile(path, exportForeignProject(project, path));
}

}  // namespace c64
