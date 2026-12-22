// GUI tests of the media manager (disk and tape images) inside the real MainWindow, offscreen:
// opening, the C64-style listing, add / extract / delete / rename / move / type through the
// editor's actions (dialogs replaced by hooks), drag and drop, undo, save and reload, Run, and
// layout stability. With C64W_VICE_TESTS=1 the last test builds the DiskDemo sample to a D64,
// boots it in VICE with true drive emulation on and off, and checks through the monitor that
// the second file was loaded and ran.

#include "DebugSession.hpp"
#include "MainWindow.hpp"
#include "MediaEditor.hpp"
#include "PetsciiFont.hpp"
#include "ToolPaths.hpp"

#include "c64core/Media.hpp"
#include "c64core/Project.hpp"
#include "c64core/ProjectFile.hpp"

#include <QAction>
#include <QApplication>
#include <QDir>
#include <QDockWidget>
#include <QPlainTextEdit>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QEnterEvent>
#include <QFile>
#include <QFileInfo>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMap>
#include <QMimeData>
#include <QProcess>
#include <QRegularExpression>
#include <QSettings>
#include <QTabWidget>
#include <QTemporaryDir>
#include <QTest>
#include <QToolButton>
#include <QTreeWidget>
#include <QUndoStack>
#include <QUrl>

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

QMap<QString, QRect> layoutOf(QWidget* editor) {
  QMap<QString, QRect> m;
  int n = 0;
  for (QWidget* w : editor->findChildren<QWidget*>())
    if (w->isVisible())
      m.insert(QString("%1#%2#%3").arg(w->metaObject()->className()).arg(w->objectName()).arg(n++),
               QRect(w->mapTo(editor, QPoint(0, 0)), w->size()));
  return m;
}

QString diff(const QMap<QString, QRect>& a, const QMap<QString, QRect>& b) {
  if (a.keys() != b.keys()) return "the set of visible widgets changed";
  for (const QString& k : a.keys())
    if (a[k] != b[k])
      return QString("%1: %2,%3 %4x%5 -> %6,%7 %8x%9")
          .arg(k)
          .arg(a[k].x())
          .arg(a[k].y())
          .arg(a[k].width())
          .arg(a[k].height())
          .arg(b[k].x())
          .arg(b[k].y())
          .arg(b[k].width())
          .arg(b[k].height());
  return {};
}

void hoverEverywhere(QWidget* editor, const QList<QWidget*>& targets) {
  for (QWidget* t : targets)
    for (int i = 0; i < 12; ++i) QTest::mouseMove(t, QPoint(t->width() * i / 12 + 1, t->height() * ((i * 5) % 12) / 12 + 1));
  for (QWidget* w : editor->findChildren<QWidget*>()) {
    QEnterEvent enter(QPointF(1, 1), w->mapTo(w->window(), QPointF(1, 1)), w->mapToGlobal(QPointF(1, 1)));
    QApplication::sendEvent(w, &enter);
    QEvent leave(QEvent::Leave);
    QApplication::sendEvent(w, &leave);
  }
  QApplication::processEvents();
}

// drops local files on a widget as Finder would
bool dropFiles(QWidget* target, const QStringList& files) {
  QMimeData mime;
  QList<QUrl> urls;
  for (const auto& f : files) urls << QUrl::fromLocalFile(f);
  mime.setUrls(urls);
  const QPointF at(target->width() / 2.0, target->height() / 2.0);
  QDragEnterEvent enter(at, Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
  QApplication::sendEvent(target, &enter);
  if (!enter.isAccepted()) return false;
  QDragMoveEvent move(at, Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
  QApplication::sendEvent(target, &move);
  QDropEvent drop(at, Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
  QApplication::sendEvent(target, &drop);
  return drop.isAccepted();
}

QString outputText(MainWindow& w) {
  QString text;
  for (auto* e : w.findChildren<QPlainTextEdit*>()) text += e->toPlainText() + "\n";
  return text;
}

// the address of a label in Kick Assembler's VICE symbol file ("al C:c00e .part2Done")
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

}  // namespace

class MediaGuiTests : public QObject {
  Q_OBJECT

private slots:
  void initTestCase();
  void init();
  void cleanup();

  void petsciiFontDrawsScreenCodes();
  void diskOpensAndListsLikeTheC64();
  void addExtractDeleteRenameThroughActions();
  void dragInFromFinderAndOutToFinder();
  void moveTypeFlagsAndValidate();
  void diskNameAndIdEdits();
  void saveReloadAndC1541ReadsIt();
  void newFileDiskImagesAndTape();
  void runFileAndRunDiskStartVice();
  void mainWindowOpensDroppedImagesAndProjectTree();
  void layoutIsStableOnHoverAndSelection();
  void diskDemoBuildsToDiskAndLoadsPart2InVice();

private:
  MediaEditor* openDisk(const QString& path);
  QString makeTestDisk(const QString& name = "test.d64");
  std::unique_ptr<MainWindow> m_w;
  std::unique_ptr<QTemporaryDir> m_tmp;
  QStringList m_started;   // VICE command lines (Run), instead of starting VICE
};

void MediaGuiTests::initTestCase() {
  QCoreApplication::setOrganizationName("C64Wizard");
  QCoreApplication::setApplicationName("C64Wizard GUI Tests");
  QSettings().clear();
}

void MediaGuiTests::init() {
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

void MediaGuiTests::cleanup() {
  m_w.reset();
  m_tmp.reset();
}

QString MediaGuiTests::makeTestDisk(const QString& name) {
  c64::CbmDisk d = c64::CbmDisk::create("test disk", "01");
  d.writeFile("first", pattern(600, 1));
  d.writeFile("second", pattern(100, 2));
  d.writeFile("notes", pattern(30, 3), c64::CbmFileType::SEQ);
  const QString path = m_tmp->filePath(name);
  return writeBytes(path, d.serialize()) ? path : QString();
}

MediaEditor* MediaGuiTests::openDisk(const QString& path) {
  m_w->openFile(path);
  QApplication::processEvents();
  auto* tabs = m_w->findChild<QTabWidget*>();
  return tabs ? qobject_cast<MediaEditor*>(tabs->currentWidget()) : nullptr;
}

void MediaGuiTests::petsciiFontDrawsScreenCodes() {
  QCOMPARE(PetsciiFont::screenCode('A'), std::uint8_t(1));
  QCOMPARE(PetsciiFont::screenCode('0'), std::uint8_t(0x30));
  QCOMPARE(PetsciiFont::screenCode(0xC1), std::uint8_t(0x41));   // shifted A: a graphics character
  QCOMPARE(PetsciiFont::screenCode(0xA0), std::uint8_t(0x60));
  QCOMPARE(PetsciiFont::screenCode(0xFF), std::uint8_t(0x5E));
  QCOMPARE(PetsciiFont::screenCode(0x05), std::uint8_t(0xC5));   // a control code shows reversed
  // a fake ROM: character n is a single row of n's bits
  c64::Bytes rom(4096, 0);
  for (int c = 0; c < 512; ++c) rom[static_cast<std::size_t>(c * 8)] = static_cast<std::uint8_t>(c & 0xFF);
  PetsciiFont::overrideRom(rom);
  const auto& font = PetsciiFont::instance();
  QVERIFY(font.isValid());
  const QImage img = font.render(c64::Bytes{'A'}, Qt::white, Qt::black);   // screen code 1: bit 0 set
  QCOMPARE(img.size(), QSize(8, 8));
  QCOMPARE(img.pixelColor(7, 0), QColor(Qt::white));
  QCOMPARE(img.pixelColor(6, 0), QColor(Qt::black));
  PetsciiFont::overrideRom({});   // no ROM: plain text
  QVERIFY(!PetsciiFont::instance().isValid());
  PetsciiFont::overrideRom(c64::Bytes{});
}

void MediaGuiTests::diskOpensAndListsLikeTheC64() {
  MediaEditor* e = openDisk(makeTestDisk());
  QVERIFY(e);
  QCOMPARE(e->entryCount(), 3);
  QTreeWidget* list = e->directoryList();
  QCOMPARE(list->topLevelItem(0)->text(0), QString("3"));
  QCOMPARE(list->topLevelItem(0)->text(1), QString("\"FIRST\""));
  QCOMPARE(list->topLevelItem(2)->text(2), QString("SEQ"));
  QCOMPARE(e->findChild<QLabel*>("DiskHeader")->accessibleName(), QString("0 \"TEST DISK\" 01 2A"));
  QCOMPARE(e->findChild<QLabel*>("BlocksFree")->accessibleName(), QString("659 BLOCKS FREE."));
  QVERIFY(e->findChild<QLabel*>("labelFormat")->text().startsWith("D64, 35 tracks"));
  QVERIFY(!e->isDirty());
  // the sector map shows the files; selecting one highlights it
  SectorMap* map = e->sectorMap();
  QCOMPARE(map->size(), map->sizeHint());   // all 35 tracks, not one row
  QCOMPARE(map->height(), 35 * map->cellSize() + 1);
  QVERIFY(map->describe(18, 0).contains("BAM"));
  const auto first = e->disk()->fileSectors(*e->disk()->find("first"));
  QVERIFY(map->describe(first[0].first, first[0].second).contains("\"FIRST\""));
  e->selectRows({1});
  QCOMPARE(e->selectedRows(), QList<int>{1});
  QVERIFY(e->action("actionRename")->isEnabled());
  QVERIFY(e->action("actionMoveUp")->isEnabled());
}

void MediaGuiTests::addExtractDeleteRenameThroughActions() {
  const QString disk = makeTestDisk();
  MediaEditor* e = openDisk(disk);
  QVERIFY(e);
  // Add Files…
  const QString host = m_tmp->filePath("game.prg");
  QVERIFY(writeBytes(host, pattern(1000, 9)));
  const QString seq = m_tmp->filePath("data.seq");
  QVERIFY(writeBytes(seq, pattern(50, 4)));
  e->chooseFilesToAdd = [&] { return QStringList{host, seq}; };
  e->action("actionAddFiles")->trigger();
  QCOMPARE(e->entryCount(), 5);
  QCOMPARE(e->entryName(3), QString("GAME"));
  QCOMPARE(e->disk()->find("data")->type, c64::CbmFileType::SEQ);
  QCOMPARE(e->disk()->readFile("game"), pattern(1000, 9));
  QVERIFY(e->isDirty());
  QCOMPARE(e->selectedRows(), QList<int>{4});   // the last one added
  // the same file again gets a free name
  e->chooseFilesToAdd = [&] { return QStringList{host}; };
  e->action("actionAddFiles")->trigger();
  QCOMPARE(e->entryName(5), QString("GAME-2"));

  // Extract…
  const QString out = m_tmp->filePath("out");
  QDir().mkpath(out);
  e->chooseExtractDirectory = [&] { return out; };
  e->selectRows({0, 2});
  e->action("actionExtract")->trigger();
  QCOMPARE(readBytes(QDir(out).filePath("first.prg")), pattern(600, 1));
  QCOMPARE(readBytes(QDir(out).filePath("notes.seq")), pattern(30, 3));
  e->action("actionExtract")->trigger();   // never overwrites
  QVERIFY(QFileInfo::exists(QDir(out).filePath("first (2).prg")));

  // Delete, with undo
  const int freeBefore = e->disk()->freeBlocks();
  e->selectRows({0});
  e->action("actionDelete")->trigger();
  QCOMPARE(e->entryCount(), 5);
  QCOMPARE(e->entryName(0), QString("SECOND"));
  QCOMPARE(e->disk()->freeBlocks(), freeBefore + 3);
  QCOMPARE(e->selectedRows(), QList<int>{0});
  e->undoStack()->undo();
  QCOMPARE(e->entryName(0), QString("FIRST"));
  QCOMPARE(e->disk()->readFile("first"), pattern(600, 1));
  e->undoStack()->redo();
  QCOMPARE(e->entryName(0), QString("SECOND"));

  // Rename, with undo; a taken name is refused
  e->selectRows({0});
  e->askNewName = [](const QString& current) {
    if (current != "SECOND") return QString();
    return QString("renamed");
  };
  e->action("actionRename")->trigger();
  QCOMPARE(e->entryName(0), QString("RENAMED"));
  e->askNewName = [](const QString&) { return QString("notes"); };
  e->action("actionRename")->trigger();
  QCOMPARE(e->entryName(0), QString("RENAMED"));
  e->undoStack()->undo();
  QCOMPARE(e->entryName(0), QString("SECOND"));
  c64::CbmDisk check = *e->disk();
  QVERIFY(check.validate().empty());
}

void MediaGuiTests::dragInFromFinderAndOutToFinder() {
  MediaEditor* e = openDisk(makeTestDisk());
  QVERIFY(e);
  const QString host = m_tmp->filePath("dropped.prg");
  QVERIFY(writeBytes(host, pattern(300, 5)));
  QVERIFY(dropFiles(e->directoryList()->viewport(), {host}));
  QCOMPARE(e->entryCount(), 4);
  QCOMPARE(e->entryName(3), QString("DROPPED"));
  QCOMPARE(e->undoStack()->count(), 1);
  // drag out: the selected files are written to a temporary folder and offered as URLs
  QVERIFY(e->directoryList()->exportForDrag);
  const QStringList files = e->directoryList()->exportForDrag({1, 3});
  QCOMPARE(files.size(), 2);
  QCOMPARE(QFileInfo(files[0]).fileName(), QString("second.prg"));
  QCOMPARE(readBytes(files[1]), pattern(300, 5));
}

void MediaGuiTests::moveTypeFlagsAndValidate() {
  MediaEditor* e = openDisk(makeTestDisk());
  QVERIFY(e);
  e->selectRows({2});
  e->action("actionMoveUp")->trigger();
  e->action("actionMoveUp")->trigger();
  QCOMPARE(e->entryName(0), QString("NOTES"));
  QCOMPARE(e->selectedRows(), QList<int>{0});
  QVERIFY(!e->action("actionMoveUp")->isEnabled());
  e->action("actionMoveDown")->trigger();
  QCOMPARE(e->entryName(1), QString("NOTES"));
  QCOMPARE(e->disk()->readFile("notes"), pattern(30, 3));

  e->selectRows({0});
  QVERIFY(e->setSelectedType(c64::CbmFileType::USR));
  QVERIFY(e->setSelectedFlag(true, true));
  QCOMPARE(e->directoryList()->topLevelItem(0)->text(2), QString("USR<"));
  QVERIFY(e->setSelectedFlag(false, false));
  QCOMPARE(e->directoryList()->topLevelItem(0)->text(2), QString("*USR<"));
  // validate finds the open file; repairing deletes it and rebuilds the BAM
  QString report;
  e->askRepair = [&](const QString& r) {
    report = r;
    return true;
  };
  e->action("actionValidate")->trigger();
  QVERIFY(report.contains("never closed"));
  QCOMPARE(e->entryCount(), 2);
  QCOMPARE(e->disk()->freeBlocks(), 664 - 2);   // second (1) + notes (1)
  e->undoStack()->undo();
  QCOMPARE(e->entryCount(), 3);
}

void MediaGuiTests::diskNameAndIdEdits() {
  MediaEditor* e = openDisk(makeTestDisk());
  QVERIFY(e);
  auto* name = e->findChild<QLineEdit*>("editDiskName");
  auto* id = e->findChild<QLineEdit*>("editDiskId");
  QCOMPARE(name->text(), QString("TEST DISK"));
  name->setFocus();
  name->selectAll();
  QTest::keyClicks(name, "my game");
  QTest::keyClick(name, Qt::Key_Return);
  QCOMPARE(QString::fromStdString(e->disk()->diskName()), QString("MY GAME"));
  id->setFocus();
  id->selectAll();
  QTest::keyClicks(id, "zz");
  QTest::keyClick(id, Qt::Key_Return);
  QCOMPARE(QString::fromStdString(e->disk()->diskId()), QString("ZZ"));
  QCOMPARE(e->findChild<QLabel*>("DiskHeader")->accessibleName(), QString("0 \"MY GAME\" ZZ 2A"));
  QCOMPARE(e->undoStack()->count(), 2);
}

void MediaGuiTests::saveReloadAndC1541ReadsIt() {
  const QString disk = makeTestDisk();
  MediaEditor* e = openDisk(disk);
  QVERIFY(e);
  const QString host = m_tmp->filePath("extra.prg");
  QVERIFY(writeBytes(host, pattern(2000, 7)));
  e->addFiles({host});
  e->selectRows({1});
  e->renameSelected("two");
  e->selectRows({0});
  e->deleteSelected();
  QVERIFY(e->save());
  QVERIFY(!e->isDirty());
  // reopened in a fresh editor, the same
  MediaEditor again;
  QVERIFY(again.loadFile(disk));
  QCOMPARE(again.entryCount(), 3);
  QCOMPARE(again.entryName(0), QString("TWO"));
  QCOMPARE(again.disk()->readFile("extra"), pattern(2000, 7));
  QCOMPARE(again.disk()->serialize(), readBytes(disk));
  // and VICE's c1541 reads it
  const QString c1541 = "/Applications/vice-arm64-gtk3-3.10/bin/c1541";
  if (QFileInfo::exists(c1541)) {
    QProcess p;
    p.start(c1541, {"-attach", disk, "-list"});
    QVERIFY(p.waitForFinished(20000));
    const QString list = QString::fromLocal8Bit(p.readAllStandardOutput() + p.readAllStandardError());
    QVERIFY2(list.contains("\"two\"") && list.contains("\"extra\"") && !list.contains("\"first\""), qPrintable(list));
  }
}

void MediaGuiTests::newFileDiskImagesAndTape() {
  for (const QString& name : {QString("new.d64"), QString("big.d71"), QString("huge.d81")}) {
    const QString path = m_tmp->filePath(name);
    QString error;
    QCOMPARE(m_w->createNewFile(path, &error), path);
    MediaEditor* e = openDisk(path);
    QVERIFY2(e, qPrintable(name));
    QCOMPARE(e->entryCount(), 0);
    const QString suffix = QFileInfo(name).suffix().toUpper();
    QVERIFY2(e->findChild<QLabel*>("labelFormat")->text().startsWith(suffix), qPrintable(name));
    QCOMPARE(QString::fromStdString(e->disk()->diskName()), QFileInfo(name).completeBaseName().toUpper());
  }
  // a tape: add, rename, save, reload
  const QString tape = m_tmp->filePath("tape.t64");
  QCOMPARE(m_w->createNewFile(tape), tape);
  MediaEditor* t = openDisk(tape);
  QVERIFY(t);
  QVERIFY(t->isTape());
  QVERIFY(!t->sectorMap()->isVisible());
  QVERIFY(!t->findChild<QLineEdit*>("editDiskId")->isEnabled());
  const QString host = m_tmp->filePath("prog.prg");
  QVERIFY(writeBytes(host, c64::Prg{0x0801, pattern(500, 1)}.serialize()));
  QCOMPARE(t->addFiles({host}), 1);
  QCOMPARE(t->tape()->entries[0].startAddress, 0x0801);
  QVERIFY(t->renameSelected("game"));
  QVERIFY(t->save());
  MediaEditor again;
  QVERIFY(again.loadFile(tape));
  QCOMPARE(again.entryName(0), QString("GAME"));
  const QString out = m_tmp->filePath("tapeout");
  QDir().mkpath(out);
  again.selectRows({0});
  QCOMPARE(again.extractTo(out).size(), 1);
  QCOMPARE(readBytes(QDir(out).filePath("game.prg")), readBytes(host));
}

void MediaGuiTests::runFileAndRunDiskStartVice() {
  if (ToolPaths::load().vice.isEmpty() || !QFileInfo::exists(ToolPaths::load().vice)) QSKIP("VICE not installed");
  const QString disk = makeTestDisk();
  MediaEditor* e = openDisk(disk);
  QVERIFY(e);
  e->selectRows({1});
  e->action("actionRunFile")->trigger();
  QCOMPARE(m_started.size(), 1);
  QVERIFY2(m_started[0].contains("-autostart " + disk + ":second"), qPrintable(m_started[0]));
  // unsaved changes are saved first
  const QString host = m_tmp->filePath("more.prg");
  QVERIFY(writeBytes(host, pattern(10, 1)));
  e->addFiles({host});
  QVERIFY(e->isDirty());
  e->action("actionRunDisk")->trigger();
  QCOMPARE(m_started.size(), 2);
  QVERIFY2(m_started[1].endsWith("-autostart " + disk), qPrintable(m_started[1]));
  QVERIFY(!e->isDirty());
  QVERIFY(c64::CbmDisk::parse(readBytes(disk))->find("more"));
}

void MediaGuiTests::mainWindowOpensDroppedImagesAndProjectTree() {
  const QString disk = makeTestDisk("dropped.d64");
  QVERIFY(dropFiles(m_w.get(), {disk}));
  QApplication::processEvents();
  auto* tabs = m_w->findChild<QTabWidget*>();
  auto* e = qobject_cast<MediaEditor*>(tabs->currentWidget());
  QVERIFY(e);
  QCOMPARE(QFileInfo(e->filePath()).fileName(), QString("dropped.d64"));
  // a disk in a project (a "media" element) opens from the tree with a double click
  const QString projDir = m_tmp->filePath("Disks");
  QDir().mkpath(projDir);
  QVERIFY(QFile::copy(disk, QDir(projDir).filePath("data.d64")));
  {
    QFile src(QDir(projDir).filePath("main.asm"));
    QVERIFY(src.open(QIODevice::WriteOnly));
    src.write("BasicUpstart2(start)\nstart: rts\n");
  }
  c64::Project p = c64::createKickAssProject("Disks", "main.asm");
  c64::ProjectElement media;
  media.type = c64::ElementType::MediaManager;
  media.name = "data.d64";
  media.file = "data.d64";
  p.elements.push_back(media);
  const QString projPath = QDir(projDir).filePath("Disks.c64proj");
  QVERIFY(c64::saveProjectFile(p, projPath.toStdString()));
  QVERIFY(m_w->openProject(projPath));
  auto* tree = m_w->findChild<QDockWidget*>("ProjectExplorer")->findChild<QTreeWidget*>();
  QVERIFY(tree);
  const auto items = tree->findItems("data.d64", Qt::MatchExactly | Qt::MatchRecursive);
  QCOMPARE(items.size(), 1);
  tree->scrollToItem(items[0]);
  const QRect r = tree->visualItemRect(items[0]);
  QTest::mouseClick(tree->viewport(), Qt::LeftButton, {}, r.center());   // the press that a double click needs
  QTest::mouseDClick(tree->viewport(), Qt::LeftButton, {}, r.center());
  QApplication::processEvents();
  e = qobject_cast<MediaEditor*>(tabs->currentWidget());
  QVERIFY2(e, qPrintable(QString("%1 visible=%2 rect=%3,%4 tabs=%5 out=%6")
                             .arg(tabs->currentWidget() ? tabs->currentWidget()->metaObject()->className() : "none")
                             .arg(tree->isVisible())
                             .arg(r.x())
                             .arg(r.y())
                             .arg(tabs->count())
                             .arg(outputText(*m_w))));
  QCOMPARE(QFileInfo(e->filePath()).fileName(), QString("data.d64"));
  QCOMPARE(e->entryCount(), 3);
  // Return on the selected item opens it too (macOS item views only edit on Return)
  tabs->setCurrentIndex(0);
  tree->setCurrentItem(items[0]);
  QTest::keyClick(tree, Qt::Key_Return);
  QCOMPARE(qobject_cast<MediaEditor*>(tabs->currentWidget()), e);
}

void MediaGuiTests::layoutIsStableOnHoverAndSelection() {
  MediaEditor* e = openDisk(makeTestDisk());
  QVERIFY(e);
  for (const QSize size : {QSize(1300, 850), QSize(1280, 800), QSize(1024, 700)}) {
    m_w->resize(size);
    QApplication::processEvents();
    const QString where = QString("%1x%2").arg(size.width()).arg(size.height());
    const auto before = layoutOf(e);
    hoverEverywhere(e, {e->directoryList()->viewport(), e->sectorMap()});
    QString d = diff(before, layoutOf(e));
    QVERIFY2(d.isEmpty(), qPrintable(where + " hover: " + d));
    e->selectRows({1});
    QApplication::processEvents();
    d = diff(before, layoutOf(e));
    QVERIFY2(d.isEmpty(), qPrintable(where + " selection: " + d));
    // adding a file (more rows, fewer blocks free) moves nothing either
    const QString host = m_tmp->filePath(QString("f%1.prg").arg(size.width()));
    QVERIFY(writeBytes(host, pattern(10, 1)));
    e->addFiles({host});
    QApplication::processEvents();
    d = diff(before, layoutOf(e));
    QVERIFY2(d.isEmpty(), qPrintable(where + " add: " + d));
    e->selectRows({});
    // nothing is cut off: the listing's three columns and the sector map fit
    QVERIFY2(e->directoryList()->viewport()->width() >= e->directoryList()->header()->length(), qPrintable(where));
    QVERIFY2(e->sectorMap()->visibleRegion().boundingRect().width() == e->sectorMap()->width(), qPrintable(where));
  }
}

void MediaGuiTests::diskDemoBuildsToDiskAndLoadsPart2InVice() {
  if (qEnvironmentVariable("C64W_VICE_TESTS") != "1") QSKIP("set C64W_VICE_TESTS=1 to boot the disk in a real VICE");
  const QString x64sc = qEnvironmentVariableIsEmpty("C64W_X64SC") ? "/Applications/vice-arm64-gtk3-3.10/bin/x64sc"
                                                                  : qEnvironmentVariable("C64W_X64SC");
  if (!QFileInfo::exists(x64sc)) QSKIP("VICE not installed");
  const ToolPaths tools = ToolPaths::load();
  if (tools.kickAssJar.isEmpty() || !QFileInfo::exists(tools.kickAssJar)) QSKIP("Kick Assembler not found");

  const QString proj = m_w->openSampleProject("DiskDemo");
  QVERIFY(!proj.isEmpty());
  const QString dir = QFileInfo(proj).absolutePath();
  const QString diskPath = QDir(dir).filePath("build/diskdemo.d64");
  QVERIFY(!QFileInfo::exists(diskPath));

  // Cmd+R: build, write the disk, start VICE with it
  m_w->findChild<QAction*>("actionBuildAndRun")->trigger();
  QTRY_VERIFY2_WITH_TIMEOUT(!m_started.isEmpty(), qPrintable(outputText(*m_w)), 60000);
  QVERIFY2(m_started[0].contains("-autostart " + diskPath), qPrintable(m_started[0]));
  auto disk = c64::CbmDisk::parse(readBytes(diskPath));
  QVERIFY(disk);
  const auto entries = disk->directory();
  QCOMPARE(entries.size(), std::size_t(2));
  QCOMPARE(QString::fromStdString(c64::petsciiNameToAscii(entries[0].name)), QString("DISKDEMO"));
  QCOMPARE(QString::fromStdString(c64::petsciiNameToAscii(entries[1].name)), QString("PART2"));
  QCOMPARE(disk->readFile(entries[0]), readBytes(QDir(dir).filePath("build/main.prg")));
  QCOMPARE(disk->readFile(entries[1]), readBytes(QDir(dir).filePath("build/part2.prg")));

  // the disk opens from the project tree's element
  MediaEditor* e = openDisk(diskPath);
  QVERIFY(e);
  QCOMPARE(e->entryCount(), 2);

  // boot it for real: true drive emulation on, then off (with VICE's virtual device)
  const int done = labelAddress(QDir(dir).filePath("build/main.vs"), "part2Done");
  QVERIFY(done > 0xC000);
  for (const QStringList& mode : {QStringList{"-drive8truedrive"}, QStringList{"+drive8truedrive", "-trapdevice8"}}) {
    DebugSession s;
    QStringList messages;
    QList<quint16> stops;
    connect(&s, &DebugSession::message, this, [&](const QString& m) { messages << m; });
    connect(&s, &DebugSession::stoppedAt, this, [&](quint16 pc) { stops << pc; });
    s.setExtraArguments(QStringList{"-warp"} + mode);
    DebugSession::Breakpoint bp;
    bp.address = done;
    QVERIFY(s.start(x64sc, diskPath, QDir(dir).filePath("build/main.vs"), {}, {bp}));
    QTRY_VERIFY2_WITH_TIMEOUT(!stops.isEmpty(), qPrintable(mode.join(' ') + "\n" + messages.join('\n')), 90000);
    QCOMPARE(int(stops.last()), done);
    int marker = -1;
    s.readMemory(0x02, 0x02, [&](const QByteArray& b) { marker = b.isEmpty() ? -2 : static_cast<quint8>(b[0]); });
    QTRY_VERIFY_WITH_TIMEOUT(marker != -1, 5000);
    QCOMPARE(marker, 0x42);
    int part2 = -1;   // PART2's first byte at $C000: LDA #imm
    s.readMemory(0xC000, 0xC000, [&](const QByteArray& b) { part2 = b.isEmpty() ? -2 : static_cast<quint8>(b[0]); });
    QTRY_VERIFY_WITH_TIMEOUT(part2 != -1, 5000);
    QCOMPARE(part2, 0xA9);
    s.stop();
    QTRY_VERIFY_WITH_TIMEOUT(s.state() == DebugSession::State::Idle, 10000);
  }
}

QTEST_MAIN(MediaGuiTests)
#include "test_media_gui.moc"
