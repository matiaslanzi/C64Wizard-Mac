// Edit menu tools for sources: which tools show for which file, one undo step per tool,
// selection-only work, the Renumber / Insert Line Numbers dialogs, Cmd+L by BASIC line
// number, Tab / Shift+Tab, format on save and the Preferences for re-indenting; Option-click
// on links and memory addresses.
#include "Branding.hpp"
#include "CodeEditor.hpp"
#include "EditTools.hpp"
#include "MainWindow.hpp"
#include "Preferences.hpp"
#include "ThemeManager.hpp"
#include "AppSettings.hpp"

#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QLabel>
#include <QMenu>
#include <QPushButton>
#include <QSettings>
#include <QSpinBox>
#include <QTemporaryDir>
#include <QTest>
#include <QTextBlock>
#include <QTextLayout>
#include <QTreeWidget>

#include <memory>

namespace {
const char* kBasic =
    "10 rem demo\n"
    "20 for i=1 to 3:gosub 100:next i\n"
    "30 if i>3 then 50\n"
    "40 goto 999\n"
    "50 print \"goto 20\"\n"
    "100 print i:return";

const char* kAsm =
    "BasicUpstart2(start)\n"
    "  * = $0810\n"
    "start:   lda   #0   // clear\n"
    "  sta $d020\n"
    "loop: inc 53280\n"
    "   jmp loop";

void write(const QString& path, const QByteArray& bytes) {
  QDir().mkpath(QFileInfo(path).path());
  QFile f(path);
  if (f.open(QIODevice::WriteOnly)) f.write(bytes);
}
QString readAll(const QString& path) {
  QFile f(path);
  return f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.readAll()) : QString();
}
void selectLines(CodeEditor* e, int first, int last) {
  QTextCursor c(e->document());
  c.setPosition(e->document()->findBlockByNumber(first).position());
  const QTextBlock b = e->document()->findBlockByNumber(last);
  c.setPosition(b.position() + b.length() - 1, QTextCursor::KeepAnchor);
  e->setTextCursor(c);
}
void cursorAt(CodeEditor* e, int line, int column) {
  QTextCursor c(e->document());
  c.setPosition(e->document()->findBlockByNumber(line).position() + column);
  e->setTextCursor(c);
}
QString lineText(CodeEditor* e, int line) { return e->document()->findBlockByNumber(line).text(); }
}  // namespace

class EditToolsGuiTests : public QObject {
  Q_OBJECT
private slots:
  void initTestCase();
  void init();
  void menuShowsTheToolsOfTheCurrentFile();
  void renumberIsOneUndoAndReportsMissingLines();
  void renumberSortsFirstWhenAsked();
  void renumberDialogPreviewAndRange();
  void basicToolsWorkOnTheSelection();
  void insertLineNumbersDialog();
  void goToLineUsesBasicNumbers();
  void reindentSelectionOnlyAndUndo();
  void asmCommentCaseAndNumbers();
  void tabIndentsSelectedLinesAndDuplicate();
  void formatOnSaveAndPreferences();
  void optionClickOpensLinks();
  void basicShowsLikeTheC64();
  void screenshots();

private:
  std::unique_ptr<QTemporaryDir> m_tmp;
  QString file(const QString& name, const char* text) {
    const QString p = m_tmp->filePath(name);
    write(p, text);
    return p;
  }
};

void EditToolsGuiTests::initTestCase() {
  QCoreApplication::setOrganizationName("C64Wizard");
  QCoreApplication::setApplicationName("C64Wizard Edit Tools Tests");
}

void EditToolsGuiTests::init() {
  QSettings().clear();
  m_tmp = std::make_unique<QTemporaryDir>();
}

void EditToolsGuiTests::menuShowsTheToolsOfTheCurrentFile() {
  MainWindow w;
  w.show();
  EditTools* t = w.editTools();
  QVERIFY(t);
  // nothing open: no source tools
  t->updateVisibility();
  QVERIFY(!t->renumber->isVisible());
  QVERIFY(!t->reindent->isVisible());
  QVERIFY(!t->toggleComment->isVisible());

  CodeEditor* bas = w.openFile(file("prog.bas", kBasic));
  QVERIFY(bas);
  QVERIFY(t->renumber->isVisible());
  QVERIFY(t->crunch->isVisible());
  QVERIFY(t->insertNumbers->isVisible());
  QVERIFY(!t->reindent->isVisible());
  QVERIFY(!t->numberMenu->menuAction()->isVisible());
  QVERIFY(!t->indent->isVisible());
  QCOMPARE(t->toggleComment->text(), QString("Toggle REM Comment"));
  QVERIFY(t->contextActions().contains(t->renumber));
  QVERIFY(!t->contextActions().contains(t->reindent));

  CodeEditor* as = w.openFile(file("main.asm", kAsm));
  QVERIFY(as);
  QVERIFY(!t->renumber->isVisible());
  QVERIFY(t->reindent->isVisible());
  QVERIFY(t->numberMenu->menuAction()->isVisible());
  QVERIFY(t->indent->isVisible());
  QVERIFY(t->lowercaseMnemonics->isVisible());
  QCOMPARE(t->toggleComment->text(), QString("Toggle // Comment"));
  QVERIFY(t->contextActions().contains(t->reindent));

  CodeEditor* txt = w.openFile(file("notes.txt", "b\na"));
  QVERIFY(txt);
  QVERIFY(!t->renumber->isVisible());
  QVERIFY(!t->reindent->isVisible());
  QVERIFY(t->sortLines->isVisible());
  QVERIFY(t->duplicate->isVisible());

  // switching tabs switches the tools
  auto* tabs = w.findChild<QTabWidget*>();
  tabs->setCurrentWidget(bas);
  QVERIFY(t->renumber->isVisible());
  QVERIFY(!t->sortLines->isVisible());

  // the shortcuts, and none taken twice
  QCOMPARE(t->renumber->shortcut(), QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_R));
  QCOMPARE(t->toggleComment->shortcut(), QKeySequence(Qt::CTRL | Qt::Key_Slash));
  QCOMPARE(t->reindent->shortcuts(),
           (QList<QKeySequence>{QKeySequence(Qt::META | Qt::Key_I), QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_I)}));
  QCOMPARE(t->indent->shortcut(), QKeySequence(Qt::CTRL | Qt::Key_BracketRight));
  QCOMPARE(t->outdent->shortcut(), QKeySequence(Qt::CTRL | Qt::Key_BracketLeft));
  QCOMPARE(t->duplicate->shortcut(), QKeySequence(Qt::CTRL | Qt::Key_D));
  QHash<QString, QString> seen;
  for (QAction* a : w.findChildren<QAction*>())
    for (const QKeySequence& k : a->shortcuts()) {
      const QString key = k.toString();
      QVERIFY2(!seen.contains(key) || seen[key] == a->text(), qPrintable(key + ": " + seen[key] + " / " + a->text()));
      seen[key] = a->text();
    }
  // the right-click menu of the editor carries them too
  QVERIFY(bas->contextTools);
  QVERIFY(bas->contextTools().contains(t->renumber));
}

void EditToolsGuiTests::renumberIsOneUndoAndReportsMissingLines() {
  MainWindow w;
  w.show();
  CodeEditor* e = w.openFile(file("prog.bas", kBasic));
  EditTools* t = w.editTools();
  t->askRenumber = [](const QString&, int, int, bool) -> std::optional<c64::basic::RenumberOptions> {
    c64::basic::RenumberOptions o;
    o.start = 1000;
    o.step = 5;
    return o;
  };
  t->renumber->trigger();
  QCOMPARE(e->toPlainText(), QString("1000 rem demo\n"
                                     "1005 for i=1 to 3:gosub 1025:next i\n"
                                     "1010 if i>3 then 1020\n"
                                     "1015 goto 999\n"
                                     "1020 print \"goto 20\"\n"
                                     "1025 print i:return"));
  // the GOTO 999 is in Problems, as a warning on its line
  auto* problems = w.findChild<QTreeWidget*>("problemsList");
  QVERIFY(problems);
  QCOMPARE(problems->topLevelItemCount(), 1);
  QVERIFY(problems->topLevelItem(0)->text(0).contains("GOTO 999"));
  QCOMPARE(problems->topLevelItem(0)->text(2), QString("4"));
  // one undo brings it all back
  e->undo();
  QCOMPARE(e->toPlainText(), QString(kBasic));
  // too far: refused, nothing changes
  QString error;
  t->showError = [&](const QString& m) { error = m; };
  t->askRenumber = [](const QString&, int, int, bool) -> std::optional<c64::basic::RenumberOptions> {
    c64::basic::RenumberOptions o;
    o.start = 63990;
    return o;
  };
  t->renumber->trigger();
  QVERIFY(error.contains("63999"));
  QCOMPARE(e->toPlainText(), QString(kBasic));
}

void EditToolsGuiTests::renumberSortsFirstWhenAsked() {
  MainWindow w;
  w.show();
  CodeEditor* e = w.openFile(file("prog.bas", "30 goto 10\n10 print\n20 goto 30"));
  EditTools* t = w.editTools();
  bool answer = false;
  QString question;
  t->askYesNo = [&](const QString& q) {
    question = q;
    return answer;
  };
  QString seenText;
  t->askRenumber = [&](const QString& text, int, int, bool) -> std::optional<c64::basic::RenumberOptions> {
    seenText = text;
    return c64::basic::RenumberOptions{};
  };
  t->renumber->trigger();
  QVERIFY(question.contains("not in order"));
  QCOMPARE(e->toPlainText(), QString("30 goto 10\n10 print\n20 goto 30"));   // said no
  answer = true;
  t->renumber->trigger();
  QCOMPARE(seenText, QString("10 print\n20 goto 30\n30 goto 10"));   // the dialog previews the sorted text
  QCOMPARE(e->toPlainText(), QString("10 print\n20 goto 30\n30 goto 10"));
  e->undo();
  QCOMPARE(e->toPlainText(), QString("30 goto 10\n10 print\n20 goto 30"));
}

void EditToolsGuiTests::renumberDialogPreviewAndRange() {
  RenumberDialog d(kBasic, 0, 63999, false);
  auto* preview = d.findChild<QLabel*>("labelRenumberPreview");
  auto* start = d.findChild<QSpinBox*>("spinRenumberStart");
  auto* step = d.findChild<QSpinBox*>("spinRenumberStep");
  auto* range = d.findChild<QCheckBox*>("checkRenumberRange");
  auto* from = d.findChild<QSpinBox*>("spinRenumberFrom");
  auto* ok = d.findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok);
  QVERIFY(preview && start && step && range && from && ok);
  QCOMPARE(start->value(), 10);
  QCOMPARE(step->value(), 10);
  QVERIFY(!from->isEnabled());
  QVERIFY2(preview->text().startsWith("6 lines (10-100) become 10-60; 1 line reference changes."), qPrintable(preview->text()));
  QVERIFY2(preview->text().contains("1 reference goes to a line that isn't there"), qPrintable(preview->text()));
  QVERIFY(ok->isEnabled());
  start->setValue(63990);
  QVERIFY(preview->text().contains("63999"));
  QVERIFY(!ok->isEnabled());
  // only 30..50: must stay between 20 and 100
  start->setValue(30);
  step->setValue(1);
  range->setChecked(true);
  from->setValue(30);
  d.findChild<QSpinBox*>("spinRenumberTo")->setValue(50);
  QVERIFY2(preview->text().startsWith("3 lines (30-50) become 30-32"), qPrintable(preview->text()));
  QVERIFY(ok->isEnabled());
  QCOMPARE(d.options().from, 30);
  QCOMPARE(d.options().to, 50);

  // a selection in the editor suggests the range
  MainWindow w;
  w.show();
  CodeEditor* e = w.openFile(file("prog.bas", kBasic));
  int gotFrom = -1, gotTo = -1;
  bool gotRange = false;
  w.editTools()->askRenumber = [&](const QString&, int f, int t, bool r) -> std::optional<c64::basic::RenumberOptions> {
    gotFrom = f;
    gotTo = t;
    gotRange = r;
    return std::nullopt;
  };
  selectLines(e, 2, 4);
  w.editTools()->renumber->trigger();
  QCOMPARE(gotFrom, 30);
  QCOMPARE(gotTo, 50);
  QVERIFY(gotRange);
  QCOMPARE(e->toPlainText(), QString(kBasic));   // cancelled
}

void EditToolsGuiTests::basicToolsWorkOnTheSelection() {
  MainWindow w;
  w.show();
  CodeEditor* e = w.openFile(file("prog.bas", "10 PRINT \"HI\" : GOTO 10\n20 FOR I = 1 TO 2 : NEXT\n30 a=1"));
  EditTools* t = w.editTools();
  selectLines(e, 1, 1);
  t->crunch->trigger();
  QCOMPARE(e->toPlainText(), QString("10 PRINT \"HI\" : GOTO 10\n20FORI=1TO2:NEXT\n30 a=1"));
  // the selection stays on the line, so the next tool works on it too
  t->lowercaseCode->trigger();
  QCOMPARE(e->toPlainText(), QString("10 PRINT \"HI\" : GOTO 10\n20fori=1to2:next\n30 a=1"));
  t->addSpaces->trigger();
  QCOMPARE(e->toPlainText(), QString("10 PRINT \"HI\" : GOTO 10\n20 for i=1 to 2:next\n30 a=1"));
  e->undo();
  QCOMPARE(e->toPlainText(), QString("10 PRINT \"HI\" : GOTO 10\n20fori=1to2:next\n30 a=1"));
  // no selection: the whole file
  cursorAt(e, 0, 0);
  t->lowercaseAll->trigger();
  QCOMPARE(e->toPlainText(), QString("10 print \"hi\" : goto 10\n20fori=1to2:next\n30 a=1"));
  // Cmd+/ comments the cursor's line out with REM, and in again
  cursorAt(e, 2, 3);
  t->toggleComment->trigger();
  QCOMPARE(lineText(e, 2), QString("30 rem a=1"));
  selectLines(e, 1, 2);
  t->toggleComment->trigger();   // not all are REM: both get one
  QCOMPARE(lineText(e, 1), QString("20 rem fori=1to2:next"));
  QCOMPARE(lineText(e, 2), QString("30 rem rem a=1"));
  t->toggleComment->trigger();
  QCOMPARE(lineText(e, 2), QString("30 rem a=1"));
}

void EditToolsGuiTests::insertLineNumbersDialog() {
  MainWindow w;
  w.show();
  CodeEditor* e = w.openFile(file("prog.bas", "10 print \"a\"\nprint \"b\"\ngoto 10"));
  EditTools* t = w.editTools();
  int askedStart = -1;
  t->askLineNumbers = [&](int start, int step) -> std::optional<std::pair<int, int>> {
    askedStart = start;
    return std::make_pair(start, step);
  };
  QString error;
  t->showError = [&](const QString& m) { error = m; };
  t->insertNumbers->trigger();   // the whole file: line 1 already has a number
  QVERIFY(error.contains("already starts with a number"));
  selectLines(e, 1, 2);
  t->insertNumbers->trigger();
  QCOMPARE(askedStart, 20);   // goes on after line 10
  QCOMPARE(e->toPlainText(), QString("10 print \"a\"\n20 print \"b\"\n30 goto 10"));
  e->undo();
  QCOMPARE(e->toPlainText(), QString("10 print \"a\"\nprint \"b\"\ngoto 10"));
  LineNumbersDialog d(100, 5);
  QCOMPARE(d.findChild<QSpinBox*>("spinNumbersStart")->value(), 100);
  QCOMPARE(d.step(), 5);
}

void EditToolsGuiTests::goToLineUsesBasicNumbers() {
  MainWindow w;
  w.show();
  CodeEditor* e = w.openFile(file("prog.bas", kBasic));
  EditTools* t = w.editTools();
  int offered = -1;
  int target = 100;
  t->askBasicLine = [&](int current) -> std::optional<int> {
    offered = current;
    return target;
  };
  cursorAt(e, 2, 0);
  w.findChild<QAction*>("actionGoTo")->trigger();
  QCOMPARE(offered, 30);
  QCOMPARE(e->textCursor().blockNumber(), 5);   // BASIC line 100 is text line 6
  target = 45;   // not there: the next one up
  w.findChild<QAction*>("actionGoTo")->trigger();
  QCOMPARE(e->textCursor().blockNumber(), 4);
  QString status;
  t->showStatus = [&](const QString& m) { status = m; };
  target = 5000;
  w.findChild<QAction*>("actionGoTo")->trigger();
  QVERIFY(status.contains("no line 5000"));
}

void EditToolsGuiTests::reindentSelectionOnlyAndUndo() {
  MainWindow w;
  w.show();
  CodeEditor* e = w.openFile(file("main.asm", kAsm));
  EditTools* t = w.editTools();
  selectLines(e, 2, 3);
  t->reindent->trigger();
  QCOMPARE(e->toPlainText(), QString("BasicUpstart2(start)\n"
                                     "  * = $0810\n"
                                     "start:  lda #0                          // clear\n"
                                     "        sta $d020\n"
                                     "loop: inc 53280\n"
                                     "   jmp loop"));
  // still selected: the same two lines
  QCOMPARE(EditTools::selectedLines(e, false).first, 2);
  QCOMPARE(EditTools::selectedLines(e, false).last, 3);
  e->undo();
  QCOMPARE(e->toPlainText(), QString(kAsm));
  // the whole file, with the settings from Preferences
  QSettings().setValue("asmFormat/commentColumn", 24);
  cursorAt(e, 0, 0);
  t->reindent->trigger();
  QCOMPARE(e->toPlainText(), QString("BasicUpstart2(start)\n"
                                     "* = $0810\n"
                                     "start:  lda #0          // clear\n"
                                     "        sta $d020\n"
                                     "loop:   inc 53280\n"
                                     "        jmp loop"));
  QCOMPARE(e->textCursor().blockNumber(), 0);
  // twice changes nothing (and adds no undo step)
  t->reindent->trigger();
  e->undo();
  QCOMPARE(e->toPlainText(), QString(kAsm));
}

void EditToolsGuiTests::asmCommentCaseAndNumbers() {
  MainWindow w;
  w.show();
  CodeEditor* e = w.openFile(file("main.asm", "  LDA #255\n  STA $d020\n  rts"));
  EditTools* t = w.editTools();
  selectLines(e, 0, 1);
  t->toggleComment->trigger();
  QCOMPARE(e->toPlainText(), QString("  // LDA #255\n  // STA $d020\n  rts"));
  t->toggleComment->trigger();
  QCOMPARE(e->toPlainText(), QString("  LDA #255\n  STA $d020\n  rts"));
  cursorAt(e, 2, 0);
  t->lowercaseMnemonics->trigger();   // no selection: the whole file
  QCOMPARE(e->toPlainText(), QString("  lda #255\n  sta $d020\n  rts"));
  // the number under the cursor
  cursorAt(e, 0, 8);
  t->toHex->trigger();
  QCOMPARE(lineText(e, 0), QString("  lda #$ff"));
  t->toBinary->trigger();
  QCOMPARE(lineText(e, 0), QString("  lda #%11111111"));
  // a selection: every number in it
  selectLines(e, 0, 1);
  t->toDecimal->trigger();
  QCOMPARE(e->toPlainText(), QString("  lda #255\n  sta 53280\n  rts"));
  e->undo();
  QCOMPARE(e->toPlainText(), QString("  lda #%11111111\n  sta $d020\n  rts"));
}

void EditToolsGuiTests::tabIndentsSelectedLinesAndDuplicate() {
  MainWindow w;
  w.show();
  CodeEditor* e = w.openFile(file("main.asm", "a\nb\nc"));
  EditTools* t = w.editTools();
  selectLines(e, 0, 1);
  QTest::keyClick(e, Qt::Key_Tab);
  QCOMPARE(e->toPlainText(), QString("    a\n    b\nc"));
  QTest::keyClick(e, Qt::Key_Backtab, Qt::ShiftModifier);
  QCOMPARE(e->toPlainText(), QString("a\nb\nc"));
  // Tab without a selection still types a tab
  cursorAt(e, 2, 1);
  QTest::keyClick(e, Qt::Key_Tab);
  QCOMPARE(lineText(e, 2), QString("c\t"));
  e->undo();
  cursorAt(e, 1, 1);
  t->indent->trigger();
  QCOMPARE(lineText(e, 1), QString("    b"));
  QCOMPARE(e->textCursor().positionInBlock(), 5);   // moved with the text
  t->outdent->trigger();
  QCOMPARE(lineText(e, 1), QString("b"));
  t->duplicate->trigger();
  QCOMPARE(e->toPlainText(), QString("a\nb\nb\nc"));
  QCOMPARE(e->textCursor().blockNumber(), 2);
  selectLines(e, 0, 1);
  t->duplicate->trigger();
  QCOMPARE(e->toPlainText(), QString("a\nb\na\nb\nb\nc"));
  e->undo();
  QCOMPARE(e->toPlainText(), QString("a\nb\nb\nc"));
  // sort (a text file)
  CodeEditor* txt = w.openFile(file("notes.txt", "pear\napple\nFig"));
  QVERIFY(txt);
  t->sortLines->trigger();
  QCOMPARE(txt->toPlainText(), QString("apple\nFig\npear"));
}

void EditToolsGuiTests::formatOnSaveAndPreferences() {
  {
    PreferencesDialog p;
    p.findChild<QSpinBox*>("spinFormatCodeColumn")->setValue(10);
    p.findChild<QSpinBox*>("spinFormatCommentColumn")->setValue(0);
    p.findChild<QCheckBox*>("checkFormatTabs")->setChecked(false);
    p.findChild<QComboBox*>("comboFormatCase")->setCurrentIndex(1);
    p.findChild<QCheckBox*>("checkFormatOnSave")->setChecked(true);
    p.accept();
  }
  QCOMPARE(QSettings().value("asmFormat/codeColumn").toInt(), 10);
  QCOMPARE(settings::asmFormat().commentColumn, 0);
  QCOMPARE(settings::asmFormat().mnemonicCase, c64::kickass::MnemonicCase::Lower);
  QVERIFY(settings::asmFormatOnSave());
  MainWindow w;
  w.show();
  const QString path = file("main.asm", "start: LDA #1 // one\n RTS");
  CodeEditor* e = w.openFile(path);
  e->insertPlainText(" ");
  w.findChild<QAction*>("actionSave")->trigger();
  QCOMPARE(readAll(path), QString("start:    lda #1 // one\n          rts"));
  // BASIC files are left alone
  const QString bas = file("p.bas", "10  print");
  CodeEditor* b = w.openFile(bas);
  b->insertPlainText(" ");
  w.findChild<QAction*>("actionSave")->trigger();
  QCOMPARE(readAll(bas), QString(" 10  print"));
}

// Option-click opens web addresses in the browser, and memory addresses and opcodes in
// Commodore Navigator; a plain click only moves the cursor.
void EditToolsGuiTests::optionClickOpensLinks() {
  QList<QUrl> opened;
  branding::urlOpener() = [&opened](const QUrl& u) { opened << u; };
  MainWindow w;
  w.show();
  CodeEditor* as = w.openFile(
      file("links.asm", "  sta $d020   // https://theweb.dk/KickAssembler\n  lda #$10\nloop: lax $fb\n  // lda in a comment\n"));
  QVERIFY(as);
  // the middle of the character at a column of a line, in viewport coordinates
  auto pointAt = [](CodeEditor* e, int line, int column) {
    QTextCursor c(e->document()->findBlockByNumber(line));
    c.setPosition(c.position() + column);
    const QRect r = e->cursorRect(c);
    return QPoint(r.left() + e->fontMetrics().horizontalAdvance('x') / 2, r.center().y());
  };
  QTest::mouseClick(as->viewport(), Qt::LeftButton, Qt::AltModifier, pointAt(as, 0, 8));
  QCOMPARE(opened, QList<QUrl>{QUrl("https://commodorenavigator.com/memory-map.html#/addr/D020")});
  QTest::mouseClick(as->viewport(), Qt::LeftButton, Qt::AltModifier, pointAt(as, 0, 25));
  QCOMPARE(opened.size(), 2);
  QCOMPARE(opened.last(), QUrl("https://theweb.dk/KickAssembler"));
  // a plain click, and Option-click on an immediate value, open nothing
  QTest::mouseClick(as->viewport(), Qt::LeftButton, Qt::NoModifier, pointAt(as, 0, 8));
  QTest::mouseClick(as->viewport(), Qt::LeftButton, Qt::AltModifier, pointAt(as, 1, 8));
  QCOMPARE(opened.size(), 2);
  QVERIFY(as->linkAt(pointAt(as, 1, 8)).isEmpty());
  // an opcode opens Commodore Navigator's opcode table
  QTest::mouseClick(as->viewport(), Qt::LeftButton, Qt::AltModifier, pointAt(as, 1, 3));
  QCOMPARE(opened.size(), 3);
  QCOMPARE(opened.last(), QUrl("https://commodorenavigator.com/memory-map.html#/opcodes/legal"));
  QCOMPARE(as->linkAt(pointAt(as, 2, 6)), QUrl("https://commodorenavigator.com/memory-map.html#/opcodes/illegal"));
  QVERIFY(as->linkAt(pointAt(as, 3, 6)).isEmpty());   // not in a comment

  // BASIC: the POKE's address, not the line number
  CodeEditor* bas = w.openFile(file("poke.bas", "10 poke 53280,0\n"));
  QVERIFY(bas);
  QCOMPARE(bas->linkAt(pointAt(bas, 0, 10)), QUrl("https://commodorenavigator.com/memory-map.html#/addr/D020"));
  QVERIFY(bas->linkAt(pointAt(bas, 0, 0)).isEmpty());
  QVERIFY(bas->linkAt(pointAt(bas, 0, 4)).isEmpty());   // no opcodes in BASIC
  branding::urlOpener() = [](const QUrl& u) { QDesktopServices::openUrl(u); };
}

namespace {
// the format the highlighter gave a character of a line
QTextCharFormat formatAt(CodeEditor* e, int line, int column) {
  const QTextBlock b = e->document()->findBlockByNumber(line);
  for (const QTextLayout::FormatRange& r : b.layout()->formats())
    if (column >= r.start && column < r.start + r.length) return r.format;
  return {};
}
}  // namespace

// BASIC in uppercase as the C64 shows it: only the drawing changes, the file keeps petcat's
// text; Caps Lock and an all-uppercase paste still give BASIC that runs.
void EditToolsGuiTests::basicShowsLikeTheC64() {
  MainWindow w;
  w.show();
  const QString path = file("show.bas", "10 print \"hi\":poke 53280,0\n20 rem Ab {clr}\n30 PRINT\n");
  CodeEditor* bas = w.openFile(path);
  QVERIFY(bas);
  QVERIFY(settings::basicUppercase());
  QVERIFY(bas->basicUppercase());
  // the text is as in the file; lowercase letters are drawn in uppercase
  QCOMPARE(lineText(bas, 0), QString("10 print \"hi\":poke 53280,0"));
  const bool c64Font = bas->font().family() == ThemeManager::c64GraphicsFontFamily();
  if (!c64Font) {
    QCOMPARE(formatAt(bas, 0, 3).fontCapitalization(), QFont::AllUppercase);    // p of print
    QCOMPARE(formatAt(bas, 0, 10).fontCapitalization(), QFont::AllUppercase);   // h in the string
    QCOMPARE(formatAt(bas, 1, 7).underlineStyle(), QTextCharFormat::DotLine);  // A: shifted, a graphic
    QVERIFY(formatAt(bas, 1, 8).underlineStyle() != QTextCharFormat::DotLine); // b
    QVERIFY(formatAt(bas, 1, 11).fontCapitalization() != QFont::AllUppercase); // {clr} stays as written
  }
  // PRINT in uppercase is not a command to petcat: not colored as one
  const QColor keyword = ThemeManager::instance().color(c64::theme::Role::BasicKeyword);
  QCOMPARE(formatAt(bas, 0, 3).foreground().color(), keyword);
  QVERIFY(formatAt(bas, 2, 3).foreground().color() != keyword);

  // typing: a letter without Shift is unshifted, also with Caps Lock; Shift gives a graphic
  bas->moveCursor(QTextCursor::End);
  QTest::sendKeyEvent(QTest::Click, bas, Qt::Key_X, QString("X"), Qt::NoModifier);   // Caps Lock
  QTest::sendKeyEvent(QTest::Click, bas, Qt::Key_Y, QString("y"), Qt::NoModifier);
  QTest::sendKeyEvent(QTest::Click, bas, Qt::Key_Z, QString("Z"), Qt::ShiftModifier);
  QVERIFY2(bas->toPlainText().endsWith("xyZ"), qPrintable(bas->toPlainText()));

  // a listing pasted all in uppercase becomes lowercase; mixed case is left alone
  bas->moveCursor(QTextCursor::End);
  QApplication::clipboard()->setText("\n40 PRINT \"HELLO\"");
  bas->paste();
  QVERIFY2(bas->toPlainText().endsWith("\n40 print \"hello\""), qPrintable(bas->toPlainText()));
  QApplication::clipboard()->setText("\n50 rem Mixed");
  bas->paste();
  QVERIFY(bas->toPlainText().endsWith("\n50 rem Mixed"));

  // assembler is not touched
  CodeEditor* as = w.openFile(file("caps.asm", "  lda #0\n"));
  QVERIFY(as && !as->basicUppercase());
  as->moveCursor(QTextCursor::End);
  QTest::sendKeyEvent(QTest::Click, as, Qt::Key_X, QString("X"), Qt::NoModifier);
  QVERIFY(as->toPlainText().endsWith("X"));

  // the setting off: shown as typed, keywords in any case
  QSettings().setValue("editor/basicUppercase", false);
  w.applyEditorSettings();
  QVERIFY(!bas->basicUppercase());
  QVERIFY(formatAt(bas, 0, 3).fontCapitalization() != QFont::AllUppercase);
  QCOMPARE(formatAt(bas, 2, 3).foreground().color(), keyword);
  QSettings().remove("editor/basicUppercase");
  w.applyEditorSettings();
  QVERIFY(bas->basicUppercase());

  // with the C64 font, BASIC uses the ROM's upper case and graphics set
  if (!ThemeManager::c64GraphicsFontFamily().isEmpty()) {
    ThemeManager::instance().setFont(ThemeManager::kC64Font, 16);
    QCOMPARE(bas->font().family(), ThemeManager::c64GraphicsFontFamily());
    QCOMPARE(as->font().family(), ThemeManager::c64FontFamily());
    QVERIFY(formatAt(bas, 0, 3).fontCapitalization() != QFont::AllUppercase);   // the font does it
    ThemeManager::instance().setFont({}, 13);
    QVERIFY(bas->font().family() != ThemeManager::c64GraphicsFontFamily());
  }
}

void EditToolsGuiTests::screenshots() {
  const QString out = qEnvironmentVariable("C64W_SCREENSHOT_DIR");
  if (out.isEmpty()) QSKIP("C64W_SCREENSHOT_DIR not set");
  MainWindow w;
  w.resize(1300, 860);
  w.show();
  QVERIFY(QTest::qWaitForWindowExposed(&w));
  const QString bas = file("main.bas",
                           "10 rem guess the number\n20 n=int(rnd(1)*100)+1:t=0\n"
                           "25 print \"{clr}guess my number (1-100)\"\n30 input g:t=t+1\n"
                           "40 if g<n then print \"higher\":goto 30\n45 if g>n then print \"lower\":goto 30\n"
                           "50 print \"yes! in\";t;\"tries\"\n60 on t gosub 200,200,300\n70 goto 999\n"
                           "200 print \"great\":return\n300 print \"good\":return");
  CodeEditor* e = w.openFile(bas);
  QVERIFY(e);
  RenumberDialog d(e->toPlainText(), 0, 63999, false, &w);
  d.findChild<QSpinBox*>("spinRenumberStart")->setValue(100);
  d.show();
  QVERIFY(QTest::qWaitForWindowExposed(&d));
  QTest::qWait(150);
  QVERIFY(d.grab().save(out + "/edittools-01-renumber-dialog.png"));
  d.hide();
  w.editTools()->askRenumber = [](const QString&, int, int, bool) -> std::optional<c64::basic::RenumberOptions> {
    c64::basic::RenumberOptions o;
    o.start = 100;
    return o;
  };
  w.editTools()->renumber->trigger();
  QTest::qWait(150);
  QVERIFY(w.grab().save(out + "/edittools-02-renumbered-with-problem.png"));
}

QTEST_MAIN(EditToolsGuiTests)
#include "test_edittools_gui.moc"
