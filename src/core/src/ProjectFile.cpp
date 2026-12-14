// The native JSON project format, *.c64proj (see c64core/ProjectFile.hpp).

#include "c64core/ProjectFile.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <fstream>
#include <sstream>

namespace c64 {

using json = nlohmann::ordered_json;
using ordered = nlohmann::ordered_json;

// ---------------------------------------------------------------- base64

namespace {
constexpr char kB64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
}

std::string base64Encode(const Bytes& data) {
  std::string out;
  out.reserve((data.size() + 2) / 3 * 4);
  std::size_t i = 0;
  for (; i + 2 < data.size(); i += 3) {
    const std::uint32_t v = (data[i] << 16) | (data[i + 1] << 8) | data[i + 2];
    out += kB64[(v >> 18) & 63];
    out += kB64[(v >> 12) & 63];
    out += kB64[(v >> 6) & 63];
    out += kB64[v & 63];
  }
  if (i + 1 == data.size()) {
    const std::uint32_t v = data[i] << 16;
    out += kB64[(v >> 18) & 63];
    out += kB64[(v >> 12) & 63];
    out += "==";
  } else if (i + 2 == data.size()) {
    const std::uint32_t v = (data[i] << 16) | (data[i + 1] << 8);
    out += kB64[(v >> 18) & 63];
    out += kB64[(v >> 12) & 63];
    out += kB64[(v >> 6) & 63];
    out += '=';
  }
  return out;
}

std::optional<Bytes> base64Decode(const std::string& text) {
  auto val = [](char c) -> int {
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= 'a' && c <= 'z') return c - 'a' + 26;
    if (c >= '0' && c <= '9') return c - '0' + 52;
    if (c == '+') return 62;
    if (c == '/') return 63;
    return -1;
  };
  Bytes out;
  std::uint32_t acc = 0;
  int bits = 0;
  for (char c : text) {
    if (c == '=') break;
    if (c == '\n' || c == '\r' || c == ' ') continue;
    const int v = val(c);
    if (v < 0) return std::nullopt;
    acc = (acc << 6) | static_cast<std::uint32_t>(v);
    bits += 6;
    if (bits >= 8) {
      bits -= 8;
      out.push_back(static_cast<std::uint8_t>((acc >> bits) & 0xFF));
    }
  }
  return out;
}

// ---------------------------------------------------------------- JSON mapping

namespace {

template <typename E>
ordered enumJson(E v) {
  const std::string s = toString(v);
  if (!s.empty() && s.find_first_not_of("0123456789") == std::string::npos) return static_cast<std::uint32_t>(v);
  return s;
}

template <typename E, typename F>
E enumFrom(const json& j, F parse, E fallback) {
  if (j.is_number_unsigned() || j.is_number_integer()) return static_cast<E>(j.get<std::uint32_t>());
  if (j.is_string()) {
    if (auto v = parse(j.get<std::string>())) return *v;
  }
  return fallback;
}

template <typename T>
T get(const json& j, const char* key, T fallback) {
  auto it = j.find(key);
  if (it == j.end() || it->is_null()) return fallback;
  return it->get<T>();
}

ordered chainToJson(const BuildChain& c) {
  ordered entries = ordered::array();
  for (const auto& e : c.entries)
    entries.push_back({{"project", e.project}, {"config", e.config}, {"document", e.documentFile}, {"preDefines", e.preDefines}});
  return {{"active", c.active}, {"entries", entries}};
}

BuildChain chainFromJson(const json& j) {
  BuildChain c;
  if (!j.is_object()) return c;
  c.active = get(j, "active", false);
  if (auto it = j.find("entries"); it != j.end())
    for (const auto& e : *it)
      c.entries.push_back({get<std::string>(e, "project", ""), get<std::string>(e, "config", ""),
                           get<std::string>(e, "document", ""), get<std::string>(e, "preDefines", "")});
  return c;
}

ordered elementToJson(const ProjectElement& el) {
  ordered j;
  j["type"] = enumJson(el.type);
  j["name"] = el.name;
  if (!el.file.empty()) j["file"] = el.file;
  if (!el.folder.empty()) j["folder"] = el.folder;
  j["assembler"] = enumJson(el.assembler);
  ordered target;
  target["type"] = enumJson(el.targetType);
  target["file"] = el.targetFile;
  target["startAddress"] = el.startAddress;
  if (!el.diskFiles.empty()) target["diskFiles"] = el.diskFiles;
  j["target"] = target;
  if (!el.basicDialect.empty()) j["basicDialect"] = el.basicDialect;
  if (el.basicWriteTempFileWithoutMetaData) j["basicWriteTempFileWithoutMetaData"] = true;
  if (el.open) j["open"] = true;

  if (!el.dependencies.empty()) {
    ordered deps = ordered::array();
    for (const auto& d : el.dependencies)
      deps.push_back({{"file", d.file}, {"project", d.project}, {"includeSymbols", d.includeSymbols}});
    j["dependencies"] = deps;
  }
  if (!el.externalDependencies.empty()) j["externalDependencies"] = el.externalDependencies;

  if (!el.configSettings.empty()) {
    ordered cfgs = ordered::object();
    for (const auto& [name, s] : el.configSettings) {
      ordered c;
      c["preBuild"] = s.preBuild;
      c["customBuild"] = s.customBuild;
      c["postBuild"] = s.postBuild;
      c["debugFile"] = s.debugFile;
      c["debugFileType"] = enumJson(static_cast<CompileTarget>(s.debugFileType));
      c["preBuildChain"] = chainToJson(s.preBuildChain);
      c["postBuildChain"] = chainToJson(s.postBuildChain);
      cfgs[name] = c;
    }
    j["configs"] = cfgs;
  }
  if (!el.bookmarks.empty()) j["bookmarks"] = el.bookmarks;
  if (!el.collapsedFoldingBlocks.empty()) j["collapsedFolds"] = el.collapsedFoldingBlocks;

  const auto& x = el.imported;
  ordered cx = ordered::object();
  if (!x.documentData.empty()) cx["documentData"] = base64Encode(x.documentData);
  if (x.displayData) cx["displayData"] = base64Encode(*x.displayData);
  if (x.obsoleteBasicVersion) cx["obsoleteBasicVersion"] = x.obsoleteBasicVersion;
  if (!x.freeString1.empty()) cx["free1"] = x.freeString1;
  if (!x.freeString2.empty()) cx["free2"] = x.freeString2;
  if (!cx.empty()) j["imported"] = cx;
  return j;
}

ProjectElement elementFromJson(const json& j) {
  ProjectElement el;
  el.type = enumFrom(j.value("type", json()), elementTypeFromString, ElementType::Invalid);
  el.name = get<std::string>(j, "name", "");
  el.file = get<std::string>(j, "file", "");
  el.folder = get<std::vector<std::string>>(j, "folder", {});
  el.assembler = enumFrom(j.value("assembler", json()), assemblerTypeFromString, AssemblerType::Auto);
  if (auto t = j.find("target"); t != j.end()) {
    el.targetType = enumFrom(t->value("type", json()), compileTargetFromString, CompileTarget::None);
    el.targetFile = get<std::string>(*t, "file", "");
    el.startAddress = get<std::string>(*t, "startAddress", "");
    el.diskFiles = get<std::vector<std::string>>(*t, "diskFiles", {});
  }
  el.basicDialect = get<std::string>(j, "basicDialect", "");
  el.basicWriteTempFileWithoutMetaData = get(j, "basicWriteTempFileWithoutMetaData", false);
  el.open = get(j, "open", false);
  if (auto d = j.find("dependencies"); d != j.end())
    for (const auto& dj : *d)
      el.dependencies.push_back(
          {get<std::string>(dj, "file", ""), get<std::string>(dj, "project", ""), get(dj, "includeSymbols", true)});
  el.externalDependencies = get<std::vector<std::string>>(j, "externalDependencies", {});
  if (auto c = j.find("configs"); c != j.end() && c->is_object()) {
    for (auto it = c->begin(); it != c->end(); ++it) {
      PerConfigSettings s;
      const json& cj = it.value();
      s.preBuild = get<std::string>(cj, "preBuild", "");
      s.customBuild = get<std::string>(cj, "customBuild", "");
      s.postBuild = get<std::string>(cj, "postBuild", "");
      s.debugFile = get<std::string>(cj, "debugFile", "");
      s.debugFileType =
          static_cast<std::int32_t>(enumFrom(cj.value("debugFileType", json()), compileTargetFromString, CompileTarget::None));
      s.preBuildChain = chainFromJson(cj.value("preBuildChain", json()));
      s.postBuildChain = chainFromJson(cj.value("postBuildChain", json()));
      el.configSettings.emplace_back(it.key(), std::move(s));
    }
  }
  el.bookmarks = get<std::vector<std::int32_t>>(j, "bookmarks", {});
  el.collapsedFoldingBlocks = get<std::vector<std::int32_t>>(j, "collapsedFolds", {});
  if (auto x = j.find("imported"); x != j.end()) {
    if (auto d = x->find("documentData"); d != x->end())
      el.imported.documentData = base64Decode(d->get<std::string>()).value_or(Bytes{});
    if (auto d = x->find("displayData"); d != x->end())
      el.imported.displayData = base64Decode(d->get<std::string>()).value_or(Bytes{});
    el.imported.obsoleteBasicVersion = get<std::uint32_t>(*x, "obsoleteBasicVersion", 0);
    el.imported.freeString1 = get<std::string>(*x, "free1", "");
    el.imported.freeString2 = get<std::string>(*x, "free2", "");
  }
  return el;
}

}  // namespace

std::string saveProjectToString(const Project& p) {
  ordered j;
  j["format"] = "c64wizard-project";
  j["version"] = kProjectFormatVersion;
  j["name"] = p.name;
  j["machine"] = enumJson(p.machine);
  if (!p.memory.empty()) j["memory"] = p.memory;
  if (!p.model.empty()) j["model"] = p.model;
  j["mainDocument"] = p.mainDocument;
  j["currentConfig"] = p.currentConfig;
  if (!p.activeElement.empty()) j["activeElement"] = p.activeElement;
  ordered tools;
  tools["build"] = p.buildTool;
  tools["run"] = p.runTool;
  tools["debugPort"] = p.debugPort;
  j["tools"] = tools;

  ordered configs = ordered::array();
  for (const auto& c : p.configs)
    configs.push_back({{"name", c.name}, {"defines", c.defines}, {"debugStartAddress", c.debugStartAddressLabel}});
  j["configs"] = configs;

  ordered elements = ordered::array();
  for (const auto& el : p.elements) elements.push_back(elementToJson(el));
  j["elements"] = elements;

  if (!p.watches.empty()) {
    ordered watches = ordered::array();
    for (const auto& w : p.watches)
      watches.push_back({{"name", w.name},
                         {"size", w.sizeInBytes},
                         {"displayType", w.displayType},
                         {"displayMemory", w.displayMemory},
                         {"indexedX", w.indexedX},
                         {"indexedY", w.indexedY},
                         {"literal", w.literalValue},
                         {"address", w.address},
                         {"bigEndian", w.bigEndian}});
    j["watches"] = watches;
  }

  if (!p.breakpoints.empty()) {
    ordered bps = ordered::array();
    for (const auto& b : p.breakpoints) {
      ordered bj;
      if (b.file.empty() && b.rasterLine >= 0) {
        bj["rasterLine"] = b.rasterLine;
      } else if (b.file.empty()) {
        bj["address"] = b.address;
      } else {
        bj["file"] = b.file;
        bj["line"] = b.line;
      }
      if (!b.enabled) bj["enabled"] = false;
      if (!b.condition.empty()) bj["condition"] = b.condition;
      if (b.ignoreCount != 0) bj["ignoreCount"] = b.ignoreCount;
      bps.push_back(bj);
    }
    j["breakpoints"] = bps;
  }

  if (!p.watchpoints.empty()) {
    ordered wps = ordered::array();
    for (const auto& w : p.watchpoints) {
      ordered wj;
      wj["expression"] = w.expression;
      if (w.length != 1) wj["length"] = w.length;
      wj["read"] = w.onLoad;
      wj["write"] = w.onStore;
      if (!w.enabled) wj["enabled"] = false;
      if (!w.condition.empty()) wj["condition"] = w.condition;
      wps.push_back(wj);
    }
    j["watchpoints"] = wps;
  }

  const auto& x = p.imported;
  ordered cx = ordered::object();
  if (!x.originalFilename.empty()) cx["originalFilename"] = x.originalFilename;
  if (x.obsoleteDebugStartAddress) cx["obsoleteDebugStartAddress"] = x.obsoleteDebugStartAddress;
  if (x.flags) cx["flags"] = x.flags;
  if (!x.breakpoints.empty()) {
    ordered bps = ordered::array();
    for (const auto& [key, raw] : x.breakpoints) bps.push_back({{"key", key}, {"data", base64Encode(raw)}});
    cx["breakpoints"] = bps;
  }
  if (!cx.empty()) j["imported"] = cx;

  return j.dump(2) + "\n";
}

LoadResult loadProjectFromString(const std::string& text) {
  LoadResult r;
  json j = json::parse(text, nullptr, false);
  if (j.is_discarded() || !j.is_object()) {
    r.error = "Project file is not valid JSON";
    return r;
  }
  if (j.value("format", "") != "c64wizard-project") {
    r.error = "Not a C64Wizard project file";
    return r;
  }
  if (j.value("version", 0) > kProjectFormatVersion) {
    r.error = "Project was saved by a newer version (format " + std::to_string(j.value("version", 0)) + ")";
    return r;
  }
  try {
    Project p;
    p.name = get<std::string>(j, "name", "");
    p.machine = enumFrom(j.value("machine", json()), machineTypeFromString, MachineType::C64);
    if (j.contains("memory") && j["memory"].is_string()) p.memory = j["memory"].get<std::string>();
    if (j.contains("model") && j["model"].is_string()) p.model = j["model"].get<std::string>();
    p.mainDocument = get<std::string>(j, "mainDocument", "");
    p.currentConfig = get<std::string>(j, "currentConfig", "Default");
    p.activeElement = get<std::string>(j, "activeElement", "");
    if (auto t = j.find("tools"); t != j.end()) {
      p.buildTool = get<std::string>(*t, "build", "");
      p.runTool = get<std::string>(*t, "run", "");
      p.debugPort = get<std::uint16_t>(*t, "debugPort", 6510);
    }
    if (auto c = j.find("configs"); c != j.end())
      for (const auto& cj : *c)
        p.configs.push_back({get<std::string>(cj, "name", ""), get<std::string>(cj, "defines", ""),
                             get<std::string>(cj, "debugStartAddress", "")});
    if (p.configs.empty()) p.configs.push_back({"Default", "", ""});
    if (auto e = j.find("elements"); e != j.end())
      for (const auto& ej : *e) p.elements.push_back(elementFromJson(ej));
    if (auto w = j.find("watches"); w != j.end())
      for (const auto& wj : *w) {
        WatchEntry we;
        we.name = get<std::string>(wj, "name", "");
        we.sizeInBytes = get<std::int32_t>(wj, "size", 1);
        we.displayType = get<std::uint32_t>(wj, "displayType", 0);
        we.displayMemory = get(wj, "displayMemory", false);
        we.indexedX = get(wj, "indexedX", false);
        we.indexedY = get(wj, "indexedY", false);
        we.literalValue = get(wj, "literal", false);
        we.address = get<std::int32_t>(wj, "address", 0);
        we.bigEndian = get(wj, "bigEndian", false);
        p.watches.push_back(std::move(we));
      }
    if (auto b = j.find("breakpoints"); b != j.end() && b->is_array())
      for (const auto& bj : *b) {
        SourceBreakpoint bp;
        bp.file = get<std::string>(bj, "file", "");
        bp.line = get<std::int32_t>(bj, "line", 0);
        bp.enabled = get(bj, "enabled", true);
        bp.condition = get<std::string>(bj, "condition", "");
        bp.ignoreCount = get<std::int32_t>(bj, "ignoreCount", 0);
        bp.address = get<std::int32_t>(bj, "address", -1);
        bp.rasterLine = get<std::int32_t>(bj, "rasterLine", -1);
        if (!bp.file.empty() || bp.address >= 0) bp.rasterLine = -1;
        if ((!bp.file.empty() && bp.line > 0) || (bp.file.empty() && bp.address >= 0 && bp.address <= 0xffff) ||
            (bp.file.empty() && bp.rasterLine >= 0 && bp.rasterLine < 512))
          p.breakpoints.push_back(std::move(bp));
      }
    if (auto w = j.find("watchpoints"); w != j.end() && w->is_array())
      for (const auto& wj : *w) {
        MemoryWatchpoint wp;
        wp.expression = get<std::string>(wj, "expression", "");
        wp.length = std::max(1, get<std::int32_t>(wj, "length", 1));
        wp.onLoad = get(wj, "read", false);
        wp.onStore = get(wj, "write", true);
        wp.enabled = get(wj, "enabled", true);
        wp.condition = get<std::string>(wj, "condition", "");
        if (!wp.expression.empty()) p.watchpoints.push_back(std::move(wp));
      }
    if (auto x = j.find("imported"); x != j.end()) {
      p.imported.originalFilename = get<std::string>(*x, "originalFilename", "");
      p.imported.obsoleteDebugStartAddress = get<std::uint16_t>(*x, "obsoleteDebugStartAddress", 0);
      p.imported.flags = get<std::uint32_t>(*x, "flags", 0);
      if (auto b = x->find("breakpoints"); b != x->end())
        for (const auto& bj : *b)
          p.imported.breakpoints.emplace_back(get<std::string>(bj, "key", ""),
                                              base64Decode(get<std::string>(bj, "data", "")).value_or(Bytes{}));
    }
    r.project = std::move(p);
  } catch (const std::exception& ex) { r.error = std::string("Malformed project file: ") + ex.what(); }
  return r;
}

bool saveProjectFile(const Project& project, const std::string& path) {
  std::ofstream f(path, std::ios::trunc);
  if (!f) return false;
  f << saveProjectToString(project);
  return static_cast<bool>(f);
}

LoadResult loadProjectFile(const std::string& path) {
  std::ifstream f(path);
  if (!f) {
    LoadResult r;
    r.error = "Cannot read " + path;
    return r;
  }
  std::stringstream ss;
  ss << f.rdbuf();
  return loadProjectFromString(ss.str());
}

}  // namespace c64
