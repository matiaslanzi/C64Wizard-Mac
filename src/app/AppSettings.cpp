// The app's general preferences (see AppSettings.hpp).

#include "AppSettings.hpp"

#include <QFileInfo>
#include <QSettings>

namespace settings {

namespace {
constexpr const char* kShowSplash = "ui/showSplash";
constexpr const char* kMinimap = "editor/minimap";
constexpr const char* kBasicUppercase = "editor/basicUppercase";
constexpr const char* kFormatTabs = "asmFormat/useTabs";
constexpr const char* kFormatCodeColumn = "asmFormat/codeColumn";
constexpr const char* kFormatBlockIndent = "asmFormat/blockIndent";
constexpr const char* kFormatCommentColumn = "asmFormat/commentColumn";
constexpr const char* kFormatLowercase = "asmFormat/lowercaseMnemonics";
constexpr const char* kFormatOnSave = "asmFormat/onSave";
constexpr const char* kRecentProjects = "recentProjects";
constexpr int kMaxRecentProjects = 10;
}  // namespace

bool showSplash() { return QSettings().value(kShowSplash, true).toBool(); }
void setShowSplash(bool on) { QSettings().setValue(kShowSplash, on); }

bool minimap() { return QSettings().value(kMinimap, true).toBool(); }
void setMinimap(bool on) { QSettings().setValue(kMinimap, on); }

bool basicUppercase() { return QSettings().value(kBasicUppercase, true).toBool(); }
void setBasicUppercase(bool on) { QSettings().setValue(kBasicUppercase, on); }

c64::kickass::FormatOptions asmFormat() {
  using c64::kickass::MnemonicCase;
  const QSettings s;
  c64::kickass::FormatOptions o;   // its values are the defaults
  o.useTabs = s.value(kFormatTabs, o.useTabs).toBool();
  o.codeColumn = s.value(kFormatCodeColumn, o.codeColumn).toInt();
  o.blockIndent = s.value(kFormatBlockIndent, o.blockIndent).toInt();
  o.commentColumn = s.value(kFormatCommentColumn, o.commentColumn).toInt();
  o.mnemonicCase = s.value(kFormatLowercase, false).toBool() ? MnemonicCase::Lower : MnemonicCase::Keep;
  return o;
}

void setAsmFormat(const c64::kickass::FormatOptions& o) {
  QSettings s;
  s.setValue(kFormatTabs, o.useTabs);
  s.setValue(kFormatCodeColumn, o.codeColumn);
  s.setValue(kFormatBlockIndent, o.blockIndent);
  s.setValue(kFormatCommentColumn, o.commentColumn);
  s.setValue(kFormatLowercase, o.mnemonicCase == c64::kickass::MnemonicCase::Lower);
}

bool asmFormatOnSave() { return QSettings().value(kFormatOnSave, false).toBool(); }
void setAsmFormatOnSave(bool on) { QSettings().setValue(kFormatOnSave, on); }

QStringList recentProjects() { return QSettings().value(kRecentProjects).toStringList(); }

void addRecentProject(const QString& path) {
  const QString absolute = QFileInfo(path).absoluteFilePath();
  QStringList recent = recentProjects();
  recent.removeAll(absolute);
  recent.prepend(absolute);
  while (recent.size() > kMaxRecentProjects) recent.removeLast();
  QSettings().setValue(kRecentProjects, recent);
}

void clearRecentProjects() { QSettings().remove(kRecentProjects); }

}  // namespace settings
