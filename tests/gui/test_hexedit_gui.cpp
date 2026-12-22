// The byte editor: typing in the hex and text columns, insert / overwrite, selection, copy as
// hex / .byte, paste, undo / redo (a row of typing is one step), PRG addresses and the load
// address, go to, find, fill, export, save / reload, mouse, opening files from the main
// window, Edit Bytes in a disk image (round trip), layout stability and a 4 MB file.
#include "ByteEditor.hpp"
#include "HexView.hpp"
#include "MainWindow.hpp"
#include "MediaEditor.hpp"
#include "NewFile.hpp"

#include "c64core/Media.hpp"

#include <QAction>
#include <QCheckBox>
#include <QComboBox>
#include <QMenu>
#include <QToolButton>
#include <QApplication>
#include <QClipboard>
#include <QElapsedTimer>
#include <QDir>
#include <QFile>
#include <QLabel>
#include <QLineEdit>
#include <QMimeData>
#include <QRandomGenerator>
#include <QScrollBar>
#include <QSettings>
#include <QTemporaryDir>
#include <QTest>
#include <QTreeWidget>
#include <QUndoStack>

#include <memory>

namespace {
QByteArray readAll(const QString& path) {
  QFile f(path);
  return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}
void write(const QString& path, const QByteArray& b) {
  QFile f(path);
  if (f.open(QIODevice::WriteOnly)) f.write(b);
}
QByteArray counting(int n) {
  QByteArray b;
  for (int i = 0; i < n; ++i) b.append(char(i));
  return b;
}
}  // namespace

class HexEditTests : public QObject {
  Q_OBJECT
private slots:
  void initTestCase();
  void init();
  void typingInTheHexColumn();
  void typingInTheTextColumn();
  void insertVersusOverwrite();
  void selectionCopyAndPaste();
  void undoRedoSteps();
  void prgAddressesAndLoadAddress();
  void goTo();
  void findHexTextAndPetscii();
  void fillDeleteAndExport();
  void saveAndReload();
  void mouseClicksAndDrags();
  void statusLine();
  void layoutDoesNotMoveOnHover();
  void openingFilesFromTheMainWindow();
  void projectRemembersByteAndMediaTabs();
  void editBytesInADiskImage();
  void editBytesInATape();
  void bigFileIsFast();
  void screenshots();

private:
  std::unique_ptr<QTemporaryDir> m_tmp;
  std::unique_ptr<ByteEditor> editor(const QByteArray& data, const QString& name = "data.bin");
};

void HexEditTests::initTestCase() {
  QCoreApplication::setOrganizationName("C64Wizard");
  QCoreApplication::setApplicationName("C64Wizard Hex Tests");
}

void HexEditTests::init() {
  QSettings().clear();
  m_tmp = std::make_unique<QTemporaryDir>();
  qputenv("C64W_SAMPLES_HOME", m_tmp->filePath("samples").toLocal8Bit());
}

std::unique_ptr<ByteEditor> HexEditTests::editor(const QByteArray& data, const QString& name) {
  const QString path = m_tmp->filePath(name);
  write(path, data);
  auto e = std::make_unique<ByteEditor>();
  if (!e->loadFile(path)) return nullptr;
  e->resize(1000, 600);
  e->show();
  if (!QTest::qWaitForWindowExposed(e.get())) return nullptr;
  e->view()->setFocus();
  return e;
}

void HexEditTests::typingInTheHexColumn() {
  auto e = editor(counting(32));
  QVERIFY(e);
  HexView* v = e->view();
  QCOMPARE(v->column(), HexView::Column::Hex);
  QTest::keyClicks(v, "a9");
  QCOMPARE(v->buffer().at(0), quint8(0xa9));
  QCOMPARE(v->cursor(), 1);
  QVERIFY(v->buffer().isModified(0));
  QVERIFY(!v->buffer().isModified(1));
  QTest::keyClick(v, Qt::Key_C);   // first nibble only
  QCOMPARE(v->buffer().at(1), quint8(0xc1));
  QCOMPARE(v->nibble(), 1);
  QTest::keyClick(v, Qt::Key_X);   // not hex: ignored
  QCOMPARE(v->buffer().at(1), quint8(0xc1));
  QTest::keyClick(v, Qt::Key_0);
  QCOMPARE(v->buffer().at(1), quint8(0xc0));
  QCOMPARE(v->buffer().size(), 32);
  QVERIFY(e->isDirty());
  // past the end the file grows
  v->setCursor(32);
  QTest::keyClicks(v, "ff");
  QCOMPARE(v->buffer().size(), 33);
  QCOMPARE(v->buffer().at(32), quint8(0xff));
}

void HexEditTests::typingInTheTextColumn() {
  auto e = editor(QByteArray(8, 0));
  QVERIFY(e);
  HexView* v = e->view();
  QTest::keyClick(v, Qt::Key_Tab);
  QCOMPARE(v->column(), HexView::Column::Text);
  QTest::keyClicks(v, "Hi!");
  QCOMPARE(v->data().left(3), QByteArray::fromHex("c84921"));   // PETSCII
  v->setTextMode(HexView::TextMode::Ascii);
  v->setCursor(4);
  QTest::keyClicks(v, "Hi");
  QCOMPARE(v->data().mid(4, 2), QByteArray("Hi"));
  QTest::keyClick(v, Qt::Key_Tab);
  QCOMPARE(v->column(), HexView::Column::Hex);
}

void HexEditTests::insertVersusOverwrite() {
  auto e = editor(QByteArray::fromHex("00112233"));
  QVERIFY(e);
  HexView* v = e->view();
  v->setCursor(2);
  QTest::keyClick(v, Qt::Key_Backspace);   // overwrite: only moves
  QCOMPARE(v->buffer().size(), 4);
  QCOMPARE(v->cursor(), 1);
  QTest::keyClick(v, Qt::Key_Insert);
  QVERIFY(v->insertMode());
  QVERIFY(e->findChild<QToolButton*>("buttonInsert")->isChecked());
  QTest::keyClicks(v, "ee");
  QCOMPARE(v->data(), QByteArray::fromHex("00ee112233"));
  QCOMPARE(v->cursor(), 2);
  QTest::keyClick(v, Qt::Key_Backspace);
  QCOMPARE(v->data(), QByteArray::fromHex("00112233"));
  QTest::keyClick(v, Qt::Key_Delete);
  QCOMPARE(v->data(), QByteArray::fromHex("002233"));
  // text column inserts too
  QTest::keyClick(v, Qt::Key_Tab);
  QTest::keyClick(v, Qt::Key_A);
  QCOMPARE(v->data(), QByteArray::fromHex("00412233"));
  // a selection is replaced
  v->select(0, 2);
  QTest::keyClick(v, Qt::Key_Delete);
  QCOMPARE(v->data(), QByteArray::fromHex("2233"));
  e->findChild<QToolButton*>("buttonInsert")->click();
  QVERIFY(!v->insertMode());
}

void HexEditTests::selectionCopyAndPaste() {
  auto e = editor(counting(32));
  QVERIFY(e);
  HexView* v = e->view();
  for (int i = 0; i < 3; ++i) QTest::keyClick(v, Qt::Key_Right, Qt::ShiftModifier);
  QVERIFY(v->hasSelection());
  QCOMPARE(v->selectionStart(), 0);
  QCOMPARE(v->selectionLength(), 3);
  v->copyKickBytes();
  QCOMPARE(QApplication::clipboard()->text(), QString("    .byte $00, $01, $02\n"));
  v->copyHex();
  QCOMPARE(QApplication::clipboard()->text(), QString("00 01 02"));
  QCOMPARE(QApplication::clipboard()->mimeData()->data("application/octet-stream"), QByteArray::fromHex("000102"));
  // paste raw bytes at 16 (overwrite)
  v->setCursor(16);
  QVERIFY(v->paste());
  QCOMPARE(v->data().mid(15, 5), QByteArray::fromHex("0f00010213"));
  QCOMPARE(v->buffer().size(), 32);
  // paste hex text in insert mode
  QApplication::clipboard()->setText(".byte $de, $ad");
  v->setInsertMode(true);
  v->setCursor(0);
  QVERIFY(v->paste());
  QCOMPARE(v->data().left(3), QByteArray::fromHex("dead00"));
  QCOMPARE(v->buffer().size(), 34);
  // text pasted in the text column is typed as characters
  QApplication::clipboard()->setText("ab");
  v->setInsertMode(false);
  v->setColumn(HexView::Column::Text);
  v->setCursor(0);
  QVERIFY(v->paste());
  QCOMPARE(v->data().left(2), QByteArray::fromHex("4142"));
  // Cmd+A
  QTest::keyClick(v, Qt::Key_A, Qt::ControlModifier);
  QCOMPARE(v->selectionLength(), 34);
}

void HexEditTests::undoRedoSteps() {
  auto e = editor(counting(48));
  QVERIFY(e);
  HexView* v = e->view();
  QUndoStack* u = e->undoStack();
  QTest::keyClicks(v, "11223344");   // one row: one step
  QCOMPARE(u->count(), 1);
  QCOMPARE(v->data().left(4), QByteArray::fromHex("11223344"));
  v->setCursor(14);
  QTest::keyClicks(v, "aabbcc");     // crosses into row 2: two steps
  QCOMPARE(u->count(), 3);
  u->undo();
  u->undo();
  QCOMPARE(v->data().mid(14, 3), QByteArray::fromHex("0e0f10"));
  u->undo();
  QCOMPARE(v->data(), counting(48));
  QVERIFY(!e->isDirty());
  QCOMPARE(v->buffer().modifiedCount(), 0);
  u->redo();
  QCOMPARE(v->data().left(4), QByteArray::fromHex("11223344"));
  // paste is one step
  QApplication::clipboard()->setText("01 02 03 04 05 06 07 08 09 0a 0b 0c 0d 0e 0f 10 11 12");
  const int before = u->index();
  v->setCursor(20);
  v->paste();
  QCOMPARE(u->index(), before + 1);
  u->undo();
  QCOMPARE(v->data().mid(20, 2), QByteArray::fromHex("1415"));
}

void HexEditTests::prgAddressesAndLoadAddress() {
  QByteArray prg = QByteArray::fromHex("0108") + counting(40);
  auto e = editor(prg, "game.prg");
  QVERIFY(e);
  HexView* v = e->view();
  QVERIFY(v->prgAddresses());
  QVERIFY(e->findChild<QCheckBox*>("checkPrg")->isChecked());
  QCOMPARE(v->loadAddress(), quint16(0x0801));
  QCOMPARE(v->addressText(2), QString("$0801"));
  QCOMPARE(v->addressText(16), QString("$080F"));
  QCOMPARE(v->addressText(0), QString("$07FF"));
  QCOMPARE(e->findChild<QLineEdit*>("loadAddress")->text(), QString("$0801"));
  // change the load address in the field
  auto* load = e->findChild<QLineEdit*>("loadAddress");
  load->setText("$c000");
  emit load->editingFinished();
  QCOMPARE(v->data().left(2), QByteArray::fromHex("00c0"));
  QCOMPARE(v->addressText(2), QString("$C000"));
  e->undoStack()->undo();
  QCOMPARE(v->loadAddress(), quint16(0x0801));
  QCOMPARE(load->text(), QString("$0801"));
  // off: offsets
  e->findChild<QCheckBox*>("checkPrg")->setChecked(false);
  QCOMPARE(v->addressText(16), QString("0010"));
  QVERIFY(!load->isEnabled());
  // a .bin is not a program
  auto b = editor(prg, "x.bin");
  QVERIFY(!b->view()->prgAddresses());
}

void HexEditTests::goTo() {
  auto e = editor(QByteArray::fromHex("0108") + counting(300), "p.prg");
  QVERIFY(e);
  QVERIFY(e->goTo("$0810"));
  QCOMPARE(e->view()->cursor(), 0x0f + 2);   // $0801 is offset 2
  QVERIFY(e->goTo("2049"));
  QCOMPARE(e->view()->cursor(), 2);
  QVERIFY(e->goTo("+5"));
  QCOMPARE(e->view()->cursor(), 5);
  QVERIFY(!e->goTo("$0000"));   // before the program
  QVERIFY(!e->goTo("nonsense"));
  e->askText = [](const QString&, const QString&) { return QString("$0900"); };
  e->goToInteractive();
  QCOMPARE(e->view()->cursor(), 0x100 + 1);
  // the row is scrolled into view
  QVERIFY(e->view()->cursor() / 16 >= e->view()->firstVisibleRow());
  auto b = editor(counting(64));
  QVERIFY(b->goTo("$20"));
  QCOMPARE(b->view()->cursor(), 32);
}

void HexEditTests::findHexTextAndPetscii() {
  QByteArray d = QByteArray::fromHex("a9008d20d0a9018d21d0") + QByteArray("HELLO") + QByteArray::fromHex("c8454c4c4f");
  auto e = editor(d);
  QVERIFY(e);
  e->openFind();
  QVERIFY(e->findVisible());
  QVERIFY(e->findEdit()->hasFocus());
  QTest::keyClicks(e->findEdit(), "a9 ?? 8d");
  QCOMPARE(e->findMatchCount(), 2);
  QCOMPARE(e->view()->selectionStart(), 0);
  QCOMPARE(e->findStatus(), QString("1 of 2"));
  QTest::keyClick(e->findEdit(), Qt::Key_Return);
  QCOMPARE(e->view()->selectionStart(), 5);
  QCOMPARE(e->findStatus(), QString("2 of 2"));
  QTest::keyClick(e->findEdit(), Qt::Key_Return);   // wraps
  QCOMPARE(e->view()->selectionStart(), 0);
  QTest::keyClick(e->findEdit(), Qt::Key_Return, Qt::ShiftModifier);
  QCOMPARE(e->view()->selectionStart(), 5);
  e->setFindText("zz", ByteEditor::FindMode::Hex);
  QCOMPARE(e->findStatus(), QString("Bad hex"));
  e->setFindText("HELLO", ByteEditor::FindMode::Text);
  QCOMPARE(e->view()->selectionStart(), 10);
  e->setFindText("Hello", ByteEditor::FindMode::Petscii);   // H = $c8, ello = $45 $4c $4c $4f
  QCOMPARE(e->view()->selectionStart(), 15);
  QCOMPARE(e->findMatchCount(), 1);
  // use the selection
  e->view()->select(5, 2);
  e->useSelectionForFind();
  QCOMPARE(e->findEdit()->text(), QString("A9 01"));
  QTest::keyClick(e->findEdit(), Qt::Key_Escape);
  QVERIFY(!e->findVisible());
}

void HexEditTests::fillDeleteAndExport() {
  auto e = editor(QByteArray::fromHex("0108") + counting(16), "p.prg");
  QVERIFY(e);
  HexView* v = e->view();
  v->select(4, 4);
  e->fill(0xea);
  QCOMPARE(v->data().mid(3, 6), QByteArray::fromHex("01eaeaeaea06"));
  QCOMPARE(e->undoStack()->count(), 1);
  // export the selection
  const QString src = m_tmp->filePath("out.asm"), bin = m_tmp->filePath("out.bin"), prg = m_tmp->filePath("out.prg");
  QVERIFY(e->exportBytes(src, ByteEditor::ExportFormat::KickSource, 0));
  QCOMPARE(QString::fromUtf8(readAll(src)), QString("// p.prg: 4 bytes from $0803\n    .byte $ea, $ea, $ea, $ea\n"));
  QVERIFY(e->exportBytes(bin, ByteEditor::ExportFormat::Raw, 0));
  QCOMPARE(readAll(bin), QByteArray::fromHex("eaeaeaea"));
  QVERIFY(e->exportBytes(prg, ByteEditor::ExportFormat::Prg, 0xc000));
  QCOMPARE(readAll(prg), QByteArray::fromHex("00c0eaeaeaea"));
  // the interactive export asks for the address and the file
  e->askText = [](const QString&, const QString& v) { return v; };   // keeps the suggestion
  QString suggested;
  e->chooseSavePath = [&](const QString& s, const QString&) {
    suggested = s;
    return m_tmp->filePath("asked.prg");
  };
  auto* exportButton = e->findChild<QToolButton*>("buttonExport");
  exportButton->menu()->actions().at(2)->trigger();
  QVERIFY(suggested.endsWith("p-export.prg"));
  QCOMPARE(readAll(m_tmp->filePath("asked.prg")), QByteArray::fromHex("0308eaeaeaea"));   // address of the selection
  // delete the selection
  v->select(4, 4);
  v->deleteSelection();
  QCOMPARE(v->buffer().size(), 14);
  // whole file without a selection
  v->setCursor(0);
  QVERIFY(e->exportBytes(bin, ByteEditor::ExportFormat::Raw, 0));
  QCOMPARE(readAll(bin), v->data());
}

void HexEditTests::saveAndReload() {
  auto e = editor(counting(20));
  QVERIFY(e);
  QTest::keyClicks(e->view(), "ff");
  QVERIFY(e->view()->buffer().isModified(0));
  QVERIFY(e->save());
  QVERIFY(!e->isDirty());
  QCOMPARE(e->view()->buffer().modifiedCount(), 0);   // orange marks go away
  QCOMPARE(readAll(e->filePath()).left(2), QByteArray::fromHex("ff01"));
  ByteEditor again;
  QVERIFY(again.loadFile(e->filePath()));
  QCOMPARE(again.data(), readAll(e->filePath()));
}

void HexEditTests::mouseClicksAndDrags() {
  auto e = editor(counting(64));
  QVERIFY(e);
  HexView* v = e->view();
  const QRect t = v->byteRect(20, HexView::Column::Text);
  QTest::mouseClick(v->viewport(), Qt::LeftButton, {}, t.center());
  QCOMPARE(v->column(), HexView::Column::Text);
  QCOMPARE(v->cursor(), 20);
  const QRect h = v->byteRect(5, HexView::Column::Hex);
  QTest::mouseClick(v->viewport(), Qt::LeftButton, {}, QPoint(h.left() + 2, h.center().y()));
  QCOMPARE(v->column(), HexView::Column::Hex);
  QCOMPARE(v->cursor(), 5);
  QCOMPARE(v->nibble(), 0);
  QTest::mouseClick(v->viewport(), Qt::LeftButton, {}, QPoint(h.right() - 2, h.center().y()));
  QCOMPARE(v->nibble(), 1);   // the second digit
  // drag from byte 2 to byte 9
  const QPoint a = v->byteRect(2, HexView::Column::Hex).center(), b = v->byteRect(9, HexView::Column::Hex).center();
  QTest::mousePress(v->viewport(), Qt::LeftButton, {}, a);
  QMouseEvent move(QEvent::MouseMove, b, v->viewport()->mapToGlobal(b), Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
  QApplication::sendEvent(v->viewport(), &move);
  QTest::mouseRelease(v->viewport(), Qt::LeftButton, {}, b);
  QCOMPARE(v->selectionStart(), 2);
  QCOMPARE(v->selectionLength(), 8);
  // shift-click extends
  QTest::mouseClick(v->viewport(), Qt::LeftButton, Qt::ShiftModifier, v->byteRect(12, HexView::Column::Hex).center());
  QCOMPARE(v->selectionStart(), 2);
  QCOMPARE(v->selectionLength(), 10);
}

void HexEditTests::statusLine() {
  auto e = editor(QByteArray::fromHex("0108ff7f"), "s.prg");
  QVERIFY(e);
  e->view()->setCursor(2);
  const QString s = e->statusText();
  QVERIFY2(s.contains("$0801") && s.contains("$ff") && s.contains("255") && s.contains("%11111111") && s.contains("-1") &&
               s.contains("word $7fff"),
           qPrintable(s));
  e->view()->select(2, 2);
  QVERIFY(e->statusText().contains("Selected 2 bytes"));
  e->view()->setCursor(4);
  QVERIFY(e->statusText().contains("end of file"));
}

void HexEditTests::layoutDoesNotMoveOnHover() {
  auto e = editor(counting(200));
  QVERIFY(e);
  QList<QRect> before;
  const auto children = e->findChildren<QWidget*>();
  for (QWidget* w : children) before << w->geometry();
  for (QWidget* w : children)
    if (w->isVisible()) QTest::mouseMove(w, QPoint(2, 2));
  QTest::mouseMove(e->view()->viewport(), QPoint(100, 50));
  e->view()->setCursor(150);   // the status text changes
  QApplication::processEvents();
  for (int i = 0; i < children.size(); ++i) QCOMPARE(children[i]->geometry(), before[i]);
}

void HexEditTests::openingFilesFromTheMainWindow() {
  MainWindow w;
  w.show();
  write(m_tmp->filePath("game.prg"), QByteArray::fromHex("0108aabb"));
  write(m_tmp->filePath("data.xyz"), QByteArray("\x01\x02\x00", 3));
  write(m_tmp->filePath("main.asm"), "lda #0\n");
  QVERIFY(w.openFile(m_tmp->filePath("game.prg")) == nullptr);
  ByteEditor* b = w.currentByteEditor();
  QVERIFY(b);
  QVERIFY(b->view()->prgAddresses());
  w.openFile(m_tmp->filePath("data.xyz"));
  QVERIFY(w.currentByteEditor() && w.currentByteEditor()->filePath().endsWith("data.xyz"));
  // a source opens as text, Open With > Byte Editor as bytes
  QVERIFY(w.openFile(m_tmp->filePath("main.asm")));
  ByteEditor* asBytes = w.openBytes(m_tmp->filePath("main.asm"));
  QVERIFY(asBytes);
  QCOMPARE(asBytes->data(), QByteArray("lda #0\n"));
  QCOMPARE(w.openBytes(m_tmp->filePath("main.asm")), asBytes);   // the same tab again
  QVERIFY(w.findChild<QAction*>("actionOpenInByteEditor"));
  // a new binary file
  QVERIFY(newfile::createBinary(m_tmp->filePath("new.bin"), 300, "$ea"));
  QCOMPARE(readAll(m_tmp->filePath("new.bin")), QByteArray(300, char(0xea)));
  QVERIFY(!newfile::createBinary(m_tmp->filePath("bad.bin"), 3, "$100"));
  // Edit > Find and Cmd+L reach the byte editor
  w.openBytes(m_tmp->filePath("new.bin"));
  w.findChild<QAction*>("actionFind")->trigger();
  QVERIFY(w.currentByteEditor()->findVisible());
  w.currentByteEditor()->askText = [](const QString&, const QString&) { return QString("$10"); };
  w.findChild<QAction*>("actionGoTo")->trigger();
  QCOMPARE(w.currentByteEditor()->view()->cursor(), 16);
  // Edit > Copy / Paste and undo go to the byte editor
  w.currentByteEditor()->view()->select(0, 2);
  w.findChild<QAction*>("actionCopy")->trigger();
  QCOMPARE(QApplication::clipboard()->text(), QString("EA EA"));
  QTest::keyClicks(w.currentByteEditor()->view(), "00");
  w.findChild<QAction*>("actionUndo")->trigger();
  QCOMPARE(w.currentByteEditor()->data(), QByteArray(300, char(0xea)));
}

void HexEditTests::projectRemembersByteAndMediaTabs() {
  const QString dir = m_tmp->filePath("proj");
  QDir().mkpath(dir + "/build");
  write(dir + "/build/part.prg", QByteArray::fromHex("00c0a900"));
  write(dir + "/P.c64proj", R"({
  "format": "c64wizard-project", "version": 1, "name": "P", "machine": "c64", "mainDocument": "",
  "currentConfig": "Default", "configs": [{"name": "Default", "defines": "", "debugStartAddress": ""}],
  "elements": [{"type": "binary", "name": "part.prg", "file": "build/part.prg", "open": true}]
})");
  {
    MainWindow w;
    QVERIFY(w.openProject(dir + "/P.c64proj"));
    QVERIFY(w.currentByteEditor());   // reopened
    QVERIFY(w.currentByteEditor()->view()->prgAddresses());
    QVERIFY(w.saveProject());
  }
  QVERIFY(readAll(dir + "/P.c64proj").contains("\"open\": true"));   // still remembered after saving
}

void HexEditTests::editBytesInADiskImage() {
  c64::CbmDisk disk = c64::CbmDisk::create("TEST", "01");
  const c64::Bytes prog{0x01, 0x08, 0xa9, 0x00, 0x60};
  QVERIFY(disk.writeFile("FIRST", c64::Bytes{0x00, 0xc0, 0x01}));
  QVERIFY(disk.writeFile("PROG", prog));
  QVERIFY(disk.writeFile("LAST", c64::Bytes{0x00, 0xc0, 0x02}));
  const c64::Bytes image = disk.serialize();
  const QString path = m_tmp->filePath("disk.d64");
  write(path, QByteArray(reinterpret_cast<const char*>(image.data()), static_cast<qsizetype>(image.size())));
  MainWindow w;
  w.show();
  w.openFile(path);
  auto* media = w.findChild<MediaEditor*>();
  QVERIFY(media);
  media->selectRows({1});
  QVERIFY(media->action("actionEditBytes")->isEnabled());
  media->action("actionEditBytes")->trigger();
  ByteEditor* b = w.currentByteEditor();
  QVERIFY(b);
  QVERIFY(b->isEmbedded());
  QVERIFY(b->view()->prgAddresses());
  QCOMPARE(b->data(), QByteArray::fromHex("0108a90060"));
  b->view()->setCursor(3);
  QTest::keyClicks(b->view(), "05");   // lda #$05
  b->view()->setCursor(5);
  QTest::keyClicks(b->view(), "ea");   // grows by one
  QVERIFY(b->save());
  QVERIFY(!b->isDirty());
  QVERIFY(media->isDirty());           // the image tab has the change, not yet on disk
  QCOMPARE(readAll(path).size(), qsizetype(image.size()));
  const auto dir = media->disk()->directory();
  QCOMPARE(dir.size(), size_t(3));
  QCOMPARE(c64::petsciiNameToAscii(dir[1].name), std::string("PROG"));   // same place
  QCOMPARE(*media->disk()->readFile("PROG"), (c64::Bytes{0x01, 0x08, 0xa9, 0x05, 0x60, 0xea}));
  QCOMPARE(*media->disk()->readFile("FIRST"), (c64::Bytes{0x00, 0xc0, 0x01}));
  // undo in the disk tab
  media->undoStack()->undo();
  QCOMPARE(*media->disk()->readFile("PROG"), prog);
  media->undoStack()->redo();
  QVERIFY(media->save());
  const QByteArray saved = readAll(path);
  auto reread = c64::CbmDisk::parse(c64::Bytes(saved.begin(), saved.end()));
  QVERIFY(reread);
  QCOMPARE(*reread->readFile("PROG"), (c64::Bytes{0x01, 0x08, 0xa9, 0x05, 0x60, 0xea}));
  QVERIFY(reread->validate().empty());
  // the same entry again reuses the tab
  media->selectRows({1});
  media->action("actionEditBytes")->trigger();
  QCOMPARE(w.currentByteEditor(), b);
}

void HexEditTests::editBytesInATape() {
  c64::T64 tape;
  tape.entries.push_back({c64::asciiToPetsciiName("ONE"), c64::CbmFileType::PRG, 0x0801, {0xa9, 0x00}});
  const c64::Bytes bytes = tape.serialize();
  const QString path = m_tmp->filePath("tape.t64");
  write(path, QByteArray(reinterpret_cast<const char*>(bytes.data()), static_cast<qsizetype>(bytes.size())));
  MainWindow w;
  w.openFile(path);
  auto* media = w.findChild<MediaEditor*>();
  QVERIFY(media);
  media->selectRows({0});
  media->action("actionEditBytes")->trigger();
  ByteEditor* b = w.currentByteEditor();
  QVERIFY(b);
  QCOMPARE(b->data(), QByteArray::fromHex("0108a900"));
  b->view()->setLoadAddress(0xc000);
  QVERIFY(b->save());
  QCOMPARE(media->tape()->entries[0].startAddress, std::uint16_t(0xc000));
  QCOMPARE(media->tape()->entries[0].data, (c64::Bytes{0xa9, 0x00}));
}

void HexEditTests::bigFileIsFast() {
  QByteArray big(4 * 1024 * 1024, 0);
  auto* rng = QRandomGenerator::global();
  for (int i = 0; i < big.size(); i += 4) {
    const quint32 r = rng->generate();
    memcpy(big.data() + i, &r, 4);
  }
  QElapsedTimer t;
  t.start();
  auto e = editor(big, "big.bin");
  QVERIFY(e);
  const qint64 openMs = t.elapsed();
  HexView* v = e->view();
  QScrollBar* sb = v->verticalScrollBar();
  QCOMPARE(sb->maximum() + v->visibleRows(), big.size() / 16 + 1);
  t.restart();
  const int steps = 200;
  for (int i = 0; i < steps; ++i) {
    sb->setValue(sb->maximum() * i / steps);
    v->viewport()->repaint();
  }
  const double perFrame = double(t.elapsed()) / steps;
  t.restart();
  v->setCursor(2 * 1024 * 1024);
  QTest::keyClicks(v, "1234");
  v->viewport()->repaint();
  const qint64 typeMs = t.elapsed();
  t.restart();
  e->setFindText("12 34", ByteEditor::FindMode::Hex);
  const qint64 findMs = t.elapsed();
  qInfo("4 MB: open %lld ms, %.2f ms per scrolled frame, typing %lld ms, find %lld ms", openMs, perFrame, typeMs, findMs);
  QVERIFY2(perFrame < 30, "scrolling is smooth");
  QVERIFY(typeMs < 500);
  QVERIFY(findMs < 2000);
  QVERIFY(e->findMatchCount() >= 1);
}

// C64W_SCREENSHOT_DIR set: saves hexedit-*.png (run with QT_QPA_PLATFORM=cocoa)
void HexEditTests::screenshots() {
  const QString out = qEnvironmentVariable("C64W_SCREENSHOT_DIR"), prgPath = qEnvironmentVariable("C64W_SCREENSHOT_PRG");
  if (out.isEmpty() || prgPath.isEmpty()) QSKIP("C64W_SCREENSHOT_DIR / C64W_SCREENSHOT_PRG not set");
  MainWindow w;
  w.resize(1300, 860);
  w.show();
  QVERIFY(QTest::qWaitForWindowExposed(&w));
  ByteEditor* b = w.openBytes(prgPath);
  QVERIFY(b);
  auto shot = [&](const QString& name) {
    QApplication::processEvents();
    QTest::qWait(150);
    QVERIFY(w.grab().save(out + "/" + name));
  };
  b->view()->setFocus();
  b->view()->setCursor(0x20);
  QTest::keyClicks(b->view(), "a9");
  b->view()->select(0x30, 12);
  shot("hexedit-01-prg.png");
  b->openFind();
  b->setFindText("8d ?? d0", ByteEditor::FindMode::Hex);
  shot("hexedit-02-find.png");
  b->closeFind();
  b->findChild<QComboBox*>("textMode")->setCurrentIndex(1);
  b->findChild<QComboBox*>("bytesPerRow")->setCurrentIndex(2);
  shot("hexedit-03-lowercase-32.png");
}

QTEST_MAIN(HexEditTests)
#include "test_hexedit_gui.moc"
