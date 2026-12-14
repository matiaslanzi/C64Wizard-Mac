// GUI tests for C64Wizard: real mouse clicks and key presses on the real MainWindow.
// Runs offscreen (ctest sets QT_QPA_PLATFORM=offscreen). Settings go to a separate
// "C64Wizard GUI Tests" namespace and samples are copied to a temporary folder.
// With C64W_VICE_TESTS=1 the last test also debugs DebugDemo in a real VICE.

#include "CodeEditor.hpp"
#include "DebugSession.hpp"
#include "MainWindow.hpp"

#include "c64core/ProjectFile.hpp"

#include <QAction>
#include <QApplication>
#include <QContextMenuEvent>
#include <QDir>
#include <QDockWidget>
#include <QPlainTextEdit>
#include <QFile>
#include <QMenu>
#include <QSettings>
#include <QTemporaryDir>
#include <QScrollBar>
#include <QTest>
#include <QTimer>

#include <memory>

namespace {

CodeEditor* editorFor(MainWindow& w, const QString& fileName) {
  for (auto* e : w.findChildren<CodeEditor*>())
    if (QFileInfo(e->filePath()).fileName() == fileName) return e;
  return nullptr;
}

std::vector<c64::SourceBreakpoint> savedBreakpoints(const QString& projectPath) {
  auto r = c64::loadProjectFile(projectPath.toStdString());
  return r.project ? r.project->breakpoints : std::vector<c64::SourceBreakpoint>{};
}

bool hasSaved(const QString& projectPath, int line) {
  for (const auto& b : savedBreakpoints(projectPath))
    if (b.file == "main.asm" && b.line == line) return true;
  return false;
}

// The Output dock's text, to explain a failure.
QString outputText(MainWindow& w) {
  for (auto* dock : w.findChildren<QDockWidget*>())
    if (dock->objectName() == "Output")
      if (auto* text = qobject_cast<QPlainTextEdit*>(dock->widget())) return text->toPlainText();
  return {};
}

// Scrolls the line into view, as a user would before clicking it.
void showLine(CodeEditor* ed, int line) {
  if (ed->lineCenterY(line) >= 0) return;
  ed->verticalScrollBar()->setValue(std::max(0, line - 5));   // the scroll bar counts lines
  QApplication::processEvents();
}

void clickMargin(CodeEditor* ed, int line, int x = 6) {
  showLine(ed, line);
  const int y = ed->lineCenterY(line);
  QVERIFY2(y >= 0, qPrintable(QString("line %1 is not visible").arg(line)));
  QTest::mouseClick(ed->gutter(), Qt::LeftButton, {}, QPoint(x, y));
}

}  // namespace

class GuiTests : public QObject {
  Q_OBJECT

private slots:
  void initTestCase();
  void init();
  void cleanup();

  void sampleProjectsAreBundled();
  void openSampleOpensEditorWithSavedBreakpoint();
  void breakpointMarginIsVisible();
  void clickInMarginTogglesAndSavesBreakpoint();
  void clickOnLineNumberTogglesBreakpoint();
  void f9TogglesBreakpoint();
  void contextMenuTogglesBreakpoint();
  void debugMenuHasActionsAndShortcuts();
  void newProjectCreatesFiles();
  void openRecentRemembersProjects();
  void debugDemoStopsStepsAndStopsWithVice();

private:
  std::unique_ptr<MainWindow> m_w;
  std::unique_ptr<QTemporaryDir> m_tmp;
  QString openDemo();
};

void GuiTests::initTestCase() {
  QCoreApplication::setOrganizationName("C64Wizard");
  QCoreApplication::setApplicationName("C64Wizard GUI Tests");
  QSettings().clear();
}

void GuiTests::init() {
  m_tmp = std::make_unique<QTemporaryDir>();
  QVERIFY(m_tmp->isValid());
  qputenv("C64W_SAMPLES_HOME", m_tmp->filePath("samples").toLocal8Bit());
  m_w = std::make_unique<MainWindow>();
  m_w->resize(1300, 900);
  m_w->show();
  m_w->activateWindow();
  QVERIFY(QTest::qWaitForWindowActive(m_w.get()));
}

void GuiTests::cleanup() {
  if (m_w && m_w->debugSession()->isActive()) {
    m_w->debugSession()->stop();
    QTRY_VERIFY_WITH_TIMEOUT(!m_w->debugSession()->isActive(), 10000);
  }
  m_w.reset();
  m_tmp.reset();
}

QString GuiTests::openDemo() {
  const QString proj = m_w->openSampleProject("DebugDemo");
  return proj;
}

void GuiTests::sampleProjectsAreBundled() {
  const QStringList names = MainWindow::sampleProjectNames();
  QVERIFY2(names.contains("DebugDemo"), qPrintable(names.join(",")));
  QVERIFY(names.contains("HelloTest"));
  QCOMPARE(names.first(), QString("DebugDemo"));
  QVERIFY(m_w->findChild<QAction*>("actionSampleDebugDemo"));
}

void GuiTests::openSampleOpensEditorWithSavedBreakpoint() {
  const QString proj = openDemo();
  QVERIFY(!proj.isEmpty());
  QVERIFY(proj.startsWith(m_tmp->filePath("samples")));
  QVERIFY(QFileInfo::exists(m_tmp->filePath("samples/DebugDemo/main.asm")));
  QVERIFY(QFileInfo::exists(m_tmp->filePath("samples/DebugDemo/README.md")));
  CodeEditor* ed = editorFor(*m_w, "main.asm");
  QVERIFY2(ed, "main.asm did not open in the editor");
  QVERIFY(ed->toPlainText().contains("inc counter"));
  QCOMPARE(ed->breakpointLines(), QList<int>{33});
}

void GuiTests::breakpointMarginIsVisible() {
  openDemo();
  CodeEditor* ed = editorFor(*m_w, "main.asm");
  QVERIFY(ed);
  QWidget* gutter = ed->gutter();
  QVERIFY(gutter->isVisible());
  QVERIFY(CodeEditor::breakpointMarginWidth() >= 16);
  QVERIFY(gutter->width() > CodeEditor::breakpointMarginWidth());
  QVERIFY(gutter->toolTip().contains("toggle breakpoint", Qt::CaseInsensitive));
  QCOMPARE(gutter->cursor().shape(), Qt::PointingHandCursor);
  // the margin column is shaded differently from the line-number column
  const QImage img = gutter->grab().toImage();
  const int y = ed->lineCenterY(3);   // a line without a breakpoint
  const QColor margin = img.pixelColor(img.width() * 0 + 4 * img.devicePixelRatio(), y * img.devicePixelRatio());
  const QColor numbers = img.pixelColor(img.width() - 3, y * img.devicePixelRatio());
  QVERIFY2(margin != numbers, "breakpoint margin has the same color as the line numbers");
  // the saved breakpoint is drawn as a red dot (beside the white plus of its condition)
  showLine(ed, 33);
  const QImage img2 = gutter->grab().toImage();
  const QColor dot = img2.pixelColor(6 * img2.devicePixelRatio(), (ed->lineCenterY(33) - 3) * img2.devicePixelRatio());
  QVERIFY2(dot.red() > 150 && dot.green() < 90, qPrintable(dot.name()));
}

void GuiTests::clickInMarginTogglesAndSavesBreakpoint() {
  const QString proj = openDemo();
  CodeEditor* ed = editorFor(*m_w, "main.asm");
  QVERIFY(ed);
  clickMargin(ed, 37);
  QCOMPARE(ed->breakpointLines(), (QList<int>{33, 37}));
  QVERIFY2(hasSaved(proj, 37), "breakpoint was not saved in the project");
  clickMargin(ed, 33);   // remove the saved one
  QCOMPARE(ed->breakpointLines(), QList<int>{37});
  QVERIFY(!hasSaved(proj, 33));
  clickMargin(ed, 37);
  QVERIFY(ed->breakpointLines().isEmpty());
  QVERIFY(savedBreakpoints(proj).empty());
}

void GuiTests::clickOnLineNumberTogglesBreakpoint() {
  openDemo();
  CodeEditor* ed = editorFor(*m_w, "main.asm");
  QVERIFY(ed);
  clickMargin(ed, 36, ed->gutter()->width() - 4);   // on the number itself
  QVERIFY(ed->breakpointLines().contains(36));
}

void GuiTests::f9TogglesBreakpoint() {
  const QString proj = openDemo();
  CodeEditor* ed = editorFor(*m_w, "main.asm");
  QVERIFY(ed);
  ed->goToLine(38);
  QTest::keyClick(ed, Qt::Key_F9);
  QVERIFY2(ed->breakpointLines().contains(38), "F9 did not set a breakpoint");
  QVERIFY(hasSaved(proj, 38));
  QTest::keyClick(ed, Qt::Key_F9);
  QVERIFY(!ed->breakpointLines().contains(38));
}

void GuiTests::contextMenuTogglesBreakpoint() {
  openDemo();
  CodeEditor* ed = editorFor(*m_w, "main.asm");
  QVERIFY(ed);
  bool found = false;
  QTimer::singleShot(100, [&] {
    if (auto* menu = qobject_cast<QMenu*>(QApplication::activePopupWidget())) {
      if (auto* a = menu->findChild<QAction*>("ToggleBreakpointContext")) {
        found = true;
        a->trigger();
      }
      menu->close();
    }
  });
  showLine(ed, 35);
  const QPoint pos(40, ed->lineCenterY(35));
  QContextMenuEvent ev(QContextMenuEvent::Mouse, pos, ed->viewport()->mapToGlobal(pos));
  QApplication::sendEvent(ed->viewport(), &ev);
  QVERIFY2(found, "no Toggle Breakpoint item in the editor's context menu");
  QVERIFY(ed->breakpointLines().contains(35));
}

void GuiTests::debugMenuHasActionsAndShortcuts() {
  struct Expect {
    const char* name;
    QKeySequence key;
  };
  const Expect expected[] = {
      {"actionStartDebugging", QKeySequence(Qt::Key_F5)},
      {"actionStopDebugging", QKeySequence(Qt::SHIFT | Qt::Key_F5)},
      {"actionStepOver", QKeySequence(Qt::Key_F10)},
      {"actionStepInto", QKeySequence(Qt::Key_F11)},
      {"actionStepOut", QKeySequence(Qt::SHIFT | Qt::Key_F11)},
      {"actionToggleBreakpoint", QKeySequence(Qt::Key_F9)},
      {"actionPause", QKeySequence()},
  };
  for (const auto& e : expected) {
    auto* a = m_w->findChild<QAction*>(e.name);
    QVERIFY2(a, e.name);
    QCOMPARE(a->shortcut(), e.key);
  }
  QVERIFY(m_w->findChild<QAction*>("actionStartDebugging")->isEnabled());
  QVERIFY(!m_w->findChild<QAction*>("actionStepOver")->isEnabled());   // only while paused
}

void GuiTests::newProjectCreatesFiles() {
  const QString proj = m_w->createProject("GuiTestProject", m_tmp->path());
  QVERIFY(!proj.isEmpty());
  QVERIFY(QFileInfo::exists(m_tmp->filePath("GuiTestProject/GuiTestProject.c64proj")));
  QVERIFY(QFileInfo::exists(m_tmp->filePath("GuiTestProject/main.asm")));
  auto r = c64::loadProjectFile(proj.toStdString());
  QVERIFY(r.project);
  QCOMPARE(QString::fromStdString(r.project->mainDocument), QString("main.asm"));
  QVERIFY2(editorFor(*m_w, "main.asm"), "the new project's main.asm is not open");
  // creating it again refuses to overwrite
  QTimer::singleShot(100, [] {
    if (auto* box = QApplication::activeModalWidget()) box->close();
  });
  QVERIFY(m_w->createProject("GuiTestProject", m_tmp->path()).isEmpty());
}

void GuiTests::openRecentRemembersProjects() {
  const QString proj = openDemo();
  const QStringList recent = QSettings().value("recentProjects").toStringList();
  QVERIFY(!recent.isEmpty());
  QCOMPARE(recent.first(), QFileInfo(proj).absoluteFilePath());
  auto* menu = m_w->findChild<QMenu*>("menuOpenRecent");
  QVERIFY(menu);
  QMetaObject::invokeMethod(menu, "aboutToShow");
  bool listed = false;
  for (QAction* a : menu->actions()) listed |= a->toolTip() == QFileInfo(proj).absoluteFilePath();
  QVERIFY(listed);
}

void GuiTests::debugDemoStopsStepsAndStopsWithVice() {
  if (qEnvironmentVariable("C64W_VICE_TESTS") != "1") QSKIP("set C64W_VICE_TESTS=1 to debug in a real VICE");
  if (!QFileInfo::exists("/Applications/vice-arm64-gtk3-3.10/bin/x64sc") && qEnvironmentVariableIsEmpty("C64W_X64SC"))
    QSKIP("VICE not installed");
  openDemo();
  CodeEditor* ed = editorFor(*m_w, "main.asm");
  QVERIFY(ed);
  DebugSession* s = m_w->debugSession();

  QTest::keyClick(ed, Qt::Key_F5);   // build, start VICE, stop at the saved breakpoint
  QTRY_VERIFY2_WITH_TIMEOUT(ed->executionLine() == 33, qPrintable(outputText(*m_w)), 60000);
  QCOMPARE(s->state(), DebugSession::State::Paused);
  QVERIFY(m_w->findChild<QAction*>("actionStepOver")->isEnabled());

  QTest::keyClick(ed, Qt::Key_F10);   // step over: next line
  QTRY_COMPARE_WITH_TIMEOUT(ed->executionLine(), 34, 10000);

  QTest::keyClick(ed, Qt::Key_F10);   // lda counter -> jsr setBorder
  QTRY_COMPARE_WITH_TIMEOUT(ed->executionLine(), 35, 10000);
  QTest::keyClick(ed, Qt::Key_F11);   // step into setBorder
  QTRY_COMPARE_WITH_TIMEOUT(ed->executionLine(), 45, 10000);
  m_w->findChild<QAction*>("actionStepOut")->trigger();   // F11+Shift: macOS may own F11
  QTRY_COMPARE_WITH_TIMEOUT(ed->executionLine(), 36, 10000);

  QTest::keyClick(ed, Qt::Key_F5);    // continue: stops at the breakpoint again (next time counter == 5)
  QTRY_COMPARE_WITH_TIMEOUT(ed->executionLine(), 33, 20000);

  QTest::keyClick(ed, Qt::Key_F5, Qt::ShiftModifier);   // stop debugging, VICE quits
  QTRY_VERIFY_WITH_TIMEOUT(!s->isActive(), 10000);
  QCOMPARE(ed->executionLine(), 0);
}

QTEST_MAIN(GuiTests)
#include "test_gui.moc"
