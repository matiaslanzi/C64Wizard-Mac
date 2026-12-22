// The main window's debugging session: starting it, following the program counter, the
// Disassembly dock and the state of the Debug menu (see MainWindow.hpp).

#include "CodeEditor.hpp"
#include "DebugDocks.hpp"
#include "DebugViews.hpp"
#include "FileTypes.hpp"
#include "Keybindings.hpp"
#include "MainWindow.hpp"
#include "QtConversions.hpp"
#include "ToolPaths.hpp"

#include "c64core/DebugTools.hpp"
#include "c64core/Disassembler.hpp"

#include <QAction>
#include <QComboBox>
#include <QDockWidget>
#include <QFile>
#include <QFileInfo>
#include <QStatusBar>
#include <QTreeWidget>

namespace {
constexpr int kHintMs = 5000;
constexpr int kNoSourceMs = 4000;
constexpr int kStoppedMs = 4000;

std::string readText(const QString& path) {
  QFile f(path);
  return f.open(QIODevice::ReadOnly) ? f.readAll().toStdString() : std::string();
}

// The source file of a location, empty when there is none to show: code of Kick Assembler's own
// includes, or a file that is gone.
QString existingSource(const std::optional<c64::SourceLocation>& location) {
  if (!location || c64::isKickAssInclude(location->file)) return {};
  const QString file = qs(location->file);
  return QFileInfo::exists(file) ? file : QString();
}
}  // namespace

// ====================================================================== the docks

// What the debugger's docks do, and how they follow the session.
void MainWindow::connectDebugger() {
  connect(m_debug, &DebugSession::stateChanged, this, &MainWindow::onDebugStateChanged);
  connect(m_debug, &DebugSession::stoppedAt, this, &MainWindow::onStoppedAt);
  connect(m_debug, &DebugSession::registersChanged, m_registersView, &RegistersView::refresh);
  connect(m_debug, &DebugSession::message, this, &MainWindow::log);
  connect(m_debug, &DebugSession::unresolvedBreakpoints, this, &MainWindow::showUnresolvedBreakpoints);
  connect(m_debug, &DebugSession::hitCountsChanged, this, &MainWindow::refreshBreakpointsView);
  connect(m_debug, &DebugSession::breakpointErrorsChanged, this, &MainWindow::refreshBreakpointsView);
  connectWatches();
  connectBreakpoints();

  // opened (View menu, its tab) while paused: show the code at the PC now, not at the next stop
  connect(m_disasmDock, &QDockWidget::visibilityChanged, this, [this](bool visible) {
    if (visible && m_debug->state() == DebugSession::State::Paused && m_disasmView->tree()->topLevelItemCount() == 0)
      m_disasmView->showAround(m_debug->pc(), m_debug->pc(), memoryReader(), m_debug->debugInfo());
  });
  connect(m_disasmView, &DisassemblyView::goToRequested, this, &MainWindow::showDisassembly);
  connect(m_disasmView, &DisassemblyView::followPcRequested, this, [this] { showDisassembly(m_debug->pc()); });
  connect(m_disasmView, &DisassemblyView::toggleBreakpointRequested, this, &MainWindow::toggleAddressBreakpoint);
  connect(m_disasmView, &DisassemblyView::runToRequested, this, [this](quint16 a) { m_debug->runTo({a}); });
  connect(m_disasmView, &DisassemblyView::showSourceRequested, this, &MainWindow::showSourceForAddress);
  // memory dock: a watchpoint on the address shown
  connect(m_memoryView, &MemoryView::memoryWritten, this, [this] {
    if (m_debug->state() != DebugSession::State::Paused) return;
    m_watchView->refresh(memoryReader(), m_debug->debugInfo());
    if (m_disasmDock->isVisible()) showDisassembly(m_debug->pc());
  });
  connect(m_memoryView, &MemoryView::watchpointRequested, this, [this](const QString& e) {
    DebugSession::Watchpoint w;
    w.expression = e;
    addWatchpoint(w);
  });
}

MemoryReader MainWindow::memoryReader() {
  return [this](quint16 start, quint16 end, std::function<void(const QByteArray&)> done) {
    m_debug->readMemory(start, end, std::move(done));
  };
}

void MainWindow::showDebugDocks() {
  m_registersDock->show();
  m_memoryDock->show();
  m_watchDock->show();
  m_memoryView->clear();
  m_watchView->clearValues();
  m_disasmView->clear();
}

void MainWindow::showDisassembly(quint16 address) {
  showDock(m_disasmDock);
  if (m_debug->state() != DebugSession::State::Paused) return;
  m_disasmView->showAround(address, m_debug->pc(), memoryReader(), m_debug->debugInfo());
}

void MainWindow::showSourceForAddress(quint16 address) {
  const auto* info = m_debug->debugInfo();
  if (!info) return;
  const auto loc = info->locationFor(address);
  const QString file = existingSource(loc);
  if (file.isEmpty()) {
    statusBar()->showMessage(tr("No source line for %1").arg(hexAddress(address)), kNoSourceMs);
    return;
  }
  if (auto* ed = openFile(file)) ed->goToLine(loc->line, loc->column);
}

// ====================================================================== start and run to

void MainWindow::startOrContinueDebugging() {
  if (m_debug->state() == DebugSession::State::Paused) {
    m_debug->resume();
    return;
  }
  if (m_debug->isActive()) return;
  if (unsupportedMachine()) {
    log(tr("Debugging is off: this project is for the %1, which isn't supported (only machines VICE emulates). "
           "Switch it to the C64 in Project > Project Settings….")
            .arg(qs(c64::machines::displayName(m_project->machine))));
    return;
  }
  if (usesC64Debugger(ToolPaths::debugWith())) {
    build([this](bool ok, const QString& program, const QString& symbols) {
      if (ok) launchC64Debugger(program, symbols, debugDumpFor(program), true);
    });
    return;
  }
  build([this](bool ok, const QString& program, const QString& symbols) {
    if (ok) debugInVice(program, symbols);
  });
}

void MainWindow::debugInVice(const QString& program, const QString& symbols) {
  const QString vice = findVice();
  if (vice.isEmpty()) return;
  showDebugDocks();
  QStringList extra;
  for (const auto& a : c64::machines::viceArguments(machine(), model())) extra << qs(a);
  m_debug->setExtraArguments(extra);
  const QString source = buildSource();
  if (filetypes::isBasic(source)) {
    const quint16 lineAddress = c64::machines::basicLineAddress(machine(), model());
    m_debug->setBasicProgram(lineAddress, source, c64::machines::basicLineNumbers(readText(source)));
    if (!lineAddress)
      log(tr("Stepping by BASIC line isn't available for %1: its BASIC's line number isn't in CPU memory.").arg(machineTitle()));
  } else {
    m_debug->setBasicProgram(0, {}, {});
  }
  m_debug->start(vice, program, symbols, debugDumpFor(program), breakpointList(), m_watchpoints);
  refreshBreakpointsView();   // hit counts start again
}

void MainWindow::runToCursor() {
  CodeEditor* ed = currentEditor();
  if (!ed) return;
  const int line = ed->textCursor().blockNumber() + 1;
  if (m_debug->state() != DebugSession::State::Paused) {
    statusBar()->showMessage(tr("Run to Cursor works while the program is paused (start with %1, stop at a breakpoint).")
                                 .arg(keybindings::label("actionStartDebugging")),
                             kHintMs);
    return;
  }
  if (!m_debug->runToLine(ed->filePath(), line))
    statusBar()->showMessage(tr("No code on or after line %1 to run to.").arg(line), kHintMs);
}

// ====================================================================== state

void MainWindow::clearExecutionLine() {
  for (CodeEditor* ed : openTabs<CodeEditor>()) ed->setExecutionLine(0);
}

void MainWindow::onDebugStateChanged(DebugSession::State state) {
  using S = DebugSession::State;
  const bool paused = state == S::Paused;
  const bool active = state != S::Idle;
  m_debugAction->setText(paused ? tr("&Continue") : tr("Start &Debugging"));
  m_debugAction->setToolTip(m_debugAction->text().remove('&') + " (" +
                            m_debugAction->shortcut().toString(QKeySequence::NativeText) + ")");
  m_debugAction->setEnabled(state == S::Idle || paused);
  m_pauseAction->setEnabled(state == S::Running);
  m_stopDebugAction->setEnabled(active || c64DebuggerRunning());
  m_stepIntoAction->setEnabled(paused);
  m_stepOverAction->setEnabled(paused);
  m_stepOutAction->setEnabled(paused && !m_debug->isBasic());
  m_stepBasicAction->setEnabled(paused && m_debug->isBasic());
  m_runToCursorAction->setEnabled(paused);
  if (!paused) clearExecutionLine();
  if (state == S::Idle) {
    m_watchView->clearValues();
    m_disasmView->clear();
  }
  m_registersView->refresh();
  switch (state) {
    case S::Idle:
      if (c64DebuggerRunning()) statusBar()->showMessage(tr("Debugging in the C64 65XE NES Debugger window"));
      else statusBar()->showMessage(tr("Debugging stopped"), kStoppedMs);
      break;
    case S::Starting:
      statusBar()->showMessage(tr("Starting VICE…"));
      break;
    case S::Running:
      statusBar()->showMessage(tr("Running in VICE"));
      break;
    case S::Paused:
      break;   // onStoppedAt says where
  }
}

void MainWindow::onStoppedAt(quint16 pc) {
  clearExecutionLine();
  if (m_debug->isBasic() && m_debug->basicLine() >= 0) showStoppedInBasic(pc);
  else showStoppedInCode(pc);
  m_registersView->refresh();
  if (m_memoryView->bankBox()->count() <= 1) m_memoryView->updateBanks();
  m_memoryView->refresh();
}

// A BASIC program: shows the line BASIC is running.
void MainWindow::showStoppedInBasic(quint16 pc) {
  const int number = m_debug->basicLine();
  const QString file = buildSource();
  int sourceLine = 0;
  for (const auto& [line, n] : c64::machines::basicLineNumbers(readText(file)))
    if (n == number) sourceLine = line;
  m_watchView->refresh(memoryReader(), nullptr);
  if (m_disasmDock->isVisible()) m_disasmView->showAround(pc, pc, memoryReader(), nullptr);
  if (sourceLine > 0)
    if (auto* ed = openFile(file)) {
      ed->setExecutionLine(sourceLine);
      ed->goToLine(sourceLine);
    }
  statusBar()->showMessage(tr("Paused in BASIC line %1 (the CPU at %2)").arg(number).arg(hexAddress(pc)));
}

void MainWindow::showStoppedInCode(quint16 pc) {
  QString where = hexAddress(pc).toUpper();
  const auto* info = m_debug->debugInfo();
  std::optional<c64::SourceLocation> loc;
  if (info) {
    loc = info->locationFor(pc);
    if (const auto labels = info->labelsAt(pc); !labels.empty()) where += " (" + qs(labels.front()) + ")";
  }
  const QString file = existingSource(loc);
  m_watchView->refresh(memoryReader(), info);
  m_disasmView->setBreakpointAddresses(breakpointAddresses());
  if (file.isEmpty()) showDock(m_disasmDock);   // no source line here: the disassembly shows where the program is
  if (m_disasmDock->isVisible()) m_disasmView->showAround(pc, pc, memoryReader(), info);
  if (!file.isEmpty()) {
    if (auto* ed = openFile(file)) {
      ed->setExecutionLine(loc->line);
      ed->goToLine(loc->line, loc->column);
    }
    statusBar()->showMessage(tr("Paused at %1 — %2:%3").arg(where, QFileInfo(file).fileName()).arg(loc->line));
    return;
  }
    // no source line: show the instruction instead
  statusBar()->showMessage(tr("Paused at %1 (no source line)").arg(where));
  m_debug->readMemory(pc, static_cast<quint16>(std::min(0xffff, pc + 2)), [this, pc, where](const QByteArray& b) {
    const auto ins =
        c64::disassemble(reinterpret_cast<const std::uint8_t*>(b.constData()), static_cast<std::size_t>(b.size()), pc);
    const QString text = tr("Paused at %1: %2 (no source line)").arg(where, qs(ins.text));
    statusBar()->showMessage(text);
    log(text);
  });
}
