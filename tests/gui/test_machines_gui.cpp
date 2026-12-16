// Project machines (the ones VICE emulates: C64 and VIC-20): New Project and Project Settings,
// the starters, petcat per machine, Run/Debug (fake VICE; the real xvic with C64W_VICE_TESTS=1),
// and imported MEGA65 / Commander X16 projects and graphics, which open read-only.
#include "CharScreenEditor.hpp"
#include "CharsetEditor.hpp"
#include "CodeEditor.hpp"
#include "DebugSession.hpp"
#include "MainWindow.hpp"
#include "HexView.hpp"
#include "Preferences.hpp"
#include "SpriteEditor.hpp"

#include "c64core/Machine.hpp"
#include "c64core/PixelOps.hpp"
#include "c64core/ProjectFile.hpp"

#include <QAbstractButton>
#include <QAction>
#include <QCheckBox>
#include <QApplication>
#include <QTimer>
#include <QComboBox>
#include <QDialog>
#include <QDir>
#include <QDockWidget>
#include <QLabel>
#include <QToolButton>
#include <QRegularExpression>
#include <QFile>
#include <QPlainTextEdit>
#include <QSettings>
#include <QTemporaryDir>
#include <QUndoStack>
#include <QTest>

#include <memory>

namespace {
QString kickJar() {
  const QString env = qEnvironmentVariable("C64W_KICKASS_JAR");
  if (!env.isEmpty()) return env;
  const QString home = QDir::home().filePath("KickAssembler/KickAss.jar");
  return QFileInfo::exists(home) ? home : QString();
}
QString realVice() {
  const QString env = qEnvironmentVariable("C64W_X64SC");
  if (!env.isEmpty()) return env;
  const QString def = "/Applications/vice-arm64-gtk3-3.10/bin/x64sc";
  return QFileInfo::exists(def) ? def : QString();
}
QString outputText(MainWindow& w) {
  for (auto* d : w.findChildren<QDockWidget*>())
    if (d->objectName() == "Output")
      if (auto* t = qobject_cast<QPlainTextEdit*>(d->widget())) return t->toPlainText();
  return {};
}
// Saves what an editor shows when C64W_SHOTS names a folder (for looking at it by eye).
void shot(QWidget* w, const QString& name) {
  const QString dir = qEnvironmentVariable("C64W_SHOTS");
  if (dir.isEmpty()) return;
  QDir().mkpath(dir);
  w->grab().save(QDir(dir).filePath(name + ".png"));
}
QByteArray readAll(const QString& path) {
  QFile f(path);
  return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}
}  // namespace

class MachinesGuiTests : public QObject {
  Q_OBJECT
private slots:
  void initTestCase();
  void init();
  void cleanup();
  void newProjectPerMachine();
  void projectSettingsChangeTheMachine();
  void runUsesTheMachinesEmulator();
  void unsupportedMachineProjects();
  void basicBuildPerMachine();          // the real petcat
  void startersAssemble();              // the real Kick Assembler
  void vic20DemoDebugsInXvic();
  void startersDebugInTheirVice_data();
  void startersDebugInTheirVice();
  void basicLinesDebugInTheirVice_data();
  void basicLinesDebugInTheirVice();
  void c128VdcMemoryInTheMemoryDock();
  void samplesDebugInTheirVice_data();
  void samplesDebugInTheirVice();         // the real xvic, with C64W_VICE_TESTS=1
  void newGraphicsFollowTheMachine();
  void vic20Charset();
  void machineGraphics();
  void loadRomCharsetPerMachine();
  void cbm7x0TallCharacters();
  void otherMachineGraphicsReadOnly();

private:
  std::unique_ptr<QTemporaryDir> m_tmp;
  std::unique_ptr<MainWindow> m_w;
  QList<QPair<QString, QStringList>> m_started;
  QString makeExe(const QString& path);
  void fakeTools();
};

void MachinesGuiTests::initTestCase() {
  QCoreApplication::setOrganizationName("C64Wizard");
  QCoreApplication::setApplicationName("C64Wizard Machines Tests");
}

void MachinesGuiTests::init() {
  QSettings().clear();
  QSettings().setValue("setup/done", true);
  m_tmp = std::make_unique<QTemporaryDir>();
  QVERIFY(m_tmp->isValid());
  qputenv("C64W_SAMPLES_HOME", m_tmp->filePath("samples").toLocal8Bit());
  m_started.clear();
  m_w = std::make_unique<MainWindow>();
  m_w->startDetached = [this](const QString& program, const QStringList& args, const QString&) {
    m_started.append({program, args});
    return true;
  };
}

void MachinesGuiTests::cleanup() {
  if (m_w && m_w->debugSession()->isActive()) {
    m_w->debugSession()->stop();
    QTRY_VERIFY_WITH_TIMEOUT(!m_w->debugSession()->isActive(), 10000);
  }
  m_w.reset();
  qunsetenv("C64W_DETECT_ROOT");
  QSettings().clear();
}

QString MachinesGuiTests::makeExe(const QString& path) {
  QDir().mkpath(QFileInfo(path).path());
  QFile f(path);
  if (!f.open(QIODevice::WriteOnly)) return {};
  f.write("#!/bin/sh\nexit 0\n");
  f.close();
  f.setPermissions(f.permissions() | QFileDevice::ExeOwner | QFileDevice::ExeUser);
  return path;
}

// x64sc and xvic side by side
void MachinesGuiTests::fakeTools() {
  const QString root = m_tmp->filePath("tools");
  ToolPaths t;
  t.vice = makeExe(root + "/vice/bin/x64sc");
  for (const QString& e : ToolPaths::viceEmulators()) makeExe(root + "/vice/bin/" + e);
  makeExe(root + "/vice/bin/petcat");
  t.java = "/usr/bin/java";
  t.kickAssJar = root + "/KickAss.jar";
  t.save();
}

void MachinesGuiTests::newProjectPerMachine() {
  struct Case {
    c64::MachineType machine;
    QString memory;
    QString start, title;
  } cases[] = {{c64::MachineType::C64, "", "BasicUpstart2(start)", ""},
               {c64::MachineType::VIC20, "", "* = $1001 \"Basic\"", "(VIC-20)"},
               {c64::MachineType::VIC20, "8k", "* = $1201 \"Basic\"", "(VIC-20 +8K)"},
               {c64::MachineType::C64, "dtv", ".cpu dtv", "(C64 DTV)"},
               {c64::MachineType::C64, "scpu", "no 65816", "(C64 with SuperCPU)"},
               {c64::MachineType::C128, "", "* = $1c01 \"Basic\"", "(Commodore 128)"},
               {c64::MachineType::C128, "80", "* = $1c01 \"Basic\"", "(Commodore 128, 80 columns)"},
               {c64::MachineType::Plus4, "", "* = $1001 \"Basic\"", "(Plus/4)"},
               {c64::MachineType::Plus4, "c16", "* = $1001 \"Basic\"", "(C16)"},
               {c64::MachineType::PET, "", "* = $0401 \"Basic\"", "(PET 4032)"},
               {c64::MachineType::PET, "2001", "* = $0401 \"Basic\"", "(PET 2001)"},
               {c64::MachineType::CBM, "", "* = $0003 \"Basic\"", "(CBM 610)"},
               {c64::MachineType::CBM, "510", "* = $0003 \"Basic\"", "(CBM 510)"}};
  int n = 0;
  for (const auto& c : cases) {
    const QString name = QString("P%1").arg(n++);
    const QString proj = m_w->createProject(name, m_tmp->path(), c.machine, c.memory);
    QVERIFY(!proj.isEmpty());
    QVERIFY2(readAll(QDir(m_tmp->filePath(name)).filePath("main.asm")).contains(c.start.toUtf8()), qPrintable(name));
    QVERIFY(m_w->machine() == c.machine);
    if (!c.title.isEmpty()) QVERIFY2(m_w->windowTitle().contains(c.title), qPrintable(m_w->windowTitle()));
    else QVERIFY(!m_w->windowTitle().contains("("));
    auto loaded = c64::loadProjectFile(proj.toStdString());
    QVERIFY(loaded.project);
    QVERIFY(loaded.project->machine == c.machine);
    QCOMPARE(QString::fromStdString(c64::machines::projectModel(*loaded.project)), c.memory);
    QCOMPARE(QString::fromStdString(loaded.project->memory), c.machine == c64::MachineType::VIC20 ? c.memory : QString());
  }
  // New Project's dialog answer goes through the same path
  m_w->askNewProject = [](QString& name, c64::MachineType& machine, QString& memory) {
    name = "Asked";
    machine = c64::MachineType::VIC20;
    memory = "3k";
    return false;   // cancelled: nothing happens
  };
  m_w->findChild<QAction*>("actionNewProject")->trigger();
  QVERIFY(!QFileInfo::exists(m_tmp->filePath("Asked")));
}

void MachinesGuiTests::projectSettingsChangeTheMachine() {
  const QString proj = m_w->createProject("Settings", m_tmp->path());
  QVERIFY(!proj.isEmpty());
  QVERIFY(m_w->machine() == c64::MachineType::C64);
  m_w->projectSettingsHook = [](QDialog* d) {
    auto* machine = d->findChild<QComboBox*>("comboMachine");
    auto* memory = d->findChild<QComboBox*>("comboModel");
    auto* note = d->findChild<QLabel*>("machineNote");
    QVERIFY(machine && memory && note);
    // only the machines VICE emulates: no MEGA65, no Commander X16
    QCOMPARE(machine->count(), 6);
    QVERIFY(machine->findData(static_cast<unsigned>(c64::MachineType::Mega65)) < 0);
    QVERIFY(machine->findData(static_cast<unsigned>(c64::MachineType::CommanderX16)) < 0);
    // the C64's models: plain, DTV, SuperCPU
    QCOMPARE(memory->count(), 3);
    QVERIFY(note->text().contains("x64sc"));
    memory->setCurrentIndex(memory->findData("scpu"));
    QVERIFY(note->text().contains("xscpu64") && note->text().contains("65816"));
    // each machine lists its models
    const std::pair<c64::MachineType, int> counts[] = {{c64::MachineType::VIC20, 5},
                                                       {c64::MachineType::C128, 2},
                                                       {c64::MachineType::Plus4, 2},
                                                       {c64::MachineType::PET, 4},
                                                       {c64::MachineType::CBM, 5}};
    for (auto [m, n] : counts) {
      machine->setCurrentIndex(machine->findData(static_cast<unsigned>(m)));
      QCOMPARE(memory->count(), n);
      QVERIFY(memory->isEnabled());
    }
    QVERIFY(note->text().contains("xcbm2") && note->text().contains("bank 15"));
    machine->setCurrentIndex(machine->findData(static_cast<unsigned>(c64::MachineType::VIC20)));
    memory->setCurrentIndex(memory->findData("16k"));
    d->accept();
  };
  m_w->showProjectSettings();
  QVERIFY(m_w->machine() == c64::MachineType::VIC20);
  QVERIFY(m_w->vic20Memory() == c64::Vic20Memory::Plus16K);
  QVERIFY(m_w->windowTitle().contains("VIC-20 +16K"));
  auto loaded = c64::loadProjectFile(proj.toStdString());
  QVERIFY(loaded.project);
  QVERIFY(loaded.project->machine == c64::MachineType::VIC20);
  QCOMPARE(loaded.project->memory, std::string("16k"));
  // another machine drops the VIC-20 memory; Cancel changes nothing
  m_w->setProjectMachine(c64::MachineType::C64, "16k");
  QCOMPARE(c64::loadProjectFile(proj.toStdString()).project->memory, std::string());
  m_w->projectSettingsHook = [](QDialog* d) { d->reject(); };
  m_w->showProjectSettings();
  QVERIFY(m_w->machine() == c64::MachineType::C64);
  // a PET 8032: the model is saved, the title and Run follow it
  m_w->setProjectMachine(c64::MachineType::PET, "8032");
  QCOMPARE(c64::loadProjectFile(proj.toStdString()).project->model, std::string("8032"));
  QCOMPARE(c64::loadProjectFile(proj.toStdString()).project->memory, std::string());
  QVERIFY(m_w->windowTitle().contains("PET 8032"));
  QCOMPARE(m_w->model(), std::string("8032"));
  m_w->setProjectMachine(c64::MachineType::C64, {});
  QCOMPARE(c64::loadProjectFile(proj.toStdString()).project->model, std::string());
}

void MachinesGuiTests::runUsesTheMachinesEmulator() {
  fakeTools();
  const QString tools = m_tmp->filePath("tools");
  QVERIFY(!m_w->createProject("Run", m_tmp->path()).isEmpty());
  const QString prg = m_tmp->filePath("Run/build/main.prg");
  const QString vs = m_tmp->filePath("Run/build/main.vs");

  QVERIFY(m_w->runProgram(prg, vs));   // C64: x64sc
  QCOMPARE(m_started.last().first, tools + "/vice/bin/x64sc");
  QVERIFY(!m_started.last().second.contains("-memory"));
  // every other machine runs in its VICE emulator next to x64sc, with its model
  const struct {
    c64::MachineType m;
    QString model, exe;
    QStringList args;
  } runs[] = {{c64::MachineType::C64, "dtv", "x64dtv", {}},
              {c64::MachineType::C64, "scpu", "xscpu64", {}},
              {c64::MachineType::C128, "80", "x128", {"-80col"}},
              {c64::MachineType::Plus4, "c16", "xplus4", {"-model", "c16"}},
              {c64::MachineType::PET, "8032", "xpet", {"-model", "8032"}},
              {c64::MachineType::CBM, "", "xcbm2", {"-model", "610", "-autostartprgmode", "1"}},
              {c64::MachineType::CBM, "510", "xcbm5x0", {"-model", "510", "-autostartprgmode", "1"}}};
  for (const auto& r : runs) {
    m_w->setProjectMachine(r.m, r.model);
    QVERIFY(m_w->runProgram(prg, vs));
    QCOMPARE(m_started.last().first, tools + "/vice/bin/" + r.exe);
    QCOMPARE(m_started.last().second, QStringList({"-moncommands", vs}) + r.args + QStringList({"-autostart", prg}));
  }

  m_w->setProjectMachine(c64::MachineType::VIC20, "8k");
  QVERIFY(m_w->runProgram(prg, vs));
  QCOMPARE(m_started.last().first, tools + "/vice/bin/xvic");
  QCOMPARE(m_started.last().second, (QStringList{"-moncommands", vs, "-memory", "8k", "-autostart", prg}));
}

// Imported MEGA65 and X16 projects open with a notice and the offer to switch to the C64;
// until then Run and Debug say why they are off.
void MachinesGuiTests::unsupportedMachineProjects() {
  fakeTools();
  for (auto m : {c64::MachineType::Mega65, c64::MachineType::CommanderX16}) {
    const QString name = m == c64::MachineType::Mega65 ? "M65" : "X16";
    const QString dir = m_tmp->filePath(name);
    QDir().mkpath(dir);
    QFile src(dir + "/main.asm");
    QVERIFY(src.open(QIODevice::WriteOnly));
    src.write("BasicUpstart2(start)\nstart: rts\n");
    src.close();
    c64::Project p = c64::createKickAssProject(name.toStdString(), "main.asm");
    p.machine = m;
    const QString proj = dir + "/" + name + ".c64proj";
    QVERIFY(c64::saveProjectFile(p, proj.toStdString()));

    // "No": the project keeps its machine; Run and Debug are off and say why
    QString asked;
    m_w->askSwitchToC64 = [&](const QString& machineName) {
      asked = machineName;
      return false;
    };
    QVERIFY(m_w->openProject(proj));
    QCOMPARE(asked, QString::fromStdString(c64::machines::displayName(m)));
    QVERIFY(m_w->unsupportedMachine());
    QVERIFY(outputText(*m_w).contains("This machine isn't supported (only machines VICE emulates)"));
    const int before = static_cast<int>(m_started.size());
    m_w->findChild<QAction*>("actionBuildAndRun")->trigger();
    QVERIFY(!m_w->runProgram(dir + "/build/main.prg", {}));
    QVERIFY(outputText(*m_w).contains("Run is off"));
    m_w->findChild<QAction*>("actionStartDebugging")->trigger();
    QVERIFY(outputText(*m_w).contains("Debugging is off"));
    QCOMPARE(static_cast<int>(m_started.size()), before);   // no emulator started
    QVERIFY(!m_w->debugSession()->isActive());
    QVERIFY(c64::loadProjectFile(proj.toStdString()).project->machine == m);   // unchanged

    // "Yes": switched to the C64 and saved
    m_w->askSwitchToC64 = [](const QString&) { return true; };
    QVERIFY(m_w->openProject(proj));
    QVERIFY(!m_w->unsupportedMachine());
    QVERIFY(m_w->machine() == c64::MachineType::C64);
    QVERIFY(c64::loadProjectFile(proj.toStdString()).project->machine == c64::MachineType::C64);
    QVERIFY(m_w->runProgram(dir + "/build/main.prg", {}));
    QCOMPARE(m_started.last().first, m_tmp->filePath("tools") + "/vice/bin/x64sc");
  }
}

void MachinesGuiTests::basicBuildPerMachine() {
  const QString vice = realVice();
  if (vice.isEmpty()) QSKIP("VICE (petcat) is not installed");
  ToolPaths t = ToolPaths::load();
  t.vice = vice;
  t.save();
  struct Case {
    c64::MachineType machine;
    QString memory;
    quint8 lo, hi;
  } cases[] = {{c64::MachineType::C64, "", 0x01, 0x08},     {c64::MachineType::VIC20, "", 0x01, 0x10},
               {c64::MachineType::VIC20, "3k", 0x01, 0x04}, {c64::MachineType::VIC20, "24k", 0x01, 0x12},
               {c64::MachineType::C128, "", 0x01, 0x1C},    {c64::MachineType::Plus4, "c16", 0x01, 0x10},
               {c64::MachineType::PET, "", 0x01, 0x04},     {c64::MachineType::PET, "2001", 0x01, 0x04},
               {c64::MachineType::CBM, "", 0x03, 0x00}};
  int n = 0;
  for (const auto& c : cases) {
    const QString name = QString("B%1").arg(n++);
    QVERIFY(!m_w->createProject(name, m_tmp->path(), c.machine, c.memory).isEmpty());
    const QString bas = m_tmp->filePath(name + "/main.bas");
    QVERIFY(!m_w->createNewFile(bas).isEmpty());
    QVERIFY(m_w->openFile(bas));
    bool ok = false;
    QString program;
    m_w->build([&](bool success, const QString& p, const QString&) {
      ok = success;
      program = p;
    });
    QTRY_VERIFY2_WITH_TIMEOUT(ok, qPrintable(outputText(*m_w)), 20000);
    const QByteArray prg = readAll(program);
    QVERIFY(prg.size() > 4);
    QCOMPARE(static_cast<quint8>(prg[0]), c.lo);
    QCOMPARE(static_cast<quint8>(prg[1]), c.hi);
  }
}

void MachinesGuiTests::startersAssemble() {
  const QString jar = kickJar();
  if (jar.isEmpty()) QSKIP("Kick Assembler is not installed");
  ToolPaths t = ToolPaths::load();
  t.kickAssJar = jar;
  t.save();
  struct Case {
    c64::MachineType machine;
    QString memory;
    quint16 load;
  } cases[] = {{c64::MachineType::VIC20, "", 0x1001},    {c64::MachineType::VIC20, "3k", 0x0401},
               {c64::MachineType::VIC20, "8k", 0x1201},  {c64::MachineType::C64, "dtv", 0x0801},
               {c64::MachineType::C64, "scpu", 0x0801},  {c64::MachineType::C128, "", 0x1C01},
               {c64::MachineType::C128, "80", 0x1C01},   {c64::MachineType::Plus4, "", 0x1001},
               {c64::MachineType::Plus4, "c16", 0x1001}, {c64::MachineType::PET, "", 0x0401},
               {c64::MachineType::PET, "8032", 0x0401},  {c64::MachineType::PET, "2001", 0x0401},
               {c64::MachineType::CBM, "", 0x0003},      {c64::MachineType::CBM, "510", 0x0003}};
  int n = 0;
  for (const auto& c : cases) {
    const QString name = QString("A%1").arg(n++);
    QVERIFY(!m_w->createProject(name, m_tmp->path(), c.machine, c.memory).isEmpty());
    bool ok = false;
    QString program;
    m_w->build([&](bool success, const QString& p, const QString&) {
      ok = success;
      program = p;
    });
    QTRY_VERIFY2_WITH_TIMEOUT(ok, qPrintable(outputText(*m_w)), 60000);
    const QByteArray prg = readAll(program);
    QVERIFY(prg.size() > 16);
    QCOMPARE(static_cast<quint16>(static_cast<quint8>(prg[0]) | static_cast<quint8>(prg[1]) << 8), c.load);
    // SYS (the CBM-II's line starts with BANK: it copies the code to bank 15 first)
    QCOMPARE(static_cast<quint8>(prg[6]), quint8(c.machine == c64::MachineType::CBM ? 0xdc : 0x9e));
  }
}

void MachinesGuiTests::vic20DemoDebugsInXvic() {
  if (qEnvironmentVariable("C64W_VICE_TESTS") != "1") QSKIP("set C64W_VICE_TESTS=1 to debug in a real xvic");
  const QString vice = realVice();
  const QString jar = kickJar();
  if (vice.isEmpty() || jar.isEmpty()) QSKIP("VICE or Kick Assembler is not installed");
  ToolPaths t = ToolPaths::load();
  t.vice = vice;
  t.kickAssJar = jar;
  t.save();
  if (t.xvicProgram().isEmpty()) QSKIP("no xvic next to x64sc");
  m_w->resize(1300, 900);
  m_w->show();
  QVERIFY(!m_w->openSampleProject("Vic20Demo").isEmpty());
  QVERIFY(m_w->machine() == c64::MachineType::VIC20);
  CodeEditor* ed = nullptr;
  for (auto* e : m_w->findChildren<CodeEditor*>())
    if (QFileInfo(e->filePath()).fileName() == "main.asm") ed = e;
  QVERIFY(ed);
  DebugSession* s = m_w->debugSession();
  s->setExtraArguments({"-warp"});   // replaced by the machine's arguments when debugging starts
  m_w->findChild<QAction*>("actionStartDebugging")->trigger();
  QTRY_VERIFY2_WITH_TIMEOUT(ed->executionLine() == 56, qPrintable(outputText(*m_w)), 90000);
  QVERIFY2(outputText(*m_w).contains("xvic") && outputText(*m_w).contains("-memory none"), qPrintable(outputText(*m_w)));
  int counter = -1;
  s->readMemory(0xfb, 0xfb, [&](const QByteArray& b) { counter = b.isEmpty() ? -2 : static_cast<quint8>(b[0]); });
  QTRY_VERIFY_WITH_TIMEOUT(counter != -1, 5000);
  QCOMPARE(counter, 3);
  // the VIC-20 memory map: the message on screen at $1e00 + 22*2 + 1 ("h" = 8)
  int h = -1;
  s->readMemory(0x1e2d, 0x1e2d, [&](const QByteArray& b) { h = b.isEmpty() ? -2 : static_cast<quint8>(b[0]); });
  QTRY_VERIFY_WITH_TIMEOUT(h != -1, 5000);
  QCOMPARE(h, 8);
  s->stop();
  QTRY_VERIFY_WITH_TIMEOUT(!s->isActive(), 10000);
}

// Each machine's starter, built with the real Kick Assembler and debugged in its real VICE
// emulator: it stops at a breakpoint in its loop, and the monitor reads what it printed.
void MachinesGuiTests::startersDebugInTheirVice_data() {
  QTest::addColumn<int>("machine");
  QTest::addColumn<QString>("model");
  QTest::addColumn<QString>("emulator");
  QTest::addColumn<int>("address");   // where the starter left a known byte
  QTest::addColumn<int>("value");
  using M = c64::MachineType;
  // the message's "H" on the text screen (screen code 72 in the lowercase set; 8 on the PET 2001,
  // whose text is written with the cases swapped), or the first instruction (lda #147)
  QTest::newRow("C64 DTV") << int(M::C64) << "dtv" << "x64dtv" << 0x0400 + 40 * 12 + 10 << 72;
  QTest::newRow("C64 SuperCPU") << int(M::C64) << "scpu" << "xscpu64" << 0x0400 + 40 * 12 + 10 << 72;
  QTest::newRow("C128 40") << int(M::C128) << "" << "x128 -40col" << 0x0400 << 72;
  QTest::newRow("C128 80") << int(M::C128) << "80" << "x128 -80col" << 0x1c10 << 0xa9;
  QTest::newRow("Plus/4") << int(M::Plus4) << "" << "xplus4 -model plus4" << 0x0c00 << 72;
  QTest::newRow("C16") << int(M::Plus4) << "c16" << "xplus4 -model c16" << 0x0c00 << 72;
  QTest::newRow("PET 4032") << int(M::PET) << "" << "xpet -model 4032" << 0x8000 << 72;
  QTest::newRow("PET 8032") << int(M::PET) << "8032" << "xpet -model 8032" << 0x8000 << 72;
  QTest::newRow("PET 3032") << int(M::PET) << "3032" << "xpet -model 3032" << 0x8000 << 72;
  QTest::newRow("PET 2001") << int(M::PET) << "2001" << "xpet -model 2001" << 0x8000 << 8;
  QTest::newRow("CBM 610") << int(M::CBM) << "" << "xcbm2 -model 610" << 0xd000 << 72;
  QTest::newRow("CBM 720") << int(M::CBM) << "720" << "xcbm2 -model 720" << 0xd000 << 72;
  QTest::newRow("CBM 510") << int(M::CBM) << "510" << "xcbm5x0 -model 510" << 0xd000 << 72;
}

void MachinesGuiTests::startersDebugInTheirVice() {
  if (qEnvironmentVariable("C64W_VICE_TESTS") != "1") QSKIP("set C64W_VICE_TESTS=1 to debug in the real VICE emulators");
  QFETCH(int, machine);
  QFETCH(QString, model);
  QFETCH(QString, emulator);
  QFETCH(int, address);
  QFETCH(int, value);
  const QString vice = realVice();
  const QString jar = kickJar();
  if (vice.isEmpty() || jar.isEmpty()) QSKIP("VICE or Kick Assembler is not installed");
  ToolPaths t = ToolPaths::load();
  t.vice = vice;
  t.kickAssJar = jar;
  t.save();
  const QString exe = emulator.section(' ', 0, 0);
  if (t.emulatorProgram(exe).isEmpty()) QSKIP(qPrintable(exe + " is not next to x64sc"));
  m_w->resize(1300, 900);
  m_w->show();
  const QString name = QString(QTest::currentDataTag()).remove(' ').remove('/');
  QVERIFY(!m_w->createProject(name, m_tmp->path(), static_cast<c64::MachineType>(machine), model).isEmpty());
  CodeEditor* ed = nullptr;
  for (auto* e : m_w->findChildren<CodeEditor*>())
    if (QFileInfo(e->filePath()).absoluteFilePath() == QFileInfo(m_tmp->filePath(name + "/main.asm")).absoluteFilePath()) ed = e;
  QVERIFY(ed);
  const bool cbm = static_cast<c64::MachineType>(machine) == c64::MachineType::CBM;
  if (cbm) {
    // a CBM-II program runs in bank 1, so it can be larger than bank 15's free 1K: pad it to
    // over 6K, with the loop at the end
    QString text = ed->toPlainText();
    QVERIFY(text.contains("\nmain:\n"));
    text.replace("\nmain:\n", "\n        .fill 6000, $ea        // padding\nmain:\n");
    ed->setPlainText(text);
    QVERIFY(ed->saveFile());
  }
  const QStringList lines = ed->toPlainText().split('\n');
  const int loopLine = static_cast<int>(lines.indexOf("loop:")) + 2;   // the loop's first instruction (1-based)
  QVERIFY(loopLine > 2);
  QVERIFY(ed->toggleBreakpoint(loopLine));
  DebugSession* s = m_w->debugSession();
  m_w->findChild<QAction*>("actionStartDebugging")->trigger();
  QTRY_VERIFY2_WITH_TIMEOUT(ed->executionLine() == loopLine, qPrintable(outputText(*m_w)), 120000);
  for (const QString& word : emulator.split(' '))   // the emulator and the model's options
    QVERIFY2(outputText(*m_w).contains(word), qPrintable(outputText(*m_w)));
  int got = -1;
  // the CBM-II's screen is in bank 15's I/O area; the program, stopped in bank 1, sees RAM there
  s->readMemory(
      static_cast<quint16>(address), static_cast<quint16>(address),
      [&](const QByteArray& b) { got = b.isEmpty() ? -2 : static_cast<quint8>(b[0]); }, cbm ? "io" : QString());
  QTRY_VERIFY_WITH_TIMEOUT(got != -1, 5000);
  QCOMPARE(got, value);
  if (cbm) {
    QVERIFY(s->pc() > 0x1700);   // the loop, past the padding
    QVERIFY2(outputText(*m_w).contains("$0400-$1"), qPrintable(outputText(*m_w)));
  }
  // it goes on and stops there again
  m_w->findChild<QAction*>("actionStartDebugging")->trigger();   // Continue
  QTRY_VERIFY_WITH_TIMEOUT(ed->executionLine() == 0, 10000);
  QTRY_VERIFY2_WITH_TIMEOUT(ed->executionLine() == loopLine, qPrintable(outputText(*m_w)), 30000);
  s->stop();
  QTRY_VERIFY_WITH_TIMEOUT(!s->isActive(), 10000);
}

void MachinesGuiTests::basicLinesDebugInTheirVice_data() {
  QTest::addColumn<int>("machine");
  QTest::addColumn<QString>("model");
  using M = c64::MachineType;
  QTest::newRow("C64") << int(M::C64) << "";
  QTest::newRow("VIC-20") << int(M::VIC20) << "";
  QTest::newRow("C128") << int(M::C128) << "";
  QTest::newRow("Plus/4") << int(M::Plus4) << "";
  QTest::newRow("PET 4032") << int(M::PET) << "";
  QTest::newRow("PET 3032") << int(M::PET) << "3032";
  QTest::newRow("PET 2001") << int(M::PET) << "2001";
}

// A BASIC program: a breakpoint on a BASIC line stops there (and shows the line), F10 steps
// to the next BASIC line, a loop's line stops again, and the end of the program runs on.
void MachinesGuiTests::basicLinesDebugInTheirVice() {
  if (qEnvironmentVariable("C64W_VICE_TESTS") != "1") QSKIP("set C64W_VICE_TESTS=1 to debug in the real VICE emulators");
  QFETCH(int, machine);
  QFETCH(QString, model);
  const QString vice = realVice();
  if (vice.isEmpty()) QSKIP("VICE is not installed");
  ToolPaths t = ToolPaths::load();
  t.vice = vice;
  t.save();
  m_w->resize(1300, 900);
  m_w->show();
  const QString name = "Bas" + QString(QTest::currentDataTag()).remove(' ').remove('/').remove('-');
  QVERIFY(!m_w->createProject(name, m_tmp->path(), static_cast<c64::MachineType>(machine), model).isEmpty());
  const QString bas = m_tmp->filePath(name + "/main.bas");
  {
    QFile f(bas);
    QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
    f.write(
        "10 a=0\n"
        "20 a=a+1\n"
        "30 if a<3 then 20\n"
        "\n"
        "40 b=7\n"
        "50 goto 50\n");
  }
  CodeEditor* ed = m_w->openFile(bas);
  QVERIFY(ed);
  QVERIFY(ed->toggleBreakpoint(2));   // 20 a=a+1
  QVERIFY(ed->toggleBreakpoint(4));   // the empty line binds to 40
  DebugSession* s = m_w->debugSession();
  m_w->findChild<QAction*>("actionStartDebugging")->trigger();
  QTRY_VERIFY2_WITH_TIMEOUT(ed->executionLine() == 2, qPrintable(outputText(*m_w)), 120000);
  QVERIFY(s->isBasic());
  QCOMPARE(s->basicLine(), 20);
  QVERIFY(m_w->findChild<QAction*>("actionStepBasicLine")->isEnabled());
  QVERIFY(outputText(*m_w).contains("Breakpoint hit at BASIC line 20"));
  // the loop: line 20 again, twice
  for (int lap = 2; lap <= 3; ++lap) {
    m_w->findChild<QAction*>("actionStartDebugging")->trigger();
    QTRY_VERIFY_WITH_TIMEOUT(s->state() != DebugSession::State::Paused, 5000);
    QTRY_VERIFY2_WITH_TIMEOUT(s->state() == DebugSession::State::Paused && ed->executionLine() == 2, qPrintable(outputText(*m_w)),
                              20000);
    QCOMPARE(s->hitCount(bas + ":2"), lap);
  }
  // F10: line 30, then (a = 3) on to 40, where the other breakpoint is
  QTest::keyClick(ed, Qt::Key_F10);
  QTRY_VERIFY2_WITH_TIMEOUT(s->state() == DebugSession::State::Paused && s->basicLine() == 30, qPrintable(outputText(*m_w)),
                            20000);
  QTRY_COMPARE_WITH_TIMEOUT(ed->executionLine(), 3, 5000);
  m_w->findChild<QAction*>("actionStepBasicLine")->trigger();
  QTRY_VERIFY2_WITH_TIMEOUT(s->state() == DebugSession::State::Paused && s->basicLine() == 40, qPrintable(outputText(*m_w)),
                            20000);
  QTRY_COMPARE_WITH_TIMEOUT(ed->executionLine(), 5, 5000);
  QTest::keyClick(ed, Qt::Key_F11);
  QTRY_VERIFY_WITH_TIMEOUT(s->state() == DebugSession::State::Paused && s->basicLine() == 50, 20000);
  QTRY_COMPARE_WITH_TIMEOUT(ed->executionLine(), 6, 5000);
  QTest::keyClick(ed, Qt::Key_F10);   // GOTO 50: the same line again
  QTRY_VERIFY_WITH_TIMEOUT(s->state() != DebugSession::State::Paused, 5000);
  QTRY_VERIFY_WITH_TIMEOUT(s->state() == DebugSession::State::Paused && s->basicLine() == 50, 20000);
  QTRY_COMPARE_WITH_TIMEOUT(ed->executionLine(), 6, 5000);
  s->stop();
  QTRY_VERIFY_WITH_TIMEOUT(!s->isActive(), 10000);
}

// The C128's VDC has its own 16K (or 64K) of RAM, outside the CPU's map: VICE's "vdc" bank.
// The Memory dock offers it, and reading it shows the 80-column screen (spaces after a reset).
void MachinesGuiTests::c128VdcMemoryInTheMemoryDock() {
  if (qEnvironmentVariable("C64W_VICE_TESTS") != "1") QSKIP("set C64W_VICE_TESTS=1 to debug in the real VICE emulators");
  const QString vice = realVice();
  if (vice.isEmpty()) QSKIP("VICE is not installed");
  ToolPaths t = ToolPaths::load();
  t.vice = vice;
  t.save();
  m_w->resize(1300, 900);
  m_w->show();
  QVERIFY(!m_w->createProject("Vdc", m_tmp->path(), c64::MachineType::C128, "").isEmpty());
  const QString bas = m_tmp->filePath("Vdc/main.bas");
  {
    QFile f(bas);
    QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
    f.write("10 a=0\n20 goto 20\n");
  }
  CodeEditor* ed = m_w->openFile(bas);
  QVERIFY(ed);
  QVERIFY(ed->toggleBreakpoint(2));
  DebugSession* s = m_w->debugSession();
  m_w->findChild<QAction*>("actionStartDebugging")->trigger();
  QTRY_VERIFY2_WITH_TIMEOUT(s->state() == DebugSession::State::Paused && ed->executionLine() == 2, qPrintable(outputText(*m_w)),
                            120000);
  // the bank list comes from VICE
  auto* banks = m_w->findChild<QComboBox*>("comboMemoryBank");
  QVERIFY(banks);
  QTRY_VERIFY_WITH_TIMEOUT(banks->findData("vdc") >= 0, 10000);
  QCOMPARE(banks->itemText(banks->findData("vdc")), QString("VDC (C128 80 columns)"));
  QVERIFY(s->banks().contains("vdc"));
  // the 80-column screen: spaces; the CPU's $0000 is the zero page, not spaces
  QByteArray vdc, cpu;
  s->readMemory(0x0000, 0x004f, [&](const QByteArray& m) { vdc = m; }, "vdc");
  QTRY_VERIFY_WITH_TIMEOUT(!vdc.isEmpty(), 10000);
  QCOMPARE(vdc, QByteArray(80, ' '));
  s->readMemory(0x0000, 0x004f, [&](const QByteArray& m) { cpu = m; }, "cpu");
  QTRY_VERIFY_WITH_TIMEOUT(!cpu.isEmpty(), 10000);
  QVERIFY(cpu != vdc);
  // choosing it in the dock shows it
  banks->setCurrentIndex(banks->findData("vdc"));
  auto* hex = m_w->findChild<HexView*>("memoryHex");
  QVERIFY(hex);
  QTRY_VERIFY_WITH_TIMEOUT(hex->data().left(16) == QByteArray(16, ' '), 10000);
  s->stop();
  QTRY_VERIFY_WITH_TIMEOUT(!s->isActive(), 10000);
}

void MachinesGuiTests::newGraphicsFollowTheMachine() {
  m_w->resize(1400, 900);
  QVERIFY(!m_w->createProject("Vic", m_tmp->path(), c64::MachineType::VIC20).isEmpty());
  const QString scr = m_tmp->filePath("Vic/screen.charscreen");
  QVERIFY(!m_w->createNewFile(scr).isEmpty());
  auto* screen = qobject_cast<CharScreenEditor*>(m_w->openGraphics(scr));
  QVERIFY(screen);
  QCOMPARE(screen->gridWidth(), 22);
  QCOMPARE(screen->gridHeight(), 23);
  QVERIFY(screen->textMode() == c64::TextMode::VIC20_8x8);
  QCOMPARE(screen->modeCombo()->currentText(), QString("VIC-20 8x8"));
  QCOMPARE(screen->paletteBar()->colors().size(), 16);
  QCOMPARE(screen->paletteBar()->colors()[2], QColor(0x9E, 0x31, 0x35));   // the VIC-20's red
  QCOMPARE(screen->colorSlots()->button(1)->text(), QString("Border"));
  const QString cs = m_tmp->filePath("Vic/chars.charsetproject");
  QVERIFY(!m_w->createNewFile(cs).isEmpty());
  auto* chars = qobject_cast<CharsetEditor*>(m_w->openGraphics(cs));
  QVERIFY(chars && chars->project().mode == c64::TextCharMode::VIC20);
  shot(m_w.get(), "vic20-screen-and-charset");
}

void MachinesGuiTests::vic20Charset() {
  m_w->resize(1400, 900);
  const QString path = m_tmp->filePath("vic.charsetproject");
  QVERIFY(!m_w->createNewFile(path).isEmpty());
  auto* ed = qobject_cast<CharsetEditor*>(m_w->openGraphics(path));
  QVERIFY(ed);
  ed->modeCombo()->setCurrentIndex(ed->modeCombo()->findData(int(c64::TextCharMode::VIC20)));
  QVERIFY(ed->project().mode == c64::TextCharMode::VIC20);
  QCOMPARE(ed->paletteBar()->colors()[3], QColor(0x67, 0xE7, 0xE1));   // VIC-20 cyan
  // color 8-15: multicolor with background, border, char color and auxiliary
  ed->setCurrentItem(1);
  ed->charMulticolorCheck()->setChecked(true);
  QVERIFY(ed->isMulticolorChar(1));
  QCOMPARE(ed->colorSlots()->button(1)->text(), QString("Border"));
  QCOMPARE(ed->colorSlots()->button(2)->text(), QString("Char color"));
  QCOMPARE(ed->colorSlots()->button(3)->text(), QString("Auxiliary"));
  // the char color slot can only take 0-7
  ed->colorSlots()->setPen(2);
  QTest::mouseClick(ed->paletteBar(), Qt::LeftButton, {}, ed->paletteBar()->swatchRect(12).center());
  QCOMPARE(ed->project().chars[1].color, 8 | (1 & 7));   // unchanged: 12 is out of range
  QTest::mouseClick(ed->paletteBar(), Qt::LeftButton, {}, ed->paletteBar()->swatchRect(5).center());
  QCOMPARE(ed->project().chars[1].color, 8 | 5);
  // painting value 2 (bits 10) uses the char color
  QTest::mouseClick(ed->canvas(), Qt::LeftButton, {}, ed->canvas()->pixelCenter(0, 0));
  QCOMPARE(ed->project().chars[1].data[0] & 0xc0, 0x80);
  // 8x16 doubles the char height
  ed->modeCombo()->setCurrentIndex(ed->modeCombo()->findData(int(c64::TextCharMode::VIC20_8x16)));
  QCOMPARE(ed->itemLayout(1).height, 16);
  QCOMPARE(ed->project().chars[1].data.size(), std::size_t(16));
  QCOMPARE(c64::charsetKickAsm(ed->project(), 0, 1, "c").find("16 bytes each") != std::string::npos, true);
  shot(m_w.get(), "vic20-charset-8x16");
}

// MEGA65 / X16 graphics: not offered anywhere, and files in those modes open read-only with a
// notice; nothing changes and saving keeps every byte.
// Each machine's sample, debugged in its real VICE emulator: the project's breakpoint
// (counter == 3) stops it, and the monitor reads counter there.
void MachinesGuiTests::samplesDebugInTheirVice_data() {
  QTest::addColumn<QString>("sample");
  QTest::addColumn<QString>("emulator");
  for (const auto& [name, emu] : std::vector<std::pair<const char*, const char*>>{{"C128Demo", "x128 -80col"},
                                                                                  {"Plus4Demo", "xplus4 -model plus4"},
                                                                                  {"PetDemo", "xpet -model 4032"},
                                                                                  {"CbmDemo", "xcbm2 -model 610"},
                                                                                  {"DtvDemo", "x64dtv"},
                                                                                  {"ScpuDemo", "xscpu64"}})
    QTest::newRow(name) << QString(name) << QString(emu);
}

void MachinesGuiTests::samplesDebugInTheirVice() {
  if (qEnvironmentVariable("C64W_VICE_TESTS") != "1") QSKIP("set C64W_VICE_TESTS=1 to debug in the real VICE emulators");
  QFETCH(QString, sample);
  QFETCH(QString, emulator);
  const QString vice = realVice();
  const QString jar = kickJar();
  if (vice.isEmpty() || jar.isEmpty()) QSKIP("VICE or Kick Assembler is not installed");
  ToolPaths t = ToolPaths::load();
  t.vice = vice;
  t.kickAssJar = jar;
  t.save();
  if (t.emulatorProgram(emulator.section(' ', 0, 0)).isEmpty()) QSKIP("the emulator is not next to x64sc");
  m_w->resize(1300, 900);
  m_w->show();
  const QString proj = m_w->openSampleProject(sample);
  QVERIFY(!proj.isEmpty());
  CodeEditor* ed = nullptr;
  for (auto* e : m_w->findChildren<CodeEditor*>())
    if (QFileInfo(e->filePath()).fileName() == "main.asm") ed = e;
  QVERIFY(ed);
  const int line = static_cast<int>(ed->toPlainText().split('\n').indexOf(QRegularExpression(".*inc counter.*breakpoint.*"))) + 1;
  QVERIFY(line > 1);
  DebugSession* s = m_w->debugSession();
  m_w->findChild<QAction*>("actionStartDebugging")->trigger();
  QTRY_VERIFY2_WITH_TIMEOUT(ed->executionLine() == line, qPrintable(outputText(*m_w)), 120000);
  for (const QString& word : emulator.split(' ')) QVERIFY2(outputText(*m_w).contains(word), qPrintable(outputText(*m_w)));
  // counter's address from the VICE labels Kick wrote
  int address = -1;
  {
    QFile vs(QFileInfo(proj).dir().filePath("build/main.vs"));
    QVERIFY(vs.open(QIODevice::ReadOnly));
    for (const QString& l : QString::fromUtf8(vs.readAll()).split('\n'))
      if (l.trimmed().endsWith(" .counter")) address = l.section(' ', 1, 1).mid(2).toInt(nullptr, 16);
  }
  QVERIFY(address >= 0);
  int got = -1;
  s->readMemory(static_cast<quint16>(address), static_cast<quint16>(address),
                [&](const QByteArray& b) { got = b.isEmpty() ? -2 : static_cast<quint8>(b[0]); });
  QTRY_VERIFY_WITH_TIMEOUT(got != -1, 5000);
  QCOMPARE(got, 3);
  shot(m_w.get(), "sample-" + sample);
  s->stop();
  QTRY_VERIFY_WITH_TIMEOUT(!s->isActive(), 10000);
}

// New graphics in a Plus/4, C128 80-column, PET or CBM-II project: the machine's mode, palette,
// screen size and its characters from VICE's ROMs (a fake VICE folder here).
void MachinesGuiTests::machineGraphics() {
  m_w->resize(1400, 900);
  const QString root = m_tmp->filePath("fakevice");
  ToolPaths t;
  t.vice = makeExe(root + "/bin/x64sc");
  t.save();
  QVERIFY(t.viceDataDir().isEmpty());   // no ROMs yet
  auto rom = [&](const QString& rel, int size) {
    QDir().mkpath(QFileInfo(root + "/share/vice/" + rel).path());
    QByteArray b(size, 0);
    for (int i = 0; i < size; ++i) b[i] = static_cast<char>((i * 7 + i / 256) & 0xff);
    QFile f(root + "/share/vice/" + rel);
    if (f.open(QIODevice::WriteOnly)) f.write(b);
    return b;
  };
  const QByteArray plus4 = rom("PLUS4/kernal-318004-05.bin", 16384);
  const QByteArray pet = rom("PET/characters-2.901447-10.bin", 2048);
  const QByteArray cbm = rom("CBM-II/chargen-901237-01.bin", 4096);
  rom("C128/chargen-390059-01.bin", 8192);
  QCOMPARE(ToolPaths::load().viceDataDir(), QDir(root + "/share/vice").canonicalPath());

  struct Case {
    c64::MachineType machine;
    QString model;
    c64::TextMode screenMode;
    int cols, rows, paletteSize;
    QByteArray rom;
    int romOffset, stride;   // where char 1 is in the ROM
  } cases[] = {
      {c64::MachineType::Plus4, "", c64::TextMode::TEDHires, 40, 25, 128, plus4, 0x1000, 8},
      {c64::MachineType::Plus4, "c16", c64::TextMode::TEDHires, 40, 25, 128, plus4, 0x1000, 8},
      {c64::MachineType::C128, "80", c64::TextMode::C128VDC_80x25, 80, 25, 16, {}, 0, 8},
      {c64::MachineType::C128, "", c64::TextMode::C64Hires, 40, 25, 16, {}, 0, 8},
      {c64::MachineType::PET, "8032", c64::TextMode::C64Hires, 80, 25, 16, pet, 0, 8},
      {c64::MachineType::PET, "", c64::TextMode::C64Hires, 40, 25, 16, pet, 0, 8},
      {c64::MachineType::CBM, "", c64::TextMode::C64Hires, 80, 25, 16, cbm, 2048, 16},
  };
  int n = 0;
  for (const auto& c : cases) {
    const QString name = QString("G%1").arg(n++);
    QVERIFY(!m_w->createProject(name, m_tmp->path(), c.machine, c.model).isEmpty());
    const QString scr = m_tmp->filePath(name + "/screen.charscreen");
    QVERIFY(!m_w->createNewFile(scr).isEmpty());
    auto* screen = qobject_cast<CharScreenEditor*>(m_w->openGraphics(scr));
    QVERIFY(screen);
    QVERIFY2(screen->textMode() == c.screenMode, qPrintable(name));
    QVERIFY(!screen->readOnly());
    QCOMPARE(screen->gridWidth(), c.cols);
    QCOMPARE(screen->gridHeight(), c.rows);
    QCOMPARE(screen->paletteBar()->colors().size(), c.paletteSize);
    if (!c.rom.isEmpty()) {
      // char 1 ("A" or "a") as the ROM has it, and char 129 reversed (the ROMs hold 128 per set)
      const auto& chars = screen->project().charset.chars;
      for (int row = 0; row < 8; ++row) {
        const quint8 want = static_cast<quint8>(c.rom[c.romOffset + c.stride + row]);
        QCOMPARE(chars[1].data[static_cast<std::size_t>(row)], want);
        QCOMPARE(chars[129].data[static_cast<std::size_t>(row)], static_cast<quint8>(~want));
      }
    }
    // the machine's modes are offered and editable
    QStringList modes;
    for (int i = 0; i < screen->modeCombo()->count(); ++i) modes << screen->modeCombo()->itemText(i);
    QVERIFY(modes.contains("TED multicolor") && modes.contains("C128 VDC 80x25"));
  }
  // the TED's palette and multicolor chars: bit 3 of the color makes one, the luminance stays
  const QVector<QColor> ted = gfx::charPalette(c64::CharsetProject::createDefault(), c64::TextCharMode::TEDMulticolor);
  QCOMPARE(ted.size(), 128);
  QCOMPARE(ted[0x32].rgb(), QColor(0x84, 0x3B, 0x31).rgb());   // luminance 3, red
  const QVector<QColor> mc = gfx::charColors(c64::TextCharMode::TEDMulticolor, 0x3B, ted, 0x71, 0x32, 0x55);
  QCOMPARE(mc.size(), 4);
  QCOMPARE(mc[3], ted[0x33]);
  const QVector<QColor> hi = gfx::charColors(c64::TextCharMode::TEDMulticolor, 0x35, ted, 0x71, 0x32, 0x55);
  QCOMPARE(hi.size(), 2);
  QCOMPARE(hi[1], ted[0x35]);
  QCOMPARE(gfx::charColors(c64::TextCharMode::TEDHires, 0x7B, ted, 0, 0, 0)[1], ted[0x7B]);
  // the VDC's RGBI colors: 7 is light cyan
  const QVector<QColor> vdc = gfx::charPalette(c64::CharsetProject::createDefault(), c64::TextCharMode::C128VDCHires);
  QCOMPARE(vdc[7].rgb(), QColor(0x55, 0xFF, 0xFF).rgb());

  // a Plus/4 charset: TED hires; ticking multicolor switches to TED multicolor and keeps the luminance
  QVERIFY(!m_w->createProject("TedChars", m_tmp->path(), c64::MachineType::Plus4).isEmpty());
  const QString cs = m_tmp->filePath("TedChars/chars.charsetproject");
  QVERIFY(!m_w->createNewFile(cs).isEmpty());
  auto* chars = qobject_cast<CharsetEditor*>(m_w->openGraphics(cs));
  QVERIFY(chars && !chars->readOnly());
  QVERIFY(chars->project().mode == c64::TextCharMode::TEDHires);
  QCOMPARE(chars->paletteBar()->colors().size(), 128);
  QCOMPARE(chars->project().colors.background, 0x71);
  chars->setCurrentItem(1);
  chars->colorSlots()->setPen(1);
  chars->paletteBar()->colorClicked(0x46);
  QCOMPARE(chars->project().chars[1].color, 0x46);
  chars->charMulticolorCheck()->setChecked(true);
  QVERIFY(chars->project().mode == c64::TextCharMode::TEDMulticolor);
  QVERIFY(chars->isMulticolorChar(1));
  QCOMPARE(chars->project().chars[1].color, 0x4E);
  QCOMPARE(chars->colorSlots()->button(3)->text(), QString("Char color"));
  shot(m_w.get(), "plus4-ted-charset");
  // TED ECM is edited too (hires characters; the screen picks their backgrounds)
  c64::CharsetProject ecm = c64::CharsetProject::createDefault();
  ecm.mode = c64::TextCharMode::TEDECM;
  const QString ecmPath = m_tmp->filePath("ecm.charsetproject");
  {
    QFile f(ecmPath);
    QVERIFY(f.open(QIODevice::WriteOnly));
    const c64::Bytes b = ecm.serialize();
    f.write(reinterpret_cast<const char*>(b.data()), static_cast<qint64>(b.size()));
  }
  auto* ecmEditor = qobject_cast<CharsetEditor*>(m_w->openGraphics(ecmPath));
  QVERIFY(ecmEditor && !ecmEditor->readOnly());
  QCOMPARE(ecmEditor->modeCombo()->currentText(), QString(c64::textCharModeName(c64::TextCharMode::TEDECM)));
}

// Load ROM Charset uses the project machine's ROM from VICE, and the C64's when that machine's is missing.
void MachinesGuiTests::loadRomCharsetPerMachine() {
  m_w->resize(1400, 900);
  const QString root = m_tmp->filePath("fakevice");
  ToolPaths t;
  t.vice = makeExe(root + "/bin/x64sc");
  t.save();
  auto rom = [&](const QString& rel, int size, int salt) {
    QDir().mkpath(QFileInfo(root + "/share/vice/" + rel).path());
    QByteArray b(size, 0);
    for (int i = 0; i < size; ++i) b[i] = static_cast<char>((i * 5 + salt) & 0xff);
    QFile f(root + "/share/vice/" + rel);
    if (f.open(QIODevice::WriteOnly)) f.write(b);
    return b;
  };
  const QByteArray vic = rom("VIC20/chargen-901460-03.bin", 4096, 3);
  const QByteArray pet = rom("PET/characters-2.901447-10.bin", 2048, 9);
  rom("C64/chargen-901225-01.bin", 4096, 1);   // no ROM ships with the app: the C64's comes from VICE too
  const c64::Bytes c64rom = CharsetEditor::characterRom();
  QCOMPARE(c64rom.size(), std::size_t(4096));

  struct Case {
    c64::MachineType machine;
    QString model;
    QByteArray rom;
    int lowerOffset, charsPerSet;
  } cases[] = {{c64::MachineType::VIC20, "", vic, 2048, 256},
               {c64::MachineType::PET, "8032", pet, 1024, 128},
               {c64::MachineType::C64, "", {}, 2048, 256}};
  int n = 0;
  for (const auto& c : cases) {
    const QString name = QString("R%1").arg(n++);
    QVERIFY(!m_w->createProject(name, m_tmp->path(), c.machine, c.model).isEmpty());
    const QString cs = m_tmp->filePath(name + "/chars.charsetproject");
    QVERIFY(!m_w->createNewFile(cs, nullptr, MainWindow::CharsetStart::Empty).isEmpty());
    auto* chars = qobject_cast<CharsetEditor*>(m_w->openGraphics(cs));
    QVERIFY(chars);
    QCOMPARE(chars->findChild<QToolButton*>("buttonLoadRom")->text(), QString("Load ROM Charset…"));
    QVERIFY(chars->loadRomCharset(true));
    const auto& ch = chars->project().chars;
    for (int row = 0; row < 8; ++row) {
      const quint8 want = c.rom.isEmpty() ? c64rom[static_cast<std::size_t>(2048 + 8 + row)]
                                          : static_cast<quint8>(c.rom[c.lowerOffset + 8 + row]);
      QCOMPARE(ch[1].data[static_cast<std::size_t>(row)], want);
    }
    QVERIFY(outputText(*m_w).contains("share/vice"));
    // the screen editor's button too
    const QString scr = m_tmp->filePath(name + "/s.charscreen");
    QVERIFY(!m_w->createNewFile(scr).isEmpty());
    auto* screen = qobject_cast<CharScreenEditor*>(m_w->openGraphics(scr));
    QVERIFY(screen && screen->loadRomCharset(false));
    const quint8 want = c.rom.isEmpty() ? c64rom[8] : static_cast<quint8>(c.rom[8]);
    QCOMPARE(screen->project().charset.chars[1].data[0], want);
    QVERIFY(chars->save() && screen->save());   // no "save changes?" when the next project opens
  }
  // without VICE's ROM: the C64's, and the message says so
  QFile::remove(root + "/share/vice/PET/characters-2.901447-10.bin");
  QVERIFY(!m_w->createProject("NoRom", m_tmp->path(), c64::MachineType::PET).isEmpty());
  const QString cs = m_tmp->filePath("NoRom/chars.charsetproject");
  QVERIFY(!m_w->createNewFile(cs, nullptr, MainWindow::CharsetStart::Empty).isEmpty());
  auto* chars = qobject_cast<CharsetEditor*>(m_w->openGraphics(cs));
  QVERIFY(chars && chars->loadRomCharset(false));
  QCOMPARE(chars->project().chars[1].data[0], c64rom[8]);
  QVERIFY(outputText(*m_w).contains("wasn't found"));
  QVERIFY(chars->save());
}

// The CBM-II 710/720: 8x14 characters (16-byte cells) from VICE's ROM in the charset, screen
// and map editors, in C64Wizard's own CBM-II 7x0 modes.
void MachinesGuiTests::cbm7x0TallCharacters() {
  m_w->resize(1400, 900);
  const QString root = m_tmp->filePath("fakevice7x0");
  ToolPaths t;
  t.vice = makeExe(root + "/bin/x64sc");
  t.save();
  QDir().mkpath(root + "/share/vice/CBM-II");
  QDir().mkpath(root + "/share/vice/C64");   // how VICE's data folder is recognized
  QByteArray rom(4096, 0);
  for (int i = 0; i < rom.size(); ++i) rom[i] = static_cast<char>((i * 7 + 1) & 0xff);
  {
    QFile f(root + "/share/vice/CBM-II/chargen-901232-01.bin");
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(rom);
  }
  QVERIFY(c64::machines::hasTallCharacters(c64::MachineType::CBM, "720"));
  QVERIFY(c64::machines::hasTallCharacters(c64::MachineType::CBM, "710"));
  QVERIFY(!c64::machines::hasTallCharacters(c64::MachineType::CBM, "610"));
  QCOMPARE(gfx::charPixels(c64::TextCharMode::CBM7x0), QSize(8, 14));

  QVERIFY(!m_w->createProject("Tall", m_tmp->path(), c64::MachineType::CBM, "720").isEmpty());
  // a new charset: the 7x0 mode, VICE's characters, 16 bytes each (uppercase set at 2048)
  const QString cs = m_tmp->filePath("Tall/chars.charsetproject");
  QVERIFY(!m_w->createNewFile(cs).isEmpty());
  auto* chars = qobject_cast<CharsetEditor*>(m_w->openGraphics(cs));
  QVERIFY(chars);
  QVERIFY(!chars->readOnly());
  QCOMPARE(chars->project().mode, c64::TextCharMode::CBM7x0);
  QCOMPARE(chars->modeCombo()->currentText(), QString("CBM-II 7x0 8x14"));
  QCOMPARE(chars->project().chars[1].data.size(), std::size_t(16));
  for (int row = 0; row < 16; ++row) {
    QCOMPARE(chars->project().chars[1].data[static_cast<std::size_t>(row)], static_cast<quint8>(rom[2048 + 16 + row]));
    QCOMPARE(chars->project().chars[129].data[static_cast<std::size_t>(row)], static_cast<quint8>(~rom[2048 + 16 + row]));
  }
  // Load ROM Charset (lowercase, at 0) keeps the 16 bytes
  QVERIFY(chars->loadRomCharset(true));
  QCOMPARE(chars->project().chars[1].data[13], static_cast<quint8>(rom[16 + 13]));
  QVERIFY(chars->save());
  {   // saved and read back: the mode survives
    const QByteArray b = readAll(cs);
    const auto back = c64::CharsetProject::parse(c64::Bytes(b.begin(), b.end()));
    QVERIFY(back);
    QCOMPARE(back->mode, c64::TextCharMode::CBM7x0);
    QCOMPARE(back->chars[1].data.size(), std::size_t(16));
  }
  // a new screen: 80 x 25 in the 7x0 mode, editable, 8 x 14 cells
  const QString scr = m_tmp->filePath("Tall/s.charscreen");
  QVERIFY(!m_w->createNewFile(scr).isEmpty());
  auto* screen = qobject_cast<CharScreenEditor*>(m_w->openGraphics(scr));
  QVERIFY(screen);
  QCOMPARE(screen->project().mode, c64::TextMode::CBM7x0_80x25);
  QVERIFY(!screen->readOnly());
  QCOMPARE(screen->cellPixels(), QSize(8, 14));
  QCOMPARE(screen->canvas()->image().size(), QSize(80 * 8, 25 * 14));   // drawn 14 rows high
  QCOMPARE(screen->project().screens[0].width, 80);
  QCOMPARE(screen->project().screens[0].height, 25);
  QCOMPARE(screen->project().charset.chars[1].data[0], static_cast<quint8>(rom[2048 + 16]));
  QVERIFY(screen->save());
  {
    const QByteArray b = readAll(scr);
    const auto back = c64::CharScreenProject::parse(c64::Bytes(b.begin(), b.end()));
    QVERIFY(back);
    QCOMPARE(back->mode, c64::TextMode::CBM7x0_80x25);
    QCOMPARE(back->charset.mode, c64::TextCharMode::CBM7x0);
  }
  // the core reads the whole 16-byte cells
  QVERIFY(c64::machines::characterRom(c64::MachineType::CBM, "720", (root + "/share/vice").toStdString()).size() == 4096);
}

void MachinesGuiTests::otherMachineGraphicsReadOnly() {
  m_w->resize(1400, 900);
  // a full-color charset
  c64::CharsetProject cs = c64::CharsetProject::createDefault();
  cs.mode = c64::TextCharMode::Mega65FCM;
  for (auto& ch : cs.chars) ch.data.assign(64, 7);
  const QString csPath = m_tmp->filePath("fcm.charsetproject");
  {
    QFile f(csPath);
    QVERIFY(f.open(QIODevice::WriteOnly));
    const c64::Bytes b = cs.serialize();
    f.write(reinterpret_cast<const char*>(b.data()), static_cast<qint64>(b.size()));
  }
  const QByteArray csBytes = readAll(csPath);
  auto* chars = qobject_cast<CharsetEditor*>(m_w->openGraphics(csPath));
  QVERIFY(chars);
  QVERIFY(chars->readOnly());
  QVERIFY(!chars->modeCombo()->isEnabled());
  QCOMPARE(chars->modeCombo()->currentText(), QString(c64::textCharModeName(c64::TextCharMode::Mega65FCM)));
  QVERIFY(!chars->canvas()->isEnabled());
  QVERIFY2(outputText(*m_w).contains("fcm.charsetproject is in") && outputText(*m_w).contains("opens read-only"),
           qPrintable(outputText(*m_w)));
  QTest::mouseClick(chars->canvas(), Qt::LeftButton, {}, chars->canvas()->pixelCenter(0, 0));
  chars->setCurrentItem(1);
  QVERIFY(!chars->isDirty());
  chars->save();
  QCOMPARE(readAll(csPath), csBytes);
  // ...and the charset modes offered are those of the machines VICE emulates
  const QString c64cs = m_tmp->filePath("c64.charsetproject");
  QVERIFY(!m_w->createNewFile(c64cs).isEmpty());
  auto* plain = qobject_cast<CharsetEditor*>(m_w->openGraphics(c64cs));
  QVERIFY(plain && !plain->readOnly());
  QStringList modes;
  for (int i = 0; i < plain->modeCombo()->count(); ++i) modes << plain->modeCombo()->itemText(i);
  QCOMPARE(modes.size(), 10);   // C64 x3 (with ECM), VIC-20 x2, TED x3 (with ECM), C128 VDC, CBM-II 7x0
  QVERIFY2(!modes.join(' ').contains("MEGA65") && !modes.join(' ').contains("X16"), qPrintable(modes.join(", ")));
  shot(m_w.get(), "readonly-mega65-charset");

  // a VERA sprite set
  c64::SpriteProject sp = c64::SpriteProject::createDefault();
  sp.sprites.resize(2);
  sp.totalSprites = 2;
  c64::sprites::setProjectMode(sp, 8);
  const QString spPath = m_tmp->filePath("x16.spriteproject");
  {
    QFile f(spPath);
    QVERIFY(f.open(QIODevice::WriteOnly));
    const c64::Bytes b = sp.serialize();
    f.write(reinterpret_cast<const char*>(b.data()), static_cast<qint64>(b.size()));
  }
  const QByteArray spBytes = readAll(spPath);
  auto* sprites = qobject_cast<SpriteEditor*>(m_w->openGraphics(spPath));
  QVERIFY(sprites && sprites->readOnly());
  QVERIFY(!sprites->modeCombo()->isEnabled());
  QVERIFY(!sprites->canvas()->isEnabled());
  QCOMPARE(sprites->project().projectMode, 8);
  sprites->save();
  QCOMPARE(readAll(spPath), spBytes);
  // a C64 set offers no other machine's modes
  const QString c64sp = m_tmp->filePath("c64.spriteproject");
  QVERIFY(!m_w->createNewFile(c64sp).isEmpty());
  auto* c64sprites = qobject_cast<SpriteEditor*>(m_w->openGraphics(c64sp));
  QVERIFY(c64sprites && !c64sprites->readOnly());
  QCOMPARE(c64sprites->modeCombo()->count(), 1);

  // a screen editor offers only C64 and VIC-20 modes
  const QString scr = m_tmp->filePath("c64.charscreen");
  QVERIFY(!m_w->createNewFile(scr).isEmpty());
  auto* screen = qobject_cast<CharScreenEditor*>(m_w->openGraphics(scr));
  QVERIFY(screen);
  for (int i = 0; i < screen->modeCombo()->count(); ++i)
    QVERIFY2(!screen->modeCombo()->itemText(i).contains("MEGA65") && !screen->modeCombo()->itemText(i).contains("X16"),
             qPrintable(screen->modeCombo()->itemText(i)));
}

QTEST_MAIN(MachinesGuiTests)
#include "test_machines_gui.moc"
