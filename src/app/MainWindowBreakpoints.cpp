// The main window's breakpoints, watchpoints and watches: kept per file, stored in the project,
// shown in the editors and docks, and sent to the debugger (see MainWindow.hpp).

#include "CodeEditor.hpp"
#include "DebugDocks.hpp"
#include "MainWindow.hpp"
#include "QtConversions.hpp"

#include <QDockWidget>
#include <QFileInfo>

#include <algorithm>

namespace {
constexpr int kMaxRasterLine = 511;

QList<DebugSession::Breakpoint> fromEditor(CodeEditor* ed) {
  QList<DebugSession::Breakpoint> out;
  for (const auto& b : ed->breakpoints()) {
    DebugSession::Breakpoint x;
    x.file = ed->filePath();
    x.line = b.line;
    x.enabled = b.enabled;
    x.condition = b.condition;
    x.ignoreCount = b.ignoreCount;
    out.append(x);
  }
  return out;
}
}  // namespace

// ====================================================================== the docks

void MainWindow::connectWatches() {
  connect(m_watchView, &WatchView::watchesChanged, this, [this] {
    storeWatchesInProject();
    if (m_debug->state() == DebugSession::State::Paused) m_watchView->refresh(memoryReader(), m_debug->debugInfo());
  });
  connect(m_watchView, &WatchView::watchpointRequested, this, [this](const QString& e, int length, bool load, bool store) {
    DebugSession::Watchpoint w;
    w.expression = e;
    w.length = length;
    w.onLoad = load;
    w.onStore = store;
    addWatchpoint(w);
  });
}

void MainWindow::connectBreakpoints() {
  connect(m_breakpointsView, &BreakpointsView::breakpointEdited, this, &MainWindow::editBreakpoint);
  connect(m_breakpointsView, &BreakpointsView::breakpointRemoved, this, &MainWindow::removeBreakpoint);
  connect(m_breakpointsView, &BreakpointsView::watchpointAdded, this, &MainWindow::addWatchpoint);
  connect(m_breakpointsView, &BreakpointsView::rasterBreakpointRequested, this,
          [this](int line, const QString& c) { addRasterBreakpoint(line, c); });
  connect(m_breakpointsView, &BreakpointsView::watchpointEdited, this, [this](int i, const DebugSession::Watchpoint& w) {
    if (i < 0 || i >= m_watchpoints.size()) return;
    m_watchpoints[i] = w;
    breakpointsChanged();
  });
  connect(m_breakpointsView, &BreakpointsView::watchpointRemoved, this, [this](int i) {
    if (i < 0 || i >= m_watchpoints.size()) return;
    m_watchpoints.removeAt(i);
    breakpointsChanged();
  });
  connect(m_breakpointsView, &BreakpointsView::removeAllRequested, this, [this] {
    for (CodeEditor* ed : openTabs<CodeEditor>()) ed->setBreakpoints({});
    m_breakpoints.clear();
    m_watchpoints.clear();
    m_unresolved.clear();
    breakpointsChanged();
  });
  connect(m_breakpointsView, &BreakpointsView::showSource, this, [this](const QString& file, int line) {
    if (auto* ed = openFile(file)) ed->goToLine(line);
  });
}

// ====================================================================== the list

QList<DebugSession::Breakpoint> MainWindow::breakpointList() const {
  QList<DebugSession::Breakpoint> out;
  for (auto it = m_breakpoints.begin(); it != m_breakpoints.end(); ++it) {   // "" (addresses) first
    QList<DebugSession::Breakpoint> list = it.value();
    std::sort(list.begin(), list.end(), [](const auto& a, const auto& b) {
      if (a.file.isEmpty() && a.rasterLine != b.rasterLine) return a.rasterLine < b.rasterLine;
      return a.file.isEmpty() ? a.address < b.address : a.line < b.line;
    });
    out.append(list);
  }
  return out;
}

CodeEditor* MainWindow::editorFor(const QString& file) const {
  for (int i = 0; i < m_tabs->count(); ++i)
    if (auto* ed = qobject_cast<CodeEditor*>(m_tabs->widget(i)); ed && ed->filePath() == file) return ed;
  return nullptr;
}

void MainWindow::applyBreakpointsToEditor(CodeEditor* ed) {
  QList<CodeEditor::Breakpoint> list;
  for (const auto& b : m_breakpoints.value(ed->filePath())) list.append({b.line, b.enabled, b.condition, b.ignoreCount});
  std::sort(list.begin(), list.end(), [](const auto& a, const auto& b) { return a.line < b.line; });
  ed->setBreakpoints(list);
  const QList<int> un = m_unresolved.value(ed->filePath());
  ed->setUnresolvedBreakpointLines(QSet<int>(un.begin(), un.end()));
}

void MainWindow::collectBreakpointsFromEditors() {
  for (CodeEditor* ed : openTabs<CodeEditor>()) collectBreakpointsFrom(ed);
}

void MainWindow::collectBreakpointsFrom(CodeEditor* ed) {
  const auto list = fromEditor(ed);
  if (list.isEmpty()) m_breakpoints.remove(ed->filePath());
  else m_breakpoints[ed->filePath()] = list;
}

void MainWindow::breakpointsChanged() {
  storeBreakpointsInProject();
  if (m_debug->isActive()) {
    m_debug->setBreakpoints(breakpointList());
    m_debug->setWatchpoints(m_watchpoints);
  }
  refreshBreakpointsView();
}

void MainWindow::refreshBreakpointsView() {
  QMap<QString, int> hits;
  for (const auto& b : breakpointList()) hits[b.key()] = m_debug->hitCount(b.key());
  for (const auto& w : m_watchpoints) hits[w.key()] = m_debug->hitCount(w.key());
  m_breakpointsView->setDebugInfo(m_debug->debugInfo());
  m_breakpointsView->setItems(breakpointList(), m_watchpoints, hits, m_debug->breakpointErrors(), m_unresolved, m_baseDir);
  m_disasmView->setBreakpointAddresses(breakpointAddresses());
}

QSet<quint16> MainWindow::breakpointAddresses() const {
  QSet<quint16> out;
  const auto* info = m_debug->debugInfo();
  for (const auto& b : breakpointList()) {
    if (b.isRaster()) continue;
    if (b.file.isEmpty()) {
      out.insert(static_cast<quint16>(b.address));
    } else if (info) {
      if (auto r = info->resolveBreakpoint(b.file.toStdString(), b.line))
        for (auto a : r->addresses) out.insert(a);
    }
  }
  return out;
}

void MainWindow::onEditorBreakpointToggled(CodeEditor* ed) {
  collectBreakpointsFrom(ed);
  breakpointsChanged();
}

// ====================================================================== in the project

void MainWindow::loadBreakpointsFromProject() {
  m_breakpoints.clear();
  m_watchpoints.clear();
  m_unresolved.clear();
  for (const auto& bp : m_project->breakpoints) {
    DebugSession::Breakpoint b;
    b.file = bp.file.empty() ? QString() : resolve(bp.file);
    b.line = bp.line;
    b.address = bp.address;
    b.rasterLine = bp.file.empty() ? bp.rasterLine : -1;
    b.enabled = bp.enabled;
    b.condition = qs(bp.condition);
    b.ignoreCount = bp.ignoreCount;
    m_breakpoints[b.file].append(b);
  }
  for (const auto& wp : m_project->watchpoints)
    m_watchpoints.append({qs(wp.expression), wp.length, wp.onLoad, wp.onStore, wp.enabled, qs(wp.condition)});
}

void MainWindow::storeBreakpointsInProject() {
  if (!m_project) return;
  std::vector<c64::SourceBreakpoint> bps;
  for (const auto& b : breakpointList()) {
    c64::SourceBreakpoint s;
    if (b.isRaster()) {
      s.rasterLine = b.rasterLine;
    } else if (b.file.isEmpty()) {
      s.address = b.address;
    } else {
      s.file = relativeToProject(b.file).toStdString();
      s.line = b.line;
    }
    s.enabled = b.enabled;
    s.condition = b.condition.toStdString();
    s.ignoreCount = b.ignoreCount;
    bps.push_back(std::move(s));
  }
  std::stable_sort(bps.begin(), bps.end(), [](const auto& a, const auto& b) {
    if (a.file != b.file) return a.file < b.file;
    if (a.file.empty() && a.rasterLine != b.rasterLine) return a.rasterLine < b.rasterLine;
    return a.file.empty() ? a.address < b.address : a.line < b.line;
  });
  std::vector<c64::MemoryWatchpoint> wps;
  for (const auto& w : m_watchpoints)
    wps.push_back({w.expression.toStdString(), w.length, w.onLoad, w.onStore, w.enabled, w.condition.toStdString()});
  if (bps == m_project->breakpoints && wps == m_project->watchpoints) return;
  m_project->breakpoints = std::move(bps);
  m_project->watchpoints = std::move(wps);
  m_projectDirty = true;
  if (!m_projectPath.isEmpty()) saveProject();   // imported .c64 projects wait for Save As
}

void MainWindow::storeWatchesInProject() {
  if (!m_project || m_watchView->watches() == m_project->watches) return;
  m_project->watches = m_watchView->watches();
  m_projectDirty = true;
  if (!m_projectPath.isEmpty()) saveProject();
}

void MainWindow::addWatchFromEditor(const QString& expression) {
  showDock(m_watchDock);
  m_watchView->addWatch(expression);
}

// ====================================================================== changes

void MainWindow::editBreakpoint(const QString& key, const DebugSession::Breakpoint& changed) {
  if (!changed.file.isEmpty()) {
    if (auto* ed = editorFor(changed.file)) {   // the editor holds open files' breakpoints
      ed->setBreakpointProperties({changed.line, changed.enabled, changed.condition, changed.ignoreCount});
      return;   // breakpointChanged -> onEditorBreakpointToggled
    }
  }
  for (auto& list : m_breakpoints)
    for (auto& b : list)
      if (b.key() == key) b = changed;
  breakpointsChanged();
}

void MainWindow::removeBreakpoint(const QString& key) {
  for (auto it = m_breakpoints.begin(); it != m_breakpoints.end(); ++it)
    for (const auto& b : it.value())
      if (b.key() == key) {
        if (!b.file.isEmpty())
          if (auto* ed = editorFor(b.file)) {
            ed->toggleBreakpoint(b.line);   // breakpointToggled -> onEditorBreakpointToggled
            return;
          }
        it.value().removeIf([&](const DebugSession::Breakpoint& x) { return x.key() == key; });
        if (it.value().isEmpty()) m_breakpoints.erase(it);
        breakpointsChanged();
        return;
      }
}

void MainWindow::toggleAddressBreakpoint(quint16 address) {
  // where the address starts the code of a source line, toggle that line's breakpoint
  if (const auto* info = m_debug->debugInfo()) {
    if (const auto loc = info->locationFor(address)) {
      const QString file = qs(loc->file);
      const auto starts = info->addressesFor(loc->file, loc->line);
      if (!c64::isKickAssInclude(loc->file) && QFileInfo::exists(file) &&
          std::find(starts.begin(), starts.end(), address) != starts.end()) {
        if (auto* ed = editorFor(file)) {
          ed->toggleBreakpoint(loc->line);
          return;
        }
        DebugSession::Breakpoint b;
        b.file = file;
        b.line = loc->line;
        toggleInList(b);
        return;
      }
    }
  }
  DebugSession::Breakpoint b;
  b.address = address;
  toggleInList(b);
}

// Removes the breakpoint on the same line or address, or adds this one.
void MainWindow::toggleInList(const DebugSession::Breakpoint& breakpoint) {
  auto& list = m_breakpoints[breakpoint.file];
  const auto removed = list.removeIf([&](const DebugSession::Breakpoint& b) {
    return breakpoint.file.isEmpty() ? !b.isRaster() && b.address == breakpoint.address : b.line == breakpoint.line;
  });
  if (removed == 0) list.append(breakpoint);
  if (list.isEmpty()) m_breakpoints.remove(breakpoint.file);
  breakpointsChanged();
}

bool MainWindow::machineHasRaster() const {
  switch (machine()) {
    case c64::MachineType::C64:
    case c64::MachineType::VIC20:
    case c64::MachineType::C128:
    case c64::MachineType::Plus4:
      return true;
    default:
      return false;   // the PET's and CBM-II's CRTC has no raster line VICE can break on
  }
}

void MainWindow::addRasterBreakpoint(int line, const QString& condition) {
  if (line < 0 || line > kMaxRasterLine) return;
  auto& list = m_breakpoints[QString()];
  for (auto& b : list)
    if (b.isRaster() && b.rasterLine == line) {
      b.enabled = true;
      b.condition = condition;
      breakpointsChanged();
      return;
    }
  DebugSession::Breakpoint b;
  b.rasterLine = line;
  b.condition = condition;
  list.append(b);
  m_breakpointsDock->show();
  breakpointsChanged();
}

void MainWindow::addWatchpoint(const DebugSession::Watchpoint& wp) {
  if (wp.expression.trimmed().isEmpty()) return;
  for (auto& w : m_watchpoints)
    if (w.key() == wp.key() && w.onLoad == wp.onLoad && w.onStore == wp.onStore) {
      if (w.enabled) return;
      w.enabled = true;   // asking again for one that is off turns it on
      showDock(m_breakpointsDock);
      breakpointsChanged();
      return;
    }
  m_watchpoints.append(wp);
  showDock(m_breakpointsDock);
  breakpointsChanged();
  log(tr("Watchpoint on %1 (%2)")
          .arg(wp.expression, wp.onLoad && wp.onStore ? tr("read/write")
                              : wp.onLoad             ? tr("read")
                                                      : tr("write")));
}

void MainWindow::editBreakpointAtLine(CodeEditor* ed, int line) {
  for (const auto& b : fromEditor(ed)) {
    if (b.line != line) continue;
    BreakpointDialog dlg(QString("%1:%2").arg(QFileInfo(b.file).fileName()).arg(line), b, m_debug->debugInfo(), this);
    if (dlg.exec() == QDialog::Accepted) editBreakpoint(b.key(), dlg.breakpoint());
    return;
  }
}

void MainWindow::toggleBreakpointAtCursor() {
  if (auto* ed = currentEditor()) ed->toggleBreakpoint(ed->textCursor().blockNumber() + 1);
}

// ====================================================================== after a build

void MainWindow::showUnresolvedBreakpoints(const QMap<QString, QList<int>>& unresolved) {
  const bool same = unresolved == m_unresolved;
  m_unresolved = unresolved;
  for (CodeEditor* ed : openTabs<CodeEditor>()) {
    const QList<int> un = m_unresolved.value(ed->filePath());
    ed->setUnresolvedBreakpointLines(QSet<int>(un.begin(), un.end()));
  }
  if (same) return;   // already reported after the build
  for (auto it = unresolved.begin(); it != unresolved.end(); ++it)
    for (int line : it.value())
      log(tr("Breakpoint at %1:%2 has no code nearby and will not be hit.").arg(QFileInfo(it.key()).fileName()).arg(line));
}

void MainWindow::remapBreakpoints(const QString& debugDumpPath, const QString& symbolsPath) {
  collectBreakpointsFromEditors();
  QMap<QString, QList<int>> unresolved;
  std::optional<c64::DebugInfo> info;
  if (QFileInfo::exists(debugDumpPath))
    info = c64::DebugInfo::loadKickAss(debugDumpPath.toStdString(), symbolsPath.toStdString());
  m_buildInfo = info;
  if (!info) {
    m_unresolved.clear();
    showUnresolvedBreakpoints({});
    return;
  }
  // only files that are part of this program can be checked
  for (const auto& bp : breakpointList()) {
    if (!info->sourceIndex(bp.file.toStdString())) continue;
    if (!info->resolveBreakpoint(bp.file.toStdString(), bp.line)) unresolved[bp.file].append(bp.line);
  }
  showUnresolvedBreakpoints(unresolved);
}
