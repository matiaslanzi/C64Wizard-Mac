// The Preferences dialog and the tool paths it stores (see Preferences.hpp).

#include "Preferences.hpp"
#include "TemplateFolder.hpp"
#include "HelpWindow.hpp"
#include "Keybindings.hpp"
#include "SampleLibrary.hpp"
#include "SetupWizard.hpp"
#include "ThemesPage.hpp"

#include <QTabWidget>

#include <algorithm>

#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QPushButton>
#include <QSettings>

#include "UltimateClient.hpp"
#include "UltimateSettings.hpp"
#include <QSpinBox>
#include <QLabel>
#include <QComboBox>
#include <QCheckBox>
#include <QStandardPaths>
#include <QProcess>
#include <QRegularExpression>
#include <QFile>
#include <QMessageBox>

#include <functional>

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

PreferencesDialog::PreferencesDialog(QWidget* parent) : QDialog(parent) {
  setWindowTitle(tr("Preferences"));
  const ToolPaths t = ToolPaths::load();
  confirmResetTemplates = [this] {
    return QMessageBox::question(this, tr("Reset Templates"),
                                 tr("Put C64Wizard's own templates back? Your changes to them are lost; files you added "
                                    "are kept.")) == QMessageBox::Yes;
  };

  auto* form = new QFormLayout;
  auto row = [&](QLineEdit*& edit, const QString& value, const QString& label, const QString& filter) {
    edit = new QLineEdit(value, this);
    edit->setMinimumWidth(420);
    auto* browse = new QPushButton(tr("Choose…"), this);
    QLineEdit* target = edit;
    connect(browse, &QPushButton::clicked, this, [this, target, filter] {
      const QString f = QFileDialog::getOpenFileName(this, tr("Choose file"), QFileInfo(target->text()).path(), filter);
      if (!f.isEmpty()) target->setText(f);
    });
    auto* h = new QHBoxLayout;
    h->addWidget(edit);
    h->addWidget(browse);
    form->addRow(label, h);
  };
  row(m_kickAss, t.kickAssJar, tr("Kick Assembler (KickAss.jar):"), tr("Java archive (*.jar)"));
  row(m_java, t.java, tr("Java:"), {});
  row(m_vice, t.vice, tr("VICE (x64sc):"), {});
  row(m_c64Debugger, t.c64Debugger, tr("C64 65XE NES Debugger:"), tr("Applications (*.app);;All files (*)"));
  m_c64Debugger->setObjectName("editC64Debugger");
  m_c64Debugger->setPlaceholderText(tr("optional: Retro Debugger.app"));
  row(m_characterRom, t.characterRom, tr("C64 character ROM:"), tr("ROM files (*.bin *.rom chargen*);;All files (*)"));
  m_characterRom->setObjectName("editCharacterRom");
  m_characterRom->setPlaceholderText(tr("optional: VICE's C64/chargen-901225-01.bin is used"));
  m_characterRom->setToolTip(
      tr("The 4 KB C64 character ROM for Load ROM Charset, new charsets and the C64 font. "
         "C64Wizard comes without ROMs: it reads VICE's, or the file set here."));
  {
    auto* detect = new QPushButton(tr("Find"), this);
    detect->setObjectName("buttonDetectC64Debugger");
    detect->setToolTip(tr("Look in Applications, ~/Applications, Homebrew and Spotlight"));
    connect(detect, &QPushButton::clicked, this, [this] {
      const QString found = ToolPaths::detectC64Debugger();
      if (!found.isEmpty()) m_c64Debugger->setText(found);
      else m_c64Debugger->setPlaceholderText(tr("not found: get it from GitHub (Setup Wizard)"));
    });
    auto combo = [this](const char* name, ToolPaths::Emulator current) {
      auto* c = new QComboBox(this);
      c->setObjectName(name);
      c->addItem(tr("VICE (built-in debugger)"), int(ToolPaths::Emulator::Vice));
      c->addItem(tr("C64 65XE NES Debugger"), int(ToolPaths::Emulator::C64Debugger));
      c->setCurrentIndex(c->findData(int(current)));
      return c;
    };
    m_debugWith = combo("comboDebugWith", ToolPaths::debugWith());
    m_runWith = combo("comboRunWith", ToolPaths::runWith());
    m_runWith->setItemText(0, tr("VICE"));
    auto* h = new QHBoxLayout;
    h->addWidget(new QLabel(tr("Debug with"), this));
    h->addWidget(m_debugWith);
    h->addWidget(new QLabel(tr("Run with"), this));
    h->addWidget(m_runWith);
    h->addStretch();
    h->addWidget(detect);
    form->addRow(QString(), h);
    m_c64DebuggerRemote = new QCheckBox(tr("Control the C64 65XE NES Debugger from C64Wizard's panels (turns on its "
                                           "WebSockets server, port 3563)"),
                                        this);
    m_c64DebuggerRemote->setObjectName("checkC64DebuggerRemote");
    m_c64DebuggerRemote->setChecked(ToolPaths::c64DebuggerRemote());
    m_c64DebuggerRemote->setToolTip(
        tr("When you debug in it, Continue, Pause, the steps, registers, memory and "
           "breakpoints in C64Wizard drive it. Its settings file is changed once (a copy "
           "is kept as settings.hjson.before-c64wizard)."));
    form->addRow(QString(), m_c64DebuggerRemote);
  }
  m_splash = new QCheckBox(tr("Show splash screen at startup"), this);
  m_splash->setObjectName("checkShowSplash");
  m_splash->setChecked(QSettings().value("ui/showSplash", true).toBool());
  form->addRow(QString(), m_splash);
  m_minimap = new QCheckBox(tr("Show minimap in source editors"), this);
  m_minimap->setObjectName("checkShowMinimap");
  m_minimap->setChecked(QSettings().value("editor/minimap", true).toBool());
  form->addRow(QString(), m_minimap);
  // BASIC as the C64 shows it (CodeEditor::basicUppercaseSetting)
  m_basicUppercase = new QCheckBox(tr("Show BASIC in uppercase, as the C64 does"), this);
  m_basicUppercase->setObjectName("checkBasicUppercase");
  m_basicUppercase->setToolTip(
      tr("Letters typed without Shift show in uppercase and shifted letters as graphics, as on the C64. "
         "The file keeps petcat's text, so the program builds and runs the same."));
  m_basicUppercase->setChecked(QSettings().value("editor/basicUppercase", true).toBool());
  form->addRow(QString(), m_basicUppercase);
  // Edit > Re-indent for assembler sources
  {
    QSettings st;
    auto spin = [this](const char* name, int lo, int hi, int value, const QString& special = {}) {
      auto* sp = new QSpinBox(this);
      sp->setObjectName(name);
      sp->setRange(lo, hi);
      sp->setValue(value);
      if (!special.isEmpty()) sp->setSpecialValueText(special);
      return sp;
    };
    m_fmtCode = spin("spinFormatCodeColumn", 1, 40, st.value("asmFormat/codeColumn", 8).toInt());
    m_fmtBlock = spin("spinFormatBlockIndent", 1, 16, st.value("asmFormat/blockIndent", 2).toInt());
    m_fmtComment = spin("spinFormatCommentColumn", 0, 120, st.value("asmFormat/commentColumn", 40).toInt(), tr("leave as is"));
    m_fmtTabs = new QCheckBox(tr("Fill with tabs (4 columns wide)"), this);
    m_fmtTabs->setObjectName("checkFormatTabs");
    m_fmtTabs->setChecked(st.value("asmFormat/useTabs", false).toBool());
    m_fmtCase = new QComboBox(this);
    m_fmtCase->setObjectName("comboFormatCase");
    m_fmtCase->addItems({tr("leave as written"), tr("lowercase")});
    m_fmtCase->setToolTip(tr("Kick Assembler only knows lowercase mnemonics (LDA is an error), so there is no uppercase"));
    m_fmtCase->setCurrentIndex(st.value("asmFormat/lowercaseMnemonics", false).toBool() ? 1 : 0);
    m_fmtOnSave = new QCheckBox(tr("Re-indent assembler sources when saving"), this);
    m_fmtOnSave->setObjectName("checkFormatOnSave");
    m_fmtOnSave->setChecked(st.value("asmFormat/onSave", false).toBool());
    auto* columns = new QHBoxLayout;
    columns->addWidget(new QLabel(tr("code at column"), this));
    columns->addWidget(m_fmtCode);
    columns->addWidget(new QLabel(tr("blocks +"), this));
    columns->addWidget(m_fmtBlock);
    columns->addWidget(new QLabel(tr("comments at"), this));
    columns->addWidget(m_fmtComment);
    columns->addStretch();
    form->addRow(tr("Re-indent:"), columns);
    form->addRow(QString(), m_fmtTabs);
    auto* caseRow = new QHBoxLayout;
    caseRow->addWidget(new QLabel(tr("Mnemonics:"), this));
    caseRow->addWidget(m_fmtCase);
    caseRow->addStretch();
    form->addRow(QString(), caseRow);
    form->addRow(QString(), m_fmtOnSave);
  }
  // the templates of New Project and New File, files the user edits (TemplateFolder.hpp)
  {
    auto* show = new QPushButton(tr("Show Templates Folder"), this);
    show->setObjectName("buttonShowTemplates");
    show->setToolTip(
        tr("The files New Project and New File start from. Edit one and the next new project or file "
           "uses it; {{title}} is replaced with the name. See README.txt there."));
    connect(show, &QPushButton::clicked, this, [this] {
      QString error;
      if (!templatefolder::reveal(&error)) QMessageBox::warning(this, tr("Templates"), error);
    });
    auto* reset = new QPushButton(tr("Reset Templates…"), this);
    reset->setObjectName("buttonResetTemplates");
    reset->setToolTip(tr("Puts C64Wizard's own templates back; files you added are kept."));
    connect(reset, &QPushButton::clicked, this, [this] {
      if (!confirmResetTemplates()) return;
      QString error;
      if (!templatefolder::prepare(true, &error)) QMessageBox::warning(this, tr("Templates"), error);
    });
    auto* row = new QHBoxLayout;
    row->addWidget(show);
    row->addWidget(reset);
    row->addStretch();
    form->addRow(tr("Templates:"), row);
  }
  // Samples and Tutorials: open them in place, or copy them to a folder (SampleLibrary.hpp)
  m_library = new samplelibrary::OptionsWidget(this);
  form->addRow(tr("Samples and Tutorials:"), m_library);
  auto* wizard = new QPushButton(tr("Run Setup Wizard…"), this);
  wizard->setObjectName("buttonSetupWizard");
  connect(wizard, &QPushButton::clicked, this, [this] {
    setup::SetupWizard w(this);
    if (w.exec() == QDialog::Accepted) {   // show what the wizard saved
      const ToolPaths t = ToolPaths::load();
      m_java->setText(t.java);
      m_kickAss->setText(t.kickAssJar);
      m_vice->setText(t.vice);
      m_c64Debugger->setText(t.c64Debugger);
      m_characterRom->setText(t.characterRom);
      for (auto it = m_emulatorEdits.begin(); it != m_emulatorEdits.end(); ++it) it.value()->setText(t.emulators.value(it.key()));
    }
  });
  form->addRow(tr("Tools:"), wizard);

  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
  connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
  connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
  auto* general = new QWidget(this);
  general->setLayout(form);
  m_tabs = new QTabWidget(this);
  m_tabs->setObjectName("preferencesTabs");
  m_tabs->addTab(general, tr("General"));

  // ---- VICE's emulators of the other machines (a project's machine picks one)
  auto* machinesForm = new QFormLayout;
  auto emuRow = [&](QLineEdit*& edit, const char* name, const QString& value, const QString& label, const QString& placeholder,
                    std::function<QString()> detect) {
    edit = new QLineEdit(value, this);
    edit->setObjectName(name);
    edit->setMinimumWidth(380);
    edit->setPlaceholderText(placeholder);
    QLineEdit* target = edit;
    auto* browse = new QPushButton(tr("Choose…"), this);
    connect(browse, &QPushButton::clicked, this, [this, target] {
      const QString start = target->text().isEmpty() ? QStringLiteral("/Applications") : QFileInfo(target->text()).path();
      const QString f = QFileDialog::getOpenFileName(this, tr("Choose file"), start, tr("Programs and applications (*)"));
      if (!f.isEmpty()) target->setText(f);
    });
    auto* h = new QHBoxLayout;
    h->addWidget(edit, 1);
    h->addWidget(browse);
    if (detect) {
      auto* find = new QPushButton(tr("Find"), this);
      find->setObjectName(QString(name).replace("edit", "buttonFind"));
      connect(find, &QPushButton::clicked, this, [target, detect] {
        const QString found = detect();
        if (!found.isEmpty()) target->setText(found);
        else target->setPlaceholderText(PreferencesDialog::tr("not found: see Help > Setup Wizard for where to get it"));
      });
      h->addWidget(find);
    }
    machinesForm->addRow(label, h);
  };
  for (const QString& e : ToolPaths::viceEmulators()) {
    ToolPaths next = t;
    next.emulators.remove(e);
    const QString found = next.emulatorProgram(e);
    QLineEdit* edit = nullptr;
    QString obj = "edit" + e;
    obj[4] = obj[4].toUpper();   // editXvic, editX128 ...
    emuRow(edit, qPrintable(obj), t.emulators.value(e), tr("%1 (VICE %2):").arg(ToolPaths::viceEmulatorMachine(e), e),
           found.isEmpty() ? tr("not found next to x64sc") : tr("next to x64sc: %1").arg(found), {});
    m_emulatorEdits[e] = edit;
  }
  auto* note = new QLabel(tr("These come with VICE, next to x64sc, and are found there by themselves: set one only to "
                             "use another copy. A project's machine (Project > Project Settings…) chooses the emulator "
                             "for Run and Debug; C64 projects use x64sc (General tab)."),
                          this);
  note->setWordWrap(true);
  machinesForm->addRow(QString(), note);
  auto* machinesPage = new QWidget(this);
  machinesPage->setObjectName("machinesPage");
  machinesPage->setLayout(machinesForm);
  m_tabs->addTab(machinesPage, tr("Machines"));
  m_themes = new ThemesPage(this);
  m_themes->setObjectName("themesPage");
  m_tabs->addTab(m_themes, tr("Appearance"));
  m_keybindings = new KeybindingsPage(this);
  m_keybindings->setObjectName("keybindingsPage");
  m_tabs->addTab(m_keybindings, tr("Keybindings"));
  m_ultimate = new UltimatePage(this);
  m_ultimate->setObjectName("ultimatePage");
  m_tabs->addTab(m_ultimate, tr("Ultimate"));
  auto* layout = new QVBoxLayout(this);
  layout->addWidget(m_tabs);
  layout->addWidget(buttons);
}

void PreferencesDialog::showAppearance() { m_tabs->setCurrentWidget(m_themes); }
void PreferencesDialog::showKeybindings() { m_tabs->setCurrentWidget(m_keybindings); }
void PreferencesDialog::showUltimate() { m_tabs->setCurrentWidget(m_ultimate); }

void PreferencesDialog::reject() {
  m_themes->revert();
  QDialog::reject();
}

void PreferencesDialog::accept() {
  ToolPaths t;
  t.java = m_java->text().trimmed();
  t.kickAssJar = m_kickAss->text().trimmed();
  t.vice = m_vice->text().trimmed();
  t.c64Debugger = m_c64Debugger->text().trimmed();
  t.characterRom = m_characterRom->text().trimmed();
  for (auto it = m_emulatorEdits.begin(); it != m_emulatorEdits.end(); ++it)
    if (const QString v = it.value()->text().trimmed(); !v.isEmpty()) t.emulators[it.key()] = v;
  t.save();
  ToolPaths::setDebugWith(ToolPaths::Emulator(m_debugWith->currentData().toInt()));
  ToolPaths::setRunWith(ToolPaths::Emulator(m_runWith->currentData().toInt()));
  ToolPaths::setC64DebuggerRemote(m_c64DebuggerRemote->isChecked());
  QSettings().setValue("ui/showSplash", m_splash->isChecked());
  QSettings().setValue("editor/minimap", m_minimap->isChecked());
  QSettings().setValue("editor/basicUppercase", m_basicUppercase->isChecked());
  QSettings st;
  st.setValue("asmFormat/codeColumn", m_fmtCode->value());
  st.setValue("asmFormat/blockIndent", m_fmtBlock->value());
  st.setValue("asmFormat/commentColumn", m_fmtComment->value());
  st.setValue("asmFormat/useTabs", m_fmtTabs->isChecked());
  st.setValue("asmFormat/lowercaseMnemonics", m_fmtCase->currentIndex() == 1);
  st.setValue("asmFormat/onSave", m_fmtOnSave->isChecked());
  if (m_library->copy() != samplelibrary::copyEnabled() || QDir(m_library->chosenFolder()) != QDir(samplelibrary::folder()))
    samplelibrary::setAsked();   // chosen here already: the first sample or lesson needn't ask
  samplelibrary::save(m_library->copy(), m_library->chosenFolder());
  m_themes->commit();
  m_ultimate->save();
  m_keybindings->save();
  QDialog::accept();
}

// ======================================================================= Ultimate

UltimatePage::UltimatePage(QWidget* parent) : QWidget(parent), m_client(new ultimate::Client(this)) {
  const auto st = ultimate::Settings::load();
  auto* form = new QFormLayout(this);
  auto* intro = new QLabel(tr("<p>Run your programs on a real C64: an <b>Ultimate 64</b>, <b>Commodore 64 Ultimate</b> or "
                              "<b>1541 Ultimate-II+</b> with firmware 3.11 or newer, through its web remote (REST API). On "
                              "the Ultimate, turn on remote control in its network settings and note its IP address.</p>"),
                           this);
  intro->setWordWrap(true);
  form->addRow(intro);
  m_host = new QLineEdit(st.host, this);
  m_host->setObjectName("editUltimateHost");
  m_host->setPlaceholderText(tr("192.168.1.64 or http://ultimate.local:80"));
  m_host->setToolTip(tr("IP address or name, with http:// and :port if they aren't the usual ones"));
  auto* find = new QPushButton(tr("Find"), this);
  find->setObjectName("buttonUltimateFind");
  find->setToolTip(tr("Try ultimate.local and the other usual names (no network scan)"));
  auto* hostRow = new QHBoxLayout;
  hostRow->addWidget(m_host, 1);
  hostRow->addWidget(find);
  form->addRow(tr("Address:"), hostRow);
  m_password = new QLineEdit(ultimate::password(st.host), this);
  m_password->setObjectName("editUltimatePassword");
  m_password->setEchoMode(QLineEdit::Password);
  m_password->setPlaceholderText(tr("only if a network password is set on the Ultimate"));
  form->addRow(tr("Network password:"), m_password);
  auto* store = new QLabel(ultimate::passwordStoreNote(), this);
  store->setObjectName("labelUltimatePasswordStore");
  form->addRow(QString(), store);
  auto* test = new QPushButton(tr("Test Connection"), this);
  test->setObjectName("buttonUltimateTestConnection");
  m_result = new QLabel(st.deviceName.isEmpty() ? tr("Not tested yet.") : tr("Last found: %1").arg(st.deviceName), this);
  m_result->setObjectName("labelUltimateResult");
  m_result->setWordWrap(true);
  m_result->setTextInteractionFlags(Qt::TextSelectableByMouse);
  auto* howTo = new QPushButton(tr("How to Connect…"), this);
  howTo->setObjectName("buttonUltimateHelp");
  howTo->setToolTip(tr("Step-by-step help: network, remote control, address and password"));
  connect(howTo, &QPushButton::clicked, this, [this] {
    // the help window must belong to this (modal) dialog to be usable while it is open
    if (auto* h = help::HelpWindow::instance(); h && h->parentWidget() != window()) delete h;
    help::HelpWindow::showHelp(window(), "ultimate-connect");
  });
  auto* testRow = new QHBoxLayout;
  testRow->addWidget(test);
  testRow->addWidget(m_result, 1);
  testRow->addWidget(howTo);
  form->addRow(QString(), testRow);
  m_diskAction = new QComboBox(this);
  m_diskAction->setObjectName("comboUltimateDiskAction");
  m_diskAction->addItem(tr("Mount it and run its first program"), int(ultimate::DiskAction::MountAndRun));
  m_diskAction->addItem(tr("Only mount it"), int(ultimate::DiskAction::MountOnly));
  m_diskAction->setCurrentIndex(m_diskAction->findData(int(st.diskAction)));
  m_drive = new QComboBox(this);
  m_drive->setObjectName("comboUltimateDrive");
  m_drive->addItem(tr("Drive A"), "a");
  m_drive->addItem(tr("Drive B"), "b");
  m_drive->setCurrentIndex(st.drive == 'b' ? 1 : 0);
  auto* diskRow = new QHBoxLayout;
  diskRow->addWidget(m_diskAction);
  diskRow->addWidget(new QLabel(tr("on"), this));
  diskRow->addWidget(m_drive);
  diskRow->addStretch(1);
  form->addRow(tr("Disk builds:"), diskRow);
  auto spin = [this](const char* name, int lo, int hi, int value, const QString& suffix) {
    auto* sp = new QSpinBox(this);
    sp->setObjectName(name);
    sp->setRange(lo, hi);
    sp->setValue(value);
    sp->setSuffix(suffix);
    return sp;
  };
  m_timeout = spin("spinUltimateTimeout", 1, 60, st.timeoutMs / 1000, tr(" s"));
  form->addRow(tr("Timeout:"), m_timeout);
  m_rate = spin("spinUltimateRate", 1, 200, st.writesPerSecond, tr(" writes/s"));
  m_rate->setToolTip(tr("Memory writes (live editing, the Memory dock, typing) are spaced to at most this many a second"));
  form->addRow(tr("Rate limit:"), m_rate);
  m_poll = spin("spinUltimatePoll", 100, 10000, st.pollMs, tr(" ms"));
  m_poll->setSingleStep(100);
  m_poll->setToolTip(tr("How often Watches and Memory read the Ultimate when their auto refresh is on"));
  form->addRow(tr("Watch refresh:"), m_poll);
  m_watchLog = new QLineEdit(st.watchLog, this);
  m_watchLog->setObjectName("editUltimateWatchLog");
  m_watchLog->setPlaceholderText(tr("optional: a .csv file the watch values are added to"));
  auto* browse = new QPushButton(tr("Choose…"), this);
  connect(browse, &QPushButton::clicked, this, [this] {
    const QString f = QFileDialog::getSaveFileName(this, tr("Watch log"), m_watchLog->text(), tr("CSV (*.csv)"));
    if (!f.isEmpty()) m_watchLog->setText(f);
  });
  auto* logRow = new QHBoxLayout;
  logRow->addWidget(m_watchLog, 1);
  logRow->addWidget(browse);
  form->addRow(tr("Watch log:"), logRow);
  auto* safety = new QLabel(tr("C64Wizard only runs programs, mounts disks (unlinked: nothing is written back) and reads "
                               "and writes the C64's memory. It never changes the Ultimate's settings or files, and asks "
                               "before its first memory write in a session."),
                            this);
  safety->setWordWrap(true);
  form->addRow(QString(), safety);
  connect(test, &QPushButton::clicked, this, &UltimatePage::testConnection);
  connect(find, &QPushButton::clicked, this, &UltimatePage::findDevice);
}

void UltimatePage::testConnection() {
  const QString host = ultimate::normalizeHost(m_host->text());
  if (host.isEmpty()) {
    m_result->setText(tr("Enter the Ultimate's IP address first."));
    return;
  }
  m_client->cancelPending();
  m_client->setHost(host);
  m_client->setPassword(m_password->text());
  m_client->setTimeoutMs(m_timeout->value() * 1000);
  m_result->setText(tr("Connecting to %1…").arg(host));
  m_client->identify([this, host](const ultimate::Reply& r, const ultimate::DeviceInfo& info) {
    if (!r.ok) {
      m_result->setText(tr("✘ %1").arg(r.error));
      return;
    }
    m_deviceName = info.displayName();
    m_result->setText(tr("✔ %1 at %2").arg(m_deviceName, host));
  });
}

void UltimatePage::findDevice() {
  m_result->setText(tr("Looking for an Ultimate…"));
  tryCandidate(0);
}

void UltimatePage::tryCandidate(int index) {
  if (index >= candidates.size()) {
    m_result->setText(tr("No Ultimate answered at %1. Enter its IP address (the Ultimate shows it in its network "
                         "settings).")
                          .arg(candidates.join(", ")));
    return;
  }
  m_client->cancelPending();
  m_client->setHost(candidates[index]);
  m_client->setPassword(m_password->text());
  m_client->setTimeoutMs(1500);
  m_client->version([this, index](const ultimate::Reply& r) {
    // a 403 is an Ultimate too (with a password)
    if (r.ok || r.kind == ultimate::ErrorKind::Forbidden) {
      m_host->setText(m_client->host());
      testConnection();
      return;
    }
    tryCandidate(index + 1);
  });
}

void UltimatePage::save() const {
  auto st = ultimate::Settings::load();
  const QString host = ultimate::normalizeHost(m_host->text());
  if (host != st.host) st.deviceName.clear();
  if (!m_deviceName.isEmpty()) st.deviceName = m_deviceName;
  st.host = host;
  st.diskAction = ultimate::DiskAction(m_diskAction->currentData().toInt());
  st.drive = m_drive->currentData().toString() == "b" ? QChar('b') : QChar('a');
  st.timeoutMs = m_timeout->value() * 1000;
  st.writesPerSecond = m_rate->value();
  st.pollMs = m_poll->value();
  st.watchLog = m_watchLog->text().trimmed();
  st.save();
  if (!host.isEmpty() && m_password->text() != ultimate::password(host)) ultimate::setPassword(host, m_password->text());
}
