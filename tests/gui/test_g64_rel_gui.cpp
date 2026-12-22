// GUI tests of G64 images and REL files in the media manager, inside the real MainWindow,
// offscreen: a G64 opens with its tracks and the GCR status of every sector, damaged and
// protected disks warn before a clean standard image is saved, Save as D64 / G64, New File;
// New REL File, the record editor (edit in the HexView, append, import, export), Edit Bytes of
// a REL file, and the RelDemo sample built to a D64. C64W_SCREENSHOT_DIR saves screenshots.

#include "ByteEditor.hpp"
#include "HexView.hpp"
#include "MainWindow.hpp"
#include "MediaEditor.hpp"
#include "RelEditor.hpp"
#include "FileTypes.hpp"
#include "ToolPaths.hpp"

#include "c64core/Gcr.hpp"
#include "c64core/Media.hpp"

#include <QAction>
#include <QApplication>
#include <QDialogButtonBox>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGroupBox>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSettings>
#include <QSpinBox>
#include <QTabWidget>
#include <QTemporaryDir>
#include <QTest>
#include <QTimer>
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

c64::CbmDisk sampleDisk() {
  c64::CbmDisk d = c64::CbmDisk::create("GCR DISK", "GC");
  d.writeFile("GAME", c64::Prg{0x0801, pattern(3000, 1)}.serialize());
  d.writeFile("NOTES", pattern(400, 2), c64::CbmFileType::SEQ);
  return d;
}

// the sector `sector` of a zone 3 track (1-17), as encodeG64 lays it out
std::size_t dataBlockAt(int sector) { return static_cast<std::size_t>(sector) * (5 + 10 + 9 + 5 + 325 + 8) + 5 + 10 + 9 + 5; }

void damageData(c64::G64& g, int track, int sector) {
  c64::Bytes& t = g.tracks[static_cast<std::size_t>(2 * (track - 1))];
  const auto at = t.begin() + static_cast<std::ptrdiff_t>(dataBlockAt(sector));
  c64::Bytes block = *c64::gcr::decode(c64::Bytes(at, at + 325));
  block[10] ^= 0xff;
  const c64::Bytes code = c64::gcr::encode(block);
  std::copy(code.begin(), code.end(), at);
}

QString outputText(MainWindow& w) {
  QString text;
  for (auto* e : w.findChildren<QPlainTextEdit*>()) text += e->toPlainText() + "\n";
  return text;
}

}  // namespace

class G64RelGuiTests : public QObject {
  Q_OBJECT

private slots:
  void initTestCase();
  void init();
  void cleanup();

  void g64OpensWithTracksAndGcrStatus();
  void damagedG64ShowsErrorsAndWarnsBeforeSaving();
  void saveAsD64AndG64AndNewFile();
  void newRelFileAndRecordEditor();
  void recordEditorImportExportAndAppend();
  void editBytesOfARelFile();
  void newRelDialogChecksTheSize();
  void relDemoBuildsToADisk();
  void screenshots();

private:
  MediaEditor* open(const QString& path);
  std::unique_ptr<MainWindow> m_w;
  std::unique_ptr<QTemporaryDir> m_tmp;
  QStringList m_started;
};

void G64RelGuiTests::initTestCase() {
  QCoreApplication::setOrganizationName("C64Wizard");
  QCoreApplication::setApplicationName("C64Wizard GUI Tests");
  QSettings().clear();
}

void G64RelGuiTests::init() {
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

void G64RelGuiTests::cleanup() {
  m_w.reset();
  m_tmp.reset();
}

MediaEditor* G64RelGuiTests::open(const QString& path) {
  m_w->openFile(path);
  QApplication::processEvents();
  auto* tabs = m_w->findChild<QTabWidget*>();
  return tabs ? qobject_cast<MediaEditor*>(tabs->currentWidget()) : nullptr;
}

// ---------------------------------------------------------------------- G64

void G64RelGuiTests::g64OpensWithTracksAndGcrStatus() {
  const QString path = m_tmp->filePath("disk.g64");
  QVERIFY(writeBytes(path, c64::encodeG64(sampleDisk())->serialize()));
  QVERIFY(filetypes::isDiskOrTape(path));
  MediaEditor* e = open(path);
  QVERIFY(e);
  QVERIFY(e->isG64());
  QCOMPARE(e->entryCount(), 2);
  QCOMPARE(e->entryName(0), QString("GAME"));
  QCOMPARE(*e->entryData(0), (c64::Prg{0x0801, pattern(3000, 1)}.serialize()));
  QVERIFY(e->findChild<QGroupBox*>("G64Box")->isVisible());
  QVERIFY(e->sectorMap()->isVisible());
  QCOMPARE(e->g64TrackList()->topLevelItemCount(), 35);
  auto* t1 = e->g64TrackList()->topLevelItem(0);
  QCOMPARE(t1->text(0), QString("1"));
  QCOMPARE(t1->text(1), QString("3"));
  QCOMPARE(t1->text(2), QString("7692"));
  QCOMPARE(t1->text(3), QString("21"));
  QCOMPARE(e->g64TrackList()->topLevelItem(34)->text(1), QString("0"));
  QCOMPARE(e->g64TrackList()->topLevelItem(34)->text(3), QString("17"));
  const QString format = e->findChild<QLabel*>("labelFormat")->text();
  QVERIFY2(format.contains("G64") && format.contains("standard GCR"), qPrintable(format));
  QVERIFY(e->sectorMap()->describe(18, 0).contains("GCR ok"));
  QVERIFY(e->action("actionSaveDisk")->isVisible());
  QCOMPARE(e->action("actionSaveDisk")->text(), QString("Save as D64…"));
  QVERIFY(e->action("actionNewRel")->isVisible());
  QVERIFY(!e->isDirty());
  // edit and save: a clean G64 again, no warning
  e->confirmLossySave = [](const QString&) {
    QTest::qFail("a standard G64 needs no warning", __FILE__, __LINE__);
    return false;
  };
  e->selectRows({1});
  QVERIFY(e->renameSelected("README"));
  QString error;
  QVERIFY2(e->save(&error), qPrintable(error));
  const auto back = c64::decodeG64(*c64::G64::parse(readBytes(path)));
  QVERIFY(back.standard());
  QVERIFY(back.disk->find("README"));
  QCOMPARE(back.disk->readFile("README"), pattern(400, 2));
  // Run Disk starts VICE with the G64
  if (!ToolPaths::load().vice.isEmpty() && QFileInfo::exists(ToolPaths::load().vice)) {
    e->action("actionRunDisk")->trigger();
    QCOMPARE(m_started.size(), 1);
    QVERIFY2(m_started[0].contains("-autostart " + path), qPrintable(m_started[0]));
  }
}

void G64RelGuiTests::damagedG64ShowsErrorsAndWarnsBeforeSaving() {
  c64::G64 g = *c64::encodeG64(sampleDisk());
  damageData(g, 1, 0);   // GAME's first block
  g.tracks[2 * 4 + 1] = g.tracks[2 * 4];   // data on half track 5.5
  const QString path = m_tmp->filePath("damaged.g64");
  QVERIFY(writeBytes(path, g.serialize()));
  MediaEditor* e = open(path);
  QVERIFY(e);
  QVERIFY(e->isG64());
  const auto& c = e->g64Contents();
  QCOMPARE(c.badSectors, 1);
  QCOMPARE(c.halfTracks, 1);
  QCOMPARE(c.status[0][0], c64::GcrStatus::DataChecksum);
  QVERIFY2(e->sectorMap()->describe(1, 0).contains("GCR: data checksum error"), qPrintable(e->sectorMap()->describe(1, 0)));
  QCOMPARE(e->g64TrackList()->topLevelItemCount(), 36);
  QCOMPARE(e->g64TrackList()->topLevelItem(0)->text(4), QString("1 bad sector"));
  QCOMPARE(e->g64TrackList()->topLevelItem(0)->foreground(0).color(), SectorMap::errorColor());
  QCOMPARE(e->g64TrackList()->topLevelItem(5)->text(0), QString("5.5"));
  QVERIFY(e->g64TrackList()->topLevelItem(5)->text(4).contains("half track"));
  const QString format = e->findChild<QLabel*>("labelFormat")->text();
  QVERIFY2(format.contains("1 sector(s) can't be read") && format.contains("track 5.5"), qPrintable(format));

  // saving warns; Cancel keeps the file as it was
  QString asked;
  e->confirmLossySave = [&](const QString& what) {
    asked = what;
    return false;
  };
  e->selectRows({1});
  QVERIFY(e->renameSelected("TEXT"));
  QString error;
  QVERIFY(!e->save(&error));
  QVERIFY2(asked.contains("can't be read") && asked.contains("half track"), qPrintable(asked));
  QCOMPARE(readBytes(path), g.serialize());
  QVERIFY(e->isDirty());
  // while edited, the map shows the disk as it will be written: every sector reads
  QCOMPARE(e->g64Contents().badSectors, 0);
  // Save writes a clean standard G64
  e->confirmLossySave = [](const QString&) { return true; };
  QVERIFY2(e->save(&error), qPrintable(error));
  const auto back = c64::decodeG64(*c64::G64::parse(readBytes(path)));
  QVERIFY(back.standard());
  QVERIFY(back.disk->find("TEXT"));
  QVERIFY(!e->isDirty());
  QCOMPARE(e->g64Contents().badSectors, 0);
}

void G64RelGuiTests::saveAsD64AndG64AndNewFile() {
  // D64 tab: Save as G64
  const c64::CbmDisk d = sampleDisk();
  const QString d64 = m_tmp->filePath("plain.d64");
  QVERIFY(writeBytes(d64, d.serialize()));
  MediaEditor* e = open(d64);
  QVERIFY(e && !e->isG64());
  QVERIFY(e->action("actionSaveDisk")->isVisible());
  QCOMPARE(e->action("actionSaveDisk")->text(), QString("Save as G64…"));
  QVERIFY(!e->findChild<QGroupBox*>("G64Box")->isVisible());
  const QString g64 = m_tmp->filePath("converted.g64");
  e->chooseConvertPath = [&](const QString& suggested) {
    [&] { QVERIFY(suggested.endsWith("plain.g64")); }();
    return g64;
  };
  e->action("actionSaveDisk")->trigger();
  QCOMPARE(readBytes(g64), c64::encodeG64(d)->serialize());

  // G64 tab: Save as D64 (clean: no warning)
  MediaEditor* g = open(g64);
  QVERIFY(g && g->isG64());
  const QString back = m_tmp->filePath("back.d64");
  g->chooseConvertPath = [&](const QString& suggested) {
    [&] { QVERIFY(suggested.endsWith("converted.d64")); }();
    return back;
  };
  g->confirmLossySave = [](const QString&) {
    QTest::qFail("no warning for a clean disk", __FILE__, __LINE__);
    return false;
  };
  g->action("actionSaveDisk")->trigger();
  QCOMPARE(readBytes(back), d.serialize());

  // a damaged G64 as D64: a warning, and the error codes go into the D64
  c64::G64 bad = *c64::encodeG64(d);
  damageData(bad, 2, 3);
  const QString badPath = m_tmp->filePath("bad.g64");
  QVERIFY(writeBytes(badPath, bad.serialize()));
  MediaEditor* b = open(badPath);
  QVERIFY(b);
  QString asked;
  b->confirmLossySave = [&](const QString& what) {
    asked = what;
    return true;
  };
  const QString badD64 = m_tmp->filePath("bad.d64");
  b->chooseConvertPath = [&](const QString&) { return badD64; };
  b->action("actionSaveDisk")->trigger();
  QVERIFY2(asked.contains("D64"), qPrintable(asked));
  const c64::Bytes written = readBytes(badD64);
  QCOMPARE(written.size(), std::size_t(c64::CbmDisk::kSize35Err));
  QCOMPARE(written[c64::CbmDisk::kSize35 + 21 + 3], std::uint8_t(0x05));   // 23 READ ERROR on 2/3

  // D81 tabs have no G64 conversion
  const QString d81 = m_tmp->filePath("big.d81");
  QVERIFY(writeBytes(d81, c64::CbmDisk::create(c64::DiskFormat::D81, "BIG", "01").serialize()));
  MediaEditor* e81 = open(d81);
  QVERIFY(e81);
  QVERIFY(!e81->action("actionSaveDisk")->isVisible());

  // File > New File > G64
  const QString fresh = m_tmp->filePath("new.g64");
  QString error;
  QCOMPARE(m_w->createNewFile(fresh, &error), fresh);
  const auto parsed = c64::G64::parse(readBytes(fresh));
  QVERIFY(parsed);
  const auto contents = c64::decodeG64(*parsed);
  QVERIFY(contents.standard());
  QCOMPARE(QString::fromStdString(contents.disk->diskName()), QString("NEW"));
  MediaEditor* n = open(fresh);
  QVERIFY(n && n->isG64());
  QCOMPARE(n->entryCount(), 0);
}

// ---------------------------------------------------------------------- REL

void G64RelGuiTests::newRelFileAndRecordEditor() {
  const QString path = m_tmp->filePath("rel.d64");
  QVERIFY(writeBytes(path, sampleDisk().serialize()));
  MediaEditor* e = open(path);
  QVERIFY(e);
  const int freeBefore = e->disk()->freeBlocks();
  e->askNewRel = [] { return std::optional<RelSpec>(RelSpec{"addresses", 32, 20}); };
  e->action("actionNewRel")->trigger();
  QCOMPARE(e->entryCount(), 3);
  QCOMPARE(e->entryName(2), QString("ADDRESSES"));
  QCOMPARE(e->entryType(2), c64::CbmFileType::REL);
  QCOMPARE(e->entryRecordLength(2), 32);
  QCOMPARE(e->selectedRows(), (QList<int>{2}));
  QCOMPARE(e->disk()->freeBlocks(), freeBefore - 4);   // 640 bytes: 3 data blocks + 1 side sector
  QCOMPARE(*e->entryData(2), c64::CbmDisk::emptyRecords(32, 20));
  QCOMPARE(e->directoryList()->topLevelItem(2)->text(2), QString("REL"));
  QVERIFY(e->action("actionRecords")->isEnabled());
  QVERIFY(e->action("actionEditBytes")->isEnabled());
  QVERIFY(!e->action("actionRunFile")->isEnabled());

  // the record editor: type into the HexView, the record keeps its length
  e->editRecords = [&](const QString& name, int length, const c64::Bytes& records) -> std::optional<c64::Bytes> {
    RelRecordDialog dialog(name, length, records, m_w.get());
    dialog.show();
    [&] {
      QCOMPARE(dialog.windowTitle(), QString("Records of \"ADDRESSES\""));
      QCOMPARE(dialog.recordCount(), 20);
      QCOMPARE(dialog.recordList()->topLevelItemCount(), 20);
      QCOMPARE(dialog.recordList()->topLevelItem(0)->text(0), QString("1"));
      QVERIFY(dialog.recordList()->topLevelItem(0)->text(1).startsWith("FF 00 00"));
      dialog.selectRecord(2);
      QCOMPARE(dialog.recordView()->data().size(), 32);
      dialog.recordView()->setColumn(HexView::Column::Hex);
      dialog.recordView()->setCursor(0);
      QTest::keyClicks(dialog.recordView(), "414243");
      QCOMPARE(dialog.record(2).size(), std::size_t(32));
      QCOMPARE(dialog.record(2)[0], std::uint8_t(0x41));
      QCOMPARE(dialog.record(2)[2], std::uint8_t(0x43));
      QVERIFY(dialog.recordList()->topLevelItem(2)->text(1).startsWith("41 42 43"));
      QCOMPARE(dialog.recordList()->topLevelItem(2)->data(2, Qt::UserRole).toString().left(3), QString("ABC"));
      dialog.recordView()->setColumn(HexView::Column::Text);
      dialog.recordView()->setCursor(3);
      QTest::keyClicks(dialog.recordView(), "xy");   // unshifted keys: PETSCII $58 $59
      QCOMPARE(dialog.record(2)[3], std::uint8_t('X'));
      QVERIFY(dialog.setRecord(19, c64::Bytes{'L', 'A', 'S', 'T'}));
      dialog.appendRecords(2);
      QCOMPARE(dialog.recordCount(), 22);
      QCOMPARE(dialog.currentRecord(), 20);
    }();
    return dialog.records();
  };
  e->action("actionRecords")->trigger();
  QCOMPARE(e->entryRecordLength(2), 32);
  const c64::Bytes now = *e->entryData(2);
  QCOMPARE(now.size(), std::size_t(22 * 32));
  QCOMPARE(now[2 * 32], std::uint8_t(0x41));
  QCOMPARE(now[2 * 32 + 4], std::uint8_t('Y'));
  QCOMPARE(now[19 * 32 + 3], std::uint8_t('T'));
  QCOMPARE(now[21 * 32], std::uint8_t(0xff));
  QCOMPARE(e->entryName(2), QString("ADDRESSES"));   // same place, same name
  QVERIFY(e->validateDisk(false).isEmpty());
  // one undo step each
  e->undoStack()->undo();
  QCOMPARE(*e->entryData(2), c64::CbmDisk::emptyRecords(32, 20));
  e->undoStack()->redo();
  QCOMPARE(e->entryData(2)->size(), std::size_t(22 * 32));
  // Cancel changes nothing
  e->editRecords = [](const QString&, int, const c64::Bytes&) { return std::optional<c64::Bytes>(); };
  const int steps = e->undoStack()->count();
  e->action("actionRecords")->trigger();
  QCOMPARE(e->undoStack()->count(), steps);

  // a name that exists is refused
  e->askNewRel = [] { return std::optional<RelSpec>(RelSpec{"GAME", 10, 1}); };
  e->action("actionNewRel")->trigger();
  QCOMPARE(e->entryCount(), 3);

  // saved: c1541-style layout on disk, deleting frees the side sector too
  QString error;
  QVERIFY2(e->save(&error), qPrintable(error));
  auto disk = c64::CbmDisk::parse(readBytes(path));
  QVERIFY(disk);
  const auto entry = disk->find("ADDRESSES");
  QVERIFY(entry);
  QCOMPARE(int(entry->recordLength), 32);
  const auto rel = disk->relLayout(*entry);
  QCOMPARE(rel->indexed, rel->dataBlocks);
  QVERIFY(disk->validate().empty());
  e->selectRows({2});
  QVERIFY(e->deleteSelected());
  QCOMPARE(e->disk()->freeBlocks(), freeBefore);
}

void G64RelGuiTests::recordEditorImportExportAndAppend() {
  c64::Bytes records;
  for (int r = 0; r < 5; ++r) {
    c64::Bytes rec(10, 0);
    rec[0] = static_cast<std::uint8_t>('A' + r);
    records.insert(records.end(), rec.begin(), rec.end());
  }
  RelRecordDialog dialog("DATA", 10, records);
  QCOMPARE(dialog.recordCount(), 5);
  const QString out = m_tmp->filePath("records.bin");
  dialog.chooseExportFile = [&] { return out; };
  dialog.findChild<QPushButton*>("buttonExportRecords")->click();
  QCOMPARE(readBytes(out), records);
  QVERIFY(dialog.findChild<QLabel*>("labelRelStatus")->text().contains("Exported 5 records"));
  // import 23 bytes: 3 records, the last padded
  const QString in = m_tmp->filePath("in.bin");
  QVERIFY(writeBytes(in, pattern(23, 4)));
  dialog.chooseImportFile = [&] { return in; };
  dialog.findChild<QPushButton*>("buttonImportRecords")->click();
  QCOMPARE(dialog.recordCount(), 3);
  c64::Bytes padded = pattern(23, 4);
  padded.resize(30, 0);
  QCOMPARE(dialog.records(), padded);
  dialog.askAppendCount = [] { return 4; };
  dialog.findChild<QPushButton*>("buttonAppendRecords")->click();
  QCOMPARE(dialog.recordCount(), 7);
  QCOMPARE(dialog.record(6), c64::CbmDisk::emptyRecords(10, 1));
  dialog.askAppendCount = [] { return 0; };   // cancelled
  dialog.findChild<QPushButton*>("buttonAppendRecords")->click();
  QCOMPARE(dialog.recordCount(), 7);
}

void G64RelGuiTests::editBytesOfARelFile() {
  c64::CbmDisk d = sampleDisk();
  QVERIFY(d.writeRelFile(c64::asciiToPetsciiName("TABLE"), 20, pattern(200, 3)));
  const QString path = m_tmp->filePath("table.d81");
  c64::CbmDisk d81 = c64::CbmDisk::create(c64::DiskFormat::D81, "TABLES", "01");
  QVERIFY(d81.writeRelFile(c64::asciiToPetsciiName("TABLE"), 20, pattern(200, 3)));
  QVERIFY(writeBytes(path, d81.serialize()));
  MediaEditor* e = open(path);
  QVERIFY(e);
  e->selectRows({0});
  QVERIFY(e->action("actionEditBytes")->isEnabled());
  e->action("actionEditBytes")->trigger();
  QApplication::processEvents();
  ByteEditor* b = m_w->currentByteEditor();
  QVERIFY(b);
  QCOMPARE(b->view()->data().size(), 200);
  QVERIFY(!b->view()->prgAddresses());
  b->view()->setCursor(0);
  QTest::keyClicks(b->view(), "EE");
  QString error;
  QVERIFY2(b->save(&error), qPrintable(error));
  QVERIFY(e->isDirty());
  QCOMPARE(e->entryData(0)->at(0), std::uint8_t(0xee));
  QCOMPARE(e->entryRecordLength(0), 20);
  const auto entry = e->disk()->find("TABLE");
  const auto rel = e->disk()->relLayout(*entry);
  QVERIFY(rel->superSideSector);   // a 1581 REL file
  QCOMPARE(rel->indexed, rel->dataBlocks);
  QVERIFY(e->validateDisk(false).isEmpty());
}

void G64RelGuiTests::newRelDialogChecksTheSize() {
  NewRelDialog dialog(720, 10);
  auto* ok = dialog.findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok);
  dialog.nameEdit()->setText("SMALL");
  dialog.lengthBox()->setValue(100);
  dialog.countBox()->setValue(10);   // 1000 bytes: 4 data blocks + 1 side sector
  QVERIFY(ok->isEnabled());
  QVERIFY2(dialog.findChild<QLabel*>("labelRelSize")->text().startsWith("5 blocks (4 data, 1 side sectors)"),
           qPrintable(dialog.findChild<QLabel*>("labelRelSize")->text()));
  dialog.countBox()->setValue(100);   // 40 data blocks: more than 10 free
  QVERIFY(!ok->isEnabled());
  dialog.countBox()->setValue(10);
  dialog.nameEdit()->clear();
  QVERIFY(!ok->isEnabled());
  QCOMPARE(dialog.lengthBox()->maximum(), 254);
  QCOMPARE(dialog.lengthBox()->minimum(), 1);
}

void G64RelGuiTests::relDemoBuildsToADisk() {
  const ToolPaths tools = ToolPaths::load();
  if (tools.vice.isEmpty() || !QFileInfo::exists(tools.vice)) QSKIP("VICE (petcat) not installed");
  const QString proj = m_w->openSampleProject("RelDemo");
  QVERIFY(!proj.isEmpty());
  const QString dir = QFileInfo(proj).absolutePath();
  const QString diskPath = QDir(dir).filePath("build/reldemo.d64");
  QVERIFY(!QFileInfo::exists(diskPath));
  m_w->findChild<QAction*>("actionBuildAndRun")->trigger();
  QTRY_VERIFY2_WITH_TIMEOUT(!m_started.isEmpty(), qPrintable(outputText(*m_w)), 60000);
  QVERIFY2(m_started[0].contains("-autostart " + diskPath), qPrintable(m_started[0]));
  auto disk = c64::CbmDisk::parse(readBytes(diskPath));
  QVERIFY(disk);
  QVERIFY(disk->find("RELDEMO"));
  // the walkthrough of the README: a "planets" REL file made in the media manager
  MediaEditor* e = open(diskPath);
  QVERIFY(e);
  e->askNewRel = [] { return std::optional<RelSpec>(RelSpec{"planets", 20, 8}); };
  e->action("actionNewRel")->trigger();
  QCOMPARE(e->entryRecordLength(1), 20);
  QString error;
  QVERIFY2(e->save(&error), qPrintable(error));
  QCOMPARE(c64::CbmDisk::parse(readBytes(diskPath))->find("PLANETS")->recordLength, std::uint8_t(20));
}

void G64RelGuiTests::screenshots() {
  const QString dir = qEnvironmentVariable("C64W_SCREENSHOT_DIR");
  if (dir.isEmpty()) QSKIP("C64W_SCREENSHOT_DIR not set");
  // a damaged G64 with a half track
  c64::CbmDisk d = sampleDisk();
  d.writeFile("INTRO", c64::Prg{0x0801, pattern(9000, 5)}.serialize());
  c64::Bytes scores;
  const char* names[] = {"ALICE", "BOB", "CAROL", "DAVE", "EVE"};
  for (int i = 0; i < 60; ++i) {
    const std::string line = std::string(names[i % 5]) + " " + std::to_string(9000 - i * 137);
    c64::Bytes rec(24, 0);
    std::copy(line.begin(), line.end(), rec.begin());
    rec[line.size()] = 0x0d;
    scores.insert(scores.end(), rec.begin(), rec.end());
  }
  QVERIFY(d.writeRelFile(c64::asciiToPetsciiName("HISCORES"), 24, scores));
  c64::G64 g = *c64::encodeG64(d);
  damageData(g, 1, 0);
  damageData(g, 1, 11);
  g.tracks[2 * 34 + 1] = g.tracks[2 * 34];
  const QString path = m_tmp->filePath("protected.g64");
  QVERIFY(writeBytes(path, g.serialize()));
  MediaEditor* e = open(path);
  QVERIFY(e);
  e->selectRows({0});
  QTest::qWait(300);
  QVERIFY(m_w->grab().save(QDir(dir).filePath("g64-01-tracks-and-gcr-errors.png")));

  // the record editor of the REL file
  e->selectRows({3});
  RelRecordDialog records("HISCORES", 24, *e->entryData(3), m_w.get());
  records.show();
  records.selectRecord(4);
  QTest::qWait(300);
  QVERIFY(records.grab().save(QDir(dir).filePath("rel-01-record-editor.png")));
  NewRelDialog dialog(720, e->disk()->freeBlocks(), m_w.get());
  dialog.nameEdit()->setText("ADDRESSES");
  dialog.show();
  QTest::qWait(200);
  QVERIFY(dialog.grab().save(QDir(dir).filePath("rel-02-new-rel-file.png")));
}

QTEST_MAIN(G64RelGuiTests)
#include "test_g64_rel_gui.moc"
