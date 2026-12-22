// GUI tests of TAP images in the media manager, inside the real MainWindow, offscreen: the file
// list, the tape panel (timeline, pulse histogram, blocks), editing and saving (a clean
// standard tape; a warning when turbo or damaged blocks would be lost), Edit Bytes, Run,
// conversions, New File, and the TapeDemo sample built to a TAP. With C64W_VICE_TESTS=1 the
// built tape boots in VICE with the tape traps on and off, and the monitor checks that the
// second file was loaded from the tape and ran. C64W_SCREENSHOT_DIR saves screenshots.

#include "ByteEditor.hpp"
#include "DebugSession.hpp"
#include "HexView.hpp"
#include "MainWindow.hpp"
#include "MediaEditor.hpp"
#include "TapeView.hpp"
#include "FileTypes.hpp"
#include "ToolPaths.hpp"

#include "c64core/Media.hpp"
#include "c64core/Tape.hpp"

#include <QAction>
#include <QApplication>
#include <QDir>
#include <QEnterEvent>
#include <QFile>
#include <QFileInfo>
#include <QGroupBox>
#include <QLabel>
#include <QLineEdit>
#include <QMap>
#include <QPlainTextEdit>
#include <QRegularExpression>
#include <QSettings>
#include <QTabWidget>
#include <QTemporaryDir>
#include <QTest>
#include <QTreeWidget>
#include <QUndoStack>

#include <memory>

namespace {

c64::Bytes readBytes(const QString& path) {
  QFile f(path);
  if (!f.open(QIODevice::ReadOnly)) return {};
  const QByteArray b = f.readAll();
  return c64::Bytes(b.begin(), b.end());
}

bool writeBytes(const QString& path, const c64::Bytes& b) {
  QFile f(path);
  return f.open(QIODevice::WriteOnly | QIODevice::Truncate) &&
         f.write(reinterpret_cast<const char*>(b.data()), static_cast<qint64>(b.size())) == static_cast<qint64>(b.size());
}

c64::Bytes pattern(std::size_t n, int seed) {
  c64::Bytes b(n);
  for (std::size_t i = 0; i < n; ++i) b[i] = static_cast<std::uint8_t>(seed + i * 13);
  return b;
}

std::vector<c64::TapeProgram> twoFiles() {
  return {{c64::asciiToPetsciiName("FIRST"), c64::CbmFileType::PRG, 0x0801, pattern(600, 1)},
          {c64::asciiToPetsciiName("SECOND"), c64::CbmFileType::PRG, 0xc000, pattern(200, 2)}};
}

c64::TapeContents decodeFile(const QString& path) {
  auto tap = c64::Tap::parse(readBytes(path));
  return tap ? c64::decodeTape(*tap) : c64::TapeContents{};
}

QString outputText(MainWindow& w) {
  QString text;
  for (auto* e : w.findChildren<QPlainTextEdit*>()) text += e->toPlainText() + "\n";
  return text;
}

int labelAddress(const QString& vsFile, const QString& label) {
  QFile f(vsFile);
  if (!f.open(QIODevice::ReadOnly)) return -1;
  static const QRegularExpression re("^al C:([0-9a-fA-F]+) \\.(\\S+)$");
  for (const QString& line : QString::fromUtf8(f.readAll()).split('\n')) {
    const auto m = re.match(line.trimmed());
    if (m.hasMatch() && m.captured(2) == label) return m.captured(1).toInt(nullptr, 16);
  }
  return -1;
}

QMap<QString, QRect> layoutOf(QWidget* editor) {
  QMap<QString, QRect> m;
  int n = 0;
  for (QWidget* w : editor->findChildren<QWidget*>())
    if (w->isVisible())
      m.insert(QString("%1#%2#%3").arg(w->metaObject()->className()).arg(w->objectName()).arg(n++),
               QRect(w->mapTo(editor, QPoint(0, 0)), w->size()));
  return m;
}

}  // namespace

class TapeGuiTests : public QObject {
  Q_OBJECT

private slots:
  void initTestCase();
  void init();
  void cleanup();

  void tapOpensWithFilesAndTapePanel();
  void selectingFilesAndBlocksHighlightsTheTimeline();
  void editSaveAndReloadWritesAStandardTape();
  void damagedTapeShowsErrorsAndWarnsBeforeSaving();
  void editBytesOfAFileOnTheTape();
  void runTapeAndRunFile();
  void newFileConversionsAndOpening();
  void layoutDoesNotMoveOnHover();
  void tapeDemoBuildsToATapeAndBootsInVice();
  void screenshots();

private:
  MediaEditor* open(const QString& path);
  QString makeTap(const std::vector<c64::TapeProgram>& files, const QString& name = "test.tap");
  std::unique_ptr<MainWindow> m_w;
  std::unique_ptr<QTemporaryDir> m_tmp;
  QStringList m_started;
};

void TapeGuiTests::initTestCase() {
  QCoreApplication::setOrganizationName("C64Wizard");
  QCoreApplication::setApplicationName("C64Wizard GUI Tests");
  QSettings().clear();
}

void TapeGuiTests::init() {
  m_tmp = std::make_unique<QTemporaryDir>();
  QVERIFY(m_tmp->isValid());
  qputenv("C64W_SAMPLES_HOME", m_tmp->filePath("samples").toLocal8Bit());
  m_started.clear();
  m_w = std::make_unique<MainWindow>();
  m_w->startDetached = [this](const QString& program, const QStringList& args, const QString&) {
    m_started << program + " " + args.join(' ');
    return true;
  };
  m_w->resize(1300, 850);
  m_w->show();
  m_w->activateWindow();
  QVERIFY(QTest::qWaitForWindowActive(m_w.get()));
}

void TapeGuiTests::cleanup() {
  m_w.reset();
  m_tmp.reset();
}

QString TapeGuiTests::makeTap(const std::vector<c64::TapeProgram>& files, const QString& name) {
  const QString path = m_tmp->filePath(name);
  return writeBytes(path, c64::encodeTape(files).serialize()) ? path : QString();
}

MediaEditor* TapeGuiTests::open(const QString& path) {
  m_w->openFile(path);
  QApplication::processEvents();
  auto* tabs = m_w->findChild<QTabWidget*>();
  return tabs ? qobject_cast<MediaEditor*>(tabs->currentWidget()) : nullptr;
}

void TapeGuiTests::tapOpensWithFilesAndTapePanel() {
  MediaEditor* e = open(makeTap(twoFiles()));
  QVERIFY(e);
  QVERIFY(e->isTap());
  QVERIFY(e->isTape());
  QCOMPARE(e->entryCount(), 2);
  QCOMPARE(e->entryName(0), QString("FIRST"));
  QCOMPARE(e->entryName(1), QString("SECOND"));
  QCOMPARE(*e->entryData(1), (c64::Prg{0xc000, pattern(200, 2)}.serialize()));
  QVERIFY(e->findChild<QGroupBox*>("TapeBox")->isVisible());
  QVERIFY(!e->sectorMap()->isVisible());
  // every block: two files, each a header and data, each twice, and pauses
  const auto& t = e->tapeContents();
  QCOMPARE(e->tapeBlockList()->topLevelItemCount(), static_cast<int>(t.blocks.size()));
  QCOMPARE(int(t.files.size()), 2);
  QCOMPARE(e->tapeBlockList()->topLevelItem(0)->text(0), QString("0:00"));
  QVERIFY2(e->tapeBlockList()->topLevelItem(0)->text(1).startsWith("Header (program) \"FIRST\" $0801-$0a59"),
           qPrintable(e->tapeBlockList()->topLevelItem(0)->text(1)));
  QVERIFY(e->tapeBlockList()->topLevelItem(1)->text(1).contains("(repeat)"));
  const QString format = e->findChild<QLabel*>("labelFormat")->text();
  QVERIFY2(format.contains("TAP version 1, PAL") && format.contains("2 files") && format.contains("all checksums ok"),
           qPrintable(format));
  QVERIFY(!e->findChild<QLineEdit*>("editDiskName")->isEnabled());   // TAP files have no tape name
  QCOMPARE(e->action("actionRunDisk")->text(), QString("Run Tape"));
  QCOMPARE(e->action("actionConvert")->text(), QString("Save as T64…"));
  QVERIFY(!e->action("actionValidate")->isEnabled());
  // the histogram holds the three KERNAL pulse lengths and nothing else
  const auto& h = e->tapeMap()->histogram();
  QVERIFY(h[0x30] > 50000);
  QVERIFY(h[0x42] > 0 && h[0x56] > 0);
  quint64 others = 0;
  for (int i = 0; i < TapeMap::kBins; ++i)
    if (i != 0x30 && i != 0x42 && i != 0x56) others += h[static_cast<std::size_t>(i)];
  QCOMPARE(others, quint64(0));
  QVERIFY(!e->isDirty());
}

void TapeGuiTests::selectingFilesAndBlocksHighlightsTheTimeline() {
  MediaEditor* e = open(makeTap(twoFiles()));
  QVERIFY(e);
  e->selectRows({1});
  const QList<int> blocks = e->blocksOfRow(1);
  QCOMPARE(blocks.size(), 4);   // header, repeat, data, repeat
  QCOMPARE(e->tapeMap()->highlight(), blocks);
  for (int b : blocks) QVERIFY(e->tapeContents().blocks[static_cast<std::size_t>(b)].kind != c64::TapeBlock::Kind::Pause);
  QCOMPARE(e->tapeContents().blocks[static_cast<std::size_t>(blocks[0])].kind, c64::TapeBlock::Kind::Header);
  // a click in the timeline selects that block in the list
  const int target = blocks[2];
  QTest::mouseClick(e->tapeMap(), Qt::LeftButton, {}, e->tapeMap()->blockCenter(target));
  QVERIFY(e->tapeBlockList()->currentItem());
  QCOMPARE(e->tapeBlockList()->currentItem()->data(0, Qt::UserRole).toInt(), target);
  QCOMPARE(e->tapeMap()->highlight(), (QList<int>{target}));
  QCOMPARE(e->tapeMap()->blockAt(e->tapeMap()->blockCenter(target)), target);
}

void TapeGuiTests::editSaveAndReloadWritesAStandardTape() {
  const QString path = makeTap(twoFiles());
  MediaEditor* e = open(path);
  QVERIFY(e);
  const int blocksBefore = e->tapeBlockList()->topLevelItemCount();
  // add a program, rename, move, delete, each one undo step
  const QString prg = m_tmp->filePath("extra.prg");
  QVERIFY(writeBytes(prg, c64::Prg{0x2000, pattern(300, 5)}.serialize()));
  e->chooseFilesToAdd = [&] { return QStringList{prg}; };
  e->action("actionAddFiles")->trigger();
  QCOMPARE(e->entryCount(), 3);
  QCOMPARE(e->entryName(2), QString("EXTRA"));
  QVERIFY(e->isDirty());
  QVERIFY(e->tapeBlockList()->topLevelItemCount() > blocksBefore);   // the panel shows the tape as it will be
  QCOMPARE(int(e->tapeContents().files.size()), 3);
  e->selectRows({2});
  QVERIFY(e->renameSelected("EXTRA CODE"));
  QVERIFY(e->moveSelected(true));
  QCOMPARE(e->entryName(1), QString("EXTRA CODE"));
  e->selectRows({0});
  QVERIFY(e->deleteSelected());
  QCOMPARE(e->entryCount(), 2);
  e->undoStack()->undo();
  QCOMPARE(e->entryCount(), 3);
  e->undoStack()->redo();
  QCOMPARE(e->entryCount(), 2);
  e->confirmLossySave = [](const QString&) {
    QTest::qFail("a clean tape needs no warning", __FILE__, __LINE__);
    return false;
  };
  QString error;
  QVERIFY2(e->save(&error), qPrintable(error));
  QVERIFY(!e->isDirty());
  const auto t = decodeFile(path);
  QVERIFY(t.standardOnly());
  QCOMPARE(int(t.files.size()), 2);
  QCOMPARE(QString::fromStdString(c64::petsciiNameToAscii(t.files[0].name)), QString("EXTRA CODE"));
  QCOMPARE(t.files[0].startAddress, std::uint16_t(0x2000));
  QCOMPARE(t.files[0].headerType, std::uint8_t(3));
  QCOMPARE(t.files[0].data, pattern(300, 5));
  QCOMPARE(t.files[1].data, pattern(200, 2));
  // reopening shows the same
  e->loadFile(path);
  QCOMPARE(e->entryCount(), 2);
  QCOMPARE(e->entryName(0), QString("EXTRA CODE"));
}

void TapeGuiTests::damagedTapeShowsErrorsAndWarnsBeforeSaving() {
  c64::Tap tap = c64::encodeTape(twoFiles());
  const auto clean = c64::decodeTape(tap);
  // a turbo loader's pulses after the first file, and a bad bit in both copies of SECOND's data
  std::size_t pauseAt = 0;
  for (const auto& b : clean.blocks)
    if (b.kind == c64::TapeBlock::Kind::Pause) {
      pauseAt = b.firstPulse + 1;
      break;
    }
  QVERIFY(pauseAt > 0);
  auto flip = [&](const c64::TapeBlock& b) {
    std::size_t at = b.firstPulse;
    while (c64::classifyPulse(tap.pulses[at]) == c64::Pulse::Short) ++at;
    at += 20 * 12 + 2;
    std::swap(tap.pulses[at], tap.pulses[at + 1]);
  };
  const auto& f2 = clean.files[1];
  flip(clean.blocks[static_cast<std::size_t>(f2.dataBlock)]);
  flip(clean.blocks[static_cast<std::size_t>(f2.dataBlock) + 1]);
  std::vector<std::uint32_t> turbo(3000, 0x1c * 8);
  tap.pulses.insert(tap.pulses.begin() + static_cast<std::ptrdiff_t>(pauseAt), turbo.begin(), turbo.end());
  tap.pulses.insert(tap.pulses.begin() + static_cast<std::ptrdiff_t>(pauseAt + turbo.size()), 1000000u);
  const QString path = m_tmp->filePath("damaged.tap");
  QVERIFY(writeBytes(path, tap.serialize()));
  const c64::Bytes original = readBytes(path);

  MediaEditor* e = open(path);
  QVERIFY(e);
  QCOMPARE(e->entryCount(), 2);
  const auto& t = e->tapeContents();
  QCOMPARE(t.unknownBlocks, 1);
  QCOMPARE(t.damagedBlocks, 2);
  const QString format = e->findChild<QLabel*>("labelFormat")->text();
  QVERIFY2(format.contains("1 file damaged") && format.contains("2 blocks with checksum errors") &&
               format.contains("1 unknown (turbo) block, 3000 pulses"),
           qPrintable(format));
  // SECOND is red, with the problem as its tooltip
  auto* row = e->directoryList()->topLevelItem(1);
  QCOMPARE(row->foreground(1).color(), QColor(0xe0, 0x3a, 0x3a));
  QVERIFY(row->toolTip(1).contains("checksum error"));
  bool sawUnknown = false;
  for (int i = 0; i < e->tapeBlockList()->topLevelItemCount(); ++i)
    sawUnknown = sawUnknown || e->tapeBlockList()->topLevelItem(i)->text(1) == "Unknown block (turbo or noise), 3000 pulses";
  QVERIFY(sawUnknown);

  // saving asks first: no keeps the file and the changes
  e->selectRows({0});
  QVERIFY(e->renameSelected("FIRST AGAIN"));
  QString asked;
  e->confirmLossySave = [&](const QString& what) {
    asked = what;
    return false;
  };
  QString error;
  QVERIFY(!e->save(&error));
  QVERIFY(asked.contains("1 block the KERNAL can't read") && asked.contains("2 blocks have checksum errors"));
  QVERIFY(error.contains("not saved"));
  QVERIFY(e->isDirty());
  QCOMPARE(readBytes(path), original);
  // yes writes a clean tape
  e->confirmLossySave = [](const QString&) { return true; };
  QVERIFY2(e->save(&error), qPrintable(error));
  const auto saved = decodeFile(path);
  QVERIFY(saved.standardOnly());
  QCOMPARE(int(saved.files.size()), 2);
  QCOMPARE(QString::fromStdString(c64::petsciiNameToAscii(saved.files[0].name)), QString("FIRST AGAIN"));
  QVERIFY(e->tapeContents().standardOnly());
}

void TapeGuiTests::editBytesOfAFileOnTheTape() {
  const QString path = makeTap(twoFiles());
  MediaEditor* e = open(path);
  QVERIFY(e);
  e->selectRows({1});
  QVERIFY(e->action("actionEditBytes")->isEnabled());
  e->action("actionEditBytes")->trigger();
  QApplication::processEvents();
  ByteEditor* b = m_w->currentByteEditor();
  QVERIFY(b);
  QVERIFY(b->isEmbedded());
  QCOMPARE(b->view()->data().left(2), QByteArray::fromHex("00c0"));
  QVERIFY(b->view()->prgAddresses());
  b->view()->setCursor(2);
  QTest::keyClicks(b->view(), "EA");
  QString error;
  QVERIFY2(b->save(&error), qPrintable(error));
  QVERIFY(e->isDirty());
  QCOMPARE(e->entryData(1)->at(2), std::uint8_t(0xea));
  QVERIFY2(e->save(&error), qPrintable(error));
  const auto t = decodeFile(path);
  QCOMPARE(t.files[1].data[0], std::uint8_t(0xea));
  QCOMPARE(t.files[1].data.size(), std::size_t(200));
}

void TapeGuiTests::runTapeAndRunFile() {
  if (ToolPaths::load().vice.isEmpty() || !QFileInfo::exists(ToolPaths::load().vice)) QSKIP("VICE not installed");
  const QString path = makeTap(twoFiles());
  MediaEditor* e = open(path);
  QVERIFY(e);
  e->action("actionRunDisk")->trigger();
  QCOMPARE(m_started.size(), 1);
  QVERIFY2(m_started[0].contains("-autostart " + path), qPrintable(m_started[0]));
  // the first file: the tape itself
  e->selectRows({0});
  e->action("actionRunFile")->trigger();
  QCOMPARE(m_started.size(), 2);
  QVERIFY2(m_started[1].endsWith("-autostart " + path), qPrintable(m_started[1]));
  // another file: a tape with only that file
  e->selectRows({1});
  e->action("actionRunFile")->trigger();
  QCOMPARE(m_started.size(), 3);
  const auto m = QRegularExpression("-autostart (.+\\.tap)$").match(m_started[2]);
  QVERIFY2(m.hasMatch(), qPrintable(m_started[2]));
  QVERIFY(m.captured(1) != path);
  const auto single = decodeFile(m.captured(1));
  QCOMPARE(int(single.files.size()), 1);
  QCOMPARE(QString::fromStdString(c64::petsciiNameToAscii(single.files[0].name)), QString("SECOND"));
}

void TapeGuiTests::newFileConversionsAndOpening() {
  // File > New File > Datasette tape: a blank tape, then add a program
  const QString blank = m_tmp->filePath("blank.tap");
  QString error;
  QCOMPARE(m_w->createNewFile(blank, &error), blank);
  auto t0 = c64::Tap::parse(readBytes(blank));
  QVERIFY(t0);
  QVERIFY(t0->pulses.empty());
  MediaEditor* e = open(blank);
  QVERIFY(e);
  QCOMPARE(e->entryCount(), 0);
  QVERIFY(!e->action("actionRunDisk")->isEnabled());
  const QString prg = m_tmp->filePath("hello.prg");
  QVERIFY(writeBytes(prg, c64::Prg{0x0801, pattern(40, 9)}.serialize()));
  QCOMPARE(e->addFiles({prg}), 1);
  QVERIFY(e->save(&error));
  QCOMPARE(int(decodeFile(blank).files.size()), 1);
  QCOMPARE(decodeFile(blank).files[0].headerType, std::uint8_t(1));   // at $0801: relocatable

  // TAP -> T64
  const QString t64Path = m_tmp->filePath("copy.t64");
  e->chooseConvertPath = [&](const QString& suggested) {
    [&] { QVERIFY(suggested.endsWith("blank.t64")); }();
    return t64Path;
  };
  e->action("actionConvert")->trigger();
  auto t64 = c64::T64::parse(readBytes(t64Path));
  QVERIFY(t64);
  QCOMPARE(t64->entries.size(), std::size_t(1));
  QCOMPARE(t64->entries[0].data, pattern(40, 9));

  // a disk -> TAP, and the TAP opens from the tree / Open File like any image
  c64::CbmDisk d = c64::CbmDisk::create("DISK", "01");
  d.writeFile("ONE", c64::Prg{0x1000, pattern(500, 3)}.serialize());
  d.writeFile("TWO", c64::Prg{0x0801, pattern(80, 4)}.serialize());
  const QString diskPath = m_tmp->filePath("disk.d64");
  QVERIFY(writeBytes(diskPath, d.serialize()));
  MediaEditor* de = open(diskPath);
  QVERIFY(de);
  QCOMPARE(de->action("actionConvert")->text(), QString("Save as Tape…"));
  const QString tapPath = m_tmp->filePath("fromdisk.tap");
  de->chooseConvertPath = [&](const QString&) { return tapPath; };
  de->action("actionConvert")->trigger();
  const auto fromDisk = decodeFile(tapPath);
  QCOMPARE(int(fromDisk.files.size()), 2);
  QCOMPARE(fromDisk.files[0].startAddress, std::uint16_t(0x1000));
  QCOMPARE(fromDisk.files[0].data, pattern(500, 3));
  MediaEditor* opened = open(tapPath);
  QVERIFY(opened && opened->isTap());
  QCOMPARE(opened->entryCount(), 2);
  QVERIFY(filetypes::isDiskOrTape("x.TAP"));
}

void TapeGuiTests::layoutDoesNotMoveOnHover() {
  MediaEditor* e = open(makeTap(twoFiles()));
  QVERIFY(e);
  QApplication::processEvents();
  const auto before = layoutOf(e);
  for (QWidget* t : QList<QWidget*>{e->tapeMap(), e->tapeBlockList()->viewport(), e->directoryList()->viewport()})
    for (int i = 0; i < 12; ++i) QTest::mouseMove(t, QPoint(t->width() * i / 12 + 1, t->height() * ((i * 5) % 12) / 12 + 1));
  for (QWidget* w : e->findChildren<QWidget*>()) {
    QEnterEvent enter(QPointF(1, 1), w->mapTo(w->window(), QPointF(1, 1)), w->mapToGlobal(QPointF(1, 1)));
    QApplication::sendEvent(w, &enter);
    QEvent leave(QEvent::Leave);
    QApplication::sendEvent(w, &leave);
  }
  e->selectRows({1});
  QTest::mouseClick(e->tapeMap(), Qt::LeftButton, {}, e->tapeMap()->blockCenter(3));
  QApplication::processEvents();
  QCOMPARE(layoutOf(e), before);
}

void TapeGuiTests::tapeDemoBuildsToATapeAndBootsInVice() {
  const ToolPaths tools = ToolPaths::load();
  if (tools.kickAssJar.isEmpty() || !QFileInfo::exists(tools.kickAssJar)) QSKIP("Kick Assembler not found");
  if (tools.vice.isEmpty() || !QFileInfo::exists(tools.vice)) QSKIP("VICE not installed");
  const QString proj = m_w->openSampleProject("TapeDemo");
  QVERIFY(!proj.isEmpty());
  const QString dir = QFileInfo(proj).absolutePath();
  const QString tapePath = QDir(dir).filePath("build/tapedemo.tap");
  QVERIFY(!QFileInfo::exists(tapePath));

  // Cmd+R: build, record the tape, start VICE with it
  m_w->findChild<QAction*>("actionBuildAndRun")->trigger();
  QTRY_VERIFY2_WITH_TIMEOUT(!m_started.isEmpty(), qPrintable(outputText(*m_w)), 60000);
  QVERIFY2(m_started[0].contains("-autostart " + tapePath), qPrintable(m_started[0]));
  const auto t = decodeFile(tapePath);
  QVERIFY(t.standardOnly());
  QCOMPARE(int(t.files.size()), 2);
  QCOMPARE(QString::fromStdString(c64::petsciiNameToAscii(t.files[0].name)), QString("TAPEDEMO"));
  QCOMPARE(QString::fromStdString(c64::petsciiNameToAscii(t.files[1].name)), QString("PART2"));
  QCOMPARE(c64::Prg({t.files[0].startAddress, t.files[0].data}).serialize(), readBytes(QDir(dir).filePath("build/main.prg")));
  QCOMPARE(c64::Prg({t.files[1].startAddress, t.files[1].data}).serialize(), readBytes(QDir(dir).filePath("build/part2.prg")));
  QVERIFY2(outputText(*m_w).contains("Wrote " + tapePath + " (TAPEDEMO, PART2)"), qPrintable(outputText(*m_w)));
  MediaEditor* e = open(tapePath);
  QVERIFY(e && e->isTap());
  QCOMPARE(e->entryCount(), 2);

  if (qEnvironmentVariable("C64W_VICE_TESTS") != "1") return;
  // boot it for real: VICE's fast tape traps on, then off (the KERNAL reads the pulses)
  const QString x64sc = qEnvironmentVariableIsEmpty("C64W_X64SC") ? "/Applications/vice-arm64-gtk3-3.10/bin/x64sc"
                                                                  : qEnvironmentVariable("C64W_X64SC");
  const int done = labelAddress(QDir(dir).filePath("build/main.vs"), "part2Done");
  QVERIFY(done > 0xC000);
  for (const QStringList& mode : {QStringList{"-trapdevice1"}, QStringList{"+trapdevice1"}}) {
    DebugSession s;
    QStringList messages;
    QList<quint16> stops;
    connect(&s, &DebugSession::message, this, [&](const QString& m) { messages << m; });
    connect(&s, &DebugSession::stoppedAt, this, [&](quint16 pc) { stops << pc; });
    s.setExtraArguments(QStringList{"-warp", "-autostart-warp"} + mode);
    DebugSession::Breakpoint bp;
    bp.address = done;
    QVERIFY(s.start(x64sc, tapePath, QDir(dir).filePath("build/main.vs"), {}, {bp}));
    QTRY_VERIFY2_WITH_TIMEOUT(!stops.isEmpty(), qPrintable(mode.join(' ') + "\n" + messages.join('\n')), 120000);
    QCOMPARE(int(stops.last()), done);
    int marker = -1;
    s.readMemory(0x02, 0x02, [&](const QByteArray& b) { marker = b.isEmpty() ? -2 : static_cast<quint8>(b[0]); });
    QTRY_VERIFY_WITH_TIMEOUT(marker != -1, 5000);
    QCOMPARE(marker, 0x42);
    s.stop();
    QTRY_VERIFY_WITH_TIMEOUT(s.state() == DebugSession::State::Idle, 10000);
  }
}

void TapeGuiTests::screenshots() {
  const QString dir = qEnvironmentVariable("C64W_SCREENSHOT_DIR");
  const QString source = qEnvironmentVariable("C64W_SCREENSHOT_TAP");
  if (dir.isEmpty() || source.isEmpty()) QSKIP("C64W_SCREENSHOT_DIR / C64W_SCREENSHOT_TAP not set");
  const QString copy = m_tmp->filePath(QFileInfo(source).fileName());
  QVERIFY(QFile::copy(source, copy));
  MediaEditor* e = open(copy);
  QVERIFY(e);
  e->selectRows({1});
  QTest::qWait(300);
  QVERIFY(m_w->grab().save(QDir(dir).filePath("tap-01-tape.png")));

  // a damaged tape with a turbo block
  c64::Tap tap = c64::encodeTape(twoFiles());
  const auto clean = c64::decodeTape(tap);
  std::size_t at = clean.blocks[static_cast<std::size_t>(clean.files[1].dataBlock)].firstPulse;
  while (c64::classifyPulse(tap.pulses[at]) == c64::Pulse::Short) ++at;
  std::swap(tap.pulses[at + 20 * 12 + 2], tap.pulses[at + 20 * 12 + 3]);
  std::size_t pauseAt = 0;
  for (const auto& b : clean.blocks)
    if (b.kind == c64::TapeBlock::Kind::Pause) {
      pauseAt = b.firstPulse + 1;
      break;
    }
  std::vector<std::uint32_t> turbo;
  for (int i = 0; i < 40000; ++i) turbo.push_back(i % 9 < 4 ? 0x1a * 8 : 0x28 * 8);
  tap.pulses.insert(tap.pulses.begin() + static_cast<std::ptrdiff_t>(pauseAt), turbo.begin(), turbo.end());
  const QString damaged = m_tmp->filePath("turbo.tap");
  QVERIFY(writeBytes(damaged, tap.serialize()));
  MediaEditor* d = open(damaged);
  QVERIFY(d);
  QTest::qWait(300);
  QVERIFY(m_w->grab().save(QDir(dir).filePath("tap-02-turbo-and-checksum-error.png")));
}

QTEST_MAIN(TapeGuiTests)
#include "test_tape_gui.moc"
