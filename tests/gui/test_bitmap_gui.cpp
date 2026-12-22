// GUI tests of the bitmap editor: real mouse clicks and drags on the editor inside the real
// MainWindow, offscreen, on a copy of the BitmapDemo sample; plus the sample update prompt.

#include "BitmapCanvas.hpp"
#include "BitmapEditor.hpp"
#include "CharScreenEditor.hpp"
#include "ImportImageDialog.hpp"
#include "MainWindow.hpp"
#include "BundledCopy.hpp"

#include "c64core/Bitmap.hpp"

#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QComboBox>
#include <QCursor>
#include <QDate>
#include <QDir>
#include <QDirIterator>
#include <QEnterEvent>
#include <QFile>
#include <QImage>
#include <QLabel>
#include <QListWidget>
#include <QMap>
#include <QMessageBox>
#include <QMimeData>
#include <QPainter>
#include <QSettings>
#include <QTabWidget>
#include <QTemporaryDir>
#include <QTest>
#include <QTimer>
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

bool writeText(const QString& path, const QByteArray& text) {
  QFile f(path);
  return f.open(QIODevice::WriteOnly | QIODevice::Truncate) && f.write(text) == text.size();
}

void click(BitmapCanvas* c, int x, int y, Qt::MouseButton b = Qt::LeftButton) {
  QTest::mouseClick(c, b, {}, c->pixelCenter(x, y));
}

void drag(BitmapCanvas* c, QPoint from, QPoint to) {
  QTest::mousePress(c, Qt::LeftButton, {}, c->pixelCenter(from.x(), from.y()));
  const int steps = std::max(1, std::max(std::abs(to.x() - from.x()), std::abs(to.y() - from.y())) / 3);
  for (int i = 1; i <= steps; ++i)
    QTest::mouseMove(c, c->pixelCenter(from.x() + (to.x() - from.x()) * i / steps, from.y() + (to.y() - from.y()) * i / steps));
  QTest::mouseRelease(c, Qt::LeftButton, {}, c->pixelCenter(to.x(), to.y()));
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

// a photo-like test image: sky gradient, a red disc, green ground
QImage generatedImage(QSize size) {
  QImage img(size, QImage::Format_RGB32);
  for (int y = 0; y < size.height(); ++y)
    for (int x = 0; x < size.width(); ++x) {
      const int t = y * 255 / size.height();
      img.setPixel(x, y, y > size.height() * 2 / 3 ? qRgb(40, 160, 40) : qRgb(t / 3, t / 2, 120 + t / 2));
    }
  QPainter p(&img);
  p.setBrush(QColor(200, 30, 30));
  p.setPen(Qt::NoPen);
  p.drawEllipse(QPoint(size.width() / 2, size.height() / 3), size.height() / 6, size.height() / 6);
  return img;
}

}  // namespace

class BitmapGuiTests : public QObject {
  Q_OBJECT

private slots:
  void initTestCase();
  void init();
  void cleanup();

  void bitmapDemoOpensFromProjectAndIsUpToDate();
  void newFileIsAnEmptyMulticolorBitmap();
  void pencilPaintsBitsAndRightClickPicks();
  void lineRectBoxFillAndCopyPaste();
  void clashesAreHighlightedAndFixed();
  void undoRedo();
  void modeSwitchKeepsThePicture();
  void importGeneratedImage();
  void importDialogPreviewFollowsOptions();
  void exportsAndC64FileImports();
  void saveReloadAndExportOnSave();
  void convertToCharsetOpensTheScreen();
  void layoutIsStableOnHoverAndModeSwitch();
  void menusOpenUnderTheirButtons();
  void sampleUpdateAsksAndKeepsTheOldCopy();

private:
  BitmapEditor* openPicture();
  BitmapEditor* newPicture(const QString& name = "new.graphicscreen");
  std::unique_ptr<MainWindow> m_w;
  std::unique_ptr<QTemporaryDir> m_tmp;
  QString m_dir;   // BitmapDemo copy
};

void BitmapGuiTests::initTestCase() {
  QCoreApplication::setOrganizationName("C64Wizard");
  QCoreApplication::setApplicationName("C64Wizard GUI Tests");
  QSettings().clear();
}

void BitmapGuiTests::init() {
  m_tmp = std::make_unique<QTemporaryDir>();
  QVERIFY(m_tmp->isValid());
  qputenv("C64W_SAMPLES_HOME", m_tmp->filePath("samples").toLocal8Bit());
  m_w = std::make_unique<MainWindow>();
  m_w->resize(1400, 950);
  m_w->show();
  m_w->activateWindow();
  QVERIFY(QTest::qWaitForWindowActive(m_w.get()));
  const QString proj = m_w->openSampleProject("BitmapDemo");
  QVERIFY2(!proj.isEmpty(), "BitmapDemo did not open");
  m_dir = QFileInfo(proj).absolutePath();
}

void BitmapGuiTests::cleanup() {
  QApplication::clipboard()->clear();
  m_w.reset();
  m_tmp.reset();
}

BitmapEditor* BitmapGuiTests::openPicture() {
  auto* e = qobject_cast<BitmapEditor*>(m_w->openGraphics(QDir(m_dir).filePath("picture.graphicscreen")));
  if (e) QApplication::processEvents();
  return e;
}

BitmapEditor* BitmapGuiTests::newPicture(const QString& name) {
  const QString path = m_tmp->filePath(name);
  if (m_w->createNewFile(path) != path) return nullptr;
  auto* e = qobject_cast<BitmapEditor*>(m_w->openGraphics(path));
  if (e) QApplication::processEvents();
  return e;
}

// ---------------------------------------------------------------------- opening

void BitmapGuiTests::bitmapDemoOpensFromProjectAndIsUpToDate() {
  QVERIFY(m_w->findChild<QAction*>("actionSampleBitmapDemo"));
  // reopened from the project (open: true), with the element's target file
  QVERIFY(m_w->findChild<BitmapEditor*>());
  BitmapEditor* e = openPicture();
  QVERIFY(e);
  QVERIFY(e->isMulticolor());
  QCOMPARE(e->exportTarget(), QDir(m_dir).filePath("picture.asm"));
  QVERIFY(e->clashes().empty());
  QCOMPARE(e->clashList()->count(), 0);
  QVERIFY(!e->isDirty());
  // the shipped picture.asm is what the editor writes for the shipped picture
  const QString fresh = m_tmp->filePath("picture.asm");
  QVERIFY(e->exportKickAsm(fresh));
  QCOMPARE(readText(fresh).replace("// picture.graphicscreen", ""),
           readText(QDir(m_dir).filePath("picture.asm")).replace("// picture.graphicscreen", ""));
  // opening it again from Open File gives the same tab
  QCOMPARE(m_w->openFile(QDir(m_dir).filePath("picture.graphicscreen")), nullptr);
  QCOMPARE(m_w->findChildren<BitmapEditor*>().size(), 1);
}

void BitmapGuiTests::newFileIsAnEmptyMulticolorBitmap() {
  BitmapEditor* e = newPicture();
  QVERIFY(e);
  QVERIFY(e->isMulticolor());
  QCOMPARE(e->project().imageWidth, 320);
  QCOMPARE(e->project().imageHeight, 200);
  QVERIFY(e->clashes().empty());
  // the file has the current layout
  auto p = c64::GraphicScreenProject::parse(readBytes(e->filePath()));
  QVERIFY(p);
  QCOMPARE(p->mode, c64::GraphicMode::MulticolorBitmap);
  QCOMPARE(p->palettes.size(), std::size_t(1));
}

// ---------------------------------------------------------------------- drawing

void BitmapGuiTests::pencilPaintsBitsAndRightClickPicks() {
  BitmapEditor* e = newPicture();
  QVERIFY(e);
  e->penPalette()->setFocus();
  QTest::mouseClick(e->penPalette(), Qt::LeftButton, {}, e->penPalette()->swatchRect(2).center());
  QCOMPARE(e->penColor(), 2);
  click(e->canvas(), 1, 0);   // multicolor: logical pixel 1 of cell 0
  QCOMPARE(e->project().logicalPixel(1, 0), 2);
  QCOMPARE(e->project().pixel(2, 0), 2);
  QCOMPARE(e->project().pixel(3, 0), 2);
  auto c = c64::convertToBitmap(e->project());
  QVERIFY(c.ok());
  QCOMPARE(int(c.data.bitmap[0]), 0b00010000);   // bits 01 in the second pixel pair
  QCOMPARE(int(c.data.screen[0] >> 4), 2);
  // right click picks up a color
  click(e->canvas(), 50, 50, Qt::RightButton);
  QCOMPARE(e->penColor(), 0);
  click(e->canvas(), 1, 0, Qt::RightButton);
  QCOMPARE(e->penColor(), 2);
  // a fast drag still draws a continuous line
  drag(e->canvas(), QPoint(10, 20), QPoint(40, 20));
  for (int x = 10; x <= 40; ++x) QCOMPARE(e->project().logicalPixel(x, 20), 2);
  // hires: one image pixel per logical pixel
  e->modeCombo()->setCurrentIndex(0);
  QVERIFY(!e->isMulticolor());
  e->setPenColor(1);
  click(e->canvas(), 101, 100);
  QCOMPARE(e->project().pixel(101, 100), 1);
  QCOMPARE(e->project().pixel(100, 100), 0);
  QVERIFY(e->statusLabel()->text().contains("pen: 1"));
}

void BitmapGuiTests::lineRectBoxFillAndCopyPaste() {
  BitmapEditor* e = newPicture();
  QVERIFY(e);
  e->setPenColor(5);
  e->action("toolLine")->trigger();
  QCOMPARE(e->tool(), BitmapEditor::Tool::Line);
  drag(e->canvas(), QPoint(0, 0), QPoint(20, 20));
  for (int i = 0; i <= 20; ++i) QCOMPARE(e->project().logicalPixel(i, i), 5);
  QCOMPARE(e->project().logicalPixel(5, 0), 0);   // the line only, nothing left from the drag
  e->action("toolRectangle")->trigger();
  drag(e->canvas(), QPoint(40, 40), QPoint(60, 50));
  QCOMPARE(e->project().logicalPixel(40, 45), 5);
  QCOMPARE(e->project().logicalPixel(60, 40), 5);
  QCOMPARE(e->project().logicalPixel(50, 45), 0);
  e->setPenColor(7);
  e->action("toolFill")->trigger();
  click(e->canvas(), 50, 45);   // inside the rectangle
  QCOMPARE(e->project().logicalPixel(50, 45), 7);
  QCOMPARE(e->project().logicalPixel(41, 41), 7);
  QCOMPARE(e->project().logicalPixel(40, 45), 5);
  QCOMPARE(e->project().logicalPixel(30, 45), 0);   // outside stays
  e->action("toolFilledRectangle")->trigger();
  e->setPenColor(2);
  drag(e->canvas(), QPoint(100, 100), QPoint(103, 107));
  QCOMPARE(e->project().logicalPixel(102, 104), 2);
  // select the box, copy, select elsewhere, paste
  e->action("toolSelect")->trigger();
  drag(e->canvas(), QPoint(100, 100), QPoint(103, 107));
  QCOMPARE(e->selection(), QRect(100, 100, 4, 8));
  e->action("actionCopyItem")->trigger();
  QVERIFY(QApplication::clipboard()->mimeData()->hasImage());
  click(e->canvas(), 120, 160);
  QCOMPARE(e->selection().topLeft(), QPoint(120, 160));
  e->action("actionPasteItem")->trigger();
  for (int y = 0; y < 8; ++y)
    for (int x = 0; x < 4; ++x) QCOMPARE(e->project().logicalPixel(120 + x, 160 + y), 2);
  QCOMPARE(e->selection(), QRect(120, 160, 4, 8));
  // it floats: drag it, nudge it, and what was under it comes back
  QVERIFY(e->isFloating());
  const int steps = e->undoStack()->count();
  drag(e->canvas(), QPoint(121, 161), QPoint(131, 166));
  QCOMPARE(e->floatingRect(), QRect(130, 165, 4, 8));
  QCOMPARE(e->project().logicalPixel(120, 160), 0);
  QCOMPARE(e->project().logicalPixel(133, 172), 2);
  e->canvas()->setFocus();
  QTest::keyClick(e->canvas(), Qt::Key_Up);
  QCOMPARE(e->floatingRect(), QRect(130, 164, 4, 8));
  QCOMPARE(e->project().logicalPixel(133, 172), 0);
  QCOMPARE(e->undoStack()->count(), steps);
  // Esc takes it away; paste again and Return keeps it as one step
  QTest::keyClick(e->canvas(), Qt::Key_Escape);
  QVERIFY(!e->isFloating());
  QCOMPARE(e->project().logicalPixel(131, 166), 0);
  click(e->canvas(), 120, 160);
  e->action("actionPasteItem")->trigger();
  QTest::keyClick(e->canvas(), Qt::Key_Return);
  QVERIFY(!e->isFloating());
  QCOMPARE(e->undoStack()->count(), steps + 1);
  QCOMPARE(e->undoStack()->undoText(), QString("Paste"));
  QCOMPARE(e->selection(), QRect(120, 160, 4, 8));
  // Clear clears the selection only
  e->action("actionClear")->trigger();
  QCOMPARE(e->project().logicalPixel(121, 161), 0);
  QCOMPARE(e->project().logicalPixel(101, 101), 2);
}

void BitmapGuiTests::clashesAreHighlightedAndFixed() {
  BitmapEditor* e = newPicture();
  QVERIFY(e);
  // four colors besides the black background in cell (0,0): one too many
  for (int c = 0; c < 4; ++c) {
    e->setPenColor(c + 2);
    drag(e->canvas(), QPoint(c, 0), QPoint(c, 7 - c));   // color 2 the most used, 5 the least
  }
  QCOMPARE(e->clashes().size(), std::size_t(1));
  QCOMPARE(e->clashList()->count(), 1);
  QVERIFY(e->clashList()->item(0)->text().contains("Cell 0, 0"));
  QVERIFY(e->findChild<QLabel*>("ClashCount")->text().contains("1 cell"));
  QVERIFY(e->findChild<QToolButton*>("buttonFixClashes")->isEnabled());
  // clicking the list entry selects the cell
  e->clashList()->setCurrentRow(0);
  QCOMPARE(e->selection(), QRect(0, 0, 4, 8));
  // exporting refuses, naming the cell
  QString error;
  QVERIFY(!e->exportKickAsm(m_tmp->filePath("x.asm"), &error));
  QVERIFY2(error.contains("cell 0, 0"), qPrintable(error));
  // Fix Clashes (a real click)
  QTest::mouseClick(e->findChild<QToolButton*>("buttonFixClashes"), Qt::LeftButton);
  QVERIFY(e->clashes().empty());
  QCOMPARE(e->clashList()->count(), 0);
  QCOMPARE(e->project().logicalPixel(0, 7), 2);   // the most used color stays
  QVERIFY(e->project().logicalPixel(3, 0) != 5);  // the least used is gone
  // undo brings the clash back
  e->undoStack()->undo();
  QCOMPARE(e->clashes().size(), std::size_t(1));
  // hiding the outlines does not fix anything
  e->action("actionShowClashes")->trigger();
  QCOMPARE(e->clashes().size(), std::size_t(1));
}

void BitmapGuiTests::undoRedo() {
  BitmapEditor* e = newPicture();
  QVERIFY(e);
  QVERIFY(!e->isDirty());
  e->setPenColor(1);
  click(e->canvas(), 5, 5);
  e->setPenColor(3);
  drag(e->canvas(), QPoint(10, 10), QPoint(20, 10));
  QCOMPARE(e->undoStack()->count(), 2);
  QVERIFY(e->isDirty());
  e->undoStack()->undo();
  QCOMPARE(e->project().logicalPixel(15, 10), 0);
  QCOMPARE(e->project().logicalPixel(5, 5), 1);
  e->undoStack()->undo();
  QCOMPARE(e->project().logicalPixel(5, 5), 0);
  QVERIFY(!e->isDirty());
  e->undoStack()->redo();
  e->undoStack()->redo();
  QCOMPARE(e->project().logicalPixel(15, 10), 3);
  // a color change and a mode switch are steps too
  e->colorSlots()->setPen(0);
  QTest::mouseClick(e->screenPalette(), Qt::LeftButton, {}, e->screenPalette()->swatchRect(6).center());
  QCOMPARE(int(e->project().background), 6);
  e->undoStack()->undo();
  QCOMPARE(int(e->project().background), 0);
}

void BitmapGuiTests::modeSwitchKeepsThePicture() {
  BitmapEditor* e = openPicture();
  QVERIFY(e);
  const c64::Bytes before = e->project().pixels;
  e->modeCombo()->setCurrentIndex(0);
  QVERIFY(!e->isMulticolor());
  QCOMPARE(e->project().pixels, before);
  // the demo has 3 colors per cell plus black: too many for hires in some cells
  QVERIFY(!e->clashes().empty());
  e->modeCombo()->setCurrentIndex(1);
  QVERIFY(e->clashes().empty());
  e->undoStack()->undo();
  e->undoStack()->undo();
  QVERIFY(e->isMulticolor());
  QVERIFY(!e->isDirty());
}

// ---------------------------------------------------------------------- import

void BitmapGuiTests::importGeneratedImage() {
  BitmapEditor* e = newPicture();
  QVERIFY(e);
  const QImage img = generatedImage({640, 480});   // 4:3, so Fit leaves borders and Crop cuts
  // scaling
  QCOMPARE(BitmapEditor::scaleForImport(img, BitmapEditor::Scaling::Fit).size(), QSize(320, 200));
  QCOMPARE(BitmapEditor::scaleForImport(img, BitmapEditor::Scaling::Fit).pixel(5, 100), qRgb(0, 0, 0));   // border
  QVERIFY(BitmapEditor::scaleForImport(img, BitmapEditor::Scaling::Crop).pixel(5, 100) != qRgb(0, 0, 0));
  for (bool mc : {true, false})
    for (bool dither : {false, true}) {
      e->importImage(img, BitmapEditor::Scaling::Crop, mc, dither);
      QCOMPARE(e->isMulticolor(), mc);
      QVERIFY2(e->clashes().empty(), "an imported image never clashes");
      // the red disc is red, the ground green
      QCOMPARE(e->project().pixel(160, 66), 2);
      const int ground = e->project().pixel(160, 190);
      QVERIFY2(ground == 5 || ground == 13, qPrintable(QString::number(ground)));
    }
  QCOMPARE(e->undoStack()->count(), 4);
  // import from a file (the dialog is accepted with its defaults)
  const QString png = m_tmp->filePath("photo.png");
  QVERIFY(img.save(png));
  QTimer::singleShot(200, [] {
    auto* d = qobject_cast<ImportImageDialog*>(QApplication::activeModalWidget());
    if (!d) return;
    d->modeCombo()->setCurrentIndex(0);
    d->accept();
  });
  QVERIFY(e->importImageFile(png));
  QVERIFY(!e->isMulticolor());
  QCOMPARE(e->undoStack()->count(), 5);
  QString error;
  QVERIFY(!e->importImageFile(m_tmp->filePath("missing.png"), &error));
  QVERIFY(!error.isEmpty());
}

void BitmapGuiTests::importDialogPreviewFollowsOptions() {
  ImportImageDialog d(generatedImage({320, 200}), true);
  d.show();
  QApplication::processEvents();
  QVERIFY(d.multicolor());
  QCOMPARE(d.background(), -1);
  const QImage a = d.preview()->pixmap().toImage();
  QCOMPARE(a.size(), QSize(320, 200));
  d.ditherCheck()->setChecked(true);
  QVERIFY(d.dither());
  const QImage b = d.preview()->pixmap().toImage();
  QVERIFY(a != b);
  d.backgroundCombo()->setCurrentIndex(7);   // color 6, blue
  QCOMPARE(d.background(), 6);
  d.scalingCombo()->setCurrentIndex(2);
  QCOMPARE(d.scaling(), BitmapEditor::Scaling::Stretch);
}

// ---------------------------------------------------------------------- files

void BitmapGuiTests::exportsAndC64FileImports() {
  BitmapEditor* e = openPicture();
  QVERIFY(e);
  const auto data = c64::convertToBitmap(e->project()).data;
  const QString asmPath = m_tmp->filePath("pic.asm");
  QVERIFY(e->exportKickAsm(asmPath));
  const QString src = readText(asmPath);
  QVERIFY(src.contains("pic_bitmap:\n  .byte "));
  QVERIFY(src.contains("pic_colorram:"));
  QVERIFY(src.contains(".label pic_multicolor = 1"));
  struct {
    BitmapEditor::RawPart part;
    std::size_t size;
  } raws[] = {{BitmapEditor::RawPart::Bitmap, 8000},
              {BitmapEditor::RawPart::Screen, 1000},
              {BitmapEditor::RawPart::ColorRam, 1000},
              {BitmapEditor::RawPart::All, 10001}};
  for (const auto& r : raws) {
    const QString p = m_tmp->filePath(QString("raw%1.bin").arg(int(r.part)));
    QVERIFY(e->exportRaw(p, r.part));
    QCOMPARE(readBytes(p).size(), r.size);
  }
  QCOMPARE(readBytes(m_tmp->filePath("raw0.bin")), data.bitmap);
  QCOMPARE(readBytes(m_tmp->filePath("raw1.bin")), data.screen);
  const QString kla = m_tmp->filePath("pic.kla");
  QVERIFY(e->exportKoala(kla));
  QCOMPARE(readBytes(kla).size(), std::size_t(10003));
  QString error;
  QVERIFY(!e->exportArtStudio(m_tmp->filePath("pic.art"), &error));   // multicolor
  QVERIFY(error.contains("Hires"));
  const QString png = m_tmp->filePath("pic.png");
  QVERIFY(e->exportPng(png));
  QCOMPARE(QImage(png).size(), QSize(320, 200));
  QCOMPARE(QImage(png).pixel(160, 190), e->displayImage().pixel(160, 190));
  // the Koala file comes back as the same picture
  const c64::Bytes pixels = e->project().pixels;
  e->clearPicture();
  QVERIFY(e->importC64File(kla));
  QVERIFY(e->isMulticolor());
  for (int y = 0; y < 200; ++y)
    for (int x = 0; x < 160; ++x)
      QCOMPARE(e->project().logicalPixel(x, y), int(pixels[static_cast<std::size_t>(y * 320 + 2 * x)]));
  // hires: Art Studio round trip
  BitmapEditor* h = newPicture("hires.graphicscreen");
  h->modeCombo()->setCurrentIndex(0);
  h->setPenColor(1);
  drag(h->canvas(), QPoint(0, 0), QPoint(100, 60));
  const QString art = m_tmp->filePath("pic.art");
  QVERIFY(h->exportArtStudio(art));
  QCOMPARE(readBytes(art).size(), std::size_t(9009));
  QVERIFY(!h->exportKoala(m_tmp->filePath("h.kla"), &error));
  QVERIFY(h->exportRaw(m_tmp->filePath("h.bin"), BitmapEditor::RawPart::All));
  QCOMPARE(readBytes(m_tmp->filePath("h.bin")).size(), std::size_t(9000));
  const c64::Bytes hp = h->project().pixels;
  h->clearPicture();
  QVERIFY(h->importC64File(art));
  QCOMPARE(h->project().pixels, hp);
  QVERIFY(!h->importC64File(m_tmp->filePath("pic.png"), &error));   // too short for either
}

void BitmapGuiTests::saveReloadAndExportOnSave() {
  BitmapEditor* e = openPicture();
  QVERIFY(e);
  const QString asmPath = QDir(m_dir).filePath("picture.asm");
  const QString before = readText(asmPath);
  // paint the sun's color into the sun's cells (no new color in any cell)
  click(e->canvas(), 116, 62, Qt::RightButton);
  QCOMPARE(e->penColor(), 7);
  drag(e->canvas(), QPoint(100, 60), QPoint(132, 60));   // the blue band has 2 colors per cell
  QCOMPARE(e->project().logicalPixel(101, 60), 7);
  QVERIFY(e->clashes().empty());
  QVERIFY(e->isDirty());
  QVERIFY(e->save());
  QVERIFY(!e->isDirty());
  auto reloaded = c64::GraphicScreenProject::parse(readBytes(QDir(m_dir).filePath("picture.graphicscreen")));
  QVERIFY(reloaded);
  QCOMPARE(*reloaded, e->project());
  const QString after = readText(asmPath);
  QVERIFY(after != before);
  QVERIFY(after.startsWith("// picture.graphicscreen\n"));
  // a clashing picture is saved, but its export is left alone and the log says why
  e->setPenColor(2);
  click(e->canvas(), 2, 2);   // red in a night-sky cell that already has 2 colors... and one more
  e->setPenColor(4);
  click(e->canvas(), 3, 3);
  e->setPenColor(8);
  click(e->canvas(), 1, 1);
  QVERIFY(!e->clashes().empty());
  QString logged;
  connect(e, &DocumentEditor::message, this, [&](const QString& m) { logged += m; });
  QVERIFY(e->save());
  QCOMPARE(readText(asmPath), after);
  QVERIFY2(logged.contains("Fix the clashes"), qPrintable(logged));
  // reopening reads what was saved
  BitmapEditor fresh;
  QVERIFY(fresh.loadFile(QDir(m_dir).filePath("picture.graphicscreen")));
  QCOMPARE(fresh.project(), e->project());
  QVERIFY(!fresh.isDirty());
}

void BitmapGuiTests::convertToCharsetOpensTheScreen() {
  BitmapEditor* e = newPicture("chars.graphicscreen");
  QVERIFY(e);
  e->modeCombo()->setCurrentIndex(0);
  e->setPenColor(1);
  drag(e->canvas(), QPoint(0, 0), QPoint(319, 0));
  drag(e->canvas(), QPoint(0, 8), QPoint(319, 15));
  const QString path = m_tmp->filePath("chars.charscreen");
  QVERIFY(e->convertToCharScreen(path));
  auto screen = c64::CharScreenProject::parse(readBytes(path));
  QVERIFY(screen);
  QCOMPARE(screen->screens[0].width, 40);
  QVERIFY(QFileInfo::exists(m_tmp->filePath("chars.charsetproject")));
  // the editor asks the window to open it
  emit e->openRequested(path);
  QApplication::processEvents();
  QVERIFY(m_w->findChild<CharScreenEditor*>());
  // too many colors in one cell for a character
  e->setPenColor(2);
  click(e->canvas(), 3, 3);
  e->setPenColor(5);
  click(e->canvas(), 4, 4);
  QString error;
  QVERIFY(!e->convertToCharScreen(m_tmp->filePath("bad.charscreen"), &error));
  QVERIFY2(error.contains("cell 0, 0"), qPrintable(error));
  QVERIFY(!QFileInfo::exists(m_tmp->filePath("bad.charscreen")));
}

// ---------------------------------------------------------------------- layout

void BitmapGuiTests::layoutIsStableOnHoverAndModeSwitch() {
  BitmapEditor* e = openPicture();
  QVERIFY(e);
  for (const QSize size : {QSize(1300, 850), QSize(1280, 800), QSize(1024, 700)}) {
    m_w->resize(size);
    QApplication::processEvents();
    const QString where = QString("%1x%2").arg(size.width()).arg(size.height());
    const auto before = layoutOf(e);
    hoverEverywhere(e, {e->canvas(), e->penPalette(), e->screenPalette(), e->clashList()});
    QString d = diff(before, layoutOf(e));
    QVERIFY2(d.isEmpty(), qPrintable(where + " hover: " + d));
    // a mode switch (with clashes appearing in the list) changes colors, not places
    e->modeCombo()->setCurrentIndex(0);
    QApplication::processEvents();
    QVERIFY(e->clashList()->count() > 0);
    d = diff(before, layoutOf(e));
    QVERIFY2(d.isEmpty(), qPrintable(where + " mode switch: " + d));
    e->undoStack()->undo();
    QApplication::processEvents();
    // no control is cut off
    for (QWidget* w : {static_cast<QWidget*>(e->modeCombo()), static_cast<QWidget*>(e->colorSlots()),
                       static_cast<QWidget*>(e->screenPalette()), static_cast<QWidget*>(e->penPalette())})
      QVERIFY2(w->visibleRegion().boundingRect().size() == w->size(), qPrintable(where + " " + w->objectName()));
    // the side columns give up width before the canvas does
    auto* cols = e->columns();
    QVERIFY2(cols->column(1)->width() >= 330, qPrintable(where));
  }
  // zoom: a fixed factor makes the canvas that big, Fit fills the view
  e->zoomCombo()->setCurrentIndex(e->zoomCombo()->findData(4));
  QApplication::processEvents();
  QCOMPARE(e->canvas()->scale(), 4.0);
  QVERIFY(e->canvas()->width() >= 1280);
  e->zoomCombo()->setCurrentIndex(0);
  QApplication::processEvents();
  QVERIFY(e->canvas()->scale() >= 1.0);
}

void BitmapGuiTests::menusOpenUnderTheirButtons() {
  BitmapEditor* e = openPicture();
  QVERIFY(e);
  for (const char* name : {"buttonExport", "buttonImport"}) {
    auto* button = e->findChild<QToolButton*>(name);
    QVERIFY(button);
    QPoint opened(-1, -1);
    QTimer::singleShot(150, [&] {
      if (QWidget* popup = QApplication::activePopupWidget()) {
        opened = popup->pos();
        popup->close();
      }
    });
    QCursor::setPos(e->mapToGlobal(QPoint(5, 5)));   // the pointer somewhere else
    QTest::mouseClick(button, Qt::LeftButton);
    // right under the button (Qt may move it left to keep it on a small screen)
    const QPoint expected = button->mapToGlobal(QPoint(0, button->height()));
    QCOMPARE(opened.y(), expected.y());
    QVERIFY2(opened.x() <= expected.x() && opened.x() > expected.x() - 200, qPrintable(QString::number(opened.x())));
  }
}

// ---------------------------------------------------------------------- sample updates

void BitmapGuiTests::sampleUpdateAsksAndKeepsTheOldCopy() {
  const QString home = m_tmp->filePath("samples");
  const QString copy = QDir(home).filePath("DebugDemo");
  int asked = 0;
  int answer = QMessageBox::No;
  QString offeredOld;
  m_w->askSampleUpdate = [&](const QString&, const QString& old) {
    ++asked;
    offeredOld = old;
    return answer;
  };
  QVERIFY(!m_w->openSampleProject("DebugDemo").isEmpty());
  QVERIFY(QFileInfo::exists(QDir(copy).filePath(".c64wizard-sample")));
  QCOMPARE(asked, 0);
  // your own changes to an up-to-date copy are never questioned
  QVERIFY(writeText(QDir(copy).filePath("main.asm"), "// my own program\n"));
  QVERIFY(!m_w->openSampleProject("DebugDemo").isEmpty());
  QCOMPARE(asked, 0);
  // a copy made from an older version (or before versions were stamped) that you changed: asked
  QFile::remove(QDir(copy).filePath(".c64wizard-sample"));
  QVERIFY(!m_w->openSampleProject("DebugDemo").isEmpty());
  QCOMPARE(asked, 1);
  QCOMPARE(readText(QDir(copy).filePath("main.asm")), QString("// my own program\n"));   // No keeps it
  // ... and not asked again until the sample changes again
  QVERIFY(!m_w->openSampleProject("DebugDemo").isEmpty());
  QCOMPARE(asked, 1);
  // Yes: your copy moves to DebugDemo-old-<date>, a fresh copy takes its place
  QVERIFY(writeText(QDir(copy).filePath(".c64wizard-sample"), "older\n"));
  answer = QMessageBox::Yes;
  QVERIFY(!m_w->openSampleProject("DebugDemo").isEmpty());
  QCOMPARE(asked, 2);
  const QString old = copy + "-old-" + QDate::currentDate().toString("yyyy-MM-dd");
  QCOMPARE(offeredOld, old);
  QCOMPARE(readText(QDir(old).filePath("main.asm")), QString("// my own program\n"));
  QVERIFY(readText(QDir(copy).filePath("main.asm")).contains("DebugDemo"));
  // a second update the same day gets its own name
  QVERIFY(writeText(QDir(copy).filePath(".c64wizard-sample"), "older\n"));
  QVERIFY(writeText(QDir(copy).filePath("main.asm"), "// changed again\n"));
  QVERIFY(!m_w->openSampleProject("DebugDemo").isEmpty());
  QVERIFY(QFileInfo::exists(old + "-2/main.asm"));
  QCOMPARE(bundledcopy::freeOldName(copy, QDate::currentDate()), old + "-3");
  // an old unchanged copy is brought up to date silently
  QVERIFY(writeText(QDir(copy).filePath(".c64wizard-sample"), "older\n"));
  QVERIFY(!m_w->openSampleProject("DebugDemo").isEmpty());
  QCOMPARE(asked, 3);   // unchanged from the last one: still 3 (the -2 question)
  QVERIFY(readText(QDir(copy).filePath(".c64wizard-sample")) != "older\n");
}

QTEST_MAIN(BitmapGuiTests)
#include "test_bitmap_gui.moc"
