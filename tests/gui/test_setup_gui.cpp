// The splash, the first-run setup wizard, Preferences' splash option and the Help links.
#include "Branding.hpp"
#include "MainWindow.hpp"
#include "Preferences.hpp"
#include "SetupWizard.hpp"
#include "ToolPaths.hpp"

#include <QAbstractButton>
#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QDir>
#include <QFileInfo>
#include <QComboBox>
#include <QFile>
#include <QLabel>
#include <QLineEdit>
#include <QPointer>
#include <QPushButton>
#include <QSettings>
#include <QTemporaryDir>
#include <QTest>

#include <memory>

class SetupGuiTests : public QObject {
  Q_OBJECT
private slots:
  void initTestCase();
  void init();
  void cleanup();
  void splashStaysUntilClicked();
  void splashClosesOnEscapeOrClickElsewhere();
  void preferencesSplashCheckbox();
  void javaVersions();
  void detectionInAnEmptyEnvironmentFindsNothing();
  void detectionFindsFakeTools();
  void validationFailureMessages();
  void realToolsPass();
  void wizardNeededOnlyWhenToolsAreMissing();
  void wizardPagesShowGuidanceAndOpenDownloadPages();
  void finishSavesSettingsAndSkipMarksDone();
  void helpLinks();
  void c64DebuggerDetectionAndCheck();
  void otherMachineEmulators();
  void c64DebuggerChoicesInPreferences();
  void c64DebuggerLaunch();
  void realC64DebuggerStarts();   // only with C64W_C64DEBUGGER_TESTS=1 and the app installed
  void pageScreenshots();   // only with C64W_SCREENSHOT_DIR (run with the cocoa platform for the macOS look)

private:
  std::unique_ptr<QTemporaryDir> m_tmp;
  QList<QUrl> m_opened;
  QString makeExe(const QString& path, const QByteArray& body);
  void clearTools();
};

void SetupGuiTests::initTestCase() {
  QCoreApplication::setOrganizationName("C64Wizard");
  QCoreApplication::setApplicationName("C64Wizard Setup Tests");
  branding::urlOpener() = [this](const QUrl& u) { m_opened << u; };
}

void SetupGuiTests::init() {
  m_tmp = std::make_unique<QTemporaryDir>();
  QVERIFY(m_tmp->isValid());
  QSettings().clear();
  m_opened.clear();
  qputenv("C64W_DETECT_ROOT", m_tmp->filePath("root").toLocal8Bit());
  QDir().mkpath(m_tmp->filePath("root"));
}

void SetupGuiTests::cleanup() {
  qunsetenv("C64W_DETECT_ROOT");
  QSettings().clear();
}

QString SetupGuiTests::makeExe(const QString& path, const QByteArray& body) {
  QDir().mkpath(QFileInfo(path).path());
  QFile f(path);
  if (!f.open(QIODevice::WriteOnly)) return {};
  f.write("#!/bin/sh\n" + body + "\n");
  f.close();
  f.setPermissions(f.permissions() | QFileDevice::ExeOwner | QFileDevice::ExeUser);
  return path;
}

void SetupGuiTests::clearTools() {
  QSettings s;
  s.remove("tools/java");
  s.remove("tools/kickass");
  s.remove("tools/vice");
}

void SetupGuiTests::splashStaysUntilClicked() {
  QPointer<branding::Splash> s = new branding::Splash;
  s->show();
  QVERIFY(QTest::qWaitForWindowExposed(s.data()));
  QTest::qWait(3500);   // longer than the old 2-3 s: no timeout any more
  QVERIFY(s && s->isVisible());
  QTest::mouseClick(s.data(), Qt::LeftButton, {}, QPoint(100, 100));
  QTRY_VERIFY(s.isNull());   // closed and deleted
}

void SetupGuiTests::splashClosesOnEscapeOrClickElsewhere() {
  QWidget main;
  main.resize(800, 600);
  main.show();
  QPointer<branding::Splash> s = new branding::Splash(&main);
  s->show();
  QVERIFY(QTest::qWaitForWindowExposed(s.data()));
  QTest::keyClick(s.data(), Qt::Key_A);   // other keys leave it
  QVERIFY(s && s->isVisible());
  QTest::keyClick(s.data(), Qt::Key_Escape);
  QTRY_VERIFY(s.isNull());
  // a click on the main window closes it too (it never stays stuck over the window)
  s = new branding::Splash(&main);
  s->show();
  QVERIFY(QTest::qWaitForWindowExposed(s.data()));
  QTest::mouseClick(&main, Qt::LeftButton, {}, QPoint(10, 10));
  QTRY_VERIFY(s.isNull());
  for (int key : {int(Qt::Key_Return), int(Qt::Key_Space)}) {
    s = new branding::Splash(&main);
    s->show();
    QTest::keyClick(s.data(), Qt::Key(key));
    QTRY_VERIFY(s.isNull());
  }
}

void SetupGuiTests::preferencesSplashCheckbox() {
  QVERIFY(QSettings().value("ui/showSplash", true).toBool());   // on by default
  {
    PreferencesDialog d;
    auto* box = d.findChild<QCheckBox*>("checkShowSplash");
    QVERIFY(box);
    QCOMPARE(box->text(), QString("Show splash screen at startup"));
    QVERIFY(box->isChecked());
    QVERIFY(d.findChild<QPushButton*>("buttonSetupWizard"));
    box->setChecked(false);
    d.accept();
  }
  QCOMPARE(QSettings().value("ui/showSplash").toBool(), false);
  PreferencesDialog d;
  QVERIFY(!d.findChild<QCheckBox*>("checkShowSplash")->isChecked());
}

void SetupGuiTests::javaVersions() {
  QCOMPARE(setup::javaMajorVersion("java version \"1.8.0_511\"\nJava(TM) SE"), 8);
  QCOMPARE(setup::javaMajorVersion("openjdk version \"21.0.1\" 2023-10-17"), 21);
  QCOMPARE(setup::javaMajorVersion("openjdk version \"27\" 2026-09-15"), 27);
  QCOMPARE(setup::javaMajorVersion("java version \"1.7.0_80\""), 7);
  QCOMPARE(setup::javaMajorVersion("nothing"), 0);
}

void SetupGuiTests::detectionInAnEmptyEnvironmentFindsNothing() {
  QCOMPARE(ToolPaths::detectJava(), QString());
  QCOMPARE(ToolPaths::detectKickAss(), QString());
  QCOMPARE(ToolPaths::detectVice(), QString());
  const ToolPaths t = ToolPaths::load();
  QVERIFY(!setup::checkJava(t.java).ok);
  QVERIFY(!setup::checkKickAss(t.kickAssJar, t.java).ok);
  QVERIFY(!setup::checkVice(t.vice).ok);
}

void SetupGuiTests::detectionFindsFakeTools() {
  const QString root = m_tmp->filePath("root");
  const QString java = makeExe(root + "/opt/homebrew/opt/openjdk/bin/java", "echo 'openjdk version \"21.0.1\" 2023-10-17' >&2");
  QDir().mkpath(root + "/home/KickAssembler");
  QFile jar(root + "/home/KickAssembler/KickAss.jar");
  QVERIFY(jar.open(QIODevice::WriteOnly));
  jar.close();
  const QString bin = root + "/Applications/vice-arm64-gtk3-9.9/bin";
  makeExe(bin + "/x64sc", "exit 0");
  makeExe(bin + "/petcat", "exit 0");
  makeExe(bin + "/c1541", "exit 0");
  QCOMPARE(ToolPaths::detectJava(), java);
  QCOMPARE(ToolPaths::detectKickAss(), root + "/home/KickAssembler/KickAss.jar");
  QCOMPARE(ToolPaths::detectVice(), bin + "/x64sc");
  const auto j = setup::checkJava(java);
  QVERIFY2(j.ok, qPrintable(j.message));
  QVERIFY(j.message.contains("21.0.1"));
  QVERIFY2(setup::checkVice(bin + "/x64sc").ok, qPrintable(setup::checkVice(bin + "/x64sc").message));
  // the VICE folder itself, and x64sc.app inside it, find the same x64sc
  QCOMPARE(setup::resolveVice(root + "/Applications/vice-arm64-gtk3-9.9"), bin + "/x64sc");
  QDir().mkpath(root + "/Applications/vice-arm64-gtk3-9.9/x64sc.app/Contents");
  QCOMPARE(setup::resolveVice(root + "/Applications/vice-arm64-gtk3-9.9/x64sc.app"), bin + "/x64sc");
}

void SetupGuiTests::validationFailureMessages() {
  const QString root = m_tmp->filePath("root");
  QVERIFY(setup::checkJava(root + "/nojava").message.contains("could not be started"));
  const QString stub = makeExe(root + "/stub/java", "echo 'Unable to locate a Java Runtime.' >&2; exit 1");
  auto c = setup::checkJava(stub);
  QVERIFY(!c.ok);
  QVERIFY2(c.message.contains("does not run") && c.message.contains("Unable to locate"), qPrintable(c.message));
  const QString old = makeExe(root + "/old/java", "echo 'java version \"1.7.0_80\"' >&2");
  c = setup::checkJava(old);
  QVERIFY(!c.ok);
  QVERIFY2(c.message.contains("Java 8 or newer"), qPrintable(c.message));

  QVERIFY(setup::checkKickAss(root + "/missing.jar", old).message.contains("does not exist"));
  QFile notJar(root + "/KickAss.txt");
  QVERIFY(notJar.open(QIODevice::WriteOnly));
  notJar.close();
  QVERIFY(setup::checkKickAss(root + "/KickAss.txt", old).message.contains("not a .jar"));
  QFile jar(root + "/KickAss.jar");
  QVERIFY(jar.open(QIODevice::WriteOnly));
  jar.close();
  QVERIFY(setup::checkKickAss(root + "/KickAss.jar", stub).message.contains("working Java"));
  const QString fakeJava =
      makeExe(root + "/fake/java", "echo 'java version \"1.8.0\"' >&2; echo 'Error: Invalid or corrupt jarfile'");
  c = setup::checkKickAss(root + "/KickAss.jar", fakeJava);
  QVERIFY(!c.ok);
  QVERIFY2(c.message.contains("did not assemble"), qPrintable(c.message));

  makeExe(root + "/vice/bin/x64sc", "exit 0");
  c = setup::checkVice(root + "/vice/bin/x64sc");
  QVERIFY(!c.ok);
  QVERIFY2(c.message.contains("petcat") && c.message.contains("c1541"), qPrintable(c.message));
  QVERIFY(setup::checkVice(root + "/nothing").message.contains("No x64sc"));
}

void SetupGuiTests::realToolsPass() {
  qunsetenv("C64W_DETECT_ROOT");
  const ToolPaths t = ToolPaths::load();
  const auto java = setup::checkJava(t.java);
  if (!java.ok) QSKIP("no Java on this Mac");
  const auto kick = setup::checkKickAss(t.kickAssJar, t.java);
  if (t.kickAssJar.isEmpty()) QSKIP("no KickAss.jar found");
  QVERIFY2(kick.ok, qPrintable(kick.message));
  QVERIFY(kick.message.contains("Kick Assembler v"));
  if (!t.vice.isEmpty()) QVERIFY2(setup::checkVice(t.vice).ok, qPrintable(setup::checkVice(t.vice).message));
}

void SetupGuiTests::wizardNeededOnlyWhenToolsAreMissing() {
  QVERIFY(setup::needed());   // empty environment, first launch
  setup::markDone();
  QVERIFY(!setup::needed());   // only at the first launch
  QSettings().remove("setup/done");
  // valid tools: not needed
  qunsetenv("C64W_DETECT_ROOT");
  const ToolPaths t = ToolPaths::load();
  if (!setup::checkJava(t.java).ok || !setup::checkKickAss(t.kickAssJar, t.java).ok || !setup::checkVice(t.vice).ok)
    QSKIP("the real tools are not all installed");
  QVERIFY(!setup::needed());
}

void SetupGuiTests::wizardPagesShowGuidanceAndOpenDownloadPages() {
  setup::SetupWizard w;
  w.show();
  QVERIFY(QTest::qWaitForWindowExposed(&w));
  w.next();
  QCOMPARE(w.currentPage(), static_cast<QWizardPage*>(w.javaPage()));
  QVERIFY(!w.javaPage()->lastCheck().ok);
  const QString status = w.javaPage()->status()->text();
  QVERIFY2(status.contains("skip") && status.contains("building won"), qPrintable(status));
  QVERIFY(w.javaPage()->findChild<QLabel*>("intro")->text().contains("brew&nbsp;install&nbsp;--cask&nbsp;temurin"));
  w.javaPage()->findChild<QPushButton*>("download")->click();
  w.next();
  QCOMPARE(w.currentPage(), static_cast<QWizardPage*>(w.kickAssPage()));
  w.kickAssPage()->findChild<QPushButton*>("download")->click();
  w.next();
  QCOMPARE(w.currentPage(), static_cast<QWizardPage*>(w.vicePage()));
  QVERIFY(w.vicePage()->status()->text().contains("Run and Debug won"));
  w.vicePage()->findChild<QPushButton*>("download")->click();
  w.next();
  // the optional external debugger: no warning beyond "VICE debugging still works"
  QCOMPARE(w.currentPage(), static_cast<QWizardPage*>(w.c64DebuggerPage()));
  QVERIFY(!w.c64DebuggerPage()->lastCheck().ok);
  QVERIFY2(w.c64DebuggerPage()->status()->text().contains("VICE debugging still works"),
           qPrintable(w.c64DebuggerPage()->status()->text()));
  QVERIFY(w.c64DebuggerPage()->findChild<QLabel*>("intro")->text().contains("Slajerek"));
  w.c64DebuggerPage()->findChild<QPushButton*>("download")->click();
  w.next();
  // VICE's other emulators (they come with VICE), then the summary: no MEGA65 or X16 pages
  QCOMPARE(w.currentPage(), w.viceMachinesPage());
  QVERIFY2(w.viceMachinesText().contains("only VIC-20 projects need it") &&
               w.viceMachinesText().contains("only PET projects need it"),
           qPrintable(w.viceMachinesText()));
  QCOMPARE(m_opened, (QList<QUrl>{QUrl(setup::kJavaUrl), QUrl(setup::kKickAssUrl), QUrl(setup::kViceUrl),
                                  QUrl(c64debugger::kDownloadUrl)}));
  w.next();
  // the Ultimate (optional): a real C64 through its web remote
  QCOMPARE(w.currentPage()->objectName(), QString("pageUltimate"));
  QVERIFY(w.currentPage()->subTitle().contains("Skip this page"));
  w.next();
  QCOMPARE(w.currentPage()->objectName(), QString("pageSummary"));
  for (const char* gone : {"pageXemu", "pageX16Emu"}) QVERIFY(!w.findChild<QWizardPage*>(gone));
  QVERIFY(!w.summaryText().contains("MEGA65") && !w.summaryText().contains("X16"));
  QVERIFY(w.summaryText().contains(QChar(0x2718)));   // red crosses
  QVERIFY(!w.summaryText().contains(QChar(0x2714)));
}

void SetupGuiTests::finishSavesSettingsAndSkipMarksDone() {
  const QString root = m_tmp->filePath("root");
  const QString bin = root + "/VICE/bin";
  makeExe(bin + "/x64sc", "exit 0");
  makeExe(bin + "/petcat", "exit 0");
  makeExe(bin + "/c1541", "exit 0");
  const QString java = makeExe(root + "/jdk/bin/java", "echo 'openjdk version \"21\"' >&2");
  {
    setup::SetupWizard w;
    w.javaPage()->setValue(java);
    QVERIFY(w.javaPage()->lastCheck().ok);
    w.kickAssPage()->setValue(root + "/KickAss.jar");
    w.vicePage()->setValue(root + "/VICE");   // the folder: saved as its x64sc
    QVERIFY(w.vicePage()->lastCheck().ok);
    w.accept();
  }
  QSettings s;
  QCOMPARE(s.value("tools/java").toString(), java);
  QCOMPARE(s.value("tools/kickass").toString(), root + "/KickAss.jar");
  QCOMPARE(s.value("tools/vice").toString(), bin + "/x64sc");
  QVERIFY(setup::done());
  QCOMPARE(ToolPaths::load().vice, bin + "/x64sc");   // what Preferences shows
  QSettings().clear();
  {
    setup::SetupWizard w;
    w.show();
    auto* skip = w.findChild<QAbstractButton*>("buttonSkipSetup");
    QVERIFY(skip);
    QCOMPARE(skip->text(), QString("Skip Setup"));
    skip->click();
    QVERIFY(!w.isVisible());
  }
  QVERIFY(setup::done());
  QVERIFY(!QSettings().contains("tools/vice"));
}

void SetupGuiTests::helpLinks() {
  MainWindow w;
  auto* nav = w.findChild<QAction*>("actionCommodoreNavigator");
  QVERIFY(nav);
  QCOMPARE(nav->text(), QString("Commodore Navigator"));
  nav->trigger();
  QCOMPARE(m_opened, QList<QUrl>{QUrl("https://commodorenavigator.com/")});
  auto* setupAction = w.findChild<QAction*>("actionSetupWizard");
  QVERIFY(setupAction);
  QCOMPARE(setupAction->menuRole(), QAction::NoRole);   // stays in Help on macOS
  QVERIFY(branding::creditsHtml().contains("href=\"https://matiaslanzi.com\">@matiaslanzi"));
  QVERIFY(!branding::creditsHtml().contains("github.com/matiaslanzi"));
}

void SetupGuiTests::pageScreenshots() {
  const QString dir = qEnvironmentVariable("C64W_SCREENSHOT_DIR");
  if (dir.isEmpty()) QSKIP("set C64W_SCREENSHOT_DIR to save the pages");
  const QString prefix = qEnvironmentVariable("C64W_SCREENSHOT_PREFIX", "setup");
  if (qEnvironmentVariableIsSet("C64W_REAL_TOOLS")) qunsetenv("C64W_DETECT_ROOT");
  setup::SetupWizard w;
  w.show();
  QVERIFY(QTest::qWaitForWindowExposed(&w));
  w.restart();
  const QStringList names{"welcome", "java", "kickass", "vice", "c64debugger", "vicemachines", "summary"};
  for (int i = 0; i < names.size(); ++i) {
    QTest::qWait(150);
    QCOMPARE(w.currentId(), i);
    QVERIFY(w.grab().save(QDir(dir).filePath(QString("%1-%2-%3.png").arg(prefix).arg(i + 1).arg(names[i]))));
    w.next();
  }
  PreferencesDialog prefs;
  prefs.show();
  QTest::qWait(150);
  QVERIFY(prefs.grab().save(QDir(dir).filePath(QString("%1-preferences.png").arg(prefix))));
}

namespace {
// a fake .app: Contents/MacOS/<name> and an Info.plist with a version
QString makeFakeApp(const QString& app, const QByteArray& script, const QString& version) {
  const QString name = QFileInfo(app).completeBaseName();
  QDir().mkpath(app + "/Contents/MacOS");
  QFile exe(app + "/Contents/MacOS/" + name);
  if (!exe.open(QIODevice::WriteOnly)) return {};
  exe.write("#!/bin/sh\n" + script + "\n");
  exe.close();
  exe.setPermissions(exe.permissions() | QFileDevice::ExeOwner | QFileDevice::ExeUser);
  QFile plist(app + "/Contents/Info.plist");
  if (plist.open(QIODevice::WriteOnly))
    plist.write(QString("<?xml version=\"1.0\"?>\n<plist version=\"1.0\"><dict>\n"
                        "<key>CFBundleShortVersionString</key>\n\t<string>%1</string>\n</dict></plist>\n")
                    .arg(version)
                    .toUtf8());
  return app;
}
}  // namespace

void SetupGuiTests::c64DebuggerDetectionAndCheck() {
  const QString root = m_tmp->filePath("root");
  QVERIFY(ToolPaths::detectC64Debugger().isEmpty());
  QVERIFY(setup::checkC64Debugger({}).message.contains("VICE debugging still works"));
  // ~/Applications (the fake root's "home")
  const QString older = makeFakeApp(root + "/home/Applications/C64 Debugger.app", "exit 0", "0.64.58");
  QCOMPARE(ToolPaths::detectC64Debugger(), older);
  // /Applications first, Retro Debugger's own name
  const QString app = makeFakeApp(root + "/Applications/Retro Debugger.app", "exit 0", "1.0.0");
  QCOMPARE(ToolPaths::detectC64Debugger(), app);
  QCOMPARE(c64debugger::executable(app), app + "/Contents/MacOS/Retro Debugger");
  QCOMPARE(c64debugger::version(app), QString("1.0.0"));
  const auto c = setup::checkC64Debugger(app);
  QVERIFY2(c.ok && c.message.contains("1.0.0"), qPrintable(c.message));
  // a folder that isn't an app
  QDir().mkpath(root + "/Applications/Empty.app");
  QVERIFY(!setup::checkC64Debugger(root + "/Applications/Empty.app").ok);
  // the wizard finds it and Finish saves it
  setup::SetupWizard w;
  QCOMPARE(w.c64DebuggerPage()->value(), app);
  w.c64DebuggerPage()->recheck();
  w.accept();
  QCOMPARE(ToolPaths::load().c64Debugger, app);
}

void SetupGuiTests::otherMachineEmulators() {
  const QString root = m_tmp->filePath("root");
  // VICE's emulators are next to x64sc
  const QString bin = root + "/Applications/vice-arm64-gtk3-3.10/bin/";
  const QString x64 = makeExe(bin + "x64sc", "exit 0");
  ToolPaths t = ToolPaths::load();
  QCOMPARE(t.vice, x64);
  QVERIFY(t.emulatorProgram("xvic").isEmpty());
  QVERIFY(!setup::checkViceEmulator(t, "xpet").ok);
  for (const QString& e : ToolPaths::viceEmulators()) makeExe(bin + e, "exit 0");
  for (const QString& e : ToolPaths::viceEmulators()) {
    QCOMPARE(t.emulatorProgram(e), bin + e);
    QVERIFY2(setup::checkViceEmulator(t, e).ok, qPrintable(e));
  }
  QCOMPARE(t.emulatorProgram("x64sc"), x64);
  // the wizard lists them all as found, and saves none of them (they are next to x64sc)
  setup::SetupWizard w;
  QVERIFY(w.viceMachinesText().contains("PET: " + bin + "xpet"));
  QVERIFY(!w.viceMachinesText().contains(QChar(0x2718)));
  w.accept();
  QVERIFY(ToolPaths::load().emulators.isEmpty());
  // Preferences > Machines: one row per emulator; a copy elsewhere is kept
  PreferencesDialog prefs;
  for (const char* name :
       {"editXvic", "editX128", "editXplus4", "editXpet", "editXcbm2", "editXcbm5x0", "editX64dtv", "editXscpu64"})
    QVERIFY2(prefs.findChild<QLineEdit*>(name), name);
  QVERIFY(!prefs.findChild<QLineEdit*>("editXemu"));
  QVERIFY(!prefs.findChild<QLineEdit*>("editX16emu"));
  QVERIFY(prefs.findChild<QLineEdit*>("editXpet")->placeholderText().contains(bin + "xpet"));
  const QString other = makeExe(root + "/elsewhere/xpet", "exit 0");
  prefs.findChild<QLineEdit*>("editXpet")->setText(other);
  prefs.accept();
  QCOMPARE(ToolPaths::load().emulators.value("xpet"), other);
  QCOMPARE(ToolPaths::load().emulatorProgram("xpet"), other);
  QCOMPARE(ToolPaths::load().emulatorProgram("xvic"), bin + "xvic");
}

void SetupGuiTests::c64DebuggerChoicesInPreferences() {
  QCOMPARE(ToolPaths::debugWith(), ToolPaths::Emulator::Vice);   // the defaults stay VICE
  QCOMPARE(ToolPaths::runWith(), ToolPaths::Emulator::Vice);
  const QString app = makeFakeApp(m_tmp->filePath("root") + "/Applications/RetroDebugger.app", "exit 0", "1.0.0");
  PreferencesDialog dlg;
  auto* edit = dlg.findChild<QLineEdit*>("editC64Debugger");
  QVERIFY(edit);
  QVERIFY(edit->text().isEmpty());
  dlg.findChild<QPushButton*>("buttonDetectC64Debugger")->click();
  QCOMPARE(edit->text(), app);
  auto* debugWith = dlg.findChild<QComboBox*>("comboDebugWith");
  auto* runWith = dlg.findChild<QComboBox*>("comboRunWith");
  debugWith->setCurrentIndex(debugWith->findData(int(ToolPaths::Emulator::C64Debugger)));
  runWith->setCurrentIndex(runWith->findData(int(ToolPaths::Emulator::C64Debugger)));
  dlg.accept();
  QCOMPARE(ToolPaths::debugWith(), ToolPaths::Emulator::C64Debugger);
  QCOMPARE(ToolPaths::runWith(), ToolPaths::Emulator::C64Debugger);
  QCOMPARE(ToolPaths::load().c64Debugger, app);
}

void SetupGuiTests::c64DebuggerLaunch() {
  // the fake debugger writes its arguments and stays open until stopped
  const QString argsFile = m_tmp->filePath("args.txt");
  const QString app = makeFakeApp(m_tmp->filePath("root") + "/Applications/Retro Debugger.app",
                                  "for a in \"$@\"; do echo \"$a\"; done > '" + argsFile.toUtf8() + "'\nsleep 30", "1.0.0");
  ToolPaths t = ToolPaths::load();
  t.c64Debugger = app;
  t.save();
  const QString build = m_tmp->filePath("proj/build");
  QDir().mkpath(build);
  QFile prg(build + "/main.prg");
  QVERIFY(prg.open(QIODevice::WriteOnly));
  prg.write(QByteArray("\x01\x08\x00\x00\x00", 5));
  prg.close();
  QFile vs(build + "/main.vs");
  QVERIFY(vs.open(QIODevice::WriteOnly));
  vs.write("al C:0810 .start\n");
  vs.close();

  MainWindow w;
  // Run: on its own (started detached)
  QStringList detachedArgs;
  w.startDetached = [&](const QString& program, const QStringList& args, const QString&) {
    detachedArgs = args;
    return program.endsWith("/Contents/MacOS/Retro Debugger");
  };
  QVERIFY(w.launchC64Debugger(build + "/main.prg", build + "/main.vs", {}, false));
  QCOMPARE(detachedArgs,
           (QStringList{"-c64", "-wait", "700", "-symbols", build + "/main.vs", "-prg", build + "/main.prg", "-autojmp"}));
  QVERIFY(!w.c64DebuggerRunning());
  // Debug: our own process with a breakpoints file; Stop Debugging ends it
  QVERIFY(w.launchC64Debugger(build + "/main.prg", build + "/main.vs", {}, true));
  QVERIFY(w.c64DebuggerRunning());
  QTRY_VERIFY_WITH_TIMEOUT(QFileInfo(argsFile).size() > 0, 5000);
  QFile out(argsFile);
  QVERIFY(out.open(QIODevice::ReadOnly));
  const QStringList got = QString::fromUtf8(out.readAll()).split('\n', Qt::SkipEmptyParts);
  QCOMPARE(got, (QStringList{"-c64", "-wait", "700", "-symbols", build + "/main.vs", "-breakpoints",
                             build + "/main.breakpoints.txt", "-prg", build + "/main.prg", "-autojmp"}));
  QVERIFY(QFileInfo::exists(build + "/main.breakpoints.txt"));
  auto* stop = w.findChild<QAction*>("actionStopDebugging");
  QVERIFY(stop && stop->isEnabled());
  stop->trigger();
  QVERIFY(!w.c64DebuggerRunning());
  QTRY_VERIFY(!stop->isEnabled());
  // something it can't load
  QVERIFY(!w.launchC64Debugger(build + "/main.sid", {}, {}, true));
}

void SetupGuiTests::realC64DebuggerStarts() {
  if (qgetenv("C64W_C64DEBUGGER_TESTS") != "1") QSKIP("set C64W_C64DEBUGGER_TESTS=1 to start the real debugger");
  qunsetenv("C64W_DETECT_ROOT");
  const QString app = ToolPaths::detectC64Debugger();
  if (app.isEmpty()) QSKIP("C64 65XE NES Debugger / Retro Debugger is not installed on this Mac");
  const QString prg = QString(C64W_SAMPLES_DIR) + "/HelloTest/build/main.prg";
  const QString dbg = QString(C64W_SAMPLES_DIR) + "/HelloTest/build/main.dbg";
  if (!QFileInfo::exists(prg)) QSKIP("no built sample program");
  ToolPaths t = ToolPaths::load();
  t.c64Debugger = app;
  t.save();
  MainWindow w;
  QVERIFY(w.launchC64Debugger(prg, {}, QFileInfo::exists(dbg) ? dbg : QString(), true));
  QTest::qWait(4000);   // it opens its windows and loads the program
  QVERIFY2(w.c64DebuggerRunning(), "it quit by itself");
  w.stopC64Debugger();
  QVERIFY(!w.c64DebuggerRunning());
}

QTEST_MAIN(SetupGuiTests)
#include "test_setup_gui.moc"
