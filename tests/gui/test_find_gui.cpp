// Find bar (keys, counts, options, highlights, Replace / Replace All with one undo), the Edit >
// Find menu, and Find / Replace in Project (results, double-click, preview and apply on open
// and closed files, confirmation, cancel, text files only).
#include "CodeEditor.hpp"
#include "FindBar.hpp"
#include "FindInProject.hpp"
#include "MainWindow.hpp"
#include "ThemeManager.hpp"

#include <QAction>
#include <QElapsedTimer>
#include <QApplication>
#include <QDir>
#include <QFile>
#include <QLabel>
#include <QLineEdit>
#include <QScrollBar>
#include <QSettings>
#include <QTemporaryDir>
#include <QTest>
#include <QTreeWidget>

#include <memory>

namespace {
const char* kSource =
    "start:  lda #$00\n"
    "        sta counter\n"
    "loop:   inc counter\n"
    "        lda counter      // counter value\n"
    "        sta $d020\n"
    "        jmp loop\n"
    "counter: .byte 0\n";

QString readAll(const QString& path) {
  QFile f(path);
  return f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.readAll()) : QString();
}
void write(const QString& path, const QByteArray& bytes) {
  QDir().mkpath(QFileInfo(path).path());
  QFile f(path);
  if (f.open(QIODevice::WriteOnly)) f.write(bytes);
}
}  // namespace

class FindGuiTests : public QObject {
  Q_OBJECT
private slots:
  void initTestCase();
  void init();
  void cleanup();
  void findBarOpensWithSelectionAndCounts();
  void returnShiftReturnAndEscape();
  void optionsAndBadPattern();
  void matchesHighlightedInEditorAndMinimap();
  void replaceAllIsOneUndo();
  void replaceCurrentAndGroups();
  void barDoesNotJitterOnHover();
  void editMenuShortcuts();
  void projectSearchFindsUnsavedTextAndSkipsBinaries();
  void projectDoubleClickOpensMatch();
  void projectReplacePreviewAndApply();
  void projectReplaceCanBeCancelled();
  void projectSearchCanBeStopped();
  void scopesAndFilter();
  void screenshots();

private:
  std::unique_ptr<QTemporaryDir> m_tmp;
  std::unique_ptr<CodeEditor> editor(const QString& text = kSource);
  QString makeProject();
};

void FindGuiTests::initTestCase() {
  QCoreApplication::setOrganizationName("C64Wizard");
  QCoreApplication::setApplicationName("C64Wizard Find Tests");
}

void FindGuiTests::init() {
  QSettings().clear();
  m_tmp = std::make_unique<QTemporaryDir>();
  qputenv("C64W_SAMPLES_HOME", m_tmp->filePath("samples").toLocal8Bit());
  FindInProject::confirm() = [](QWidget*, const QString&) { return true; };
}

void FindGuiTests::cleanup() { QSettings().clear(); }

std::unique_ptr<CodeEditor> FindGuiTests::editor(const QString& text) {
  const QString path = m_tmp->filePath("edit.asm");
  write(path, text.toUtf8());
  auto e = std::make_unique<CodeEditor>();
  e->loadFile(path);
  e->resize(900, 500);
  e->show();
  if (!QTest::qWaitForWindowExposed(e.get())) return nullptr;
  return e;
}

void FindGuiTests::findBarOpensWithSelectionAndCounts() {
  auto e = editor();
  QVERIFY(e);
  QTextCursor c(e->document());
  c.setPosition(QString(kSource).indexOf("counter"));
  c.setPosition(c.position() + 7, QTextCursor::KeepAnchor);
  e->setTextCursor(c);
  const int topBefore = e->viewport()->geometry().top();
  FindBar* bar = e->findBar();
  bar->open(false);
  QVERIFY(bar->isVisible());
  QCOMPARE(bar->query(), QString("counter"));
  QCOMPARE(bar->matchCount(), 5);
  QCOMPARE(bar->statusText(), QString("1 of 5"));   // the selection is the first match
  QVERIFY(e->viewport()->geometry().top() > topBefore);   // the text moves down under the bar
  QCOMPARE(bar->geometry().bottom() + 1, e->viewport()->geometry().top());
  QVERIFY(bar->findNext());
  QCOMPARE(bar->statusText(), QString("2 of 5"));
  QCOMPARE(e->textCursor().selectedText(), QString("counter"));
}

void FindGuiTests::returnShiftReturnAndEscape() {
  auto e = editor();
  QVERIFY(e);
  FindBar* bar = e->findBar();
  bar->open(false);
  QTest::keyClicks(bar->findEdit(), "lda");
  QCOMPARE(bar->matchCount(), 2);
  const int first = bar->currentIndex();
  QVERIFY(first >= 0);
  QTest::keyClick(bar->findEdit(), Qt::Key_Return);
  QCOMPARE(bar->currentIndex(), (first + 1) % 2);
  QTest::keyClick(bar->findEdit(), Qt::Key_Return, Qt::ShiftModifier);
  QCOMPARE(bar->currentIndex(), first);
  QTest::keyClick(bar->findEdit(), Qt::Key_Return);
  QTest::keyClick(bar->findEdit(), Qt::Key_Return);   // wraps
  QCOMPARE(bar->currentIndex(), first);
  const int topOpen = e->viewport()->geometry().top();
  QTest::keyClick(bar->findEdit(), Qt::Key_Escape);
  QVERIFY(!bar->isVisible());
  QVERIFY(e->searchMatches().isEmpty());
  QVERIFY(e->viewport()->geometry().top() < topOpen);
  // Esc in the editor closes it too
  bar->open(false);
  QVERIFY(bar->isVisible());
  QTest::keyClick(e.get(), Qt::Key_Escape);
  QVERIFY(!bar->isVisible());
}

void FindGuiTests::optionsAndBadPattern() {
  auto e = editor();
  QVERIFY(e);
  FindBar* bar = e->findBar();
  bar->open(false);
  bar->setQuery("LDA");
  QCOMPARE(bar->matchCount(), 2);
  bar->setOptions({true, false, false});
  QCOMPARE(bar->matchCount(), 0);
  QCOMPARE(bar->statusText(), QString("No matches"));
  bar->setOptions({false, true, false});
  bar->setQuery("count");
  QCOMPARE(bar->matchCount(), 0);   // only inside "counter"
  bar->setOptions({false, false, true});
  bar->setQuery("(lda");
  QCOMPARE(bar->statusText(), QString("Bad pattern"));
  QVERIFY(!bar->errorText().isEmpty());
  bar->setQuery(R"(\$[0-9a-f]+)");
  QCOMPARE(bar->matchCount(), 2);
}

void FindGuiTests::matchesHighlightedInEditorAndMinimap() {
  auto e = editor();
  QVERIFY(e);
  FindBar* bar = e->findBar();
  bar->open(false);
  bar->setQuery("counter");
  QCOMPARE(e->searchMatches().size(), 5);
  QVERIFY(e->extraSelections().size() >= 5);
  QCOMPARE(e->searchMatchLines(), (QList<int>{2, 3, 4, 7}));
  // the minimap marks them (the scheme's search mark, left of the edge marks)
  Minimap* m = e->minimap();
  const QImage img = m->grab().toImage();
  const qreal dpr = img.devicePixelRatio();
  const QColor c = img.pixelColor(qRound((m->width() - 7) * dpr), qRound((m->lineY(3) + 1) * dpr));
  // (under the translucent box of the part in view)
  const QColor want = ThemeManager::instance().color(c64::theme::Role::SearchMarker);
  QVERIFY2(std::abs(c.red() - want.red()) < 30 && std::abs(c.green() - want.green()) < 30 &&
               std::abs(c.blue() - want.blue()) < 30,
           qPrintable(c.name() + " vs " + want.name()));
  // edits update them
  QTextCursor end(e->document());
  end.movePosition(QTextCursor::End);
  end.insertText("        lda counter\n");
  QTRY_COMPARE(bar->matchCount(), 6);
}

void FindGuiTests::replaceAllIsOneUndo() {
  auto e = editor();
  QVERIFY(e);
  FindBar* bar = e->findBar();
  bar->open(true);
  QVERIFY(bar->replaceMode());
  QVERIFY(bar->replaceEdit()->isVisible());
  bar->setQuery("counter");
  bar->setReplacement("score");
  QCOMPARE(bar->replaceAll(), 5);
  QVERIFY(!e->toPlainText().contains("counter"));
  QCOMPARE(e->toPlainText().count("score"), 5);
  QCOMPARE(bar->matchCount(), 0);
  e->undo();   // one step
  QCOMPARE(e->toPlainText(), QString(kSource));
  QVERIFY(e->document()->isUndoAvailable() == false || e->toPlainText() == QString(kSource));
}

void FindGuiTests::replaceCurrentAndGroups() {
  auto e = editor();
  QVERIFY(e);
  FindBar* bar = e->findBar();
  bar->open(true);
  bar->setOptions({false, false, true});
  bar->setQuery(R"(sta \$(d0)(\d\d))");
  bar->setReplacement(R"(stx $$\1$2)");
  QCOMPARE(bar->matchCount(), 1);
  QCOMPARE(bar->currentIndex(), 0);   // typing selected it
  QVERIFY(bar->replaceCurrent());     // replaces it
  QVERIFY(e->toPlainText().contains("stx $d020"));
  QCOMPARE(bar->matchCount(), 0);
  // with nothing selected Replace first selects a match
  QTextCursor none(e->document());
  e->setTextCursor(none);
  bar->setOptions({});
  bar->setQuery("inc");
  e->setTextCursor(none);
  QVERIFY(bar->replaceCurrent());
  QCOMPARE(bar->currentIndex(), 0);
  QVERIFY(e->toPlainText().contains("inc counter"));
  // Return in the replace field replaces
  bar->setOptions({});
  bar->setQuery("jmp");
  bar->setReplacement("JMP");
  bar->findNext();
  QTest::keyClick(bar->replaceEdit(), Qt::Key_Return);
  QVERIFY(e->toPlainText().contains("JMP loop"));
}

void FindGuiTests::barDoesNotJitterOnHover() {
  auto e = editor();
  QVERIFY(e);
  FindBar* bar = e->findBar();
  bar->open(true);
  const QRect barRect = bar->geometry(), vp = e->viewport()->geometry();
  const QRect status = bar->findChild<QLabel*>("findStatus")->geometry();
  for (QWidget* w : bar->findChildren<QWidget*>()) QTest::mouseMove(w, QPoint(3, 3));
  bar->setQuery("counter");
  bar->findNext();
  QTest::mouseMove(e->viewport(), QPoint(20, 20));
  QApplication::processEvents();
  QCOMPARE(bar->geometry(), barRect);
  QCOMPARE(e->viewport()->geometry(), vp);
  QCOMPARE(bar->findChild<QLabel*>("findStatus")->geometry(), status);   // the count never moves things
}

void FindGuiTests::editMenuShortcuts() {
  MainWindow w;
  w.show();
  const QString path = m_tmp->filePath("main.asm");
  write(path, kSource);
  CodeEditor* e = w.openFile(path);
  QVERIFY(e);
  struct Expect {
    const char* name;
    QKeySequence key;
  };
  const QList<Expect> expected{{"actionFind", QKeySequence::Find},
                               {"actionFindNext", QKeySequence::FindNext},
                               {"actionFindPrevious", QKeySequence::FindPrevious},
                               {"actionUseSelectionForFind", QKeySequence(Qt::CTRL | Qt::Key_E)},
                               {"actionReplace", QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_F)},
                               {"actionFindInProject", QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_F)},
                               {"actionReplaceInProject", QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::ALT | Qt::Key_F)}};
  for (const Expect& x : expected) {
    auto* a = w.findChild<QAction*>(x.name);
    QVERIFY2(a, x.name);
    QCOMPARE(a->shortcut(), x.key);
  }
  // no two actions share a shortcut
  QHash<QString, QString> seen;
  for (QAction* a : w.findChildren<QAction*>()) {
    if (a->shortcut().isEmpty()) continue;
    const QString k = a->shortcut().toString();
    QVERIFY2(!seen.contains(k) || seen[k] == a->text(), qPrintable(k + ": " + seen[k] + " / " + a->text()));
    seen[k] = a->text();
  }
  // Cmd+E then Cmd+G
  QTextCursor c(e->document());
  c.setPosition(QString(kSource).indexOf("loop"));
  c.setPosition(c.position() + 4, QTextCursor::KeepAnchor);
  e->setTextCursor(c);
  w.findChild<QAction*>("actionUseSelectionForFind")->trigger();
  QCOMPARE(e->findBar()->query(), QString("loop"));
  w.findChild<QAction*>("actionFind")->trigger();
  QVERIFY(e->findBarVisible());
  w.findChild<QAction*>("actionFindNext")->trigger();
  QCOMPARE(e->findBar()->statusText(), QString("2 of 2"));
  w.findChild<QAction*>("actionReplace")->trigger();
  QVERIFY(e->findBar()->replaceMode());
  w.findChild<QAction*>("actionFindInProject")->trigger();
  QVERIFY(w.findInProject()->isVisible());
  QCOMPARE(w.findInProject()->query(), QString("loop"));
}

QString FindGuiTests::makeProject() {
  const QString dir = m_tmp->filePath("proj");
  write(dir + "/main.asm", kSource);
  write(dir + "/lib/macros.inc", "// counter macros\n.macro bump() { inc counter }\n");
  write(dir + "/notes.txt", "no matches here\n");
  write(dir + "/sprites.spriteproject", QByteArray("counter\0\1\2", 10));   // graphics: never read
  write(dir + "/fake.asm", QByteArray("counter\0binary", 14));              // binary: skipped
  write(dir + "/build/main.prg", QByteArray("\x01\x08counter", 9));
  const QString proj = dir + "/Proj.c64proj";
  write(proj, R"({
  "format": "c64wizard-project", "version": 1, "name": "Proj", "machine": "c64",
  "mainDocument": "main.asm", "currentConfig": "Default",
  "configs": [{"name": "Default", "defines": "", "debugStartAddress": ""}],
  "elements": [
    {"type": "asm", "name": "main.asm", "file": "main.asm", "assembler": "kickassembler"},
    {"type": "asm", "name": "macros.inc", "file": "lib/macros.inc", "assembler": "kickassembler"},
    {"type": "asm", "name": "notes.txt", "file": "notes.txt"},
    {"type": "asm", "name": "fake.asm", "file": "fake.asm"},
    {"type": "spriteset", "name": "sprites.spriteproject", "file": "sprites.spriteproject"}
  ]
})");
  return proj;
}

void FindGuiTests::projectSearchFindsUnsavedTextAndSkipsBinaries() {
  MainWindow w;
  w.show();
  const QString proj = makeProject();
  w.openProject(proj);
  const QString dir = QFileInfo(proj).absolutePath();
  CodeEditor* e = w.openFile(dir + "/main.asm");
  QVERIFY(e);
  QTextCursor end(e->document());
  end.movePosition(QTextCursor::End);
  end.insertText("        dec counter\n");   // unsaved
  FindInProject* f = w.findInProject();
  f->setQuery("counter");
  f->setScope(FindInProject::Scope::Project);
  f->startSearch();
  QTRY_VERIFY(!f->isSearching());
  QCOMPARE(f->fileCount(), 2);              // main.asm, macros.inc
  QCOMPARE(f->matchCount(), 5 + 1 + 2);     // 5 saved + 1 unsaved in main.asm, 2 in macros.inc
  QStringList names;
  for (int i = 0; i < f->results()->topLevelItemCount(); ++i) names << f->results()->topLevelItem(i)->toolTip(0);
  QVERIFY(!names.join(' ').contains("sprites") && !names.join(' ').contains("fake") && !names.join(' ').contains(".prg"));
  QVERIFY2(f->statusText().contains("8 matches"), qPrintable(f->statusText()));
}

void FindGuiTests::projectDoubleClickOpensMatch() {
  MainWindow w;
  w.show();
  const QString proj = makeProject();
  w.openProject(proj);
  FindInProject* f = w.findInProject();
  f->setQuery("bump");
  f->startSearch();
  QTRY_VERIFY(!f->isSearching());
  QCOMPARE(f->matchCount(), 1);
  QTreeWidgetItem* hit = f->results()->topLevelItem(0)->child(0);
  QVERIFY(hit->text(0).startsWith("2: "));
  w.showFindInProject(false);
  QApplication::processEvents();
  // a real double-click on the result line
  const QRect r = f->results()->visualItemRect(hit);
  QTest::mouseClick(f->results()->viewport(), Qt::LeftButton, {}, r.center());   // a double-click starts with a press
  QTest::mouseDClick(f->results()->viewport(), Qt::LeftButton, {}, r.center());
  CodeEditor* e = w.currentEditor();
  QVERIFY(e);
  QVERIFY(e->filePath().endsWith("lib/macros.inc"));
  QCOMPARE(e->textCursor().blockNumber(), 1);
  QCOMPARE(e->textCursor().selectedText(), QString("bump"));
  // Return on the selected result does the same
  e->moveCursor(QTextCursor::Start);
  f->results()->setCurrentItem(hit);
  f->results()->setFocus();
  QTest::keyClick(f->results(), Qt::Key_Return);
  QCOMPARE(e->textCursor().selectedText(), QString("bump"));
  QVERIFY(e->hasFocus() || QApplication::focusWidget() == e);
}

void FindGuiTests::projectReplacePreviewAndApply() {
  MainWindow w;
  w.show();
  const QString proj = makeProject();
  w.openProject(proj);
  const QString dir = QFileInfo(proj).absolutePath();
  CodeEditor* e = w.openFile(dir + "/main.asm");
  QVERIFY(e);
  const QString spritesBefore = readAll(dir + "/sprites.spriteproject");
  FindInProject* f = w.findInProject();
  w.showFindInProject(true);
  QVERIFY(f->replaceMode());
  f->setQuery("counter");
  f->setOptions({false, true, false});
  f->setReplacement("score");
  f->startSearch();
  QTRY_VERIFY(!f->isSearching());
  QCOMPARE(f->matchCount(), 7);
  // the preview column
  QTreeWidgetItem* mainFile = nullptr;
  for (int i = 0; i < f->results()->topLevelItemCount(); ++i)
    if (f->results()->topLevelItem(i)->toolTip(0).endsWith("main.asm")) mainFile = f->results()->topLevelItem(i);
  QVERIFY(mainFile);
  QVERIFY(!f->results()->isColumnHidden(1));
  QVERIFY2(mainFile->child(0)->text(1).contains("sta score"), qPrintable(mainFile->child(0)->text(1)));
  // leave one unchecked
  mainFile->child(0)->setCheckState(0, Qt::Unchecked);
  QString asked;
  FindInProject::confirm() = [&](QWidget*, const QString& text) {
    asked = text;
    return true;
  };
  QCOMPARE(f->replaceChecked(), 6);
  QVERIFY2(asked.contains("2 match") && asked.contains("1 file"), qPrintable(asked));   // macros.inc is closed
  // open file: changed in the editor, not on disk, one undo step
  QCOMPARE(e->toPlainText().count("score"), 4);
  QVERIFY(e->toPlainText().contains("sta counter"));   // the unchecked one
  QCOMPARE(readAll(dir + "/main.asm"), QString(kSource));
  e->undo();
  QCOMPARE(e->toPlainText(), QString(kSource));
  // closed file: changed on disk
  QCOMPARE(readAll(dir + "/lib/macros.inc"), QString("// score macros\n.macro bump() { inc score }\n"));
  QCOMPARE(readAll(dir + "/sprites.spriteproject"), spritesBefore);
  QTRY_VERIFY(!f->isSearching());
}

void FindGuiTests::projectReplaceCanBeCancelled() {
  MainWindow w;
  const QString proj = makeProject();
  w.openProject(proj);
  const QString dir = QFileInfo(proj).absolutePath();
  FindInProject* f = w.findInProject();
  f->setReplaceMode(true);
  f->setQuery("counter");
  f->setReplacement("x");
  f->startSearch();
  QTRY_VERIFY(!f->isSearching());
  FindInProject::confirm() = [](QWidget*, const QString&) { return false; };
  QCOMPARE(f->replaceChecked(), -1);
  QCOMPARE(readAll(dir + "/main.asm"), QString(kSource));
  QVERIFY(readAll(dir + "/lib/macros.inc").contains("counter"));
}

void FindGuiTests::projectSearchCanBeStopped() {
  FindInProject f;
  QStringList files;
  QByteArray big;
  for (int i = 0; i < 2000; ++i) big += "        lda counter   // counter\n";
  for (int i = 0; i < 400; ++i) {
    const QString p = m_tmp->filePath(QString("many/f%1.asm").arg(i));
    write(p, big);
    files << p;
  }
  f.projectFiles = [files] { return files; };
  f.setQuery("counter");
  f.startSearch();
  QVERIFY(f.isSearching());
  QTest::qWait(5);
  f.stop();
  QVERIFY(!f.isSearching());
  QVERIFY(f.wasStopped());
  QVERIFY(f.statusText().contains("stopped"));
  QVERIFY(f.fileCount() < 400);
  // and a full search finishes without blocking the UI thread
  QElapsedTimer t;
  t.start();
  f.startSearch();
  const qint64 started = t.elapsed();
  QVERIFY2(started < 500, "startSearch returns at once");
  QTRY_VERIFY_WITH_TIMEOUT(!f.isSearching(), 60000);
  QCOMPARE(f.fileCount(), 400);
  QCOMPARE(f.matchCount(), 400 * 4000);   // all counted
  QCOMPARE(f.shownCount(), FindInProject::kMaxShown);   // the tree stays small
  int rows = 0;
  for (int i = 0; i < f.results()->topLevelItemCount(); ++i) rows += f.results()->topLevelItem(i)->childCount();
  QVERIFY(rows <= FindInProject::kMaxShown + f.results()->topLevelItemCount());
}

void FindGuiTests::scopesAndFilter() {
  MainWindow w;
  w.show();
  const QString proj = makeProject();
  w.openProject(proj);
  const QString dir = QFileInfo(proj).absolutePath();
  FindInProject* f = w.findInProject();
  QStringList p = f->filesFor(FindInProject::Scope::Project);
  QVERIFY(p.contains(dir + "/main.asm") && p.contains(dir + "/lib/macros.inc"));
  QVERIFY(!p.join(' ').contains("spriteproject"));
  QVERIFY(f->filesFor(FindInProject::Scope::OpenFiles).isEmpty());
  w.openFile(dir + "/lib/macros.inc");
  QCOMPARE(f->filesFor(FindInProject::Scope::OpenFiles), QStringList{dir + "/lib/macros.inc"});
  // current folder: lib/ (the current editor's)
  QCOMPARE(f->filesFor(FindInProject::Scope::CurrentFolder), QStringList{dir + "/lib/macros.inc"});
  f->setFilter("*.inc");
  QCOMPARE(f->filesFor(FindInProject::Scope::Project), QStringList{dir + "/lib/macros.inc"});
  f->setFilter("*.asm, *.txt");
  p = f->filesFor(FindInProject::Scope::Project);
  QVERIFY(p.contains(dir + "/main.asm") && p.contains(dir + "/notes.txt") && !p.contains(dir + "/lib/macros.inc"));
}

// C64W_SCREENSHOT_DIR set: saves find-*.png of a real sample (run with QT_QPA_PLATFORM=cocoa)
void FindGuiTests::screenshots() {
  const QString out = qEnvironmentVariable("C64W_SCREENSHOT_DIR"), proj = qEnvironmentVariable("C64W_SCREENSHOT_PROJECT");
  if (out.isEmpty() || proj.isEmpty()) QSKIP("C64W_SCREENSHOT_DIR / C64W_SCREENSHOT_PROJECT not set");
  MainWindow w;
  w.resize(1300, 860);
  w.show();
  QVERIFY(QTest::qWaitForWindowExposed(&w));
  w.openProject(proj);
  CodeEditor* e = w.openFile(QFileInfo(proj).absolutePath() + "/main.asm");
  QVERIFY(e);
  auto shot = [&](const QString& name) {
    QApplication::processEvents();
    QTest::qWait(150);
    QVERIFY(w.grab().save(out + "/" + name));
  };
  e->setFocus();
  FindBar* bar = e->findBar();
  bar->open(false);
  bar->setQuery("counter");
  bar->findNext();
  bar->findNext();
  shot("find-01-find-bar.png");
  bar->open(true);
  bar->setOptions({false, false, true});
  bar->setQuery(R"(sta (\w+))");
  bar->setReplacement(R"(stx \1)");
  shot("find-02-replace-regex.png");
  bar->setQuery("(lda");
  shot("find-03-bad-pattern.png");
  bar->close();
  FindInProject* f = w.findInProject();
  w.showFindInProject(true);
  f->setOptions({false, true, false});
  f->setQuery("counter");
  f->setReplacement("score");
  f->startSearch();
  QTRY_VERIFY(!f->isSearching());
  shot("find-04-project-replace-preview.png");
  w.showFindInProject(false);
  shot("find-05-project-results.png");
}

QTEST_MAIN(FindGuiTests)
#include "test_find_gui.moc"
