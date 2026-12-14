// GUI tests of the character screen and map editors: real mouse clicks, drags and keys on the
// editors inside the real MainWindow, offscreen, on a copy of the ScreenDemo sample.

#include "CharScreenEditor.hpp"
#include "CharsetEditor.hpp"
#include "MainWindow.hpp"
#include "MapEditor.hpp"
#include "SpriteEditor.hpp"

#include "c64core/ScreenOps.hpp"

#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QDir>
#include <QDirIterator>
#include <QEnterEvent>
#include <QFile>
#include <QImage>
#include <QImageReader>
#include <QLabel>
#include <QLineEdit>
#include <QMap>
#include <QPushButton>
#include <QSettings>
#include <QSpinBox>
#include <QTabWidget>
#include <QTemporaryDir>
#include <QTest>
#include <QToolButton>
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

QString readText(const QString& path) {
  QFile f(path);
  return f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.readAll()) : QString();
}

void clickCell(gfx::CellCanvas* c, int x, int y, Qt::MouseButton b = Qt::LeftButton) {
  QTest::mouseClick(c, b, {}, c->cellCenter(x, y));
}

void dragCells(gfx::CellCanvas* c, QPoint from, QPoint to) {
  QTest::mousePress(c, Qt::LeftButton, {}, c->cellCenter(from.x(), from.y()));
  const int steps = std::max(std::abs(to.x() - from.x()), std::abs(to.y() - from.y()));
  for (int i = 1; i <= steps; ++i) {
    const int x = from.x() + (to.x() - from.x()) * i / steps, y = from.y() + (to.y() - from.y()) * i / steps;
    QTest::mouseMove(c, c->cellCenter(x, y));
  }
  QTest::mouseRelease(c, Qt::LeftButton, {}, c->cellCenter(to.x(), to.y()));
}

std::uint32_t cellAt(const CharScreenEditor* e, int x, int y) {
  return e->project()
      .screens[static_cast<std::size_t>(e->currentScreen())]
      .cells[static_cast<std::size_t>(y * e->gridWidth() + x)];
}

// Geometry of every visible widget, in editor coordinates.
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

}  // namespace

class ScreenGuiTests : public QObject {
  Q_OBJECT

private slots:
  void initTestCase();
  void init();
  void cleanup();

  void screenDemoOpensBothEditors();
  void screenClickPaintsAndRightClickPicks();
  void screenDragDrawsAndUndoRedo();
  void screenRectanglesFillAndCopyPaste();
  void screenTextToolTypesScreenCodes();
  void screenPasteFloatsUntilKept();
  void ecmScreenPicksBackgroundsByCode();
  void mapTileNamesAndOtherMachines();
  void screenModeAndColors();
  void screenResizeAndScreens();
  void screenExports();
  void screenSaveReloadAndExportOnSave();
  void mapPaintsTilesAndPicks();
  void mapEditTileChangesEveryUse();
  void mapTilesAndMapsAddDeleteResize();
  void mapExportsAndExportOnSave();
  void newFileCreatesScreenAndMap();
  void layoutIsStableOnHoverAndModeSwitch();
  void sideColumnsShrinkFirst();

private:
  CharScreenEditor* openScreen();
  MapEditor* openMap();
  std::unique_ptr<MainWindow> m_w;
  std::unique_ptr<QTemporaryDir> m_tmp;
  QString m_dir;   // ScreenDemo copy
};

void ScreenGuiTests::initTestCase() {
  QCoreApplication::setOrganizationName("C64Wizard");
  QCoreApplication::setApplicationName("C64Wizard GUI Tests");
  QSettings().clear();
}

void ScreenGuiTests::init() {
  m_tmp = std::make_unique<QTemporaryDir>();
  QVERIFY(m_tmp->isValid());
  qputenv("C64W_SAMPLES_HOME", m_tmp->filePath("samples").toLocal8Bit());
  m_w = std::make_unique<MainWindow>();
  m_w->resize(1400, 950);
  m_w->show();
  m_w->activateWindow();
  QVERIFY(QTest::qWaitForWindowActive(m_w.get()));
  const QString proj = m_w->openSampleProject("ScreenDemo");
  QVERIFY2(!proj.isEmpty(), "ScreenDemo did not open");
  m_dir = QFileInfo(proj).absolutePath();
}

void ScreenGuiTests::cleanup() {
  m_w.reset();
  m_tmp.reset();
}

CharScreenEditor* ScreenGuiTests::openScreen() {
  auto* e = qobject_cast<CharScreenEditor*>(m_w->openGraphics(QDir(m_dir).filePath("screen.charscreen")));
  if (e) {
    e->setTool(CellEditor::Tool::Draw);
    QApplication::processEvents();
  }
  return e;
}

MapEditor* ScreenGuiTests::openMap() {
  auto* e = qobject_cast<MapEditor*>(m_w->openGraphics(QDir(m_dir).filePath("level.mapproject")));
  if (e) QApplication::processEvents();
  return e;
}

// ---------------------------------------------------------------------- character screen

void ScreenGuiTests::screenDemoOpensBothEditors() {
  // reopened from the project (open: true), with the project's export targets
  QVERIFY(m_w->findChild<CharScreenEditor*>());
  QVERIFY(m_w->findChild<MapEditor*>());
  CharScreenEditor* s = openScreen();
  QCOMPARE(s->gridWidth(), 40);
  QCOMPARE(s->gridHeight(), 12);
  QCOMPARE(s->exportTarget(), QDir(m_dir).filePath("screen.asm"));
  QCOMPARE(c64::cellChar(cellAt(s, 0, 0)), 74);   // the border
  QCOMPARE(s->canvas()->gridSize(), QSize(40, 12));
  MapEditor* m = openMap();
  QCOMPARE(m->project().maps[0].width, 64);
  QCOMPARE(m->project().tiles.size(), std::size_t(7));
  QCOMPARE(m->exportTarget(), QDir(m_dir).filePath("level.asm"));
  QCOMPARE(m->canvas()->gridSize(), QSize(64, 6));   // the map, in tiles
  QVERIFY(!s->isDirty());
  QVERIFY(!m->isDirty());
}

void ScreenGuiTests::screenClickPaintsAndRightClickPicks() {
  CharScreenEditor* s = openScreen();
  // pick character 1 ("A") in the picker and color 2 in the palette, by mouse
  QTest::mouseClick(s->charGrid(), Qt::LeftButton, {}, s->charGrid()->itemRect(1).center());
  QCOMPARE(s->selectedChar(), 1);
  QTest::mouseClick(s->charPalette(), Qt::LeftButton, {}, s->charPalette()->swatchRect(2).center());
  QCOMPARE(s->selectedColor(), 2);
  clickCell(s->canvas(), 5, 6);
  QCOMPARE(cellAt(s, 5, 6), c64::makeCell(1, 2));
  QCOMPARE(s->undoStack()->count(), 1);
  // a right click picks up the border character and its color
  clickCell(s->canvas(), 0, 0, Qt::RightButton);
  QCOMPARE(s->selectedChar(), 74);
  QCOMPARE(s->selectedColor(), 14);
  QCOMPARE(s->undoStack()->count(), 1);   // picking changes nothing
  // clicking a cell that already holds the pen is no undo step
  clickCell(s->canvas(), 0, 0);
  QCOMPARE(s->undoStack()->count(), 1);
}

void ScreenGuiTests::screenDragDrawsAndUndoRedo() {
  CharScreenEditor* s = openScreen();
  s->setSelectedChar(81);
  s->setSelectedColor(7);
  dragCells(s->canvas(), {3, 10}, {12, 10});
  for (int x = 3; x <= 12; ++x) QCOMPARE(cellAt(s, x, 10), c64::makeCell(81, 7));
  QCOMPARE(s->undoStack()->count(), 1);   // one stroke, one step
  // a fast drag: one move event far away still paints every cell in between
  QTest::mousePress(s->canvas(), Qt::LeftButton, {}, s->canvas()->cellCenter(2, 8));
  QTest::mouseMove(s->canvas(), s->canvas()->cellCenter(30, 8));
  QTest::mouseRelease(s->canvas(), Qt::LeftButton, {}, s->canvas()->cellCenter(30, 8));
  for (int x = 2; x <= 30; ++x) QCOMPARE(cellAt(s, x, 8), c64::makeCell(81, 7));
  QCOMPARE(s->undoStack()->count(), 2);
  s->undoStack()->undo();
  QCOMPARE(s->undoStack()->count(), 2);
  m_w->findChild<QAction*>("actionUndo")->trigger();
  QCOMPARE(c64::cellChar(cellAt(s, 5, 10)), 32);
  m_w->findChild<QAction*>("actionRedo")->trigger();
  QCOMPARE(cellAt(s, 5, 10), c64::makeCell(81, 7));
  QTest::keyClick(s->canvas(), Qt::Key_Z, Qt::ControlModifier);   // Cmd+Z
  QCOMPARE(c64::cellChar(cellAt(s, 5, 10)), 32);
  QTest::keySequence(s->canvas(), QKeySequence(QKeySequence::Redo));
  QCOMPARE(cellAt(s, 5, 10), c64::makeCell(81, 7));
}

void ScreenGuiTests::screenRectanglesFillAndCopyPaste() {
  CharScreenEditor* s = openScreen();
  s->setSelectedChar(160);
  s->setSelectedColor(3);
  s->action("toolRectangle")->trigger();
  QCOMPARE(s->tool(), CellEditor::Tool::Rectangle);
  dragCells(s->canvas(), {2, 1}, {6, 3});
  QCOMPARE(cellAt(s, 2, 1), c64::makeCell(160, 3));
  QCOMPARE(cellAt(s, 6, 3), c64::makeCell(160, 3));
  QCOMPARE(cellAt(s, 4, 2) == c64::makeCell(160, 3), false);   // outline only
  s->action("toolFilledRectangle")->trigger();
  s->setSelectedColor(5);
  dragCells(s->canvas(), {30, 1}, {33, 2});
  for (int y = 1; y <= 2; ++y)
    for (int x = 30; x <= 33; ++x) QCOMPARE(cellAt(s, x, y), c64::makeCell(160, 5));
  // fill the inside of the outline
  s->action("toolFill")->trigger();
  s->setSelectedChar(102);
  clickCell(s->canvas(), 4, 2);
  QCOMPARE(cellAt(s, 4, 2), c64::makeCell(102, 5));
  QCOMPARE(cellAt(s, 3, 2), c64::makeCell(102, 5));
  QCOMPARE(cellAt(s, 2, 2), c64::makeCell(160, 3));   // the outline stops it
  // select the box, copy, select elsewhere, paste (Edit menu)
  s->action("toolSelect")->trigger();
  dragCells(s->canvas(), {2, 1}, {6, 3});
  QCOMPARE(s->selection(), QRect(2, 1, 5, 3));
  m_w->findChild<QAction*>("actionCopy")->trigger();
  dragCells(s->canvas(), {10, 7}, {10, 7});
  m_w->findChild<QAction*>("actionPaste")->trigger();
  for (int y = 0; y < 3; ++y)
    for (int x = 0; x < 5; ++x) QCOMPARE(cellAt(s, 10 + x, 7 + y), cellAt(s, 2 + x, 1 + y));
  // shift wraps around
  const auto before = cellAt(s, 39, 4);
  s->action("actionShiftRight")->trigger();
  QCOMPARE(cellAt(s, 0, 4), before);
  // clear the selection only
  s->action("actionClear")->trigger();
  QCOMPARE(c64::cellChar(cellAt(s, 11, 7)), 32);
}

void ScreenGuiTests::screenPasteFloatsUntilKept() {
  CharScreenEditor* s = openScreen();
  // a 2x2 block of known cells at (0,0)
  s->setSelectedColor(2);
  s->setSelectedChar(81);
  s->action("toolFilledRectangle")->trigger();
  dragCells(s->canvas(), {0, 0}, {1, 1});
  const auto block = cellAt(s, 0, 0);
  const auto under = cellAt(s, 20, 5);
  const auto under2 = cellAt(s, 23, 7);
  s->action("toolSelect")->trigger();
  dragCells(s->canvas(), {0, 0}, {1, 1});
  m_w->findChild<QAction*>("actionCopy")->trigger();
  dragCells(s->canvas(), {20, 5}, {20, 5});
  const int steps = s->undoStack()->count();
  m_w->findChild<QAction*>("actionPaste")->trigger();
  QVERIFY(s->isFloating());
  QCOMPARE(s->floatingRect(), QRect(20, 5, 2, 2));
  QCOMPARE(cellAt(s, 21, 6), block);              // shown in place already
  QCOMPARE(s->undoStack()->count(), steps);        // not a step yet
  // drag it by a cell inside it: what was under it comes back
  dragCells(s->canvas(), {21, 6}, {23, 7});
  QCOMPARE(s->floatingRect(), QRect(22, 6, 2, 2));
  QCOMPARE(cellAt(s, 20, 5), under);
  QCOMPARE(cellAt(s, 23, 7), block);
  // arrow keys nudge it
  s->canvas()->setFocus();
  QTest::keyClick(s->canvas(), Qt::Key_Left);
  QCOMPARE(s->floatingRect(), QRect(21, 6, 2, 2));
  QCOMPARE(cellAt(s, 23, 7), under2);
  // Undo takes the paste away first, without undoing the rectangle
  m_w->findChild<QAction*>("actionUndo")->trigger();
  QVERIFY(!s->isFloating());
  QCOMPARE(cellAt(s, 21, 6) == block, false);
  QCOMPARE(cellAt(s, 0, 0), block);
  QCOMPARE(s->undoStack()->count(), steps);
  // paste again, Esc takes it away too
  m_w->findChild<QAction*>("actionPaste")->trigger();
  QVERIFY(s->isFloating());
  QTest::keyClick(s->canvas(), Qt::Key_Escape);
  QVERIFY(!s->isFloating());
  QCOMPARE(cellAt(s, 0, 0), block);
  // paste, Return keeps it as one step, which undo removes
  dragCells(s->canvas(), {30, 8}, {30, 8});
  m_w->findChild<QAction*>("actionPaste")->trigger();
  QTest::keyClick(s->canvas(), Qt::Key_Down);
  QTest::keyClick(s->canvas(), Qt::Key_Return);
  QVERIFY(!s->isFloating());
  QCOMPARE(cellAt(s, 30, 9), block);
  QCOMPARE(s->undoStack()->count(), steps + 1);
  QCOMPARE(s->undoStack()->undoText(), QString("Paste"));
  s->undoStack()->undo();
  QCOMPARE(cellAt(s, 30, 9) == block, false);
  // a click outside keeps it; so does another tool, and saving
  m_w->findChild<QAction*>("actionPaste")->trigger();
  clickCell(s->canvas(), 2, 10);
  QVERIFY(!s->isFloating());
  QCOMPARE(s->undoStack()->count(), steps + 1);
  m_w->findChild<QAction*>("actionPaste")->trigger();
  s->action("toolDraw")->trigger();
  QVERIFY(!s->isFloating());
  QCOMPARE(s->undoStack()->count(), steps + 2);
}

void ScreenGuiTests::ecmScreenPicksBackgroundsByCode() {
  CharScreenEditor* s = openScreen();
  QStringList modes;
  for (int i = 0; i < s->modeCombo()->count(); ++i) modes << s->modeCombo()->itemText(i);
  QVERIFY2(modes.contains("C64 ECM") && modes.contains("TED ECM"), qPrintable(modes.join(", ")));
  s->setTextMode(c64::TextMode::C64ECM);
  QVERIFY(!s->readOnly());
  QCOMPARE(s->project().screens[0].mode, c64::TextMode::C64ECM);
  QVERIFY(s->colorSlots()->button(3)->isEnabled());
  QCOMPARE(s->colorSlots()->button(1)->text(), QString("Background 2"));
  // four backgrounds: 6, 2, 5, 7
  const int bgs[] = {6, 2, 5, 7};
  for (int which = 0; which < 4; ++which) {
    s->colorSlots()->setPen(which);
    s->paletteBar()->colorClicked(bgs[which]);
  }
  QCOMPARE(s->project().charset.colors.bgColor4, 7);
  // character 32 (space: no pixels) with codes 32, 96, 160, 224 shows each background
  s->action("toolDraw")->trigger();
  s->setSelectedColor(1);
  for (int k = 0; k < 4; ++k) {
    s->setSelectedChar(32 + 64 * k);
    clickCell(s->canvas(), k, 11);
  }
  const QImage img = s->canvas()->image();
  const QVector<QColor> c64 = gfx::c64Colors();
  const QSize cp = s->cellPixels();
  for (int k = 0; k < 4; ++k) QCOMPARE(img.pixelColor(k * cp.width() + 3, 11 * cp.height() + 3).rgb(), c64[bgs[k]].rgb());
  // export keeps the codes
  QCOMPARE(c64::cellChar(cellAt(s, 2, 11)), 160);
  // and it saves and reopens as ECM with its fourth background
  QVERIFY(s->save());
  CharScreenEditor fresh;
  QVERIFY(fresh.loadFile(s->filePath()));
  QCOMPARE(fresh.project().screens[0].mode, c64::TextMode::C64ECM);
  QCOMPARE(fresh.project().charset.colors.bgColor4, 7);
  QVERIFY(!fresh.readOnly());
}

void ScreenGuiTests::mapTileNamesAndOtherMachines() {
  MapEditor* m = openMap();
  // the tile name field follows the selected tile and renames it (one undo step)
  m->setCurrentTile(2);
  auto* name = m->findChild<QLineEdit*>("tileName");
  QCOMPARE(name->text(), QString("brick"));
  name->setText("Red Brick");
  QMetaObject::invokeMethod(name, "editingFinished");
  QCOMPARE(m->project().tiles[2].name, std::string("Red Brick"));
  QVERIFY(m->findChild<QLabel*>("EditorStatus")->text().contains("tile 2 (Red Brick)"));
  m->setCurrentTile(3);
  QCOMPARE(name->text(), QString::fromStdString(m->project().tiles[3].name));
  m->undoStack()->undo();
  QCOMPARE(m->project().tiles[2].name, std::string("brick"));
  m->undoStack()->redo();
  // the source export labels named tiles
  const QString asmPath = m_tmp->filePath("named.asm");
  QVERIFY(m->exportKickAsm(asmPath));
  QVERIFY2(readText(asmPath).contains("_tile_red_brick = 2\n"), qPrintable(readText(asmPath).left(800)));
  // every machine VICE emulates: the mode is offered, painting works, the picture follows
  QStringList modes;
  for (int i = 0; i < m->modeCombo()->count(); ++i) modes << m->modeCombo()->itemText(i);
  for (auto mode : {c64::TextMode::VIC20_8x8, c64::TextMode::VIC20_8x16, c64::TextMode::TEDHires, c64::TextMode::TEDMulticolor,
                    c64::TextMode::C128VDC_80x25, c64::TextMode::C64ECM}) {
    QVERIFY2(modes.contains(QString(c64::textModeName(mode))), c64::textModeName(mode));
    m->setTextMode(mode);
    QCOMPARE(m->project().mode, mode);
    QVERIFY(!m->readOnly());
    QVERIFY(m->canvas()->isEnabled());
    const QSize cp = m->cellPixels();
    QCOMPARE(m->canvas()->image().height() % cp.height(), 0);
    QCOMPARE(m->tileGrid()->count(), static_cast<int>(m->project().tiles.size()));
    m->setCurrentTile(1);
    clickCell(m->canvas(), 3, 2);
    QCOMPARE(m->project().maps[0].tiles[static_cast<std::size_t>(2 * 64 + 3)], 1);
    m->undoStack()->undo();
  }
}

void ScreenGuiTests::screenTextToolTypesScreenCodes() {
  CharScreenEditor* s = openScreen();
  s->setSelectedColor(1);
  // the way VoiceOver and macOS automation press a checkable button: toggle(), no click
  QToolButton* textButton = nullptr;
  for (auto* b : s->findChildren<QToolButton*>())
    if (b->defaultAction() == s->action("toolText")) textButton = b;
  QVERIFY(textButton);
  textButton->toggle();
  QCOMPARE(s->tool(), CellEditor::Tool::Text);
  clickCell(s->canvas(), 3, 10);
  QTest::keyClicks(s->canvas(), "Hi 42!");
  const int expected[] = {8, 9, 32, 52, 50, 33};
  for (int i = 0; i < 6; ++i) QCOMPARE(cellAt(s, 3 + i, 10), c64::makeCell(expected[i], 1));
  QTest::keyClick(s->canvas(), Qt::Key_Backspace);
  QCOMPARE(c64::cellChar(cellAt(s, 8, 10)), 32);
  QCOMPARE(s->undoStack()->count(), 7);
}

void ScreenGuiTests::screenModeAndColors() {
  CharScreenEditor* s = openScreen();
  QVERIFY(!s->isMulticolor());
  QVERIFY(!s->colorSlots()->button(1)->isEnabled());
  s->modeCombo()->setCurrentIndex(1);
  QVERIFY(s->isMulticolor());
  QCOMPARE(s->project().screens[0].mode, c64::TextMode::C64Multicolor);
  QVERIFY(s->colorSlots()->button(1)->isEnabled());
  // pick Multicolor 1, then a color
  QTest::mouseClick(s->colorSlots()->button(1), Qt::LeftButton);
  QTest::mouseClick(s->paletteBar(), Qt::LeftButton, {}, s->paletteBar()->swatchRect(13).center());
  QCOMPARE(s->project().multicolor1, 13);
  QCOMPARE(s->project().charset.colors.multicolor1, 13);
  // background, chosen the way accessibility presses it
  s->colorSlots()->button(0)->toggle();
  QCOMPARE(s->colorSlots()->pen(), 0);
  QTest::mouseClick(s->paletteBar(), Qt::LeftButton, {}, s->paletteBar()->swatchRect(0).center());
  QCOMPARE(s->project().background, 0);
  s->undoStack()->undo();
  s->undoStack()->undo();
  s->undoStack()->undo();
  QVERIFY(!s->isMulticolor());
  QCOMPARE(s->modeCombo()->currentIndex(), 0);
  QCOMPARE(s->project().background, 6);
}

void ScreenGuiTests::screenResizeAndScreens() {
  CharScreenEditor* s = openScreen();
  s->widthSpin()->setValue(30);
  s->heightSpin()->setValue(14);
  QTest::mouseClick(s->findChild<QPushButton*>("buttonApplySize"), Qt::LeftButton);
  QCOMPARE(s->gridWidth(), 30);
  QCOMPARE(s->gridHeight(), 14);
  QCOMPARE(s->canvas()->gridSize(), QSize(30, 14));
  QCOMPARE(c64::cellChar(cellAt(s, 0, 0)), 74);        // the top left kept
  QCOMPARE(cellAt(s, 0, 13), c64::makeCell(32, 1));     // new rows are spaces
  QTest::mouseClick(s->findChild<QPushButton*>("buttonAddScreen"), Qt::LeftButton);
  QCOMPARE(s->project().screens.size(), std::size_t(2));
  QCOMPARE(s->currentScreen(), 1);
  QCOMPARE(s->screenCombo()->count(), 2);
  s->screenCombo()->setCurrentIndex(0);
  QCOMPARE(s->currentScreen(), 0);
  s->screenCombo()->setCurrentIndex(1);
  QTest::mouseClick(s->findChild<QPushButton*>("buttonDeleteScreen"), Qt::LeftButton);
  QCOMPARE(s->project().screens.size(), std::size_t(1));
  s->undoStack()->undo();
  s->undoStack()->undo();
  s->undoStack()->undo();
  QCOMPARE(s->gridWidth(), 40);
}

void ScreenGuiTests::screenExports() {
  CharScreenEditor* s = openScreen();
  const QString asmPath = m_tmp->filePath("title.asm");
  QVERIFY(s->exportKickAsm(asmPath, true));
  const QString src = readText(asmPath);
  QVERIFY(src.contains(".label title_width = 40\n"));
  QVERIFY(src.contains(".label title_height = 12\n"));
  QVERIFY(src.contains(".label title_background = 6\n"));
  QVERIFY(src.contains("title_screen:\n  .byte $4a,$4a"));
  QVERIFY(src.contains("title_charset:\n"));
  QVERIFY(s->exportKickAsm(asmPath, false));
  QVERIFY(!readText(asmPath).contains("title_charset"));
  const QString raw = m_tmp->filePath("title.bin");
  QVERIFY(s->exportRaw(raw));
  const c64::Bytes r = readBytes(raw);
  QCOMPARE(r.size(), std::size_t(40 * 12 * 2));
  QCOMPARE(r[0], 74);              // screen RAM first
  QCOMPARE(r[40 * 12], 14);        // then color RAM
  const QString cs = m_tmp->filePath("charset.bin");
  QVERIFY(s->exportCharset(cs));
  const c64::Bytes c = readBytes(cs);
  QCOMPARE(c.size(), std::size_t(2048));
  QCOMPARE(c[1 * 8 + 1], s->project().charset.chars[1].data[1]);
  const QString png = m_tmp->filePath("title.png");
  QVERIFY(s->exportPng(png));
  QCOMPARE(QImage(png).size(), QSize(320, 96));
  // GIF: the screen at 2x, read back by Qt's own GIF reader
  const QString gif = m_tmp->filePath("title.gif");
  QVERIFY(s->exportGif(gif, false));
  {
    QImageReader reader(gif);
    QCOMPARE(reader.format(), QByteArray("gif"));
    const QImage g = reader.read();
    QCOMPARE(g.size(), QSize(640, 192));
    const QImage p(png);
    for (QPoint at : {QPoint(0, 0), QPoint(5, 3), QPoint(319, 95), QPoint(160, 50)})
      QCOMPARE(g.pixelColor(at * 2).rgb(), p.pixelColor(at).rgb());
  }
  QTest::mouseClick(s->findChild<QPushButton*>("buttonAddScreen"), Qt::LeftButton);
  QVERIFY(s->exportGif(gif, true, 300));
  {
    QImageReader reader(gif);
    QCOMPARE(reader.imageCount(), 2);
    QVERIFY(!reader.read().isNull());
    QCOMPARE(reader.nextImageDelay(), 300);
    QVERIFY(reader.loopCount() != 0);
  }
  s->undoStack()->undo();
  // raw import puts it back
  s->setSelectedChar(1);
  dragCells(s->canvas(), {1, 1}, {20, 1});
  QVERIFY(s->importScreenRaw(raw));
  QCOMPARE(c64::charScreenRaw(s->project(), 0), r);
}

void ScreenGuiTests::screenSaveReloadAndExportOnSave() {
  CharScreenEditor* s = openScreen();
  s->setSelectedChar(1);
  s->setSelectedColor(2);
  clickCell(s->canvas(), 1, 1);
  auto* tabs = m_w->findChild<QTabWidget*>();
  QVERIFY(tabs->tabText(tabs->indexOf(s)).contains("•"));
  QTest::keyClick(s->canvas(), Qt::Key_S, Qt::ControlModifier);   // Cmd+S
  QVERIFY(!s->isDirty());
  QVERIFY(!tabs->tabText(tabs->indexOf(s)).contains("•"));
  const c64::Bytes saved = readBytes(QDir(m_dir).filePath("screen.charscreen"));
  auto reloaded = c64::CharScreenProject::parse(saved);
  QVERIFY(reloaded);
  QCOMPARE(reloaded->screens[0].cells[41], c64::makeCell(1, 2));
  QCOMPARE(reloaded->serialize(), saved);   // stable byte for byte
  // the project's target for this element was written too
  QVERIFY(readText(QDir(m_dir).filePath("screen.asm")).contains("screen_screen:\n  .byte $4a"));
  QVERIFY(readText(QDir(m_dir).filePath("screen.asm")).contains("\n  .byte $4a,$01,$20"));
  CharScreenEditor fresh;
  QVERIFY(fresh.loadFile(QDir(m_dir).filePath("screen.charscreen")));
  QCOMPARE(fresh.project(), *reloaded);
}

// ---------------------------------------------------------------------- map

void ScreenGuiTests::mapPaintsTilesAndPicks() {
  MapEditor* m = openMap();
  QCOMPARE(m->target(), MapEditor::Target::Map);
  QTest::mouseClick(m->tileGrid(), Qt::LeftButton, {}, m->tileGrid()->itemRect(2).center());   // brick
  QCOMPARE(m->currentTile(), 2);
  QVERIFY(m->findChild<QLabel*>("EditorStatus")->text().contains("pen: tile 2 (brick)"));
  clickCell(m->canvas(), 0, 1);
  QCOMPARE(m->project().maps[0].tiles[64], 2);
  dragCells(m->canvas(), {1, 1}, {5, 1});
  for (int x = 1; x <= 5; ++x) QCOMPARE(m->project().maps[0].tiles[static_cast<std::size_t>(64 + x)], 2);
  QCOMPARE(m->undoStack()->count(), 2);
  // right click picks up the tile (grass at the bottom)
  clickCell(m->canvas(), 0, 4, Qt::RightButton);
  QCOMPARE(m->currentTile(), 3);
  m_w->findChild<QAction*>("actionUndo")->trigger();
  QCOMPARE(m->project().maps[0].tiles[66], 0);
}

void ScreenGuiTests::mapEditTileChangesEveryUse() {
  MapEditor* m = openMap();
  m->setCurrentTile(2);   // brick, used on the platforms
  QTest::mouseClick(m->findChild<QToolButton*>("buttonEditTile"), Qt::LeftButton);
  QCOMPARE(m->target(), MapEditor::Target::Tile);
  QCOMPARE(m->canvas()->gridSize(), QSize(2, 2));
  m->setSelectedChar(81);
  m->setSelectedColor(1);
  clickCell(m->canvas(), 1, 0);
  QCOMPARE(m->project().tiles[2].chars[1].character, 81);
  QCOMPARE(m->project().tiles[2].chars[1].color, 1);
  // every place in the map that uses the tile shows it
  int w = 0, h = 0;
  const auto cells = c64::mapCells(m->project(), 0, w, h);
  int uses = 0;
  for (int i = 0; i < 64 * 6; ++i)
    if (m->project().maps[0].tiles[static_cast<std::size_t>(i)] == 2) {
      ++uses;
      const int x = (i % 64) * 2 + 1, y = (i / 64) * 2;
      QCOMPARE(cells[static_cast<std::size_t>(y * w + x)], c64::makeCell(81, 1));
    }
  QVERIFY(uses >= 16);
  // the text tool works on tiles, not on the map
  QVERIFY(m->action("toolText")->isEnabled());
  m->findChild<QToolButton*>("buttonEditMap")->toggle();   // as accessibility presses it
  QCOMPARE(m->target(), MapEditor::Target::Map);
  QVERIFY(!m->action("toolText")->isEnabled());
}

void ScreenGuiTests::mapTilesAndMapsAddDeleteResize() {
  MapEditor* m = openMap();
  QTest::mouseClick(m->findChild<QPushButton*>("buttonAddTile"), Qt::LeftButton);
  QCOMPARE(m->project().tiles.size(), std::size_t(8));
  QCOMPARE(m->currentTile(), 7);
  m->setCurrentTile(2);
  QTest::mouseClick(m->findChild<QPushButton*>("buttonDuplicateTile"), Qt::LeftButton);
  QCOMPARE(m->project().tiles.size(), std::size_t(9));
  QCOMPARE(m->project().tiles[3], [&] {
    auto t = m->project().tiles[2];
    t.name += " copy";
    return t;
  }());
  // the map still shows the same tiles (indices above the copy moved up)
  QCOMPARE(m->project().maps[0].tiles[4 * 64], 4);   // grass was 3
  QTest::mouseClick(m->findChild<QPushButton*>("buttonDeleteTile"), Qt::LeftButton);
  QCOMPARE(m->project().tiles.size(), std::size_t(8));
  QCOMPARE(m->project().maps[0].tiles[4 * 64], 3);
  m->tileWidthSpin()->setValue(3);
  QTest::mouseClick(m->findChild<QPushButton*>("buttonApplyTileSize"), Qt::LeftButton);
  QCOMPARE(m->project().tiles[static_cast<std::size_t>(m->currentTile())].width, 3);
  m->mapWidthSpin()->setValue(80);
  m->mapHeightSpin()->setValue(8);
  QTest::mouseClick(m->findChild<QPushButton*>("buttonApplyMapSize"), Qt::LeftButton);
  QCOMPARE(m->project().maps[0].width, 80);
  QCOMPARE(m->project().maps[0].tiles.size(), std::size_t(80 * 8));
  QCOMPARE(m->canvas()->gridSize(), QSize(80, 8));
  QTest::mouseClick(m->findChild<QPushButton*>("buttonAddMap"), Qt::LeftButton);
  QCOMPARE(m->project().maps.size(), std::size_t(2));
  QCOMPARE(m->mapCombo()->count(), 2);
  QTest::mouseClick(m->findChild<QPushButton*>("buttonDeleteMap"), Qt::LeftButton);
  QCOMPARE(m->project().maps.size(), std::size_t(1));
  while (m->undoStack()->canUndo()) m->undoStack()->undo();
  QVERIFY(!m->isDirty());
  QCOMPARE(m->project().tiles.size(), std::size_t(7));
  QCOMPARE(m->project().maps[0].width, 64);
}

void ScreenGuiTests::mapExportsAndExportOnSave() {
  MapEditor* m = openMap();
  const QString asmPath = m_tmp->filePath("world.asm");
  QVERIFY(m->exportKickAsm(asmPath));
  const QString src = readText(asmPath);
  QVERIFY(src.contains(".label world_width = 64\n"));
  QVERIFY(src.contains(".label world_tile_count = 7\n"));
  QVERIFY(src.contains("world_map:\n"));
  QVERIFY(src.contains("world_tile_chars_3:\n"));
  const QString raw = m_tmp->filePath("map.bin");
  QVERIFY(m->exportMapRaw(raw));
  QCOMPARE(readBytes(raw), m->project().mapData(0));
  QCOMPARE(readBytes(raw).size(), std::size_t(64 * 6));
  const QString tiles = m_tmp->filePath("tiles.bin");
  QVERIFY(m->exportTilesRaw(tiles));
  QCOMPARE(readBytes(tiles), m->project().tileData());
  const QString cs = m_tmp->filePath("charset.bin");
  QVERIFY(m->exportCharset(cs));
  QCOMPARE(readBytes(cs).size(), std::size_t(2048));
  const QString png = m_tmp->filePath("map.png");
  QVERIFY(m->exportPng(png));
  QCOMPARE(QImage(png).size(), QSize(64 * 16, 6 * 16));
  // paint and save: level.mapproject and level.asm are written
  m->setCurrentTile(5);
  clickCell(m->canvas(), 0, 0);
  QVERIFY(m->save());
  auto reloaded = c64::MapProject::parse(readBytes(QDir(m_dir).filePath("level.mapproject")));
  QVERIFY(reloaded);
  QCOMPARE(reloaded->maps[0].tiles[0], 5);
  QCOMPARE(*reloaded, m->project());
  QVERIFY(readText(QDir(m_dir).filePath("level.asm")).contains("level_map:\n  .byte $05,"));
}

void ScreenGuiTests::newFileCreatesScreenAndMap() {
  const QString sp = m_tmp->filePath("new.charscreen");
  QCOMPARE(m_w->createNewFile(sp), sp);
  auto* s = qobject_cast<CharScreenEditor*>(m_w->openGraphics(sp));
  QVERIFY(s);
  QCOMPARE(s->gridWidth(), 40);
  QCOMPARE(s->gridHeight(), 25);
  QCOMPARE(s->project().background, 6);
  const QString mp = m_tmp->filePath("new.mapproject");
  QCOMPARE(m_w->createNewFile(mp), mp);
  auto* m = qobject_cast<MapEditor*>(m_w->openGraphics(mp));
  QVERIFY(m);
  QCOMPARE(m->project().tiles.size(), std::size_t(1));
  QCOMPARE(m->project().maps.size(), std::size_t(1));
  QCOMPARE(s->project().charset.chars[1].data[1], 0x3c);
}

// ---------------------------------------------------------------------- layout

void ScreenGuiTests::layoutIsStableOnHoverAndModeSwitch() {
  for (const QSize size : {QSize(1300, 850), QSize(1280, 800), QSize(1024, 700)}) {
    m_w->resize(size);
    for (int which = 0; which < 3; ++which) {
      CellEditor* e = which == 0 ? static_cast<CellEditor*>(openScreen()) : static_cast<CellEditor*>(openMap());
      if (which == 2) static_cast<MapEditor*>(e)->setTarget(MapEditor::Target::Tile);
      QApplication::processEvents();
      const QString where = QString("%1x%2 editor %3").arg(size.width()).arg(size.height()).arg(which);
      const auto before = layoutOf(e);
      QList<QWidget*> targets{e->canvas(), e->charGrid(), e->charPalette(), e->paletteBar()};
      if (auto* m = qobject_cast<MapEditor*>(e)) targets << m->tileGrid();
      hoverEverywhere(e, targets);
      QString d = diff(before, layoutOf(e));
      QVERIFY2(d.isEmpty(), qPrintable(where + " hover: " + d));
      // a mode switch changes colors, not places
      e->modeCombo()->setCurrentIndex(1);
      QApplication::processEvents();
      d = diff(before, layoutOf(e));
      QVERIFY2(d.isEmpty(), qPrintable(where + " mode switch: " + d));
      e->undoStack()->undo();
      if (which == 2) static_cast<MapEditor*>(e)->setTarget(MapEditor::Target::Map);
      // no control is hidden: all are fully inside the editor
      for (QWidget* w : {static_cast<QWidget*>(e->modeCombo()), static_cast<QWidget*>(e->colorSlots()),
                         static_cast<QWidget*>(e->paletteBar())})
        QVERIFY2(w->visibleRegion().boundingRect().size() == w->size(), qPrintable(where + " " + w->objectName()));
    }
  }
}

void ScreenGuiTests::sideColumnsShrinkFirst() {
  // all four graphics editors: when the window narrows, the side columns give up width first
  m_w->openSampleProject("GraphicsDemo");
  const QString gfxDir = QDir(m_tmp->filePath("samples")).filePath("GraphicsDemo");
  QList<QWidget*> editors{m_w->openGraphics(QDir(gfxDir).filePath("sprites.spriteproject")),
                          m_w->openGraphics(QDir(gfxDir).filePath("chars.charsetproject"))};
  m_w->openSampleProject("ScreenDemo");
  editors << openScreen() << openMap();
  for (QWidget* e : editors) QVERIFY(e);
  for (int width : {1400, 1100, 900}) {
    m_w->resize(width, 800);
    for (QWidget* e : editors) {
      qobject_cast<QTabWidget*>(m_w->findChild<QTabWidget*>())->setCurrentWidget(e);
      QApplication::processEvents();
      auto* cols = e->findChild<gfx::EditorColumns*>("EditorColumns");
      QVERIFY(cols);
      const int left = cols->column(0)->width(), centre = cols->column(1)->width(), right = cols->column(2)->width();
      const int leftMin = cols->column(0)->minimumSizeHint().width();
      const QString where =
          QString("%1 at %2: %3 | %4 | %5").arg(e->metaObject()->className()).arg(width).arg(left).arg(centre).arg(right);
      // either the canvas has its preferred width, or the sides are already at their minimum
      QVERIFY2(centre >= 420 || (right <= 210 && left <= std::max(leftMin, 170) + 1), qPrintable(where));
      QVERIFY2(centre >= 220, qPrintable(where));
    }
  }
}

QTEST_MAIN(ScreenGuiTests)
#include "test_screen_gui.moc"
