// Finding and storing the external tools (see ToolPaths.hpp).

#include "ToolPaths.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QRegularExpression>
#include <QSettings>
#include <QStandardPaths>

#include <algorithm>

namespace {
// C64W_DETECT_ROOT makes detection look only below that folder (tests use fake tool folders)
QString detectRoot() { return qEnvironmentVariable("C64W_DETECT_ROOT"); }
bool fakeRoot() { return !detectRoot().isEmpty(); }
QString under(const QString& path) { return detectRoot() + path; }

QString firstExisting(const QStringList& candidates) {
  for (const auto& c : candidates)
    if (QFileInfo(under(c)).isFile()) return under(c);
  return {};
}
}  // namespace

QString ToolPaths::detectJava() {
  // Apps started from Finder get a minimal PATH, so check the usual places explicitly.
  if (!fakeRoot()) {
    // the Java macOS picks (JDKs in /Library/Java/JavaVirtualMachines, the Oracle plugin JRE)
    QProcess jh;
    jh.start("/usr/libexec/java_home", {});
    if (jh.waitForFinished(5000) && jh.exitCode() == 0) {
      const QString home = QString::fromLocal8Bit(jh.readAllStandardOutput()).trimmed();
      if (QFileInfo(home + "/bin/java").isFile()) return home + "/bin/java";
    }
  }
  QString p = firstExisting({"/opt/homebrew/opt/openjdk/bin/java", "/usr/local/opt/openjdk/bin/java",
                             "/Library/Internet Plug-Ins/JavaAppletPlugin.plugin/Contents/Home/bin/java"});
  if (p.isEmpty() && !fakeRoot()) p = QStandardPaths::findExecutable("java");
  // /usr/bin/java is a stub that asks to install Java when there is none; the setup checks it
  if (p.isEmpty()) p = fakeRoot() ? QString() : QStringLiteral("/usr/bin/java");
  return p;
}

QString ToolPaths::detectKickAss() {
  // with a fake root, its "home" folder stands for the home folder
  const QString home = fakeRoot() ? QStringLiteral("/home") : QDir::homePath();
  QStringList c{home + "/KickAssembler/KickAss.jar", home + "/Downloads/KickAssembler/KickAss.jar",
                home + "/Applications/KickAssembler/KickAss.jar", "/Applications/KickAssembler/KickAss.jar"};
  return firstExisting(c);
}

QString ToolPaths::detectVice() {
  QDir apps(under("/Applications"));
  QStringList dirs = apps.entryList({"vice-*", "VICE*"}, QDir::Dirs, QDir::Name | QDir::Reversed);
  // prefer the GTK3 build, newest version first
  std::stable_sort(dirs.begin(), dirs.end(),
                   [](const QString& a, const QString& b) { return a.contains("gtk3") && !b.contains("gtk3"); });
  for (const auto& d : dirs) {
    for (const QString& rel : {QStringLiteral("/bin/x64sc"), QStringLiteral("/Contents/Resources/bin/x64sc")}) {
      const QString exe = apps.filePath(d) + rel;
      if (QFileInfo(exe).isFile()) return exe;
    }
  }
  return firstExisting({"/opt/homebrew/bin/x64sc", "/usr/local/bin/x64sc"});
}

QString bundleExecutable(const QString& path) {
  if (path.trimmed().isEmpty()) return {};
  const QFileInfo fi(path);
  if (fi.isFile()) return fi.isExecutable() ? fi.absoluteFilePath() : QString();
  if (!fi.isDir()) return {};
  QDir macos(fi.absoluteFilePath() + "/Contents/MacOS");
  const QString named = macos.filePath(fi.completeBaseName());
  if (QFileInfo(named).isFile() && QFileInfo(named).isExecutable()) return named;
  const QFileInfoList exes = macos.entryInfoList(QDir::Files | QDir::Executable);
  return exes.size() == 1 ? exes.first().absoluteFilePath() : QString();
}

QStringList ToolPaths::viceEmulators() { return {"xvic", "x128", "xplus4", "xpet", "xcbm2", "xcbm5x0", "x64dtv", "xscpu64"}; }

QString ToolPaths::viceEmulatorMachine(const QString& name) {
  static const QMap<QString, QString> names{{"xvic", "VIC-20"},    {"x128", "Commodore 128"},        {"xplus4", "Plus/4 and C16"},
                                            {"xpet", "PET"},       {"xcbm2", "CBM-II 6x0/7x0"},      {"xcbm5x0", "CBM-II 510"},
                                            {"x64dtv", "C64 DTV"}, {"xscpu64", "C64 with SuperCPU"}, {"x64sc", "Commodore 64"}};
  return names.value(name);
}

QString ToolPaths::emulatorProgram(const QString& name) const {
  if (name == "x64sc") return vice;
  if (const QString set = emulators.value(name); !set.isEmpty()) return set;
  if (vice.isEmpty()) return {};
  const QString next = QFileInfo(vice).absoluteDir().filePath(name);
  return QFileInfo(next).isFile() ? next : QString();
}

QString ToolPaths::viceDataDir() const {
  if (vice.isEmpty()) return {};
  const QDir bin = QFileInfo(vice).absoluteDir();
  // the macOS download: bin/ scripts next to VICE.app; VICE.app's own bin; Homebrew and Linux
  for (const QString& rel : {QStringLiteral("../VICE.app/Contents/Resources/share/vice"), QStringLiteral("../share/vice"),
                             QStringLiteral("../Resources/share/vice"), QStringLiteral("../lib/vice")})
    if (QDir d(bin.filePath(rel)); d.exists("C64") || d.exists("PET")) return d.canonicalPath();
  return {};
}

QString ToolPaths::detectC64Debugger() {
  const QString home = fakeRoot() ? QStringLiteral("/home") : QDir::homePath();
  const QStringList names{"Retro Debugger.app", "RetroDebugger.app", "C64 Debugger.app", "C64 65XE NES Debugger.app",
                          "C64Debugger.app"};
  for (const QString& dir : {QStringLiteral("/Applications"), home + "/Applications"})
    for (const QString& n : names) {
      const QString app = under(dir + "/" + n);
      if (!c64debugger::executable(app).isEmpty()) return app;
    }
  for (const QString& exe : {QStringLiteral("/opt/homebrew/bin/retrodebugger"), QStringLiteral("/usr/local/bin/retrodebugger")})
    if (QFileInfo(under(exe)).isFile()) return under(exe);
  if (fakeRoot()) return {};
  // anywhere Spotlight knows it (a copy built from source, a Downloads folder)
  QProcess md;
  md.start("/usr/bin/mdfind", {"kMDItemCFBundleIdentifier == 'pl.rabidus.RetroDebugger' || kMDItemFSName == 'C64 Debugger.app'"});
  if (md.waitForFinished(3000))
    for (const QString& line : QString::fromUtf8(md.readAllStandardOutput()).split('\n', Qt::SkipEmptyParts))
      if (line.endsWith(".app") && !c64debugger::executable(line).isEmpty()) return line;
  return {};
}

namespace {
ToolPaths::Emulator emulatorSetting(const char* key) {
  return QSettings().value(key).toString() == "c64debugger" ? ToolPaths::Emulator::C64Debugger : ToolPaths::Emulator::Vice;
}
}  // namespace

ToolPaths::Emulator ToolPaths::debugWith() { return emulatorSetting("debug/with"); }
ToolPaths::Emulator ToolPaths::runWith() { return emulatorSetting("run/with"); }
void ToolPaths::setDebugWith(Emulator e) { QSettings().setValue("debug/with", e == Emulator::Vice ? "vice" : "c64debugger"); }
void ToolPaths::setRunWith(Emulator e) { QSettings().setValue("run/with", e == Emulator::Vice ? "vice" : "c64debugger"); }

bool ToolPaths::c64DebuggerRemote() { return QSettings().value("debug/c64debuggerRemote", true).toBool(); }
void ToolPaths::setC64DebuggerRemote(bool on) { QSettings().setValue("debug/c64debuggerRemote", on); }

QString c64debugger::executable(const QString& path) { return bundleExecutable(path); }

QString c64debugger::version(const QString& path) {
  const QString plist = QFileInfo(path).absoluteFilePath() + "/Contents/Info.plist";
  if (!QFileInfo(plist).isFile()) return {};
  QFile f(plist);
  if (!f.open(QIODevice::ReadOnly)) return {};
  // a text plist: <key>CFBundleShortVersionString</key> <string>1.0.0</string>
  const QString text = QString::fromUtf8(f.read(1 << 20));
  const auto m = QRegularExpression(R"(<key>CFBundleShortVersionString</key>\s*<string>([^<]*)</string>)").match(text);
  return m.hasMatch() ? m.captured(1).trimmed() : QString();
}

ToolPaths ToolPaths::load() {
  QSettings s;
  ToolPaths t;
  t.java = s.value("tools/java").toString();
  t.kickAssJar = s.value("tools/kickass").toString();
  t.vice = s.value("tools/vice").toString();
  t.c64Debugger = s.value("tools/c64debugger").toString();
  t.characterRom = s.value("tools/chargen").toString();
  for (const QString& e : viceEmulators())
    if (const QString v = s.value("tools/" + e).toString(); !v.isEmpty()) t.emulators[e] = v;
  if (t.java.isEmpty()) t.java = detectJava();
  if (t.kickAssJar.isEmpty()) t.kickAssJar = detectKickAss();
  if (t.vice.isEmpty()) t.vice = detectVice();
  // (not looked for on every load: Spotlight takes a moment; the setup and Preferences detect it)
  return t;
}

void ToolPaths::save() const {
  QSettings s;
  s.setValue("tools/java", java);
  s.setValue("tools/kickass", kickAssJar);
  s.setValue("tools/vice", vice);
  s.setValue("tools/c64debugger", c64Debugger);
  if (characterRom.isEmpty()) s.remove("tools/chargen");
  else s.setValue("tools/chargen", characterRom);
  for (const QString& e : viceEmulators()) {
    if (emulators.value(e).isEmpty()) s.remove("tools/" + e);
    else s.setValue("tools/" + e, emulators.value(e));
  }
}
