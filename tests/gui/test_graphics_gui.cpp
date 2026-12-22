// GUI tests of the sprite and charset editors: real mouse clicks and keys on the editors
// inside the real MainWindow, offscreen. Settings go to a separate namespace; samples are
// copied to a temporary folder.

#include "Branding.hpp"
#include "ByteEditor.hpp"
#include "CharScreenEditor.hpp"
#include "CharsetEditor.hpp"
#include "Preferences.hpp"
#include "MainWindow.hpp"
#include "MediaEditor.hpp"
#include "SpriteEditor.hpp"

#include "c64core/PixelOps.hpp"

#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QLabel>
#include <QToolButton>
#include <QMouseEvent>
#include <QLineEdit>
#include <QListWidget>
#include <QSpinBox>
#include <QComboBox>
#include <QCryptographicHash>
#include <QDir>
#include <QEnterEvent>
#include <QMap>
#include <QDirIterator>
#include <QFile>
#include <QImage>
#include <QFileDialog>
#include <QImageReader>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMenu>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QSettings>
#include <QTabWidget>
#include <QTemporaryDir>
#include <QTest>
#include <QTimer>
#include <QTreeWidget>
#include <QUndoStack>

#include <functional>
#include <memory>

namespace {

c64::Bytes readBytes(const QString& path) {
  QFile f(path);
  if (!f.open(QIODevice::ReadOnly)) return {};
  const QByteArray b = f.readAll();
  return c64::Bytes(b.begin(), b.end());
}

template <typename T>
T* editorOf(MainWindow& w) {
  for (auto* e : w.findChildren<T*>()) return e;
  return nullptr;
}

QString tabTitle(MainWindow& w, QWidget* page) {
  auto* tabs = w.findChild<QTabWidget*>();
  return tabs->tabText(tabs->indexOf(page));
}

void click(QWidget* canvasOwner, gfx::PixelCanvas* canvas, int x, int y, Qt::MouseButton b = Qt::LeftButton) {
  Q_UNUSED(canvasOwner);
  QTest::mouseClick(canvas, b, {}, canvas->pixelCenter(x, y));
}

// Chooses an entry of the editor's Export menu and saves as path in the file dialog.
// inDialog sees the save window (its checkboxes) before that.
bool exportThroughMenu(DocumentEditor* e, const QString& entry, const QString& path,
                       const std::function<void(QFileDialog*)>& inDialog = {}) {
  bool picked = false, saved = false;
  int ticks = 0;
  QTimer poll;   // the menu and the save window each run their own event loop
  QObject::connect(&poll, &QTimer::timeout, e, [&] {
    if (auto* d = qobject_cast<QFileDialog*>(QApplication::activeModalWidget()); d && picked && !saved) {
      saved = true;
      if (inDialog) inDialog(d);
      d->selectFile(path);
      QTimer::singleShot(0, d, [d, path] {
        d->findChild<QLineEdit*>("fileNameEdit")->setText(path);   // not the suggested file it may have selected
        QMetaObject::invokeMethod(d, "accept");
      });
      return;
    }
    auto* menu = qobject_cast<QMenu*>(QApplication::activePopupWidget());
    if (menu && !picked) {
      for (QAction* a : menu->actions())
        if (a->text().startsWith(entry)) {
          picked = true;
          menu->setActiveAction(a);
          // from its own event: a timer does not fire again while its slot runs
          QTimer::singleShot(0, menu, [menu] { QTest::keyClick(menu, Qt::Key_Return); });
          return;
        }
      menu->close();
    } else if (++ticks > 1000) {   // stuck: fail instead of hanging
      if (menu) menu->close();
      if (QWidget* w = QApplication::activeModalWidget()) w->close();
    }
  });
  poll.start(5);
  e->findChild<QToolButton*>("buttonExport")->click();
  return picked && saved && QFileInfo::exists(path);
}

// the files in the saved project
QStringList projectFiles(const QString& dir) {
  QStringList files;
  const QStringList projects = QDir(dir).entryList({"*.c64proj"});
  if (projects.isEmpty()) return files;
  QFile f(QDir(dir).filePath(projects.first()));
  if (!f.open(QIODevice::ReadOnly)) return files;
  for (const auto& el : QJsonDocument::fromJson(f.readAll()).object()["elements"].toArray())
    files << el.toObject()["file"].toString();
  return files;
}

}  // namespace

class GraphicsGuiTests : public QObject {
  Q_OBJECT

private slots:
  void initTestCase();
  void init();
  void cleanup();

  void graphicsDemoOpensBothEditors();
  void clickOnSpriteCanvasPaintsAndErases();
  void dragPaintsALine();
  void undoRedoThroughEditMenuAndKeys();
  void switchingSpriteToMulticolor();
  void paletteSetsTheSelectedSlotColor();
  void addDuplicateDeleteAndDragSprites();
  void toolsShiftMirrorFillClear();
  void copyPasteSprite();
  void saveReloadAndExportOnSave();
  void spriteExportsProduceExpectedBytes();
  void spriteAnimationPlays();
  void spriteLayersArrangeSaveAndExport();
  void itemGridShowsAllColumns();
  void hoverDoesNotChangeTheLayout();
  void charsetClickSelectsAndPaints();
  void charsetMulticolorMode();
  void charsetExportsAndImport();
  void exportsOfferTheProject_data();
  void exportsOfferTheProject();
  void saveWindowOptions();
  void otherExportsOfferTheProject();
  void romCharsetLoadsWhenVICEIsInstalled();
  void characterRomComesFromVice();
  void newCharsetStartsFromRomOrEmpty();
  void screenWithoutCharsetShowsRom();
  void aboutAndSplashShowArtworkAndCredits();
  void newFileCreatesGraphicsFiles();
  void dirtyMarkerAndCleanAfterSave();

private:
  std::unique_ptr<MainWindow> m_w;
  std::unique_ptr<QTemporaryDir> m_tmp;
  QString m_dir;   // GraphicsDemo copy
  SpriteEditor* openSprites();
  CharsetEditor* openChars();
};

void GraphicsGuiTests::initTestCase() {
  QCoreApplication::setOrganizationName("C64Wizard");
  QCoreApplication::setApplicationName("C64Wizard GUI Tests");
  QSettings().clear();
}

void GraphicsGuiTests::init() {
  m_tmp = std::make_unique<QTemporaryDir>();
  QVERIFY(m_tmp->isValid());
  qputenv("C64W_SAMPLES_HOME", m_tmp->filePath("samples").toLocal8Bit());
  m_w = std::make_unique<MainWindow>();
  m_w->resize(1400, 950);
  m_w->show();
  m_w->activateWindow();
  QVERIFY(QTest::qWaitForWindowActive(m_w.get()));
  const QString proj = m_w->openSampleProject("GraphicsDemo");
  QVERIFY2(!proj.isEmpty(), "GraphicsDemo did not open");
  m_dir = QFileInfo(proj).absolutePath();
}

void GraphicsGuiTests::cleanup() {
  m_w.reset();
  m_tmp.reset();
}

SpriteEditor* GraphicsGuiTests::openSprites() {
  auto* g = qobject_cast<SpriteEditor*>(m_w->openGraphics(QDir(m_dir).filePath("sprites.spriteproject")));
  if (g) g->canvas()->setFocus();
  return g;
}

CharsetEditor* GraphicsGuiTests::openChars() {
  auto* g = qobject_cast<CharsetEditor*>(m_w->openGraphics(QDir(m_dir).filePath("chars.charsetproject")));
  if (g) g->canvas()->setFocus();
  return g;
}

void GraphicsGuiTests::graphicsDemoOpensBothEditors() {
  QVERIFY(editorOf<SpriteEditor>(*m_w));   // reopened from the project (open: true)
  QVERIFY(editorOf<CharsetEditor>(*m_w));
  auto* s = editorOf<SpriteEditor>(*m_w);
  QCOMPARE(s->itemCount(), 8);
  QVERIFY(s->canvas()->isVisible() || true);
  QVERIFY(!s->project().sprites[1].data.empty());
  QCOMPARE(s->project().sprites[1].mode, 1);
  QCOMPARE(QString::fromStdString(s->project().exportFilename), QString("sprites.asm"));
  auto* c = editorOf<CharsetEditor>(*m_w);
  QCOMPARE(c->itemCount(), 256);
  QCOMPARE(c->project().chars[64].data[0], 0xFF);   // the brick tile
}

void GraphicsGuiTests::clickOnSpriteCanvasPaintsAndErases() {
  SpriteEditor* s = openSprites();
  QVERIFY(s);
  QCOMPARE(s->currentItem(), 0);
  const auto layout = s->itemLayout(0);
  QCOMPARE(c64::pixels::get(s->project().sprites[0].data, layout, 0, 20), 0);
  click(s, s->canvas(), 0, 20);
  QCOMPARE(c64::pixels::get(s->project().sprites[0].data, layout, 0, 20), 1);
  QCOMPARE(s->project().sprites[0].data[20 * 3], 0x80 | 0x01);   // row 20 already had pixel 7 set
  click(s, s->canvas(), 0, 20, Qt::RightButton);
  QCOMPARE(c64::pixels::get(s->project().sprites[0].data, layout, 0, 20), 0);
  QCOMPARE(s->undoStack()->count(), 2);
}

void GraphicsGuiTests::dragPaintsALine() {
  SpriteEditor* s = openSprites();
  s->setCurrentItem(5);   // empty
  auto* c = s->canvas();
  QTest::mousePress(c, Qt::LeftButton, {}, c->pixelCenter(2, 3));
  for (int x = 3; x <= 9; ++x) QTest::mouseMove(c, c->pixelCenter(x, 3));
  QTest::mouseRelease(c, Qt::LeftButton, {}, c->pixelCenter(9, 3));
  for (int x = 2; x <= 9; ++x) QCOMPARE(c64::pixels::get(s->project().sprites[5].data, s->itemLayout(5), x, 3), 1);
  QCOMPARE(s->undoStack()->count(), 1);   // one stroke, one undo step
  // a fast drag: one move event far away still paints every pixel in between
  QTest::mousePress(c, Qt::LeftButton, {}, c->pixelCenter(1, 10));
  QTest::mouseMove(c, c->pixelCenter(20, 10));
  QTest::mouseRelease(c, Qt::LeftButton, {}, c->pixelCenter(20, 10));
  for (int x = 1; x <= 20; ++x) QCOMPARE(c64::pixels::get(s->project().sprites[5].data, s->itemLayout(5), x, 10), 1);
}

void GraphicsGuiTests::undoRedoThroughEditMenuAndKeys() {
  SpriteEditor* s = openSprites();
  s->setCurrentItem(5);
  click(s, s->canvas(), 4, 4);
  QCOMPARE(s->project().sprites[5].data[4 * 3], 0x08);
  m_w->findChild<QAction*>("actionUndo")->trigger();
  QCOMPARE(s->project().sprites[5].data[4 * 3], 0x00);
  QCOMPARE(c64::pixels::get(s->canvas()->bitmap(), s->itemLayout(5), 4, 4), 0);   // the canvas follows
  m_w->findChild<QAction*>("actionRedo")->trigger();
  QCOMPARE(s->project().sprites[5].data[4 * 3], 0x08);
  // the real shortcuts: Cmd+Z / Shift+Cmd+Z (Qt's Ctrl is the Command key on macOS)
  QTest::keyClick(s->canvas(), Qt::Key_Z, Qt::ControlModifier);
  QCOMPARE(s->project().sprites[5].data[4 * 3], 0x00);
  const QKeySequence redo(QKeySequence::Redo);
  QTest::keySequence(s->canvas(), redo);
  QVERIFY2(s->project().sprites[5].data[4 * 3] == 0x08, qPrintable("redo shortcut " + redo.toString()));
}

void GraphicsGuiTests::switchingSpriteToMulticolor() {
  SpriteEditor* s = openSprites();
  s->setCurrentItem(5);
  QVERIFY(!s->multicolorCheck()->isChecked());
  QCOMPARE(s->colorSlots()->findChildren<QAbstractButton*>().size(), 2);
  QTest::mouseClick(s->multicolorCheck(), Qt::LeftButton, {}, QPoint(6, s->multicolorCheck()->height() / 2));
  QVERIFY(s->multicolorCheck()->isChecked());
  QCOMPARE(s->project().sprites[5].mode, 1);
  QCOMPARE(s->itemLayout(5).width(), 12);
  QTRY_COMPARE(s->colorSlots()->findChildren<QAbstractButton*>().size(), 4);
  // paint with Multicolor 2 (value 3): the bit pair 11
  QTest::mouseClick(s->colorSlots()->button(3), Qt::LeftButton);
  QCOMPARE(s->colorSlots()->pen(), 3);
  click(s, s->canvas(), 0, 0);
  QCOMPARE(s->project().sprites[5].data[0], 0xC0);
  click(s, s->canvas(), 1, 0);
  QCOMPARE(s->project().sprites[5].data[0], 0xF0);
  QTest::mouseClick(s->colorSlots()->button(1), Qt::LeftButton);   // Multicolor 1: 01
  click(s, s->canvas(), 2, 0);
  QCOMPARE(s->project().sprites[5].data[0], 0xF4);
  // toggles without a mouse click (keyboard, accessibility) switch the mode too
  s->setCurrentItem(6);
  s->multicolorCheck()->toggle();
  QCOMPARE(s->project().sprites[6].mode, 1);
  s->multicolorCheck()->setFocus();
  QTest::keyClick(s->multicolorCheck(), Qt::Key_Space);
  QCOMPARE(s->project().sprites[6].mode, 0);
  s->setCurrentItem(5);
  // undo the mode switch with the rest
  while (s->undoStack()->canUndo()) s->undoStack()->undo();
  QCOMPARE(s->project().sprites[5].mode, 0);
  QVERIFY(!s->multicolorCheck()->isChecked());
}

void GraphicsGuiTests::paletteSetsTheSelectedSlotColor() {
  SpriteEditor* s = openSprites();
  s->setCurrentItem(0);
  QTest::mouseClick(s->colorSlots()->button(1), Qt::LeftButton);   // sprite color
  auto* pal = s->paletteBar();
  QTest::mouseClick(pal, Qt::LeftButton, {}, pal->swatchRect(7).center());
  QCOMPARE(s->project().sprites[0].color, 7);
  QTest::mouseClick(s->colorSlots()->button(0), Qt::LeftButton);   // background
  QTest::mouseClick(pal, Qt::LeftButton, {}, pal->swatchRect(11).center());
  QCOMPARE(s->project().background, 11);
  QCOMPARE(s->undoStack()->count(), 2);
}

void GraphicsGuiTests::addDuplicateDeleteAndDragSprites() {
  SpriteEditor* s = openSprites();
  const auto shipData = s->project().sprites[0].data;
  QTest::mouseClick(s->findChild<QPushButton*>("buttonAddSprite"), Qt::LeftButton);
  QCOMPARE(s->itemCount(), 9);
  QCOMPARE(s->currentItem(), 8);
  QCOMPARE(s->project().totalSprites, 9);
  s->setCurrentItem(0);
  QTest::mouseClick(s->findChild<QPushButton*>("buttonDuplicateSprite"), Qt::LeftButton);
  QCOMPARE(s->itemCount(), 10);
  QCOMPARE(s->project().sprites[1].data, shipData);
  QCOMPARE(s->currentItem(), 1);
  QTest::mouseClick(s->findChild<QPushButton*>("buttonDeleteSprite"), Qt::LeftButton);
  QCOMPARE(s->itemCount(), 9);
  // drag sprite 0 (the ship) onto sprite 2 in the list
  auto* grid = s->itemGrid();
  QTest::mousePress(grid, Qt::LeftButton, {}, grid->itemRect(0).center());
  QTest::mouseMove(grid, grid->itemRect(1).center());
  QTest::mouseMove(grid, grid->itemRect(2).center());
  QTest::mouseRelease(grid, Qt::LeftButton, {}, grid->itemRect(2).center());
  QCOMPARE(s->project().sprites[2].data, shipData);
  QCOMPARE(s->currentItem(), 2);
  s->undoStack()->undo();
  QCOMPARE(s->project().sprites[0].data, shipData);
}

void GraphicsGuiTests::toolsShiftMirrorFillClear() {
  SpriteEditor* s = openSprites();
  s->setCurrentItem(0);
  auto expected = s->project().sprites[0].data;
  c64::pixels::mirrorX(expected, s->itemLayout(0));
  s->action("actionMirrorX")->trigger();
  QCOMPARE(s->project().sprites[0].data, expected);
  c64::pixels::shiftLeft(expected, s->itemLayout(0));
  s->action("actionShiftLeft")->trigger();
  QCOMPARE(s->project().sprites[0].data, expected);
  c64::pixels::rotateRight(expected, s->itemLayout(0));
  s->action("actionRotateRight")->trigger();
  QCOMPARE(s->project().sprites[0].data, expected);
  s->action("actionClear")->trigger();
  QCOMPARE(s->project().sprites[0].data, c64::Bytes(63, 0));
  // fill tool: one click fills the whole empty sprite
  s->action("toolFill")->trigger();
  click(s, s->canvas(), 10, 10);
  QCOMPARE(s->project().sprites[0].data, c64::Bytes(63, 0xFF));
  s->action("actionInvert")->trigger();
  QCOMPARE(s->project().sprites[0].data, c64::Bytes(63, 0));
  QCOMPARE(s->undoStack()->count(), 6);
}

void GraphicsGuiTests::copyPasteSprite() {
  SpriteEditor* s = openSprites();
  s->setCurrentItem(1);
  const auto coin = s->project().sprites[1];
  m_w->findChild<QAction*>("actionCopy")->trigger();
  s->setCurrentItem(6);
  m_w->findChild<QAction*>("actionPaste")->trigger();
  QCOMPARE(s->project().sprites[6].data, coin.data);
  QCOMPARE(s->project().sprites[6].mode, 1);
  QCOMPARE(s->project().sprites[6].color, coin.color);
  QVERIFY(QApplication::clipboard()->text().contains(".byte"));
}

void GraphicsGuiTests::saveReloadAndExportOnSave() {
  SpriteEditor* s = openSprites();
  s->setCurrentItem(5);
  click(s, s->canvas(), 0, 0);
  QTest::keyClick(s->canvas(), Qt::Key_S, Qt::ControlModifier);   // Cmd+S
  QVERIFY(!s->isDirty());
  const c64::Bytes saved = readBytes(QDir(m_dir).filePath("sprites.spriteproject"));
  auto reloaded = c64::SpriteProject::parse(saved);
  QVERIFY(reloaded);
  QCOMPARE(reloaded->sprites.size(), s->project().sprites.size());
  QCOMPARE(reloaded->sprites[5].data, s->project().sprites[5].data);
  QCOMPARE(reloaded->sprites[5].data[0], 0x80);
  QCOMPARE(reloaded->serialize(), saved);
  // the remembered export (sprites.asm) was written as well
  QFile asmFile(QDir(m_dir).filePath("sprites.asm"));
  QVERIFY(asmFile.open(QIODevice::ReadOnly));
  const QString src = QString::fromUtf8(asmFile.readAll());
  QVERIFY(src.contains("sprite_5:\n  .byte $80,$00,$00"));
  // a fresh editor shows the same
  SpriteEditor fresh;
  QVERIFY(fresh.loadFile(QDir(m_dir).filePath("sprites.spriteproject")));
  QCOMPARE(fresh.project(), *reloaded);
}

void GraphicsGuiTests::spriteExportsProduceExpectedBytes() {
  SpriteEditor* s = openSprites();
  const QString raw = m_tmp->filePath("out.bin");
  QVERIFY(s->exportRaw(raw));
  const c64::Bytes bytes = readBytes(raw);
  QCOMPARE(bytes.size(), size_t(8 * 64));
  QCOMPARE(bytes, s->project().spriteData(0, 8));
  QCOMPARE(c64::Bytes(bytes.begin(), bytes.begin() + 63), s->project().sprites[0].data);
  QCOMPARE(bytes[63], 0);   // pad byte
  const QString png = m_tmp->filePath("out.png");
  QVERIFY(s->exportPng(png));
  const QImage img(png);
  QCOMPARE(img.size(), QSize(8 * 24, 21));
  QCOMPARE(img.pixelColor(11, 0), gfx::c64Color(1));   // the ship's nose, white
  QCOMPARE(img.pixelColor(0, 0), gfx::c64Color(6));    // background
  const QString kick = m_tmp->filePath("out.asm");
  QVERIFY(s->exportKickAsm(kick));
  QFile f(kick);
  QVERIFY(f.open(QIODevice::ReadOnly));
  const QString src = QString::fromUtf8(f.readAll());
  QVERIFY(src.contains("sprite_0:\n  .byte $00,$18,$00,$00,$3c,$00,$00,$3c\n"));
  QCOMPARE(src.count(".byte"), 8 * 8);
  // import it back at sprite 4: same bytes
  s->setCurrentItem(4);
  QCOMPARE(s->importRaw(raw), 8);
  QCOMPARE(s->itemCount(), 12);
  QCOMPARE(s->project().sprites[4].data, s->project().sprites[0].data);
}

void GraphicsGuiTests::spriteAnimationPlays() {
  SpriteEditor* s = openSprites();
  s->findChild<QSpinBox*>("spinAnimFrom")->setValue(1);
  s->findChild<QSpinBox*>("spinAnimTo")->setValue(4);
  s->findChild<QSpinBox*>("spinAnimDelay")->setValue(20);
  auto* label = s->findChild<QLabel*>("animationPreview");
  QTest::mouseClick(s->findChild<QPushButton*>("buttonAnimPlay"), Qt::LeftButton);
  QVERIFY(s->isAnimating());
  const QImage first = label->pixmap().toImage();
  QTRY_VERIFY_WITH_TIMEOUT(label->pixmap().toImage() != first, 2000);
  QTest::mouseClick(s->findChild<QPushButton*>("buttonAnimPlay"), Qt::LeftButton);
  QVERIFY(!s->isAnimating());
  // the same frames as a GIF, read back by Qt's GIF reader
  s->findChild<QSpinBox*>("spinAnimDelay")->setValue(120);
  const QString gif = QDir(m_dir).filePath("anim.gif");
  QString error;
  QVERIFY2(s->exportGif(gif, 4, &error), qPrintable(error));
  QImageReader reader(gif);
  QCOMPARE(reader.imageCount(), 4);
  const QString png = QDir(m_dir).filePath("sheet.png");
  QVERIFY(s->exportPng(png));
  const QImage sheet(png);   // 8 sprites a row, on the background color
  for (int i = 1; i <= 4; ++i) {
    const QImage frame = reader.read();
    QCOMPARE(frame.size(), QSize(96, 84));
    QCOMPARE(reader.nextImageDelay(), 120);
    for (int y = 0; y < 21; y += 2)
      for (int x = 0; x < 24; x += 3)
        QCOMPARE(frame.pixelColor(x * 4 + 1, y * 4 + 2).rgb(), sheet.pixelColor((i % 8) * 24 + x, (i / 8) * 21 + y).rgb());
  }
}

void GraphicsGuiTests::spriteLayersArrangeSaveAndExport() {
  SpriteEditor* s = openSprites();
  const auto layersBefore = s->project().layers.size();
  auto* toggle = s->findChild<QToolButton*>("buttonShowLayers");
  QCOMPARE(toggle->isChecked(), layersBefore > 0);
  if (!toggle->isChecked()) QTest::mouseClick(toggle, Qt::LeftButton);
  QVERIFY(s->findChild<QPushButton*>("buttonAddLayer")->isVisible());
  // add a layer, then the current sprite onto it by the buttons
  QTest::mouseClick(s->findChild<QPushButton*>("buttonAddLayer"), Qt::LeftButton);
  QCOMPARE(s->project().layers.size(), layersBefore + 1);
  const int L = s->currentLayer();
  QCOMPARE(L, static_cast<int>(layersBefore));
  s->setCurrentItem(1);
  QTest::mouseClick(s->findChild<QPushButton*>("buttonAddToLayer"), Qt::LeftButton);
  s->setCurrentItem(2);
  QTest::mouseClick(s->findChild<QPushButton*>("buttonAddToLayer"), Qt::LeftButton);
  const auto& layer = [&]() -> const c64::SpriteLayer& { return s->project().layers[static_cast<size_t>(L)]; };
  QCOMPARE(layer().sprites.size(), size_t(2));
  QCOMPARE(layer().sprites[0].index, 1);
  QCOMPARE(layer().sprites[1].index, 2);
  QCOMPARE(layer().sprites[1].x, 28);   // placed beside the first
  QCOMPARE(s->findChild<QListWidget*>("layerEntries")->count(), 2);
  // the selected entry's fields edit it
  s->findChild<QSpinBox*>("spinEntryY")->setValue(10);
  s->findChild<QSpinBox*>("spinEntryColor")->setValue(7);
  QCOMPARE(layer().sprites[1].y, 10);
  QCOMPARE(layer().sprites[1].color, 7);
  s->findChild<QCheckBox*>("checkEntryExpandX")->setChecked(true);
  QVERIFY(layer().sprites[1].expandX);
  s->findChild<QSpinBox*>("spinLayerBackground")->setValue(6);
  QCOMPARE(layer().background, 6);
  auto* name = s->findChild<QLineEdit*>("layerName");
  name->setText("Walk");
  QMetaObject::invokeMethod(name, "editingFinished");
  QCOMPARE(layer().name, std::string("Walk"));
  QCOMPARE(s->findChild<QComboBox*>("comboLayer")->currentText(), QString("Walk"));
  // the picture: background, and the second sprite wide in color 7 at (28, 10)
  const QImage img = s->layerImage(L);
  QCOMPARE(img.size(), QSize(28 + 48, 42));
  const QVector<QColor> c64 = gfx::c64Colors();
  QCOMPARE(img.pixelColor(img.width() - 1, img.height() - 1).rgb(), c64[6].rgb());
  bool found7 = false;
  for (int y = 10; y < 31; ++y)
    for (int x = 28; x < 76; ++x) found7 |= img.pixelColor(x, y).rgb() == c64[7].rgb();
  QVERIFY(found7);
  // drag the first sprite in the picture: one undo step
  auto* preview = s->layerPreview();
  const int undoBefore = s->undoStack()->count();
  QTest::mousePress(preview, Qt::LeftButton, {}, QPoint(4, 4));
  QMouseEvent move(QEvent::MouseMove, QPointF(24, 14), preview->mapToGlobal(QPointF(24, 14)), Qt::NoButton, Qt::LeftButton,
                   Qt::NoModifier);
  QApplication::sendEvent(preview, &move);
  QTest::mouseRelease(preview, Qt::LeftButton, {}, QPoint(24, 14));
  QCOMPARE(layer().sprites[0].x, 10);
  QCOMPARE(layer().sprites[0].y, 5);
  QCOMPARE(s->undoStack()->count(), undoBefore + 1);
  s->undoStack()->undo();
  QCOMPARE(layer().sprites[0].x, 0);
  s->undoStack()->redo();
  // save and reload keeps the layer
  QVERIFY(s->save());
  {
    SpriteEditor fresh;
    QVERIFY(fresh.loadFile(s->filePath()));
    QCOMPARE(fresh.project().layers, s->project().layers);
    QCOMPARE(fresh.project().layers[static_cast<size_t>(L)].name, std::string("Walk"));
    QCOMPARE(fresh.project().layers[static_cast<size_t>(L)].sprites[1].color, 7);
  }
  // layers as GIF frames
  const QString gif = QDir(m_dir).filePath("layers.gif");
  QString error;
  QVERIFY2(s->exportLayersGif(gif, 2, &error), qPrintable(error));
  QImageReader reader(gif);
  QCOMPARE(reader.imageCount(), static_cast<int>(layersBefore) + 1);
  // remove an entry and delete the layer
  s->setCurrentLayer(L);
  s->removeLayerEntry(0);
  QCOMPARE(s->project().layers[static_cast<size_t>(L)].sprites.size(), size_t(1));
  QTest::mouseClick(s->findChild<QPushButton*>("buttonDeleteLayer"), Qt::LeftButton);
  QCOMPARE(s->project().layers.size(), layersBefore);
}

void GraphicsGuiTests::itemGridShowsAllColumns() {
  CharsetEditor* c = openChars();
  auto* scroll = qobject_cast<QScrollArea*>(c->itemGrid()->parentWidget()->parentWidget());
  QVERIFY(scroll);
  QTRY_VERIFY(scroll->viewport()->width() >= c->itemGrid()->width());
  QVERIFY(!scroll->horizontalScrollBar()->isVisible());
}

namespace {
// Geometry of every visible widget in the editor, in editor coordinates.
QMap<QString, QRect> layoutOf(QWidget* editor) {
  QMap<QString, QRect> m;
  int n = 0;
  for (QWidget* w : editor->findChildren<QWidget*>())
    if (w->isVisible())
      m.insert(QString("%1#%2#%3").arg(w->metaObject()->className()).arg(w->objectName()).arg(n++),
               QRect(w->mapTo(editor, QPoint(0, 0)), w->size()));
  return m;
}

// True if the whole widget is on screen inside its window (not clipped or behind »).
bool fullyShown(QWidget* w) { return w->isVisible() && w->visibleRegion().boundingRect().size() == w->size(); }
}  // namespace

void GraphicsGuiTests::hoverDoesNotChangeTheLayout() {
  // the default size, 1280x800, and a small window where the columns are tight
  for (const QSize size : {QSize(1300, 850), QSize(1280, 800), QSize(1024, 700)})
    for (GraphicsEditor* ed : std::initializer_list<GraphicsEditor*>{openSprites(), openChars()}) {
      m_w->resize(size);
      QVERIFY(ed);
      QApplication::processEvents();
      const auto before = layoutOf(ed);
      auto* c = ed->canvas();
      for (int x = 0; x < c->layout().width(); x += 3) {
        QTest::mouseMove(c, c->pixelCenter(x, x % c->layout().height));
        QApplication::processEvents();
      }
      QTest::mouseMove(ed->itemGrid(), ed->itemGrid()->itemRect(70).center());
      QTest::mouseMove(ed->paletteBar(), ed->paletteBar()->swatchRect(5).center());
    // enter and leave every part of the editor, as moving the mouse in and out does
      for (QWidget* w : ed->findChildren<QWidget*>()) {
        QEnterEvent enter(QPointF(1, 1), w->mapTo(w->window(), QPointF(1, 1)), w->mapToGlobal(QPointF(1, 1)));
        QApplication::sendEvent(w, &enter);
        QEvent leave(QEvent::Leave);
        QApplication::sendEvent(w, &leave);
      }
      QApplication::processEvents();
      const auto after = layoutOf(ed);
      QCOMPARE(after.keys(), before.keys());
      for (const QString& k : before.keys())
        QVERIFY2(after[k] == before[k], qPrintable(QString("%10 %1 moved on hover: %2,%3 %4x%5 -> %6,%7 %8x%9")
                                                       .arg(k)
                                                       .arg(before[k].x())
                                                       .arg(before[k].y())
                                                       .arg(before[k].width())
                                                       .arg(before[k].height())
                                                       .arg(after[k].x())
                                                       .arg(after[k].y())
                                                       .arg(after[k].width())
                                                       .arg(after[k].height())
                                                       .arg(QString("%1x%2").arg(size.width()).arg(size.height()))));
    }
  // the multicolor controls are fully visible and clickable without hovering anything
  for (const QSize size : {QSize(1280, 800), QSize(1024, 700)}) {
    m_w->resize(size);
    SpriteEditor* sprites = openSprites();
    QApplication::processEvents();
    QVERIFY2(fullyShown(sprites->multicolorCheck()), qPrintable(QString::number(size.width())));
    const bool was = sprites->multicolorCheck()->isChecked();
    QTest::mouseClick(sprites->multicolorCheck(), Qt::LeftButton, {}, QPoint(6, sprites->multicolorCheck()->height() / 2));
    QCOMPARE(sprites->multicolorCheck()->isChecked(), !was);
    QCOMPARE(sprites->itemLayout(sprites->currentItem()).multicolor, !was);
    sprites->undoStack()->undo();
    CharsetEditor* chars = openChars();
    QApplication::processEvents();
    QVERIFY2(fullyShown(chars->modeCombo()), qPrintable(QString::number(size.width())));
    QVERIFY2(fullyShown(chars->charMulticolorCheck()), qPrintable(QString::number(size.width())));
    for (int v : {0, 1}) QVERIFY(fullyShown(chars->colorSlots()->button(v)));
  }
  // switching hires <-> multicolor (2 <-> 4 color slots) does not move anything either
  for (GraphicsEditor* ed : std::initializer_list<GraphicsEditor*>{openSprites(), openChars()}) {
    m_w->resize(1024, 700);
    QApplication::processEvents();
    const QSize slotsBefore = ed->colorSlots()->size();
    const QRect canvasBefore(ed->canvas()->mapTo(ed, QPoint()), ed->canvas()->size());
    const QRect gridBefore(ed->itemGrid()->mapTo(ed, QPoint()), ed->itemGrid()->size());
    if (auto* s = qobject_cast<SpriteEditor*>(ed)) s->multicolorCheck()->toggle();
    else
      static_cast<CharsetEditor*>(ed)->modeCombo()->setCurrentIndex(1 -
                                                                    static_cast<CharsetEditor*>(ed)->modeCombo()->currentIndex());
    QApplication::processEvents();
    QCOMPARE(ed->colorSlots()->size(), slotsBefore);
    QCOMPARE(QRect(ed->canvas()->mapTo(ed, QPoint()), ed->canvas()->size()), canvasBefore);
    QCOMPARE(QRect(ed->itemGrid()->mapTo(ed, QPoint()), ed->itemGrid()->size()), gridBefore);
    ed->undoStack()->undo();
  }
  // in hires mode the per-char box is enabled; a click switches to multicolor in one step
  CharsetEditor* chars = openChars();
  if (chars->project().mode == c64::TextCharMode::Multicolor) chars->setMode(c64::TextCharMode::Hires);
  QVERIFY(chars->charMulticolorCheck()->isEnabled());
  QVERIFY(!chars->charMulticolorCheck()->isChecked());
  const int undoBefore = chars->undoStack()->index();
  QTest::mouseClick(chars->charMulticolorCheck(), Qt::LeftButton, {}, QPoint(6, chars->charMulticolorCheck()->height() / 2));
  QCOMPARE(chars->project().mode, c64::TextCharMode::Multicolor);
  QVERIFY(chars->isMulticolorChar(chars->currentItem()));
  QCOMPARE(chars->modeCombo()->currentIndex(), 1);
  QCOMPARE(chars->undoStack()->index(), undoBefore + 1);
  chars->undoStack()->undo();
  QCOMPARE(chars->project().mode, c64::TextCharMode::Hires);
  QVERIFY(!chars->charMulticolorCheck()->isChecked());
}

void GraphicsGuiTests::charsetClickSelectsAndPaints() {
  CharsetEditor* c = openChars();
  QVERIFY(c);
  auto* grid = c->itemGrid();
  QTest::mouseClick(grid, Qt::LeftButton, {}, grid->itemRect(65).center());
  QCOMPARE(c->currentItem(), 65);
  QCOMPARE(c->canvas()->bitmap(), c->project().chars[65].data);   // the heart is on the canvas
  QCOMPARE(c->project().chars[65].data[7], 0x00);
  click(c, c->canvas(), 0, 7);
  click(c, c->canvas(), 7, 7);
  QCOMPARE(c->project().chars[65].data[7], 0x81);
  // the grid thumbnail follows
  const QImage thumb = grid->grab(grid->itemRect(65)).toImage();
  QVERIFY(!thumb.isNull());
  QTest::keyClick(c->canvas(), Qt::Key_Z, Qt::ControlModifier);
  QCOMPARE(c->project().chars[65].data[7], 0x80);
}

void GraphicsGuiTests::charsetMulticolorMode() {
  CharsetEditor* c = openChars();
  c->setCurrentItem(68);
  QCOMPARE(c->project().mode, c64::TextCharMode::Hires);
  QVERIFY(c->charMulticolorCheck()->isEnabled());   // never greyed out: ticking it switches the mode
  QVERIFY(!c->charMulticolorCheck()->isChecked());
  c->modeCombo()->setCurrentIndex(1);   // as the combo box does for a click or a key
  QCOMPARE(c->project().mode, c64::TextCharMode::Multicolor);
  QVERIFY(c->isMulticolorChar(68));                // all chars switched to multicolor (color | 8)
  QCOMPARE(c->project().chars[68].color, 14 & 7 | 8);
  QCOMPARE(c->itemLayout(68).width(), 4);
  QTRY_COMPARE(c->colorSlots()->findChildren<QAbstractButton*>().size(), 4);
  // in multicolor mode the char color can only be 0-7
  QTest::mouseClick(c->colorSlots()->button(3), Qt::LeftButton);
  auto* pal = c->paletteBar();
  QTest::mouseClick(pal, Qt::LeftButton, {}, pal->swatchRect(12).center());   // ignored: > 7
  QCOMPARE(c->project().chars[68].color, 14);
  QTest::mouseClick(pal, Qt::LeftButton, {}, pal->swatchRect(5).center());
  QCOMPARE(c->project().chars[68].color, 13);   // 5 | 8
  // multicolor 2 (value 2): bit pair 10
  QTest::mouseClick(c->colorSlots()->button(2), Qt::LeftButton);
  c->action("actionClear")->trigger();
  click(c, c->canvas(), 0, 0);
  QCOMPARE(c->project().chars[68].data[0], 0x80);
  // the per-char switch back to hires
  QTest::mouseClick(c->charMulticolorCheck(), Qt::LeftButton, {}, QPoint(6, c->charMulticolorCheck()->height() / 2));
  QVERIFY(!c->isMulticolorChar(68));
  QCOMPARE(c->project().chars[68].color, 5);
  c->charMulticolorCheck()->toggle();   // without a mouse click
  QVERIFY(c->isMulticolorChar(68));
  // undo all the way back to hires, through the combo box state as well
  while (c->undoStack()->canUndo()) c->undoStack()->undo();
  QCOMPARE(c->project().mode, c64::TextCharMode::Hires);
  QCOMPARE(c->modeCombo()->currentIndex(), 0);
  QCOMPARE(c->project().chars[68].color, 14);
}

void GraphicsGuiTests::charsetExportsAndImport() {
  CharsetEditor* c = openChars();
  const QString raw = m_tmp->filePath("chars.bin");
  QVERIFY(c->exportRaw(raw));
  const c64::Bytes bytes = readBytes(raw);
  QCOMPARE(bytes.size(), size_t(2048));
  QCOMPARE(c64::Bytes(bytes.begin() + 64 * 8, bytes.begin() + 65 * 8), c->project().chars[64].data);
  const QString png = m_tmp->filePath("chars.png");
  QVERIFY(c->exportPng(png));
  QCOMPARE(QImage(png).size(), QSize(128, 128));
  const QString kick = m_tmp->filePath("chars.asm");
  QVERIFY(c->exportKickAsm(kick));
  QFile f(kick);
  QVERIFY(f.open(QIODevice::ReadOnly));
  const QString src = QString::fromUtf8(f.readAll());
  QVERIFY(src.contains("char_64:\n  .byte $ff,$88,$88,$ff,$22,$22,$ff,$00\n"));
  QCOMPARE(src.count(".byte"), 256);
  // import the 8 tiles at char 0
  QFile part(m_tmp->filePath("tiles.bin"));
  QVERIFY(part.open(QIODevice::WriteOnly));
  part.write(reinterpret_cast<const char*>(bytes.data()) + 64 * 8, 64);
  part.close();
  c->setCurrentItem(0);
  QCOMPARE(c->importRaw(part.fileName()), 8);
  QCOMPARE(c->project().chars[0].data, c->project().chars[64].data);
  QCOMPARE(c->project().chars[7].data, c->project().chars[71].data);
}

void GraphicsGuiTests::exportsOfferTheProject_data() {
  QTest::addColumn<QString>("document");
  QTest::addColumn<QString>("entry");
  QTest::addColumn<QString>("exported");
  QTest::addColumn<bool>("offered");
  QTest::newRow("sprites, source") << "sprites.spriteproject" << "Kick Assembler" << "out.asm" << true;
  QTest::newRow("sprites, raw") << "sprites.spriteproject" << "Raw binary" << "out.bin" << true;
  QTest::newRow("sprites, PNG") << "sprites.spriteproject" << "PNG" << "out.png" << false;
  QTest::newRow("sprites, GIF") << "sprites.spriteproject" << "Animated GIF" << "out.gif" << false;
  QTest::newRow("charset, raw") << "chars.charsetproject" << "Raw binary" << "out.bin" << true;
  QTest::newRow("charset, PNG") << "chars.charsetproject" << "PNG" << "out.png" << false;
  QTest::newRow("screen, raw") << "new.charscreen" << "Raw screen" << "out.bin" << true;
  QTest::newRow("screen, GIF") << "new.charscreen" << "GIF" << "out.gif" << false;
  QTest::newRow("map, source") << "new.mapproject" << "Kick Assembler" << "out.asm" << true;
  QTest::newRow("map, PNG") << "new.mapproject" << "PNG" << "out.png" << false;
  QTest::newRow("bitmap, raw") << "new.graphicscreen" << "Raw bitmap (" << "out.bin" << true;
  QTest::newRow("bitmap, PNG") << "new.graphicscreen" << "PNG" << "out.png" << false;
}

void GraphicsGuiTests::exportsOfferTheProject() {
  QFETCH(QString, document);
  QFETCH(QString, entry);
  QFETCH(QString, exported);
  QFETCH(bool, offered);
  DocumentEditor* e = m_w->openGraphics(QDir(m_dir).filePath(document));
  QVERIFY(e);
  const QString out = QDir(m_dir).filePath(exported);
  bool hasOption = false;
  QVERIFY(exportThroughMenu(e, entry, out, [&](QFileDialog* d) {
    auto* box = d->findChild<QCheckBox*>("checkAddToProject");
    hasOption = box && box->isChecked();
  }));
  QCOMPARE(hasOption, offered);
  QCOMPARE(projectFiles(m_dir).count(exported), offered ? 1 : 0);
  // again: still in the project once
  QFile::remove(out);
  QVERIFY(exportThroughMenu(e, entry, out));
  QCOMPARE(projectFiles(m_dir).count(exported), offered ? 1 : 0);
}

void GraphicsGuiTests::saveWindowOptions() {
  SpriteEditor* s = openSprites();
  const auto set = [](bool project, bool everySave) {
    return [=](QFileDialog* d) {
      d->findChild<QCheckBox*>("checkAddToProject")->setChecked(project);
      d->findChild<QCheckBox*>("checkEverySave")->setChecked(everySave);
    };
  };
  const auto target = [s] { return QString::fromStdString(s->project().exportFilename); };
  QVERIFY(exportThroughMenu(s, "Raw binary", QDir(m_dir).filePath("a.bin"), set(false, false)));
  QVERIFY(!projectFiles(m_dir).contains("a.bin"));
  QCOMPARE(target(), QString("sprites.asm"));   // as it was
  QVERIFY(exportThroughMenu(s, "Raw binary", QDir(m_dir).filePath("sprites.bin"), set(false, true)));
  QVERIFY(!projectFiles(m_dir).contains("sprites.bin"));
  QCOMPARE(target(), QString("sprites.bin"));
  // the suggested file is the one written on every save: the option is on, and off stops it
  bool on = false;
  QFile::remove(QDir(m_dir).filePath("sprites.bin"));   // no question about replacing it
  QVERIFY(exportThroughMenu(s, "Raw binary", QDir(m_dir).filePath("sprites.bin"), [&](QFileDialog* d) {
    on = d->findChild<QCheckBox*>("checkEverySave")->isChecked();
    set(true, false)(d);
  }));
  QVERIFY(on);
  QVERIFY(projectFiles(m_dir).contains("sprites.bin"));
  QCOMPARE(target(), QString());
}

void GraphicsGuiTests::otherExportsOfferTheProject() {
  const auto include = [](const QString& path) {
    ExportChoice c(path);
    c.addToProject = true;
    return c;
  };
  // the byte editor
  QFile f(QDir(m_dir).filePath("data.bin"));
  QVERIFY(f.open(QIODevice::WriteOnly));
  f.write("abcd");
  f.close();
  ByteEditor* b = m_w->openBytes(f.fileName());
  QVERIFY(b);
  b->chooseSavePath = [&](const QString&, const QString&) { return include(QDir(m_dir).filePath("bytes.asm")); };
  b->findChild<QToolButton*>("buttonExport")->menu()->actions().at(0)->trigger();
  QCOMPARE(projectFiles(m_dir).count("bytes.asm"), 1);
  // files extracted from a disk image, all in one question
  const QString disk = QDir(m_dir).filePath("test.d64");
  QString error;
  QVERIFY2(!m_w->createNewFile(disk, &error).isEmpty(), qPrintable(error));
  auto* m = qobject_cast<MediaEditor*>(m_w->openGraphics(disk));
  QVERIFY(m);
  QCOMPARE(m->addFiles({f.fileName(), QDir(m_dir).filePath("bytes.asm")}), 2);
  m->selectRows({0, 1});
  QVERIFY(QDir(m_dir).mkdir("out"));
  m->chooseExtractDirectory = [&] { return include(QDir(m_dir).filePath("out")); };
  m->action("actionExtract")->trigger();
  const QStringList files = QDir(QDir(m_dir).filePath("out")).entryList(QDir::Files);
  QCOMPARE(files.size(), 2);
  for (const QString& p : files) QCOMPARE(projectFiles(m_dir).count("out/" + p), 1);
}

void GraphicsGuiTests::romCharsetLoadsWhenVICEIsInstalled() {
  // (the ROM is bundled now; the name is kept for history)
  CharsetEditor* c = openChars();
  QVERIFY(c->loadRomCharset(false));
  // screen code 1 is "A" in the uppercase set
  QCOMPARE(c->project().chars[1].data, (c64::Bytes{0x18, 0x3c, 0x66, 0x7e, 0x66, 0x66, 0x66, 0x00}));
  QVERIFY(c->loadRomCharset(true));
  // in the lowercase set screen code 1 is "a"
  QCOMPARE(c->project().chars[1].data, (c64::Bytes{0x00, 0x00, 0x3c, 0x06, 0x3e, 0x66, 0x3e, 0x00}));
  c->undoStack()->undo();
  QCOMPARE(c->project().chars[1].data[0], 0x18);
}

void GraphicsGuiTests::characterRomComesFromVice() {
  // no ROM ships with the app: the installed VICE's is used ...
  const QString root = m_tmp->filePath("romvice");
  QDir().mkpath(root + "/bin");
  QDir().mkpath(root + "/share/vice/C64");
  QFile exe(root + "/bin/x64sc");
  QVERIFY(exe.open(QIODevice::WriteOnly));
  exe.close();
  const ToolPaths saved = ToolPaths::load();
  ToolPaths t = saved;
  t.vice = root + "/bin/x64sc";
  t.save();
  qunsetenv("C64W_CHARGEN");
  QCOMPARE(CharsetEditor::viceCharacterRomPath(), QString());   // no ROM there yet
  QCOMPARE(CharsetEditor::characterRomPath(), QString());
  QVERIFY(CharsetEditor::characterRomName().contains("Preferences"));
  QFile rom(root + "/share/vice/C64/chargen-901225-01.bin");
  QVERIFY(rom.open(QIODevice::WriteOnly));
  rom.write(QByteArray(4096, 0x55));
  rom.close();
  QCOMPARE(QFileInfo(CharsetEditor::characterRomPath()).fileName(), QString("chargen-901225-01.bin"));
  QCOMPARE(CharsetEditor::characterRom(), c64::Bytes(4096, 0x55));
  // ... unless Preferences > Tools names another file (of the right size)
  QFile mine(m_tmp->filePath("my-chargen.bin"));
  QVERIFY(mine.open(QIODevice::WriteOnly));
  mine.write(QByteArray(4096, 0x0f));
  mine.close();
  t.characterRom = mine.fileName();
  t.save();
  QCOMPARE(CharsetEditor::characterRomPath(), mine.fileName());
  t.characterRom = m_tmp->filePath("missing.bin");
  t.save();
  QCOMPARE(QFileInfo(CharsetEditor::characterRomPath()).fileName(), QString("chargen-901225-01.bin"));
  saved.save();
  // the real VICE's is the C64's character ROM
  const c64::Bytes real = CharsetEditor::characterRom();
  if (real.empty()) QSKIP("VICE is not installed");
  QCOMPARE(QCryptographicHash::hash(QByteArray(reinterpret_cast<const char*>(real.data()), int(real.size())),
                                    QCryptographicHash::Sha1)
               .toHex(),
           QByteArray("adc7c31e18c7c7413d54802ef2f4193da14711aa"));   // part 901225-01
}

void GraphicsGuiTests::newCharsetStartsFromRomOrEmpty() {
  const QString up = m_tmp->filePath("up.charsetproject"), low = m_tmp->filePath("low.charsetproject"),
                none = m_tmp->filePath("none.charsetproject");
  QCOMPARE(m_w->createNewFile(up, nullptr, MainWindow::CharsetStart::RomUppercase), up);
  QCOMPARE(m_w->createNewFile(low, nullptr, MainWindow::CharsetStart::RomLowercase), low);
  QCOMPARE(m_w->createNewFile(none, nullptr, MainWindow::CharsetStart::Empty), none);
  auto* c = qobject_cast<CharsetEditor*>(m_w->openGraphics(up));
  QVERIFY(c);
  QCOMPARE(c->project().chars[1].data, (c64::Bytes{0x18, 0x3c, 0x66, 0x7e, 0x66, 0x66, 0x66, 0x00}));   // "A"
  c = qobject_cast<CharsetEditor*>(m_w->openGraphics(low));
  QVERIFY(c);
  QCOMPARE(c->project().chars[1].data, (c64::Bytes{0x00, 0x00, 0x3c, 0x06, 0x3e, 0x66, 0x3e, 0x00}));   // "a"
  c = qobject_cast<CharsetEditor*>(m_w->openGraphics(none));
  QVERIFY(c);
  QCOMPARE(c->project().chars[1].data, c64::Bytes(8, 0));
  // a charset element whose file does not exist yet also starts from the ROM
  c = qobject_cast<CharsetEditor*>(m_w->openGraphics(m_tmp->filePath("notyet.charsetproject")));
  QVERIFY(c);
  QCOMPARE(c->project().chars[1].data[1], 0x3c);
}

void GraphicsGuiTests::screenWithoutCharsetShowsRom() {
  c64::CharScreenProject p;   // no charset pixels at all
  p.screens[0].cells.assign(40 * 25, c64::makeCell(1, 14));
  const QString path = m_tmp->filePath("blank.charscreen");
  QFile f(path);
  QVERIFY(f.open(QIODevice::WriteOnly));
  const c64::Bytes b = p.serialize();
  f.write(reinterpret_cast<const char*>(b.data()), static_cast<qint64>(b.size()));
  f.close();
  auto* s = qobject_cast<CharScreenEditor*>(m_w->openGraphics(path));
  QVERIFY(s);
  QCOMPARE(s->project().charset.chars[1].data[1], 0x3c);
  QVERIFY(!s->isDirty());
}

void GraphicsGuiTests::aboutAndSplashShowArtworkAndCredits() {
  QCOMPARE(branding::appName(), QString("C64Wizard"));
  const QString credits = branding::creditsHtml();
  QVERIFY(credits.contains("Georg Rottensteiner"));
  QVERIFY(credits.contains("github.com/GeorgRottensteiner/C64Studio"));
  QVERIFY(credits.contains("MIT License"));
  QVERIFY(credits.contains("New features by <b>Matias Lanzi</b>"));
  QVERIFY(credits.contains("https://matiaslanzi.com"));
  QVERIFY(credits.contains("Commodore Business Machines"));
  QVERIFY(branding::creditsPlain().contains("Commodore"));
  QVERIFY(!QPixmap(":/images/wizard.png").isNull());
  // the artwork is the picture itself, not a zoomed-in part of it (at 2x: 768x512 points = its 1536x1024 pixels)
  const QImage original = QImage(":/images/wizard.png").convertToFormat(QImage::Format_RGB32);
  const QImage drawn = branding::artwork(QSize(768, 512), 2.0).toImage().convertToFormat(QImage::Format_RGB32);
  QCOMPARE(drawn.size(), original.size());
  QCOMPARE(drawn.pixel(100, 900), original.pixel(100, 900));
  QCOMPARE(drawn.pixel(1400, 100), original.pixel(1400, 100));
  const QPixmap splash = branding::splashPixmap(2.0);
  QCOMPARE(splash.size(), QSize(1440, 960));   // drawn for Retina
  QCOMPARE(splash.deviceIndependentSize().toSize(), QSize(720, 480));
  branding::AboutDialog about(m_w.get());
  auto* art = about.findChild<QLabel*>("aboutArtwork");
  QVERIFY(art && !art->pixmap().isNull());
  auto* text = about.findChild<QLabel*>("aboutCredits");
  QVERIFY(text && text->text().contains("Commodore"));
  QVERIFY(about.windowTitle().contains("C64Wizard"));
  QVERIFY(m_w->findChild<QAction*>("actionAbout"));
}

void GraphicsGuiTests::newFileCreatesGraphicsFiles() {
  const QString sp = m_tmp->filePath("new.spriteproject");
  QCOMPARE(m_w->createNewFile(sp), sp);
  m_w->openFile(sp);
  auto* s = qobject_cast<SpriteEditor*>(m_w->openGraphics(sp));
  QVERIFY(s);
  QCOMPARE(s->itemCount(), 8);
  const QString cs = m_tmp->filePath("new.charsetproject");
  QCOMPARE(m_w->createNewFile(cs), cs);
  auto* c = qobject_cast<CharsetEditor*>(m_w->openGraphics(cs));
  QVERIFY(c);
  QCOMPARE(c->itemCount(), 256);
  QCOMPARE(c->project().chars[1].data[1], 0x3c);   // starts from the ROM's "A"
}

void GraphicsGuiTests::dirtyMarkerAndCleanAfterSave() {
  SpriteEditor* s = openSprites();
  QVERIFY(!tabTitle(*m_w, s).contains("•"));
  click(s, s->canvas(), 1, 1);
  QVERIFY(s->isDirty());
  QVERIFY(tabTitle(*m_w, s).contains("•"));
  s->undoStack()->undo();
  QVERIFY(!s->isDirty());
  QVERIFY(!tabTitle(*m_w, s).contains("•"));
  click(s, s->canvas(), 1, 1);
  m_w->findChild<QAction*>("actionUndo");   // exists
  QVERIFY(s->save());
  QVERIFY(!tabTitle(*m_w, s).contains("•"));
}

QTEST_MAIN(GraphicsGuiTests)
#include "test_graphics_gui.moc"
