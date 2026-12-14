// GUI tests for the debugger docks: Watches, Breakpoints, Disassembly, conditional
// breakpoints, watchpoints and Run to Cursor, on the real MainWindow (offscreen).
// With C64W_VICE_TESTS=1 the last tests debug the DebugDemo sample in a real VICE.

#include "CodeEditor.hpp"
#include "DebugDocks.hpp"
#include "DebugSession.hpp"
#include "DebugViews.hpp"
#include "MainWindow.hpp"
#include <QUndoStack>
#include "HexView.hpp"
#include "Preferences.hpp"
#include <QInputDialog>

#include "c64core/DebugInfo.hpp"
#include "c64core/ProjectFile.hpp"

#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QContextMenuEvent>
#include <QDockWidget>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMenuBar>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollBar>
#include <QSettings>
#include <QSpinBox>
#include <QDir>
#include <QScopeGuard>
#include <QTemporaryDir>
#include <QTest>
#include <QTimer>
#include <QTreeWidget>

#include <memory>

namespace {

constexpr int kBreakLine = 33;    // inc counter (condition counter == 5)
constexpr int kStoreLine = 46;    // sta BORDER

CodeEditor* editorFor(MainWindow& w, const QString& fileName) {
  for (auto* e : w.findChildren<CodeEditor*>())
    if (QFileInfo(e->filePath()).fileName() == fileName) return e;
  return nullptr;
}

QDockWidget* dock(MainWindow& w, const char* name) {
  for (auto* d : w.findChildren<QDockWidget*>())
    if (d->objectName() == name) return d;
  return nullptr;
}

QString outputText(MainWindow& w) {
  if (auto* d = dock(w, "Output"))
    if (auto* text = qobject_cast<QPlainTextEdit*>(d->widget())) return text->toPlainText();
  return {};
}

void showLine(CodeEditor* ed, int line) {
  if (ed->lineCenterY(line) >= 0) return;
  ed->verticalScrollBar()->setValue(std::max(0, line - 5));
  QApplication::processEvents();
}

// Opens the context menu at a point and triggers the action with this object name (if any).
// Returns the action's text, or empty if the menu had no such action.
QString triggerContextAction(QWidget* target, const QPoint& pos, const QString& actionName) {
  QString text;
  QTimer::singleShot(100, [&] {
    if (auto* menu = qobject_cast<QMenu*>(QApplication::activePopupWidget())) {
      for (QAction* a : menu->findChildren<QAction*>())
        if (a->objectName() == actionName || a->text() == actionName) {
          text = a->text();
          menu->close();
          a->trigger();
          return;
        }
      menu->close();
    }
  });
  QContextMenuEvent ev(QContextMenuEvent::Mouse, pos, target->mapToGlobal(pos));
  QApplication::sendEvent(target, &ev);
  return text;
}

// The same through a widget's customContextMenuRequested (QTreeWidget-based docks).
QString triggerTreeMenu(QTreeWidget* tree, int row, const QString& actionText) {
  QString text;
  QTimer::singleShot(100, [&] {
    if (auto* menu = qobject_cast<QMenu*>(QApplication::activePopupWidget())) {
      std::function<QAction*(QMenu*)> find = [&](QMenu* m) -> QAction* {
        for (QAction* a : m->actions()) {
          if (a->text() == actionText) return a;
          if (a->menu())
            if (QAction* x = find(a->menu())) return x;
        }
        return nullptr;
      };
      QAction* a = find(menu);
      menu->close();
      if (a) {
        text = a->text();
        a->trigger();
      }
    }
  });
  const QRect r = tree->visualItemRect(tree->topLevelItem(row));
  emit tree->customContextMenuRequested(r.center());
  return text;
}

// A memory reader over a fixed 64K image, like VICE's but synchronous.
struct FakeMemory {
  QByteArray mem = QByteArray(0x10000, '\0');
  MemoryReader reader() {
    return [this](quint16 s, quint16 e, std::function<void(const QByteArray&)> done) { done(mem.mid(s, e - s + 1)); };
  }
};

bool viceAvailable() {
  return qEnvironmentVariable("C64W_VICE_TESTS") == "1" &&
         (QFileInfo::exists("/Applications/vice-arm64-gtk3-3.10/bin/x64sc") || !qEnvironmentVariableIsEmpty("C64W_X64SC"));
}

int readByte(DebugSession* s, quint16 address) {
  int value = -1;
  s->readMemory(address, address, [&](const QByteArray& b) { value = b.isEmpty() ? -2 : static_cast<quint8>(b[0]); });
  (void)QTest::qWaitFor([&] { return value != -1; }, 5000);
  return value;
}

int rowOf(BreakpointsView* v, bool watchpoint) {
  for (int r = 0; r < v->rowCount(); ++r)
    if (v->rowAt(r).watchpoint == watchpoint) return r;
  return -1;
}

}  // namespace

class DebugGuiTests : public QObject {
  Q_OBJECT

private slots:
  void initTestCase();
  void init();
  void cleanup();

  void docksAndMenusExist();
  void demoLoadsWatchesBreakpointAndWatchpoint();
  void conditionalBreakpointHasMarkerAndDisabledIsHollow();
  void watchViewFormatsAndMarksChanges();
  void watchInputAddsAndDeleteRemoves();
  void editorAddWatchAndRunToCursorMenu();
  void watchMenuAddsWatchpointToProject();
  void memoryDockAddsWatchpoint();
  void breakpointsDockTogglesAndEditsProperties();
  void conditionDialogHelperAndValidation();
  void disassemblyViewMarksPcAndBreakpoints();
  void disassemblyGoToErrorKeepsLayout();

  void viceConditionWatchesDisassemblyRunToCursorWatchpoint();
  void viceIgnoreCount();
  void memoryViewIsFixedSizeAndIdleReadOnly();
  void viceMemoryEditWritesAndUndoes();
  void rasterBreakpointInDockAndProject();
  void viceRasterBreakpointStopsOncePerFrame();
  void retroDebuggerDrivesTheDocks();

private:
  std::unique_ptr<MainWindow> m_w;
  std::unique_ptr<QTemporaryDir> m_tmp;
  QString m_proj;
  CodeEditor* openDemo();
};

void DebugGuiTests::initTestCase() {
  QCoreApplication::setOrganizationName("C64Wizard");
  QCoreApplication::setApplicationName("C64Wizard Debug GUI Tests");
  QSettings().clear();
}

void DebugGuiTests::init() {
  m_tmp = std::make_unique<QTemporaryDir>();
  QVERIFY(m_tmp->isValid());
  qputenv("C64W_SAMPLES_HOME", m_tmp->filePath("samples").toLocal8Bit());
  m_w = std::make_unique<MainWindow>();
  m_w->resize(1400, 950);
  m_w->show();
  m_w->activateWindow();
  QVERIFY(QTest::qWaitForWindowActive(m_w.get()));
}

void DebugGuiTests::cleanup() {
  if (m_w && m_w->debugSession()->isActive()) {
    m_w->debugSession()->stop();
    QTRY_VERIFY_WITH_TIMEOUT(!m_w->debugSession()->isActive(), 10000);
  }
  m_w.reset();
  m_tmp.reset();
}

CodeEditor* DebugGuiTests::openDemo() {
  m_proj = m_w->openSampleProject("DebugDemo");
  return m_proj.isEmpty() ? nullptr : editorFor(*m_w, "main.asm");
}

void DebugGuiTests::docksAndMenusExist() {
  for (const char* name : {"Watches", "Breakpoints", "Disassembly"}) {
    QDockWidget* d = dock(*m_w, name);
    QVERIFY2(d, name);
    bool inView = false;
    for (QAction* a : m_w->menuBar()->actions())
      if (a->menu() && a->text().remove('&') == "View") inView = a->menu()->actions().contains(d->toggleViewAction());
    QVERIFY2(inView, name);
  }
  auto* run = m_w->findChild<QAction*>("actionRunToCursor");
  QVERIFY(run);
  QCOMPARE(run->shortcut(), QKeySequence(Qt::CTRL | Qt::Key_F10));
  QVERIFY(!run->isEnabled());   // only while paused
  QVERIFY(run->toolTip().contains("Run to Cursor"));
}

void DebugGuiTests::demoLoadsWatchesBreakpointAndWatchpoint() {
  CodeEditor* ed = openDemo();
  QVERIFY(ed);
  QCOMPARE(m_w->watchView()->tree()->topLevelItemCount(), 3);
  QCOMPARE(m_w->watchView()->tree()->topLevelItem(0)->text(0), QString("counter"));
  QCOMPARE(m_w->watchView()->tree()->topLevelItem(1)->text(1), QString("$d020"));
  const auto bps = ed->breakpoints();
  QCOMPARE(bps.size(), 1);
  QCOMPARE(bps[0].line, kBreakLine);
  QCOMPARE(bps[0].condition, QString("counter == 5"));
  QCOMPARE(m_w->watchpoints().size(), 1);
  QCOMPARE(m_w->watchpoints()[0].expression, QString("$d020"));
  QVERIFY(m_w->watchpoints()[0].onStore && !m_w->watchpoints()[0].enabled);
  BreakpointsView* v = m_w->breakpointsView();
  QCOMPARE(v->rowCount(), 2);
  QCOMPARE(v->tree()->topLevelItem(0)->text(BreakpointsView::ColLocation), QString("main.asm:33"));
  QCOMPARE(v->tree()->topLevelItem(0)->text(BreakpointsView::ColCondition), QString("counter == 5"));
  QCOMPARE(v->tree()->topLevelItem(1)->checkState(BreakpointsView::ColEnabled), Qt::Unchecked);
  QVERIFY(v->tree()->topLevelItem(1)->text(BreakpointsView::ColLocation).contains("write"));
}

void DebugGuiTests::conditionalBreakpointHasMarkerAndDisabledIsHollow() {
  CodeEditor* ed = openDemo();
  QVERIFY(ed);
  showLine(ed, kBreakLine);
  QImage img = ed->gutter()->grab().toImage();
  const qreal dpr = img.devicePixelRatio();
  const int y = ed->lineCenterY(kBreakLine);
  const int cx = 2 + std::min(CodeEditor::breakpointMarginWidth() - 4, ed->fontMetrics().height() - 2) / 2;
  const QColor centre = img.pixelColor(cx * dpr, y * dpr);
  QVERIFY2(centre.red() > 200 && centre.green() > 200 && centre.blue() > 200, qPrintable("no white plus: " + centre.name()));
  const QColor body = img.pixelColor((cx - 3) * dpr, (y - 3) * dpr);
  QVERIFY2(body.red() > 150 && body.green() < 90, qPrintable(body.name()));
  // disable it from the Breakpoints dock: the dot becomes a ring
  QTreeWidgetItem* row = m_w->breakpointsView()->tree()->topLevelItem(0);
  row->setCheckState(BreakpointsView::ColEnabled, Qt::Unchecked);
  QCOMPARE(ed->breakpoints()[0].enabled, false);
  img = ed->gutter()->grab().toImage();
  const QColor inside = img.pixelColor((cx - 3) * dpr, (y - 3) * dpr);
  QVERIFY2(!(inside.red() > 150 && inside.green() < 90), qPrintable("still filled: " + inside.name()));
  // and the project keeps it disabled
  auto r = c64::loadProjectFile(m_proj.toStdString());
  QVERIFY(r.project);
  QCOMPARE(r.project->breakpoints.size(), std::size_t(1));
  QVERIFY(!r.project->breakpoints[0].enabled);
  QCOMPARE(r.project->breakpoints[0].condition, std::string("counter == 5"));
}

void DebugGuiTests::watchViewFormatsAndMarksChanges() {
  WatchView v;
  v.show();
  c64::DebugInfo info;
  info.addViceSymbols("al C:00fb .counter\nal C:0400 .screen\n");
  for (const char* w : {"counter", "counter+1", "$d020", "screen"}) QVERIFY(v.addWatch(w));
  QVERIFY(!v.addWatch("counter"));   // no duplicates
  v.setFormat(0, c64::WatchFormat::Decimal);
  v.setSize(1, 2);
  v.setFormat(2, c64::WatchFormat::Binary);
  v.setFormat(3, c64::WatchFormat::ScreenCode);
  v.setSize(3, 5);
  FakeMemory m;
  m.mem[0xfb] = 5;
  m.mem[0xfc] = 0x34;
  m.mem[0xfd] = 0x12;
  m.mem[0xd020] = char(0xf6);
  const char screen[] = {8, 5, 12, 12, 15};   // "hello" in screen codes
  for (int i = 0; i < 5; ++i) m.mem[0x400 + i] = screen[i];
  v.refresh(m.reader(), &info);
  QCOMPARE(v.valueText(0), QString("5"));
  QCOMPARE(v.valueText(1), QString("$1234"));
  QCOMPARE(v.valueText(2), QString("%11110110"));
  QVERIFY2(v.valueText(3).contains("hello", Qt::CaseInsensitive), qPrintable(v.valueText(3)));
  QCOMPARE(v.tree()->topLevelItem(0)->text(1), QString("$00fb"));
  for (int r = 0; r < 4; ++r) QVERIFY(!v.valueChanged(r));   // first values are not "changed"
  m.mem[0xfb] = 6;
  v.refresh(m.reader(), &info);
  QCOMPARE(v.valueText(0), QString("6"));
  QVERIFY(v.valueChanged(0));
  QVERIFY(!v.valueChanged(1));
  const QColor red = v.tree()->topLevelItem(0)->foreground(2).color();
  QVERIFY2(red.red() > 180 && red.green() < 80, qPrintable(red.name()));
  QVERIFY(v.tree()->topLevelItem(0)->toolTip(2).contains("was 5"));
  // an unknown label says so instead of a value
  QVERIFY(v.addWatch("nosuchlabel"));
  v.refresh(m.reader(), &info);
  QVERIFY2(v.valueText(4).contains("nosuchlabel"), qPrintable(v.valueText(4)));
  v.clearValues();
  QVERIFY(v.valueText(0).isEmpty());
}

void DebugGuiTests::watchInputAddsAndDeleteRemoves() {
  openDemo();
  WatchView* v = m_w->watchView();
  auto* input = v->findChild<QLineEdit*>("watchInput");
  QVERIFY(input);
  QTest::keyClicks(input, "counter+1");
  QTest::keyClick(input, Qt::Key_Return);
  QCOMPARE(v->tree()->topLevelItemCount(), 4);
  QVERIFY(input->text().isEmpty());
  auto r = c64::loadProjectFile(m_proj.toStdString());
  QVERIFY(r.project);
  QCOMPARE(r.project->watches.size(), std::size_t(4));
  QCOMPARE(r.project->watches[3].name, std::string("counter+1"));
  v->tree()->setFocus();
  v->tree()->setCurrentItem(v->tree()->topLevelItem(3));
  QTest::keyClick(v->tree(), Qt::Key_Delete);
  QCOMPARE(v->tree()->topLevelItemCount(), 3);
  r = c64::loadProjectFile(m_proj.toStdString());
  QCOMPARE(r.project->watches.size(), std::size_t(3));
  // format choice from the context menu is stored too
  QCOMPARE(triggerTreeMenu(v->tree(), 1, "Binary"), QString("Binary"));
  r = c64::loadProjectFile(m_proj.toStdString());
  QCOMPARE(r.project->watches[1].displayType, std::uint32_t(c64::WatchFormat::Binary));
}

void DebugGuiTests::editorAddWatchAndRunToCursorMenu() {
  CodeEditor* ed = openDemo();
  QVERIFY(ed);
  showLine(ed, kStoreLine);
  // right-click on "BORDER" in "sta BORDER"
  const QTextBlock block = ed->document()->findBlockByNumber(kStoreLine - 1);
  QTextCursor c(block);
  c.movePosition(QTextCursor::Right, QTextCursor::MoveAnchor, block.text().indexOf("BORDER") + 2);
  const QPoint pos = ed->cursorRect(c).center();
  const QString text = triggerContextAction(ed->viewport(), pos, "AddWatchContext");
  QVERIFY2(text.contains("BORDER"), qPrintable(text));
  QCOMPARE(m_w->watchView()->tree()->topLevelItemCount(), 4);
  QCOMPARE(m_w->watchView()->tree()->topLevelItem(3)->text(0), QString("BORDER"));
  QVERIFY(dock(*m_w, "Watches")->isVisible());
  // Run to Cursor is in the menu; while not debugging it explains instead of doing anything
  QVERIFY(!triggerContextAction(ed->viewport(), pos, "RunToCursorContext").isEmpty());
  QVERIFY(!m_w->debugSession()->isActive());
  // the breakpoint line offers enable/disable and the condition dialog
  showLine(ed, kBreakLine);
  const QPoint bpPos(60, ed->lineCenterY(kBreakLine));
  QCOMPARE(triggerContextAction(ed->viewport(), bpPos, "EnableBreakpointContext"), QString("Disable Breakpoint"));
  QCOMPARE(ed->breakpoints()[0].enabled, false);
  QCOMPARE(triggerContextAction(ed->viewport(), bpPos, "EnableBreakpointContext"), QString("Enable Breakpoint"));
  QCOMPARE(ed->breakpoints()[0].enabled, true);
}

void DebugGuiTests::watchMenuAddsWatchpointToProject() {
  openDemo();
  WatchView* v = m_w->watchView();
  QCOMPARE(triggerTreeMenu(v->tree(), 0, "Break on Write"), QString("Break on Write"));
  QCOMPARE(m_w->watchpoints().size(), 2);
  QCOMPARE(m_w->watchpoints()[1].expression, QString("counter"));
  QVERIFY(m_w->watchpoints()[1].onStore && !m_w->watchpoints()[1].onLoad);
  QCOMPARE(triggerTreeMenu(v->tree(), 0, "Break on Read"), QString("Break on Read"));
  QCOMPARE(m_w->watchpoints().size(), 3);
  auto r = c64::loadProjectFile(m_proj.toStdString());
  QVERIFY(r.project);
  QCOMPARE(r.project->watchpoints.size(), std::size_t(3));
  QCOMPARE(r.project->watchpoints[2].expression, std::string("counter"));
  QVERIFY(r.project->watchpoints[2].onLoad);
  QCOMPARE(m_w->breakpointsView()->rowCount(), 4);
  QVERIFY(dock(*m_w, "Breakpoints")->isVisible());
}

void DebugGuiTests::memoryDockAddsWatchpoint() {
  openDemo();
  MemoryView* mv = m_w->memoryView();
  mv->addressEdit()->setText("$d021");
  auto* b = mv->findChild<QPushButton*>("buttonMemoryWatchpoint");
  QVERIFY(b);
  b->click();
  QCOMPARE(m_w->watchpoints().size(), 2);
  QCOMPARE(m_w->watchpoints()[1].expression, QString("$d021"));
  QVERIFY(m_w->watchpoints()[1].enabled);
  // the demo's disabled $d020 watchpoint is turned on, not added twice
  QVERIFY(!m_w->watchpoints()[0].enabled);
  mv->addressEdit()->setText("$d020");
  b->click();
  QCOMPARE(m_w->watchpoints().size(), 2);
  QVERIFY(m_w->watchpoints()[0].enabled);
  auto r = c64::loadProjectFile(m_proj.toStdString());
  QVERIFY(r.project && r.project->watchpoints[0].enabled);
}

void DebugGuiTests::breakpointsDockTogglesAndEditsProperties() {
  CodeEditor* ed = openDemo();
  QVERIFY(ed);
  BreakpointsView* v = m_w->breakpointsView();
  // enable the watchpoint with its check box
  v->tree()->topLevelItem(1)->setCheckState(BreakpointsView::ColEnabled, Qt::Checked);
  QVERIFY(m_w->watchpoints()[0].enabled);
  // edit the breakpoint through the main window (as the dialog's OK does)
  DebugSession::Breakpoint b = m_w->breakpointList()[0];
  b.condition = "A >= $10";
  b.ignoreCount = 2;
  m_w->editBreakpoint(b.key(), b);
  QCOMPARE(ed->breakpoints()[0].condition, QString("A >= $10"));
  QCOMPARE(ed->breakpoints()[0].ignoreCount, 2);
  QCOMPARE(v->tree()->topLevelItem(0)->text(BreakpointsView::ColCondition), QString("A >= $10"));
  QCOMPARE(v->tree()->topLevelItem(0)->text(BreakpointsView::ColIgnore), QString("2"));
  auto r = c64::loadProjectFile(m_proj.toStdString());
  QVERIFY(r.project);
  QCOMPARE(r.project->breakpoints[0].condition, std::string("A >= $10"));
  QCOMPARE(r.project->breakpoints[0].ignoreCount, 2);
  QVERIFY(r.project->watchpoints[0].enabled);
  // an address breakpoint (from the disassembly) is listed and saved by address
  m_w->toggleAddressBreakpoint(0xea31);
  QCOMPARE(v->rowCount(), 3);
  QCOMPARE(v->tree()->topLevelItem(0)->text(BreakpointsView::ColLocation), QString("$ea31"));
  r = c64::loadProjectFile(m_proj.toStdString());
  QCOMPARE(r.project->breakpoints.size(), std::size_t(2));
  bool saved = false;
  for (const auto& sb : r.project->breakpoints) saved |= sb.file.empty() && sb.address == 0xea31;
  QVERIFY(saved);
  // Delete removes the selected row; for a source line it also clears the gutter.
  // Edit and Delete are off until a row is selected.
  v->tree()->clearSelection();
  v->tree()->setCurrentItem(nullptr);
  QVERIFY(!v->findChild<QPushButton*>("buttonEditBreakpoint")->isEnabled());
  QVERIFY(!v->findChild<QPushButton*>("buttonDeleteBreakpoint")->isEnabled());
  QVERIFY(v->findChild<QPushButton*>("buttonDeleteAllBreakpoints")->isEnabled());
  v->tree()->setCurrentItem(v->tree()->topLevelItem(1));
  QVERIFY(v->findChild<QPushButton*>("buttonEditBreakpoint")->isEnabled());
  v->findChild<QPushButton*>("buttonDeleteBreakpoint")->click();
  QVERIFY(ed->breakpoints().isEmpty());
  QCOMPARE(v->rowCount(), 2);
  v->findChild<QPushButton*>("buttonDeleteAllBreakpoints")->click();
  QCOMPARE(v->rowCount(), 0);
  QVERIFY(!v->findChild<QPushButton*>("buttonDeleteAllBreakpoints")->isEnabled());
  QVERIFY(!v->findChild<QPushButton*>("buttonEditBreakpoint")->isEnabled());
  r = c64::loadProjectFile(m_proj.toStdString());
  QVERIFY(r.project->breakpoints.empty() && r.project->watchpoints.empty());
}

void DebugGuiTests::conditionDialogHelperAndValidation() {
  c64::DebugInfo info;
  info.addViceSymbols("al C:00fb .counter\n");
  DebugSession::Breakpoint b;
  b.file = "/x/main.asm";
  b.line = 33;
  BreakpointDialog dlg("main.asm:33", b, &info);
  dlg.show();
  QVERIFY(QTest::qWaitForWindowExposed(&dlg));
  const int height = dlg.height();
  auto* ok = dlg.findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok);
  QVERIFY(ok->isEnabled());
  // build "counter == 5" with the helper
  dlg.helperLeft()->setCurrentIndex(4);   // Memory at
  QVERIFY(dlg.helperAddress()->isEnabled());
  QTest::keyClicks(dlg.helperAddress(), "counter");
  QTest::keyClicks(dlg.helperValue(), "5");
  QTest::mouseClick(dlg.helperInsert(), Qt::LeftButton);
  QCOMPARE(dlg.conditionEdit()->text(), QString("@counter == $05"));
  // a second part is joined with &&
  dlg.helperLeft()->setCurrentIndex(0);   // A
  dlg.helperOp()->setCurrentIndex(3);     // >
  dlg.helperValue()->setText("$10");
  QTest::mouseClick(dlg.helperInsert(), Qt::LeftButton);
  QCOMPARE(dlg.conditionEdit()->text(), QString("@counter == $05 && A > $10"));
  QVERIFY(ok->isEnabled());
  QVERIFY(dlg.problemLabel()->text().isEmpty());
  // a mistake is explained and OK is off; the dialog keeps its size
  dlg.conditionEdit()->setText("nosuch == 1");
  QVERIFY(!ok->isEnabled());
  QVERIFY2(dlg.problemLabel()->text().contains("nosuch"), qPrintable(dlg.problemLabel()->text()));
  QCOMPARE(dlg.height(), height);
  dlg.conditionEdit()->setText("counter == 5");
  QVERIFY(ok->isEnabled());
  QCOMPARE(dlg.breakpoint().condition, QString("counter == 5"));
  dlg.findChild<QSpinBox*>("breakpointIgnore")->setValue(3);
  QCOMPARE(dlg.breakpoint().ignoreCount, 3);

  // watchpoint form: needs read or write
  DebugSession::Watchpoint w;
  w.expression = "$d020";
  BreakpointDialog wd(w, &info);
  auto* wok = wd.findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok);
  QVERIFY(wok->isEnabled());
  wd.findChild<QCheckBox*>("watchpointWrite")->setChecked(false);
  QVERIFY(!wok->isEnabled());
  wd.findChild<QCheckBox*>("watchpointRead")->setChecked(true);
  QVERIFY(wok->isEnabled());
  wd.findChild<QLineEdit*>("watchpointAddress")->setText("$10000");
  QVERIFY(!wok->isEnabled());
  wd.findChild<QLineEdit*>("watchpointAddress")->setText("counter");
  QVERIFY(wok->isEnabled());
  QCOMPARE(wd.watchpoint().expression, QString("counter"));
  QVERIFY(wd.watchpoint().onLoad && !wd.watchpoint().onStore);
}

void DebugGuiTests::disassemblyViewMarksPcAndBreakpoints() {
  DisassemblyView v;
  v.resize(600, 400);
  v.show();
  QVERIFY(QTest::qWaitForWindowExposed(&v));
  c64::DebugInfo info;
  info.addViceSymbols("al C:c000 .start\nal C:c005 .loop\n");
  FakeMemory m;
  // start: lda #$00 / sta $d020 / loop: inc $d020 / jmp loop
  const unsigned char code[] = {0xa9, 0x00, 0x8d, 0x20, 0xd0, 0xee, 0x20, 0xd0, 0x4c, 0x05, 0xc0};
  for (std::size_t i = 0; i < sizeof code; ++i) m.mem[0xc000 + static_cast<int>(i)] = static_cast<char>(code[i]);
  v.setBreakpointAddresses({0xc005});
  v.showAround(0xc005, 0xc005, m.reader(), &info);
  const int pcRow = v.rowOfAddress(0xc005);
  QVERIFY(pcRow >= 0);
  QVERIFY(v.rowOfAddress(0xc000) >= 0);   // starts on an instruction before the target
  QTreeWidgetItem* pc = v.tree()->topLevelItem(pcRow);
  QCOMPARE(pc->text(DisassemblyView::ColInstruction).toLower(), QString("inc $d020"));
  QVERIFY(pc->text(DisassemblyView::ColWhere).contains("loop:"));
  QVERIFY(pc->text(DisassemblyView::ColMargin).contains(QChar(0x25cf)));   // ● breakpoint
  QVERIFY(pc->text(DisassemblyView::ColMargin).contains(QChar(0x25b6)));   // ▶ PC
  QVERIFY(pc->background(DisassemblyView::ColInstruction) != QBrush());
  QVERIFY(v.tree()->topLevelItem(v.rowOfAddress(0xc000))->background(DisassemblyView::ColInstruction) == QBrush());
  // clicking the margin asks for a breakpoint there; a double-click asks for the source
  quint16 toggled = 0, source = 0;
  connect(&v, &DisassemblyView::toggleBreakpointRequested, [&](quint16 a) { toggled = a; });
  connect(&v, &DisassemblyView::showSourceRequested, [&](quint16 a) { source = a; });
  const int startRow = v.rowOfAddress(0xc000);
  const QRect margin = v.tree()->visualRect(v.tree()->model()->index(startRow, DisassemblyView::ColMargin));
  QTest::mouseClick(v.tree()->viewport(), Qt::LeftButton, {}, margin.center());
  QCOMPARE(toggled, quint16(0xc000));
  const QRect ins = v.tree()->visualRect(v.tree()->model()->index(startRow, DisassemblyView::ColInstruction));
  QTest::mouseClick(v.tree()->viewport(), Qt::LeftButton, {}, ins.center());   // the view needs the press first
  QTest::mouseDClick(v.tree()->viewport(), Qt::LeftButton, {}, ins.center());
  QCOMPARE(source, quint16(0xc000));
  // Run to Here from the context menu
  quint16 runTo = 0;
  connect(&v, &DisassemblyView::runToRequested, [&](quint16 a) { runTo = a; });
  QCOMPARE(triggerTreeMenu(v.tree(), startRow, "Run to Here"), QString("Run to Here"));
  QCOMPARE(runTo, quint16(0xc000));
}

void DebugGuiTests::disassemblyGoToErrorKeepsLayout() {
  DisassemblyView v;
  v.resize(600, 400);
  v.show();
  QVERIFY(QTest::qWaitForWindowExposed(&v));
  const QRect before = v.tree()->geometry();
  quint16 asked = 0;
  connect(&v, &DisassemblyView::goToRequested, [&](quint16 a) { asked = a; });
  QTest::keyClicks(v.goToEdit(), "nosuchlabel");
  QTest::keyClick(v.goToEdit(), Qt::Key_Return);
  auto* problem = v.findChild<QLabel*>("disassemblyProblem");
  QVERIFY(!problem->text().isEmpty());
  QCOMPARE(asked, quint16(0));
  QCOMPARE(v.tree()->geometry(), before);   // the message does not push the list down
  v.goToEdit()->setText("$c000");
  QTest::keyClick(v.goToEdit(), Qt::Key_Return);
  QCOMPARE(asked, quint16(0xc000));
  QVERIFY(problem->text().isEmpty());
  QCOMPARE(v.tree()->geometry(), before);
}

// ---------------------------------------------------------------- real VICE

void DebugGuiTests::viceConditionWatchesDisassemblyRunToCursorWatchpoint() {
  if (!viceAvailable()) QSKIP("set C64W_VICE_TESTS=1 to debug in a real VICE");
  CodeEditor* ed = openDemo();
  QVERIFY(ed);
  DebugSession* s = m_w->debugSession();
  WatchView* watches = m_w->watchView();

  // the conditional breakpoint stops only when counter == 5
  QTest::keyClick(ed, Qt::Key_F5);
  QTRY_VERIFY2_WITH_TIMEOUT(ed->executionLine() == kBreakLine, qPrintable(outputText(*m_w)), 60000);
  QCOMPARE(readByte(s, 0xfb), 5);
  QCOMPARE(s->hitCount(m_w->breakpointList()[0].key()), 1);
  QTRY_COMPARE_WITH_TIMEOUT(watches->valueText(0), QString("5"), 5000);
  QTRY_VERIFY_WITH_TIMEOUT(watches->valueText(2).contains("hello debugger", Qt::CaseInsensitive), 5000);
  QVERIFY(!watches->valueChanged(0));
  QVERIFY(m_w->findChild<QAction*>("actionRunToCursor")->isEnabled());
  QCOMPARE(m_w->breakpointsView()->tree()->topLevelItem(0)->text(BreakpointsView::ColHits), QString("1"));

  // the disassembly follows the PC; opening its dock while paused fills it at once
  DisassemblyView* dis = m_w->disassemblyView();
  QCOMPARE(dis->tree()->topLevelItemCount(), 0);
  dock(*m_w, "Disassembly")->toggleViewAction()->trigger();
  QTRY_VERIFY_WITH_TIMEOUT(dis->rowOfAddress(s->pc()) >= 0, 5000);
  QTRY_VERIFY_WITH_TIMEOUT(dis->rowOfAddress(s->pc()) >= 0, 5000);
  QVERIFY(dis->tree()->topLevelItem(dis->rowOfAddress(s->pc()))->text(DisassemblyView::ColWhere).contains("loop:"));
  const quint16 firstPc = s->pc();

  // step: counter becomes 6 and its watch turns red; the disassembly moves with the PC
  QTest::keyClick(ed, Qt::Key_F10);
  QTRY_COMPARE_WITH_TIMEOUT(ed->executionLine(), kBreakLine + 1, 10000);
  QTRY_COMPARE_WITH_TIMEOUT(watches->valueText(0), QString("6"), 5000);
  QVERIFY(watches->valueChanged(0));
  QVERIFY(!watches->valueChanged(2));
  QVERIFY(s->pc() != firstPc);
  QTRY_VERIFY_WITH_TIMEOUT(dis->rowOfAddress(s->pc()) >= 0 &&
                               dis->tree()->topLevelItem(dis->rowOfAddress(s->pc()))->text(0).contains(QChar(0x25b6)),
                           5000);

  // Run to Cursor (Cmd+F10) on "sta BORDER"
  ed->goToLine(kStoreLine);
  m_w->findChild<QAction*>("actionRunToCursor")->trigger();
  QTRY_VERIFY2_WITH_TIMEOUT(ed->executionLine() == kStoreLine, qPrintable(outputText(*m_w)), 10000);
  QCOMPARE(s->state(), DebugSession::State::Paused);

  // the $d020 store watchpoint: disable the breakpoint, enable the watchpoint, continue
  BreakpointsView* v = m_w->breakpointsView();
  v->tree()->topLevelItem(rowOf(v, false))->setCheckState(BreakpointsView::ColEnabled, Qt::Unchecked);
  v->tree()->topLevelItem(rowOf(v, true))->setCheckState(BreakpointsView::ColEnabled, Qt::Checked);
  const QString wkey = m_w->watchpoints()[0].key();
  QTest::keyClick(ed, Qt::Key_F5);
  QTRY_COMPARE_WITH_TIMEOUT(s->hitCount(wkey), 1, 10000);
  QTRY_COMPARE_WITH_TIMEOUT(s->state(), DebugSession::State::Paused, 10000);
  const int stopLine = ed->executionLine();
  QVERIFY2(stopLine == kStoreLine || stopLine == kStoreLine + 1, qPrintable(QString::number(stopLine)));
  QVERIFY(outputText(*m_w).contains("Watchpoint $d020 hit (write at $d020)"));
  QTest::keyClick(ed, Qt::Key_F5);   // next lap writes the border again
  QTRY_COMPARE_WITH_TIMEOUT(s->hitCount(wkey), 2, 10000);
  QTRY_COMPARE_WITH_TIMEOUT(s->state(), DebugSession::State::Paused, 10000);

  // an address breakpoint in the KERNAL IRQ handler: no source, so the disassembly shows
  v->tree()->topLevelItem(rowOf(v, true))->setCheckState(BreakpointsView::ColEnabled, Qt::Unchecked);
  m_w->toggleAddressBreakpoint(0xea31);
  dock(*m_w, "Disassembly")->hide();
  QTest::keyClick(ed, Qt::Key_F5);
  QTRY_COMPARE_WITH_TIMEOUT(s->pc(), quint16(0xea31), 10000);
  QTRY_COMPARE_WITH_TIMEOUT(s->state(), DebugSession::State::Paused, 10000);
  QVERIFY(dock(*m_w, "Disassembly")->isVisible());
  QTRY_VERIFY_WITH_TIMEOUT(dis->rowOfAddress(0xea31) >= 0, 5000);
  QCOMPARE(ed->executionLine(), 0);

  QTest::keyClick(ed, Qt::Key_F5, Qt::ShiftModifier);
  QTRY_VERIFY_WITH_TIMEOUT(!s->isActive(), 10000);
  QVERIFY(watches->valueText(0).isEmpty());
}

void DebugGuiTests::viceIgnoreCount() {
  if (!viceAvailable()) QSKIP("set C64W_VICE_TESTS=1 to debug in a real VICE");
  CodeEditor* ed = openDemo();
  QVERIFY(ed);
  DebugSession* s = m_w->debugSession();
  DebugSession::Breakpoint b = m_w->breakpointList()[0];
  b.condition.clear();
  b.ignoreCount = 3;   // pass the first three hits (counter 0, 1, 2), stop on the fourth
  m_w->editBreakpoint(b.key(), b);
  QTest::keyClick(ed, Qt::Key_F5);
  QTRY_VERIFY2_WITH_TIMEOUT(ed->executionLine() == kBreakLine, qPrintable(outputText(*m_w)), 60000);
  QCOMPARE(readByte(s, 0xfb), 3);
  QCOMPARE(s->hitCount(b.key()), 4);
  QTRY_COMPARE_WITH_TIMEOUT(m_w->breakpointsView()->tree()->topLevelItem(0)->text(BreakpointsView::ColHits), QString("4"), 2000);
  QTest::keyClick(ed, Qt::Key_F5);   // later hits all stop
  QTRY_COMPARE_WITH_TIMEOUT(s->hitCount(b.key()), 5, 10000);
  QTRY_COMPARE_WITH_TIMEOUT(s->state(), DebugSession::State::Paused, 10000);
  QCOMPARE(readByte(s, 0xfb), 4);
}

void DebugGuiTests::memoryViewIsFixedSizeAndIdleReadOnly() {
  MemoryView* mv = m_w->memoryView();
  HexView* hex = mv->hexView();
  QVERIFY(hex->fixedSize());
  QVERIFY(!hex->isEnabled());   // nothing to edit until paused
  QCOMPARE(mv->bankBox()->count(), 1);
  QCOMPARE(mv->bankBox()->currentText(), QString("CPU"));
  // a fixed-size view never grows or shrinks
  HexView v;
  v.setFixedSize(true);
  v.setData(QByteArray(4, '\0'));
  v.setBaseAddress(0xc000);
  QCOMPARE(v.addressText(1), QString("$C001"));
  v.setInsertMode(true);
  QVERIFY(!v.insertMode());
  v.setCursor(3);
  v.setColumn(HexView::Column::Hex);
  QVERIFY(v.typeText("ab"));
  QCOMPARE(v.data(), QByteArray::fromHex("000000ab"));
  v.typeText("cd");   // past the end: refused
  QCOMPARE(v.data().size(), 4);
  v.select(0, 2);
  v.deleteSelection();
  QCOMPARE(v.data().size(), 4);
}

// Typing in the Memory dock writes into VICE; undo writes the old byte back.
void DebugGuiTests::viceMemoryEditWritesAndUndoes() {
  if (!viceAvailable()) QSKIP("set C64W_VICE_TESTS=1 to debug in a real VICE");
  CodeEditor* ed = openDemo();
  QVERIFY(ed);
  DebugSession* s = m_w->debugSession();
  QTest::keyClick(ed, Qt::Key_F5);
  QTRY_VERIFY2_WITH_TIMEOUT(ed->executionLine() == kBreakLine, qPrintable(outputText(*m_w)), 60000);
  QCOMPARE(readByte(s, 0xfb), 5);
  MemoryView* mv = m_w->memoryView();
  QVERIFY(mv->bankBox()->count() > 1);   // VICE's banks (ram, rom, io...)
  QVERIFY(mv->bankBox()->findData("ram") > 0);
  mv->addressEdit()->setText("$00f0");
  mv->findChild<QPushButton*>("buttonMemoryRefresh")->click();
  HexView* hex = mv->hexView();
  QTRY_VERIFY_WITH_TIMEOUT(hex->isEnabled() && mv->shownStart() == 0x00f0 && hex->data().size() == 0x200, 5000);
  QCOMPARE(static_cast<quint8>(hex->data()[0x0b]), quint8(5));
  // counter ($fb) := $2a, typed as two hex digits
  hex->setCursor(0x0b);
  hex->setColumn(HexView::Column::Hex);
  QVERIFY(hex->typeText("2a"));
  QTRY_COMPARE_WITH_TIMEOUT(readByte(s, 0xfb), 0x2a, 5000);
  QTRY_COMPARE_WITH_TIMEOUT(m_w->watchView()->valueText(0), QString("42"), 5000);
  QVERIFY(mv->findChild<QLabel*>("memoryStatus")->text().contains("$00fb"));
  // text column: a character writes its PETSCII byte
  hex->setCursor(0x10);   // $0100
  hex->setColumn(HexView::Column::Text);
  const int before = static_cast<quint8>(hex->data()[0x10]);
  QVERIFY(hex->typeText("Z"));
  const int typed = static_cast<quint8>(hex->data()[0x10]);
  QVERIFY(typed == 0x5a || typed == 0xda);
  QTRY_COMPARE_WITH_TIMEOUT(readByte(s, 0x0100), typed, 5000);
  // undo both, in order
  mv->undoStack()->undo();
  QTRY_COMPARE_WITH_TIMEOUT(readByte(s, 0x0100), before, 5000);
  mv->undoStack()->undo();
  QTRY_COMPARE_WITH_TIMEOUT(readByte(s, 0xfb), 5, 5000);
  mv->undoStack()->redo();
  QTRY_COMPARE_WITH_TIMEOUT(readByte(s, 0xfb), 0x2a, 5000);
  // the program sees it: the next stop happens when counter == 5 again only after wrapping,
  // so set it back to 4 and continue: it stops at 5
  hex->setCursor(0x0b);
  hex->setColumn(HexView::Column::Hex);
  QVERIFY(hex->typeText("04"));
  QTRY_COMPARE_WITH_TIMEOUT(readByte(s, 0xfb), 4, 5000);
  QTest::keyClick(ed, Qt::Key_F5);
  QTRY_COMPARE_WITH_TIMEOUT(s->state(), DebugSession::State::Paused, 10000);
  QTRY_VERIFY_WITH_TIMEOUT(ed->executionLine() == kBreakLine, 10000);
  QCOMPARE(readByte(s, 0xfb), 5);
  QTest::keyClick(ed, Qt::Key_F5, Qt::ShiftModifier);
  QTRY_VERIFY_WITH_TIMEOUT(!s->isActive(), 10000);
  QVERIFY(!hex->isEnabled());
}

void DebugGuiTests::rasterBreakpointInDockAndProject() {
  openDemo();
  BreakpointsView* v = m_w->breakpointsView();
  QVERIFY(v->rasterButton()->isEnabled());   // a C64 project
  QTimer::singleShot(200, [] {
    if (auto* d = qobject_cast<QInputDialog*>(QApplication::activeModalWidget())) {
      QCOMPARE(d->objectName(), QString("rasterLineDialog"));
      d->setIntValue(100);
      d->accept();
    }
  });
  v->rasterButton()->click();
  int row = -1;
  for (int r = 0; r < v->rowCount(); ++r)
    if (v->tree()->topLevelItem(r)->text(BreakpointsView::ColLocation).startsWith("Raster line 100")) row = r;
  QVERIFY(row >= 0);
  QCOMPARE(v->tree()->topLevelItem(row)->text(BreakpointsView::ColLocation), QString("Raster line 100 ($064)"));
  auto r = c64::loadProjectFile(m_proj.toStdString());
  QVERIFY(r.project);
  bool saved = false;
  for (const auto& b : r.project->breakpoints)
    if (b.rasterLine == 100 && b.file.empty() && b.address == -1) saved = true;
  QVERIFY(saved);
  QCOMPARE(QString::fromStdString(DebugSession::rasterCondition(100)), QString("(RL == $64) && (CY < $10)"));
  // the same line again only turns it on; a PET has no raster line
  m_w->addRasterBreakpoint(100);
  int n = 0;
  for (const auto& b : m_w->breakpointList()) n += b.isRaster();
  QCOMPARE(n, 1);
  QVERIFY(!m_w->createProject("Pet", m_tmp->path(), c64::MachineType::PET).isEmpty());
  QVERIFY(!v->rasterButton()->isEnabled());
  QVERIFY(v->rasterButton()->toolTip().contains("no raster"));
}

// Stops at the raster line, once per frame: the jiffy clock ($a2) moves between stops.
void DebugGuiTests::viceRasterBreakpointStopsOncePerFrame() {
  if (!viceAvailable()) QSKIP("set C64W_VICE_TESTS=1 to debug in a real VICE");
  CodeEditor* ed = openDemo();
  QVERIFY(ed);
  DebugSession* s = m_w->debugSession();
  // first let the program start (the KERNAL's RAM test runs with interrupts off)
  QTest::keyClick(ed, Qt::Key_F5);
  QTRY_VERIFY2_WITH_TIMEOUT(ed->executionLine() == kBreakLine, qPrintable(outputText(*m_w)), 60000);
  for (const auto& b : m_w->breakpointList()) m_w->removeBreakpoint(b.key());
  m_w->addRasterBreakpoint(100);
  QTest::keyClick(ed, Qt::Key_F5);
  QTRY_VERIFY_WITH_TIMEOUT(s->state() != DebugSession::State::Paused, 5000);
  auto reg = [&](const QString& name) {
    for (const auto& r : s->registers())
      if (r.name == name) return static_cast<int>(r.value);
    return -1;
  };
  int lastJiffy = -1;
  for (int stop = 0; stop < 4; ++stop) {
    QTRY_VERIFY2_WITH_TIMEOUT(s->state() == DebugSession::State::Paused, qPrintable(outputText(*m_w)), 60000);
    QTRY_VERIFY2_WITH_TIMEOUT(reg("LIN") == 100,
                              qPrintable(QString("pc %1 lin %2 line %3\n%4")
                                             .arg(s->pc(), 0, 16)
                                             .arg(reg("LIN"))
                                             .arg(ed->executionLine())
                                             .arg(outputText(*m_w).right(600))),
                              5000);
    QVERIFY2(reg("CYC") < DebugSession::kRasterWindow + 8, qPrintable(QString::number(reg("CYC"))));
    QCOMPARE(s->hitCount("raster:100"), stop + 1);
    const int jiffy = readByte(s, 0xa2);
    if (lastJiffy >= 0) {
      const int frames = (jiffy - lastJiffy + 256) % 256;
      QVERIFY2(frames >= 1 && frames <= 2, qPrintable(QString("%1 -> %2").arg(lastJiffy).arg(jiffy)));
    }
    lastJiffy = jiffy;
    QTest::keyClick(ed, Qt::Key_F5);
    QTRY_VERIFY_WITH_TIMEOUT(s->state() != DebugSession::State::Paused, 5000);
  }
  QVERIFY(outputText(*m_w).contains("Raster line 100 reached"));
  QTRY_VERIFY_WITH_TIMEOUT(s->state() == DebugSession::State::Paused, 10000);
  QTest::keyClick(ed, Qt::Key_F5, Qt::ShiftModifier);
  QTRY_VERIFY_WITH_TIMEOUT(!s->isActive(), 10000);
}

// The C64 65XE NES Debugger (Retro Debugger) as the debugger, driven through its WebSocket
// server. Runs a real copy only when asked (it opens its window and changes its settings file):
//   C64W_RETRODEBUGGER_TESTS=1 C64W_RETRODEBUGGER_APP=/path/to/Retro\ Debugger.app
void DebugGuiTests::retroDebuggerDrivesTheDocks() {
  if (qEnvironmentVariable("C64W_RETRODEBUGGER_TESTS") != "1")
    QSKIP("set C64W_RETRODEBUGGER_TESTS=1 to drive a real Retro Debugger");
  const QString app = qEnvironmentVariable("C64W_RETRODEBUGGER_APP");
  if (app.isEmpty() || !QFileInfo::exists(app)) QSKIP("set C64W_RETRODEBUGGER_APP to Retro Debugger.app");
  // it rewrites its settings folder, and C64Wizard turns its server on there: put it all back after
  const QString folder = QDir::homePath() + "/Library/RetroDebugger";
  QTemporaryDir saved;
  const QStringList names = QDir(folder).entryList(QDir::Files);
  for (const QString& n : names) QFile::copy(folder + "/" + n, saved.filePath(n));
  auto restore = qScopeGuard([&] {
    for (const QString& n : QDir(folder).entryList(QDir::Files))
      if (!names.contains(n)) QFile::remove(folder + "/" + n);   // made by this run
    for (const QString& n : names) {
      QFile::remove(folder + "/" + n);
      QFile::copy(saved.filePath(n), folder + "/" + n);
    }
  });
  ToolPaths t = ToolPaths::load();
  t.c64Debugger = app;
  t.save();
  ToolPaths::setDebugWith(ToolPaths::Emulator::C64Debugger);
  ToolPaths::setC64DebuggerRemote(true);
  CodeEditor* ed = openDemo();
  QVERIFY(ed);
  DebugSession* s = m_w->debugSession();
  QTest::keyClick(ed, Qt::Key_F5);
  // it stops at the breakpoint's address (its condition is left out: the debugger has none)
  QTRY_VERIFY2_WITH_TIMEOUT(s->isRetroDebugger() && s->state() == DebugSession::State::Paused, qPrintable(outputText(*m_w)),
                            60000);
  QTRY_VERIFY2_WITH_TIMEOUT(ed->executionLine() == kBreakLine,
                            qPrintable(QString("PC $%1\n").arg(s->pc(), 0, 16) + outputText(*m_w)), 10000);
  QVERIFY(outputText(*m_w).contains("Connected to the C64 65XE NES Debugger"));
  QVERIFY(outputText(*m_w).contains("condition"));
  const int counter = readByte(s, 0xfb);
  QVERIFY(counter >= 0 && counter < 256);
  QTRY_COMPARE_WITH_TIMEOUT(m_w->watchView()->valueText(0), QString::number(counter), 5000);
  // step: the next line
  QTest::keyClick(ed, Qt::Key_F10);
  QTRY_COMPARE_WITH_TIMEOUT(ed->executionLine(), kBreakLine + 1, 10000);
  QCOMPARE(readByte(s, 0xfb), (counter + 1) & 0xff);
  // memory written from the Memory dock reaches it
  bool wrote = false;
  s->writeMemory(0xfb, QByteArray(1, 0x40), [&](bool ok) { wrote = ok; });
  QTRY_VERIFY_WITH_TIMEOUT(wrote, 5000);
  QCOMPARE(readByte(s, 0xfb), 0x40);
  // continue: around the loop to the breakpoint again
  QTest::keyClick(ed, Qt::Key_F5);
  QTRY_VERIFY_WITH_TIMEOUT(s->state() == DebugSession::State::Running || ed->executionLine() == 0, 5000);
  QTRY_VERIFY2_WITH_TIMEOUT(s->state() == DebugSession::State::Paused && ed->executionLine() == kBreakLine,
                            qPrintable(outputText(*m_w)), 20000);
  QCOMPARE(readByte(s, 0xfb), 0x40);   // back before the INC
  QVERIFY(s->hitCount(m_w->breakpointList()[0].key()) >= 2);
  // Pause from C64Wizard while it runs
  QTest::keyClick(ed, Qt::Key_F5);
  QTRY_COMPARE_WITH_TIMEOUT(s->state(), DebugSession::State::Running, 5000);
  m_w->breakpointsView()->tree()->topLevelItem(0)->setCheckState(BreakpointsView::ColEnabled, Qt::Unchecked);
  QTest::qWait(300);
  m_w->findChild<QAction*>("actionPause")->trigger();
  QTRY_COMPARE_WITH_TIMEOUT(s->state(), DebugSession::State::Paused, 10000);
  // Stop Debugging closes it
  QTest::keyClick(ed, Qt::Key_F5, Qt::ShiftModifier);
  QTRY_VERIFY_WITH_TIMEOUT(!s->isActive(), 10000);
  QTRY_VERIFY_WITH_TIMEOUT(outputText(*m_w).contains("C64 65XE NES Debugger closed"), 10000);
  ToolPaths::setDebugWith(ToolPaths::Emulator::Vice);
}

QTEST_MAIN(DebugGuiTests)
#include "test_debug_gui.moc"
