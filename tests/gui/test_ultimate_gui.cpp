// GUI tests of the Ultimate features in the real MainWindow, offscreen, against a fake Ultimate
// (FakeUltimate.hpp): Preferences > Ultimate (Test Connection, Find, the password), Build & Run
// on Ultimate for a PRG and a disk target, the action per machine, the error messages, the
// media manager's Run on Ultimate and the Ultimate dock.

#include "DebugDocks.hpp"
#include "DebugViews.hpp"
#include "FakeUltimate.hpp"
#include "HelpWindow.hpp"
#include "HexView.hpp"
#include "UltimateWatch.hpp"
#include "UltimateLive.hpp"
#include "HardwareTestsPanel.hpp"
#include "HardwareTestRunner.hpp"
#include <QProcess>
#include <QSignalSpy>
#include "SpriteEditor.hpp"
#include "CharsetEditor.hpp"
#include "BitmapEditor.hpp"
#include "c64core/Bitmap.hpp"
#include "c64core/Graphics.hpp"
#include <QUndoStack>
#include "MainWindow.hpp"
#include "MediaEditor.hpp"
#include "Preferences.hpp"
#include "SetupWizard.hpp"
#include "UltimateClient.hpp"
#include "UltimatePanel.hpp"
#include "UltimateSettings.hpp"
#include "ToolPaths.hpp"
#include "UltimatePage.hpp"

#include "c64core/Media.hpp"

#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDockWidget>
#include <QFile>
#include <QLabel>
#include <QLayout>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSettings>
#include <QTabWidget>
#include <QTemporaryDir>
#include <QTest>
#include <QTreeView>
#include <QTreeWidget>

#include <memory>

namespace {

QString outputText(MainWindow* w) {
  for (auto* e : w->findChildren<QPlainTextEdit*>())
    if (e->isReadOnly() && e->parentWidget() && qobject_cast<QDockWidget*>(e->parentWidget())) return e->toPlainText();
  return {};
}

bool haveKickAss() {
  const ToolPaths t = ToolPaths::load();
  return !t.kickAssJar.isEmpty() && QFileInfo::exists(t.kickAssJar) && !t.java.isEmpty();
}

}  // namespace

class UltimateGuiTests : public QObject {
  Q_OBJECT
private slots:
  void initTestCase() {
    QCoreApplication::setOrganizationName("C64Wizard");
    QCoreApplication::setApplicationName("C64Wizard Ultimate GUI Tests");
    qputenv("C64W_ULTIMATE_PASSWORD_STORE", "settings");
    QSettings().clear();
  }
  void init() {
    QSettings s;
    for (const QString& k : s.allKeys())
      if (k.startsWith("ultimate/")) s.remove(k);
    m_tmp = std::make_unique<QTemporaryDir>();
    qputenv("C64W_SAMPLES_HOME", m_tmp->filePath("samples").toLocal8Bit());
    m_fake = std::make_unique<FakeUltimate>();
    m_w = std::make_unique<MainWindow>();
    m_w->resize(1300, 900);
    m_w->show();
  }
  void cleanup() {
    m_w.reset();
    m_fake.reset();
    m_tmp.reset();
  }

  void setUp(const QString& password = {}) {
    ultimate::Settings st;
    st.host = m_fake->host();
    st.save();
    if (!password.isEmpty()) ultimate::setPassword(st.host, password);
    m_w->applyUltimateSettings();
  }

  // ------------------------------------------------------------ Preferences

  void preferencesTestConnectionAndSave() {
    m_fake->password = "pw";
    PreferencesDialog dlg(m_w.get());
    auto* tabs = dlg.findChild<QTabWidget*>("preferencesTabs");
    QVERIFY(tabs);
    bool found = false;
    for (int i = 0; i < tabs->count(); ++i) found |= tabs->tabText(i) == "Ultimate";
    QVERIFY(found);
    dlg.showUltimate();
    UltimatePage* page = dlg.ultimatePage();
    QCOMPARE(tabs->currentWidget(), page);
    page->hostEdit()->setText(QString("127.0.0.1:%1").arg(m_fake->port()));
    page->passwordEdit()->setText("bad");
    page->findChild<QPushButton*>("buttonUltimateTestConnection")->click();
    QTRY_VERIFY2(page->resultLabel()->text().contains("403"), qPrintable(page->resultLabel()->text()));
    QVERIFY(page->resultLabel()->text().contains("password"));
    page->passwordEdit()->setText("pw");
    page->findChild<QPushButton*>("buttonUltimateTestConnection")->click();
    QTRY_VERIFY(page->resultLabel()->text().contains("Ultimate 64"));
    QVERIFY(page->resultLabel()->text().contains("firmware 3.12"));
    page->diskActionBox()->setCurrentIndex(1);
    dlg.accept();
    const auto st = ultimate::Settings::load();
    QCOMPARE(st.host, m_fake->host());
    QCOMPARE(st.diskAction, ultimate::DiskAction::MountOnly);
    QVERIFY(st.deviceName.contains("Ultimate 64"));
    QCOMPARE(ultimate::password(st.host), QString("pw"));
    QVERIFY(dlg.findChild<QLabel*>("labelUltimatePasswordStore")->text().contains("settings file"));
  }

  void preferencesFindAndUnreachable() {
    PreferencesDialog dlg(m_w.get());
    UltimatePage* page = dlg.ultimatePage();
    page->candidates = {"127.0.0.1:1", QString("127.0.0.1:%1").arg(m_fake->port())};
    page->findChild<QPushButton*>("buttonUltimateFind")->click();
    QTRY_COMPARE_WITH_TIMEOUT(page->hostEdit()->text(), m_fake->host(), 10000);
    QTRY_VERIFY(page->resultLabel()->text().contains("Ultimate 64"));
    page->candidates = {"127.0.0.1:1"};
    page->findChild<QPushButton*>("buttonUltimateFind")->click();
    QTRY_VERIFY_WITH_TIMEOUT(page->resultLabel()->text().contains("No Ultimate answered"), 10000);
    page->hostEdit()->setText("127.0.0.1:1");
    page->testConnection();
    QTRY_VERIFY_WITH_TIMEOUT(page->resultLabel()->text().contains("Can't reach"), 10000);
  }

  // How to Connect… opens the step-by-step help page, in a window the modal dialog doesn't block
  void preferencesHowToConnectOpensHelp() {
    PreferencesDialog dlg(m_w.get());
    auto* button = dlg.ultimatePage()->findChild<QPushButton*>("buttonUltimateHelp");
    QVERIFY(button);
    button->click();
    help::HelpWindow* help = help::HelpWindow::instance();
    QVERIFY(help);
    QCOMPARE(help->currentTopic(), QString("ultimate-connect"));
    QCOMPARE(help->parentWidget(), dlg.window());
    delete help;
  }

  void setupWizardHasSkippableUltimatePage() {
    setup::SetupWizard w(m_w.get());
    QVERIFY(w.ultimateWizardPage());
    QVERIFY(w.ultimateWizardPage()->title().contains("optional"));
    QVERIFY(w.ultimateSettings()->hostEdit());
    w.ultimateSettings()->hostEdit()->setText("10.1.2.3");
    w.reject();   // Skip saves nothing
    QCOMPARE(ultimate::Settings::load().host, QString());
  }

  // ------------------------------------------------------------ actions

  void actionPerMachine() {
    const QString proj = m_w->createProject("Machines", m_tmp->path());
    QVERIFY(!proj.isEmpty());
    QAction* run = m_w->runOnUltimateAction();
    QVERIFY(run);
    QCOMPARE(run->shortcut(), QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_R));
    QVERIFY(run->isEnabled());
    m_w->setProjectMachine(c64::MachineType::VIC20, "");
    QVERIFY(!run->isEnabled());
    QVERIFY2(run->toolTip().contains("VIC-20"), qPrintable(run->toolTip()));
    m_w->setProjectMachine(c64::MachineType::PET, "8032");
    QVERIFY(!run->isEnabled());
    m_w->setProjectMachine(c64::MachineType::C64, "dtv");
    QVERIFY(!run->isEnabled());
    QVERIFY(run->toolTip().contains("DTV"));
    m_w->setProjectMachine(c64::MachineType::C64, "scpu");
    QVERIFY(!run->isEnabled());
    m_w->setProjectMachine(c64::MachineType::C64, "");
    QVERIFY(run->isEnabled());
    QVERIFY(m_w->resetUltimateAction());
  }

  void notConfiguredSaysWhere() {
    m_w->createProject("NoHost", m_tmp->path());
    m_w->runOnUltimateAction()->trigger();
    QTRY_VERIFY(outputText(m_w.get()).contains("Preferences > Ultimate"));
    QCOMPARE(m_fake->requests.size(), 0);
  }

  void buildAndRunPrg() {
    if (!haveKickAss()) QSKIP("Kick Assembler / Java not found");
    setUp();
    const QString proj = m_w->openSampleProject("HelloTest");
    QVERIFY(!proj.isEmpty());
    m_w->runOnUltimateAction()->trigger();
    QTRY_VERIFY_WITH_TIMEOUT(m_fake->count("/v1/runners:run_prg") == 1, 60000);
    // the main document, or the BASIC listing in front
    const QString built = outputText(m_w.get()).section("Build succeeded: ", 1).section('\n', 0, 0).trimmed();
    QFile prg(built);
    QVERIFY2(prg.open(QIODevice::ReadOnly), qPrintable(built));
    QCOMPARE(m_fake->last("/v1/runners:run_prg")->body, prg.readAll());
    QTRY_VERIFY(outputText(m_w.get()).contains("is running"));
    const QString out = outputText(m_w.get());
    QVERIFY2(out.contains("bytes") && out.contains("loads at $0801"), qPrintable(out));
    QVERIFY(out.contains(" ms)"));
  }

  void buildAndRunDiskTarget() {
    if (!haveKickAss()) QSKIP("Kick Assembler / Java not found");
    setUp();
    const QString proj = m_w->openSampleProject("DiskDemo");
    QVERIFY(!proj.isEmpty());
    m_w->runOnUltimateAction()->trigger();
    QTRY_VERIFY_WITH_TIMEOUT(m_fake->count("/v1/runners:run_prg") == 1, 60000);
    const auto* mount = m_fake->last("/v1/drives/a:mount");
    QVERIFY(mount);
    QCOMPARE(mount->query.queryItemValue("type"), QString("d64"));
    QCOMPARE(mount->query.queryItemValue("mode"), QString("unlinked"));
    QFile d64(QFileInfo(proj).absolutePath() + "/build/diskdemo.d64");
    QVERIFY(d64.open(QIODevice::ReadOnly));
    const QByteArray image = d64.readAll();
    QCOMPARE(mount->body, image);
    // the disk's first program (DISKDEMO) ran, after the mount
    const auto disk = c64::CbmDisk::parse(c64::Bytes(image.begin(), image.end()));
    QVERIFY(disk);
    const auto first = disk->readFile(disk->directory().front());
    QCOMPARE(m_fake->last("/v1/runners:run_prg")->body,
             QByteArray(reinterpret_cast<const char*>(first->data()), static_cast<qsizetype>(first->size())));
    int mountAt = -1, runAt = -1;
    for (int i = 0; i < m_fake->requests.size(); ++i) {
      if (m_fake->requests[i].path == "/v1/drives/a:mount") mountAt = i;
      if (m_fake->requests[i].path == "/v1/runners:run_prg") runAt = i;
    }
    QVERIFY(mountAt >= 0 && mountAt < runAt);
  }

  void mountOnlyAndTapeAndErrors() {
    setUp("pw");   // the fake has no password yet: set one so the first call fails
    m_fake->password = "other";
    QTemporaryDir dir;
    const QString d64 = dir.filePath("t.d64");
    {
      std::vector<c64::DiskFile> files(1);
      files[0].name = "T";
      files[0].contents = {0x01, 0x08, 0x60};
      const auto disk = c64::makeDisk(c64::DiskFormat::D64, "T", "01", files, nullptr);
      QFile f(d64);
      QVERIFY(f.open(QIODevice::WriteOnly));
      const auto b = disk->serialize();
      f.write(reinterpret_cast<const char*>(b.data()), static_cast<qint64>(b.size()));
    }
    bool result = true;
    bool done = false;
    m_w->runOnUltimate(d64, [&](bool ok) {
      result = ok;
      done = true;
    });
    QTRY_VERIFY(done);
    QVERIFY(!result);
    QVERIFY(outputText(m_w.get()).contains("refused the password"));
    m_fake->password = "pw";
    auto st = ultimate::Settings::load();
    st.diskAction = ultimate::DiskAction::MountOnly;
    st.drive = 'b';
    st.save();
    done = false;
    m_w->runOnUltimate(d64, [&](bool ok) {
      result = ok;
      done = true;
    });
    QTRY_VERIFY(done);
    QVERIFY(result);
    QVERIFY(m_fake->last("/v1/drives/b:mount"));
    QCOMPARE(m_fake->count("/v1/runners:run_prg"), 0);
    QVERIFY(outputText(m_w.get()).contains("LOAD\"*\",8,1"));
    // tapes
    const QString tap = dir.filePath("x.tap");
    {
      QFile f(tap);
      QVERIFY(f.open(QIODevice::WriteOnly));
    }
    QVERIFY(!m_w->runOnUltimate(tap));
    QVERIFY(outputText(m_w.get()).contains("can't play tapes"));
    // unsupported firmware
    m_fake->statusFor["/v1/runners:run_crt"] = 404;
    const QString crt = dir.filePath("c.crt");
    {
      QFile f(crt);
      QVERIFY(f.open(QIODevice::WriteOnly));
      f.write("C64 CARTRIDGE   ");
    }
    done = false;
    m_w->runOnUltimate(crt, [&](bool ok) {
      result = ok;
      done = true;
    });
    QTRY_VERIFY(done);
    QVERIFY(!result);
    QVERIFY(outputText(m_w.get()).contains("firmware 3.11"));
    // timeout
    m_fake->statusFor.clear();
    m_fake->silent.insert("/v1/machine:reset");
    st.timeoutMs = 500;
    st.save();
    m_w->applyUltimateSettings();
    m_w->resetUltimateAction()->trigger();
    QTRY_VERIFY_WITH_TIMEOUT(outputText(m_w.get()).contains("didn't answer"), 5000);
  }

  void mediaManagerRunOnUltimate() {
    setUp();
    const QString d64 = m_tmp->filePath("m.d64");
    std::vector<c64::DiskFile> files(2);
    files[0].name = "FIRST";
    files[0].contents = {0x00, 0xc0, 0xa9, 0x01, 0x60};
    files[1].name = "SECOND";
    files[1].contents = {0x00, 0xc1, 0xea, 0x60};
    {
      const auto disk = c64::makeDisk(c64::DiskFormat::D64, "M", "01", files, nullptr);
      QFile f(d64);
      QVERIFY(f.open(QIODevice::WriteOnly));
      const auto b = disk->serialize();
      f.write(reinterpret_cast<const char*>(b.data()), static_cast<qint64>(b.size()));
    }
    m_w->openFile(d64);
    auto* media = m_w->findChild<MediaEditor*>();
    QVERIFY(media);
    QAction* run = nullptr;
    for (QAction* a : media->findChildren<QAction*>())
      if (a->objectName() == "actionRunOnUltimate") run = a;
    QVERIFY(run);
    media->selectRows({});
    QVERIFY(run->isEnabled());
    run->trigger();   // whole disk: mount + first program
    QTRY_COMPARE(m_fake->count("/v1/runners:run_prg"), 1);
    QCOMPARE(m_fake->count("/v1/drives/a:mount"), 1);
    QCOMPARE(m_fake->last("/v1/runners:run_prg")->body, QByteArray::fromHex("00c0a90160"));
    media->selectRows({1});
    QVERIFY(run->isEnabled());
    run->trigger();   // one file: only it
    QTRY_COMPARE(m_fake->count("/v1/runners:run_prg"), 2);
    QCOMPARE(m_fake->count("/v1/drives/a:mount"), 1);
    QCOMPARE(m_fake->last("/v1/runners:run_prg")->body, QByteArray::fromHex("00c1ea60"));
  }

  void dockTypesAfterConfirmation() {
    setUp();
    UltimatePanel* panel = m_w->ultimatePanel();
    QVERIFY(panel);
    int asked = 0;
    bool answer = false;
    m_w->confirmUltimateWrite = [&] {
      ++asked;
      return answer;
    };
    panel->typeEdit()->setText("list");
    panel->findChild<QPushButton*>("buttonUltimateType")->click();
    QCOMPARE(asked, 1);
    QTest::qWait(100);
    QCOMPARE(m_fake->count("/v1/machine:writemem"), 0);   // said no: nothing written
    answer = true;
    panel->typeEdit()->setText("list");
    panel->findChild<QPushButton*>("buttonUltimateType")->click();
    QTRY_COMPARE(m_fake->count("/v1/machine:writemem"), 2);   // keys, then the count
    QCOMPARE(m_fake->memory.mid(0x277, 5), QByteArray("LIST\r"));
    panel->typeEdit()->setText("run");
    panel->findChild<QPushButton*>("buttonUltimateType")->click();
    QCOMPARE(asked, 2);   // asked once per session
    QTRY_COMPARE(m_fake->count("/v1/machine:writemem"), 4);
    for (const char* name : {"buttonUltimateReset", "buttonUltimateReboot", "buttonUltimatePause", "buttonUltimateResume"})
      panel->findChild<QPushButton*>(name)->click();
    QTRY_VERIFY2(m_fake->last("/v1/machine:resume"), qPrintable(outputText(m_w.get())));
    QVERIFY(m_fake->last("/v1/machine:reset") && m_fake->last("/v1/machine:reboot") && m_fake->last("/v1/machine:pause"));
    panel->findChild<QPushButton*>("buttonUltimateTest")->click();
    QTRY_VERIFY(panel->statusLabel()->text().contains("Ultimate 64"));
    const QString prg = m_tmp->filePath("p.prg");
    {
      QFile f(prg);
      QVERIFY(f.open(QIODevice::WriteOnly));
      f.write(QByteArray::fromHex("00c060"));
    }
    panel->chooseFile = [prg] { return prg; };
    panel->findChild<QPushButton*>("buttonUltimateRunFile")->click();
    QTRY_COMPARE(m_fake->count("/v1/runners:run_prg"), 1);
  }

  // ------------------------------------------------------------ memory and watches

  void memoryDockOnUltimate() {
    setUp();
    MemoryView* mem = m_w->memoryView();
    QCOMPARE(mem->targetBox()->count(), 2);
    for (int i = 0; i < 32; ++i) m_fake->memory[0xc000 + i] = char(i);
    mem->setTarget(MemoryView::Target::Ultimate);
    QVERIFY(!mem->bankBox()->isEnabled());
    mem->addressEdit()->setText("$c000");
    mem->refresh();
    QTRY_COMPARE(mem->hexView()->data().left(32), m_fake->memory.mid(0xc000, 32));   // after the read of $0400
    QCOMPARE(mem->hexView()->data().size(), 512);
    QCOMPARE(m_fake->last("/v1/machine:readmem")->query.queryItemValue("address"), QString("C000"));
    QCOMPARE(m_fake->last("/v1/machine:readmem")->query.queryItemValue("length"), QString("512"));
    // writing asks once; "no" writes nothing and puts the bytes back
    int asked = 0;
    bool yes = false;
    m_w->confirmUltimateWrite = [&] {
      ++asked;
      return yes;
    };
    QByteArray changed = mem->hexView()->data();
    changed[1] = char(0x99);
    mem->hexView()->setData(changed);
    emit mem->hexView()->dataChanged();
    QCOMPARE(asked, 1);
    QCOMPARE(mem->hexView()->data()[1], char(1));
    QCOMPARE(m_fake->count("/v1/machine:writemem"), 0);
    yes = true;
    changed = mem->hexView()->data();
    changed[1] = char(0x99);
    changed[2] = char(0x98);
    mem->hexView()->setData(changed);
    emit mem->hexView()->dataChanged();
    QTRY_COMPARE(m_fake->count("/v1/machine:writemem"), 1);   // one run of changed bytes, one write
    QCOMPARE(m_fake->last("/v1/machine:writemem")->query.queryItemValue("address"), QString("C001"));
    QCOMPARE(m_fake->memory.mid(0xc001, 2), QByteArray::fromHex("9998"));
    QTRY_VERIFY2(mem->statusLabel()->text().contains("at $c001 on the Ultimate"), qPrintable(mem->statusLabel()->text()));
    // the Auto box has a place of its own in the row, over none of the other controls
    QVERIFY(mem->autoRefreshBox()->isVisibleTo(mem));
    QVERIFY(!mem->bankBox()->isVisibleTo(mem));   // VICE's banks: Auto takes their place
    mem->resize(mem->minimumSizeHint().width(), 300);
    mem->layout()->activate();   // the dock may be behind another tab, where Qt doesn't lay it out
    for (QWidget* other : mem->findChildren<QWidget*>(Qt::FindDirectChildrenOnly))
      if (other != mem->autoRefreshBox() && other->isVisibleTo(mem))
        QVERIFY2(!other->geometry().intersects(mem->autoRefreshBox()->geometry()), qPrintable(other->objectName()));
    // auto refresh follows the C64
    mem->autoRefreshBox()->setChecked(true);
    m_fake->memory[0xc005] = char(0x55);
    QTRY_COMPARE(mem->hexView()->data()[5], char(0x55));
    mem->autoRefreshBox()->setChecked(false);
    // an error is shown, not swallowed
    m_fake->statusFor["/v1/machine:readmem"] = 404;
    mem->refresh();
    QTRY_VERIFY(mem->statusLabel()->text().contains("doesn't support"));
    // back to VICE: the bank box again
    mem->setTarget(MemoryView::Target::Vice);
    QVERIFY(mem->bankBox()->isEnabled());
    QVERIFY(mem->bankBox()->isVisibleTo(mem));
    QVERIFY(!mem->autoRefreshBox()->isVisible());
  }

  void watchRangesMergeAndCsv() {
    using R = UltimateWatchPoller::Range;
    QCOMPARE(UltimateWatchPoller::merge({{0xd020, 0xd020}, {0x0002, 0x0003}, {0xd021, 0xd021}, {0x0040, 0x0041}}),
             (QList<R>{{0x0002, 0x0041}, {0xd020, 0xd021}}));
    QCOMPARE(UltimateWatchPoller::merge({{0x1000, 0x1000}, {0x1100, 0x1100}}).size(), 2);
    QCOMPARE(UltimateWatchPoller::csvLine("t", {"$01", "a,b", "say \"x\""}), QString("t,$01,\"a,b\",\"say \"\"x\"\"\""));
  }

  void watchesPollTheUltimate() {
    const QString log = m_tmp->filePath("watches.csv");
    ultimate::Settings st;
    st.host = m_fake->host();
    st.pollMs = 100;
    st.watchLog = log;
    st.save();
    m_w->applyUltimateSettings();
    WatchView* watches = m_w->watchView();
    QVERIFY(watches->ultimatePollBox());
    QVERIFY(!watches->ultimatePollBox()->isHidden());
    watches->addWatch("$d020");
    watches->addWatch("$d021");
    watches->addWatch("$0002");
    m_fake->memory[0xd020] = char(0x0e);
    m_fake->memory[0xd021] = char(0x06);
    m_fake->memory[0x0002] = char(0x42);
    watches->ultimatePollBox()->setChecked(true);
    QTRY_VERIFY(m_w->watchPoller()->polls() >= 2);
    QCOMPARE(watches->valueText(0), QString("$0e"));
    QCOMPARE(watches->valueText(2), QString("$42"));
    // batched: $d020-$d021 in one read, $0002 in another, per poll
    const auto* r = m_fake->last("/v1/machine:readmem");
    QVERIFY(r);
    QSet<QString> addresses;
    for (const auto& q : m_fake->requests)
      if (q.path == "/v1/machine:readmem")
        addresses.insert(q.query.queryItemValue("address") + "/" + q.query.queryItemValue("length"));
    QCOMPARE(addresses, (QSet<QString>{"D020/2", "0002/1"}));
    m_fake->memory[0x0002] = char(0x43);
    QTRY_COMPARE(watches->valueText(2), QString("$43"));
    QVERIFY(watches->valueChanged(2));   // red
    watches->ultimatePollBox()->setChecked(false);
    const int polls = m_w->watchPoller()->polls();
    QTest::qWait(300);
    QVERIFY(m_w->watchPoller()->polls() <= polls + 1);
    QFile f(log);
    QVERIFY(f.open(QIODevice::ReadOnly));
    const QStringList lines = QString::fromUtf8(f.readAll()).split('\n', Qt::SkipEmptyParts);
    QVERIFY(lines.size() >= 3);
    QCOMPARE(lines[0], QString("time,$d020,$d021,$0002"));
    QVERIFY2(lines.last().endsWith(",$0e,$06,$43"), qPrintable(lines.last()));
  }

  // ------------------------------------------------------------ live editing

  void liveDiffAndRegions() {
    using live::Write;
    QCOMPARE(live::diff("abcdef", "abcdef", 0x1000), QList<Write>{});
    QCOMPARE(live::diff("abcdef", "aXcdeY", 0x1000, 1), (QList<Write>{{0x1001, "X"}, {0x1005, "Y"}}));
    QCOMPARE(live::diff("abcdef", "aXcdeY", 0x1000, 8), (QList<Write>{{0x1001, "XcdeY"}}));   // merged
    QCOMPARE(live::diff("", "xyz", 0x2000), (QList<Write>{{0x2000, "xyz"}}));
    QCOMPARE(live::diff("abc", "abcde", 0x2000), (QList<Write>{{0x2003, "de"}}));
    QCOMPARE(live::parseAddress("$c000"), std::optional<quint16>(0xc000));
    QCOMPARE(live::parseAddress("0x0400"), std::optional<quint16>(0x0400));
    QVERIFY(!live::parseAddress("zz"));
    QVERIFY(!live::parseAddress("$10000"));

    c64::SpriteProject sp = c64::SpriteProject::createDefault();
    sp.sprites[2].data[0] = 0xff;
    auto r = live::spriteRegions(sp, 0x2000);
    QCOMPARE(r.size(), std::size_t(1));
    QCOMPARE(r[0].bytes.size(), 3 * 64);   // up to the last sprite that isn't empty
    QString error;
    QVERIFY(live::showSprites(sp, 0x2001, &error).isEmpty());
    QVERIFY(error.contains("64"));
    sp.sprites[1].mode = 1;
    sp.sprites[1].color = 7;
    const auto w = live::showSprites(sp, 0x6000, &error);   // bank 1
    auto value = [&w](quint16 a) {
      for (const auto& x : w)
        if (x.address <= a && a < x.address + x.bytes.size()) return int(uchar(x.bytes[a - x.address]));
      return -1;
    };
    QCOMPARE(value(0xdd00), 0x96);
    QCOMPARE(value(0x47f8), 0x80);   // $6000 is block $80 of bank 1
    QCOMPARE(value(0x47f9), 0x81);
    QCOMPARE(value(0xd015), 0xff);
    QCOMPARE(value(0xd01c), 0x02);
    QCOMPARE(value(0xd028), 7);
    QCOMPARE(value(0xd010), 0x80);   // sprite 7 at x = 264

    c64::CharsetProject cs = c64::CharsetProject::createDefault();
    QCOMPARE(live::charsetRegions(cs, 0x3000)[0].bytes.size(), 2048);
    QVERIFY(live::showCharset(cs, 0x3100, &error).isEmpty());
    const auto cw = live::showCharset(cs, 0x3000, &error);
    QCOMPARE(cw[1], (Write{0xd018, QByteArray(1, char(0x1c))}));
    QCOMPARE(cw[8].address, quint16(0x0400));
    QCOMPARE(cw[8].bytes.size(), 256);
    QCOMPARE(live::showCharset(cs, 0x0000, &error)[8].address, quint16(0x0800));   // not over the characters

    c64::GraphicScreenProject bp;
    bp.imagePalette.assign(16, 0);
    bp.pixels.assign(320 * 200, 0);
    bp.mode = c64::GraphicMode::MulticolorBitmap;
    const auto br = live::bitmapRegions(bp, 0x2000, 0x0400);
    QCOMPARE(br.size(), std::size_t(4));
    QCOMPARE(br[0].bytes.size(), 8000);
    QCOMPARE(br[1].address, quint16(0x0400));
    QCOMPARE(br[2].address, quint16(0xd800));
    QCOMPARE(br[3].address, quint16(0xd021));
    QVERIFY(live::showBitmap(bp, 0x2000, 0x4400, &error).isEmpty());
    QVERIFY(error.contains("bank"));
    const auto bw = live::showBitmap(bp, 0x6000, 0x4400, &error);
    QCOMPARE(bw[1], (Write{0xd018, QByteArray(1, char(0x18))}));
    QCOMPARE(bw[3], (Write{0xd011, QByteArray(1, char(0x3b))}));
  }

  void liveSpriteEditing() {
    setUp();
    m_w->confirmUltimateWrite = [] { return true; };
    const QString path = m_tmp->filePath("live.spriteproject");
    QString error;
    QVERIFY2(!m_w->createNewFile(path, &error).isEmpty(), qPrintable(error));
    m_w->openGraphics(path);
    auto* editor = m_w->findChild<SpriteEditor*>();
    QVERIFY(editor);
    auto* bar = editor->findChild<live::LiveBar*>();
    QVERIFY(bar);
    QVERIFY(!bar->isHidden());
    QVERIFY(bar->isEnabled());
    bar->addressEdit()->setText("$2000");
    bar->setLive(true);
    QTRY_VERIFY(m_fake->count("/v1/machine:writemem") >= 1);
    QTRY_VERIFY(m_w->ultimateClient()->pending() == 0);
    const int afterUpload = m_fake->count("/v1/machine:writemem");
    // change sprite 0: only its bytes go out
    QByteArray raw(64, '\0');
    for (int i = 0; i < 63; ++i) raw[i] = char(0x80 | i);
    const QString rawPath = m_tmp->filePath("s.raw");
    {
      QFile f(rawPath);
      QVERIFY(f.open(QIODevice::WriteOnly));
      f.write(raw);
    }
    QCOMPARE(editor->importRaw(rawPath, &error), 1);
    QTRY_COMPARE(m_fake->memory.mid(0x2000, 63), raw.left(63));
    for (int i = afterUpload; i < m_fake->requests.size(); ++i) {
      const auto& r = m_fake->requests[i];
      if (r.path != "/v1/machine:writemem") continue;
      const uint a = r.query.queryItemValue("address").toUInt(nullptr, 16);
      QVERIFY2(a >= 0x2000 && a < 0x2040, qPrintable(r.query.queryItemValue("address")));
    }
    // undo syncs too
    editor->undoStack()->undo();
    QTRY_COMPARE(m_fake->memory.mid(0x2000, 63), QByteArray(63, '\0'));
    editor->undoStack()->redo();
    QTRY_COMPARE(m_fake->memory.mid(0x2000, 63), raw.left(63));
    // show on screen: pointers and the enable register
    bar->showOnScreen();
    QTRY_COMPARE(uchar(m_fake->memory[0xd015]), uchar(0xff));
    QCOMPARE(uchar(m_fake->memory[0x07f8]), uchar(0x80));
    // off: no more writes
    bar->setLive(false);
    const int before = m_fake->count("/v1/machine:writemem");
    editor->undoStack()->undo();
    QTest::qWait(3 * live::LiveBar::kDebounceMs);
    QCOMPARE(m_fake->count("/v1/machine:writemem"), before);
    // an error turns live off and says why
    bar->setLive(true);
    QTRY_VERIFY(m_w->ultimateClient()->pending() == 0);
    m_fake->statusFor["/v1/machine:writemem"] = 403;
    editor->undoStack()->redo();
    QTRY_VERIFY(!bar->isLive());
    QVERIFY(bar->statusLabel()->text().contains("password"));
  }

  void liveCharsetAndBitmap() {
    setUp();
    QVERIFY(!m_w->createProject("Live", m_tmp->path()).isEmpty());
    m_w->confirmUltimateWrite = [] { return true; };
    QString error;
    const QString cpath = m_tmp->filePath("live.charsetproject");
    QVERIFY(!m_w->createNewFile(cpath, &error).isEmpty());
    m_w->openGraphics(cpath);
    auto* ce = m_w->findChild<CharsetEditor*>();
    QVERIFY(ce);
    auto* cbar = ce->findChild<live::LiveBar*>();
    QVERIFY(cbar);
    cbar->addressEdit()->setText("$3000");
    cbar->uploadAll();
    const auto bytes = ce->project().bitmapData(0, 256);
    QTRY_COMPARE(m_fake->memory.mid(0x3000, 2048), QByteArray(reinterpret_cast<const char*>(bytes.data()), 2048));
    cbar->showOnScreen();
    QTRY_COMPARE(m_w->ultimateClient()->pending(), 0);
    QCOMPARE(uchar(m_fake->memory[0xd018]), uchar(0x1c));
    QCOMPARE(m_fake->memory.mid(0x0400, 3), QByteArray::fromHex("000102"));

    const QString bpath = m_tmp->filePath("live.graphicscreen");
    QVERIFY(!m_w->createNewFile(bpath, &error).isEmpty());
    m_w->openGraphics(bpath);
    auto* be = m_w->findChild<BitmapEditor*>();
    QVERIFY(be);
    auto* bbar = be->findChild<live::LiveBar*>();
    QVERIFY(bbar && bbar->screenEdit());
    bbar->setLive(true);
    QTRY_VERIFY(m_w->ultimateClient()->pending() == 0);
    be->setScreenColor(0, 6);   // the background: one byte to $D021
    QTRY_COMPARE(uchar(m_fake->memory[0xd021]), uchar(6));
    QCOMPARE(m_fake->last("/v1/machine:writemem")->query.queryItemValue("address"), QString("D021"));
    bbar->setLive(false);
    // on a VIC-20 project the bars are off
    m_w->setProjectMachine(c64::MachineType::VIC20, "");
    QVERIFY(!bbar->isEnabled());
    QVERIFY(bbar->toolTip().contains("VIC-20"));
  }

  // ------------------------------------------------------------ hardware tests

  QString writeSuite() {
    {
      QFile f(m_tmp->filePath("p.prg"));
      if (!f.open(QIODevice::WriteOnly)) return {};
      f.write(QByteArray::fromHex("00c0010203"));
    }
    QFile f(m_tmp->filePath("fake.hwtest.json"));
    if (!f.open(QIODevice::WriteOnly)) return {};
    f.write(R"({ "name": "Fake suite", "tests": [
      { "name": "runs, writes and reads", "steps": [
        { "run": "p.prg" }, { "expectMemory": "$c000", "bytes": "01 ?? 03" },
        { "write": "$c100", "bytes": "aa bb" }, { "expectMemory": "$c100", "bytes": "aabb" },
        { "type": "run\n" }, { "waitScreen": "HI THERE", "row": 0, "timeout": 2000 }, { "reset": true } ] },
      { "name": "a wrong byte", "steps": [ { "expectMemory": "$c000", "bytes": "ff" } ] },
      { "name": "never comes", "steps": [ { "waitMemory": "$c200", "bytes": "55", "timeout": 300 } ] } ] })");
    return f.fileName();
  }

  void hardwareTestsOnUltimate() {
    setUp();
    m_w->confirmUltimateWrite = [] { return true; };
    // the screen shows HI THERE on row 0 (screen codes)
    const QByteArray hi = QByteArray::fromHex("0809201408051205");
    m_fake->memory.replace(0x0400, hi.size(), hi);
    const QString suite = writeSuite();
    QVERIFY(!suite.isEmpty());
    HardwareTestsPanel* panel = m_w->hardwareTests();
    QVERIFY(panel);
    panel->setFile(suite);
    panel->setTarget(HardwareTestsPanel::TargetKind::Ultimate);
    panel->setBuildFirst(false);
    QSignalSpy done(panel, &HardwareTestsPanel::runFinished);
    QVERIFY(panel->run());
    QTRY_COMPARE_WITH_TIMEOUT(done.count(), 1, 15000);
    QCOMPARE(done.first().at(0).toInt(), 1);
    QCOMPARE(done.first().at(1).toInt(), 2);
    QCOMPARE(panel->results()->topLevelItemCount(), 3);
    QVERIFY(panel->results()->topLevelItem(0)->text(1).contains("passed"));
    QVERIFY2(panel->results()->topLevelItem(1)->text(3).contains("found 01"),
             qPrintable(panel->results()->topLevelItem(1)->text(3)));
    QVERIFY(panel->results()->topLevelItem(2)->text(3).contains("not there after 300 ms"));
    QCOMPARE(m_fake->memory.mid(0xc100, 2), QByteArray::fromHex("aabb"));
    QCOMPARE(m_fake->memory.mid(0x0277, 4), QByteArray("RUN\r"));
    QVERIFY(m_fake->last("/v1/machine:reset"));
    QFile junit(panel->lastJUnitPath());
    QVERIFY(junit.open(QIODevice::ReadOnly));
    const QString xml = QString::fromUtf8(junit.readAll());
    QVERIFY2(xml.contains("tests=\"3\" failures=\"2\""), qPrintable(xml));
    QVERIFY(xml.contains("Ultimate at http://127.0.0.1"));
    QVERIFY(outputText(m_w.get()).contains("1 passed, 2 failed"));
    // a broken file says why, and nothing runs
    QFile bad(m_tmp->filePath("bad.hwtest.json"));
    QVERIFY(bad.open(QIODevice::WriteOnly));
    bad.write("{ \"tests\": [ { \"steps\": [ { \"jump\": 1 } ] } ] }");
    bad.close();
    panel->setFile(bad.fileName());
    QVERIFY(!panel->run());
    QVERIFY(panel->summary()->text().contains("needs exactly one of"));
    // the project folder's test files are listed
    panel->setFolder(m_tmp->path());
    auto* combo = panel->findChild<QComboBox*>("comboHardwareTestFile");
    QCOMPARE(combo->count(), 2);
  }

  void hardwareTestsFromTheCli() {
    const QString suite = writeSuite();
    QVERIFY(!suite.isEmpty());
    const QByteArray hi = QByteArray::fromHex("0809201408051205");
    m_fake->memory.replace(0x0400, hi.size(), hi);
    QProcess cli;
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.insert("C64W_SETTINGS_NAME", "C64Wizard CLI Tests");
    env.insert("C64W_ULTIMATE_PASSWORD_STORE", "settings");
    cli.setProcessEnvironment(env);
    cli.setProcessChannelMode(QProcess::MergedChannels);
    const QString junit = m_tmp->filePath("cli-junit.xml");
    cli.start(C64W_CLI, {"--hwtest", suite, "--host", m_fake->host(), "--junit", junit});
    QTRY_VERIFY_WITH_TIMEOUT(cli.state() == QProcess::NotRunning, 20000);
    const QString out = QString::fromUtf8(cli.readAll());
    QCOMPARE(cli.exitCode(), 1);
    QVERIFY2(out.contains("1 passed, 2 failed"), qPrintable(out));
    QVERIFY(out.contains("FAIL expectMemory $c000 ff"));
    QVERIFY(QFileInfo::exists(junit));
    QVERIFY(m_fake->last("/v1/runners:run_prg"));
    QProcess usage;
    usage.start(C64W_CLI, {"--hwtest"});
    usage.waitForFinished(10000);
    QCOMPARE(usage.exitCode(), 2);
  }

  void hardwareTestsSampleInVice() {
    if (qEnvironmentVariable("C64W_VICE_TESTS") != "1") QSKIP("set C64W_VICE_TESTS=1 to run the sample's tests in VICE");
    if (!haveKickAss()) QSKIP("Kick Assembler / Java not found");
    const ToolPaths t = ToolPaths::load();
    if (t.vice.isEmpty() || !QFileInfo::exists(t.vice)) QSKIP("VICE not installed");
    const QString proj = m_w->openSampleProject("HardwareTests");
    QVERIFY(!proj.isEmpty());
    HardwareTestsPanel* panel = m_w->hardwareTests();
    const QString suite = QFileInfo(proj).absolutePath() + "/HardwareTests.hwtest.json";
    auto* combo = panel->findChild<QComboBox*>("comboHardwareTestFile");
    QCOMPARE(combo->currentData().toString(), suite);   // found in the project folder
    panel->setTarget(HardwareTestsPanel::TargetKind::Vice);
    panel->setBuildFirst(true);
    QSignalSpy done(panel, &HardwareTestsPanel::runFinished);
    QVERIFY(panel->run());
    QTRY_COMPARE_WITH_TIMEOUT(done.count(), 1, 120000);
    QVERIFY2(done.first().at(0).toInt() == 3 && done.first().at(1).toInt() == 0, qPrintable(outputText(m_w.get())));
    // and from the command line
    QProcess cli;
    cli.setProcessChannelMode(QProcess::MergedChannels);
    cli.start(C64W_CLI, {"--hwtest", suite, "--target", "vice", "--vice", t.vice});
    QTRY_VERIFY_WITH_TIMEOUT(cli.state() == QProcess::NotRunning, 120000);
    const QString out = QString::fromUtf8(cli.readAll());
    QVERIFY2(cli.exitCode() == 0 && out.contains("3 passed, 0 failed"), qPrintable(out));
  }

private:
  std::unique_ptr<QTemporaryDir> m_tmp;
  std::unique_ptr<FakeUltimate> m_fake;
  std::unique_ptr<MainWindow> m_w;
};

QTEST_MAIN(UltimateGuiTests)
#include "test_ultimate_gui.moc"
