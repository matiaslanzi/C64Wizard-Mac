// The file types C64Wizard knows, by extension (see FileTypes.hpp).

#include "FileTypes.hpp"

#include "c64core/ProjectFile.hpp"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>

namespace filetypes {

namespace {
const QString kForeignProjectSuffix = QStringLiteral("c64");

const QStringList& assemblerSuffixes() {
  static const QStringList list{"asm", "s", "inc", "a"};
  return list;
}
const QStringList& graphicsSuffixes() {
  static const QStringList list{"spriteproject", "charsetproject", "charscreen", "mapproject", "graphicscreen"};
  return list;
}
const QStringList& diskSuffixes() {
  static const QStringList list{"d64", "g64", "d71", "d81"};
  return list;
}
const QStringList& tapeSuffixes() {
  static const QStringList list{"t64", "tap"};
  return list;
}
const QStringList& textSuffixes() {
  static const QStringList list = assemblerSuffixes() + QStringList{"bas", "txt", "src", "sym", "lib", "md"};
  return list;
}
// (not .c64proj: a replace there could break the project file)
const QStringList& searchableSuffixes() {
  static const QStringList list = textSuffixes() + QStringList{"cfg", "ini", "h", "c", "dbg", "lst", "def"};
  return list;
}

QString tr(const char* text) { return QCoreApplication::translate("filetypes", text); }

QString patterns(const QStringList& suffixes) { return "*." + suffixes.join(" *."); }
QString projectPattern() { return QStringLiteral("*") + c64::kProjectFileExtension; }
QString foreignProjectPattern() { return "*." + kForeignProjectSuffix; }
}  // namespace

QString suffixOf(const QString& path) { return QFileInfo(path).suffix().toLower(); }

bool isAssembler(const QString& path) { return assemblerSuffixes().contains(suffixOf(path)); }
bool isAssemblerExport(const QString& path) {
  const QString suffix = suffixOf(path);
  return suffix == "asm" || suffix == "s" || suffix == "inc";
}
bool isBasic(const QString& path) { return suffixOf(path) == "bas"; }
bool isText(const QString& path) { return textSuffixes().contains(suffixOf(path)); }
bool isSearchable(const QString& path) { return searchableSuffixes().contains(suffixOf(path)); }
bool isGraphics(const QString& path) { return graphicsSuffixes().contains(suffixOf(path)); }
bool isDiskOrTape(const QString& path) { return diskSuffixes().contains(suffixOf(path)) || isTape(path); }
bool isTape(const QString& path) { return tapeSuffixes().contains(suffixOf(path)); }
bool isForeignProject(const QString& path) { return suffixOf(path) == kForeignProjectSuffix; }
bool isProject(const QString& path) {
  return path.endsWith(c64::kProjectFileExtension, Qt::CaseInsensitive) || isForeignProject(path);
}

QString projectFileIn(const QString& folder, const QString& name) {
  return QDir(folder).filePath(name + c64::kProjectFileExtension);
}

QString projectFilter() { return tr("C64Wizard project (%1)").arg(projectPattern()); }
QString foreignProjectFilter() { return tr("C64 Studio project (%1)").arg(foreignProjectPattern()); }
QString openProjectFilter() {
  return tr("Projects (%1 %2)").arg(projectPattern(), foreignProjectPattern()) + ";;" + projectFilter() + ";;" +
         foreignProjectFilter();
}
QString sourcesFilter() {
  const QStringList known = QStringList{"asm", "s", "inc", "bas"} + graphicsSuffixes() + diskSuffixes() + tapeSuffixes();
  return tr("Sources, graphics and disks (%1)").arg(patterns(known)) + ";;" + tr("All files (*)");
}
QString assemblerFilter() { return tr("Assembler source (*.asm)"); }

}  // namespace filetypes
