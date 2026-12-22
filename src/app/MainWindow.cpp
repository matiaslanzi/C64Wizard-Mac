// The main window: projects, tabs, menus, builds, running and the debugger (see MainWindow.hpp).
// The Ultimate's parts are in MainWindowUltimate.cpp.

#include "MainWindow.hpp"
#include "Keybindings.hpp"
#include "RetroDebuggerLink.hpp"
#include "ThemeManager.hpp"
#include "HelpWindow.hpp"
#include "Tutorials.hpp"
#include "SampleLibrary.hpp"

#include "BitmapEditor.hpp"
#include "Branding.hpp"
#include "SetupWizard.hpp"
#include "FindBar.hpp"
#include "ByteEditor.hpp"
#include <QPointer>
#include "FindInProject.hpp"
#include "CharScreenEditor.hpp"
#include "c64core/ScreenOps.hpp"
#include "CharsetEditor.hpp"
#include "MapEditor.hpp"
#include "MediaEditor.hpp"
#include "CodeEditor.hpp"
#include "EditTools.hpp"
#include "EmptyStateLabel.hpp"
#include "ToolbarIcons.hpp"
#include "SpriteEditor.hpp"
#include "DebugDocks.hpp"
#include "DebugViews.hpp"
#include "Preferences.hpp"
#include "TemplateFolder.hpp"

#include "c64core/ForeignProject.hpp"
#include "c64core/DebugTools.hpp"
#include "c64core/Disassembler.hpp"
#include "c64core/Gcr.hpp"
#include "c64core/Media.hpp"
#include "c64core/Tape.hpp"
#include "c64core/ProjectFile.hpp"
#include "c64core/RetroDebugger.hpp"

#include <csignal>
#include <unistd.h>

#include <QApplication>
#include <QLabel>
#include <QComboBox>
#include <QFormLayout>
#include <QDialogButtonBox>
#include <QCloseEvent>
#include <QCryptographicHash>
#include <QDate>
#include <QDir>
#include <QDockWidget>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QMimeData>
#include <QUrl>
#include <QSignalBlocker>
#include <QElapsedTimer>
#include <QFile>
#include <QKeyEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QActionGroup>
#include <QHeaderView>
#include <QInputDialog>
#include <QLineEdit>
#include <QRegularExpression>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QProcess>
#include <QSaveFile>
#include <QStandardPaths>
#include <QSettings>
#include <QStatusBar>
#include <QStyle>
#include <QTabWidget>
#include <QToolBar>
#include <QTreeWidget>
#include <QTreeWidgetItemIterator>
#include <QUndoStack>

#include <map>

namespace {
constexpr int kPathRole = Qt::UserRole + 1;
constexpr int kLineRole = Qt::UserRole + 2;
constexpr int kColumnRole = Qt::UserRole + 3;

QString qs(const std::string& s) { return QString::fromStdString(s); }

bool isBasicFile(const QString& path) { return path.endsWith(".bas", Qt::CaseInsensitive); }

bool writeTextFile(const QString& path, const std::string& text) {
  QSaveFile f(path);
  if (!f.open(QIODevice::WriteOnly)) return false;
  f.write(text.data(), static_cast<qint64>(text.size()));
  return f.commit();
}

bool writeBytesFile(const QString& path, const c64::Bytes& bytes) {
  QSaveFile f(path);
  if (!f.open(QIODevice::WriteOnly)) return false;
  f.write(reinterpret_cast<const char*>(bytes.data()), static_cast<qint64>(bytes.size()));
  return f.commit();
}

}  // namespace

namespace {
// Return / Enter on a tree widget opens its current item, like a double click.
class ReturnActivates : public QObject {
public:
  explicit ReturnActivates(QTreeWidget* tree) : QObject(tree), m_tree(tree) {}
  bool eventFilter(QObject*, QEvent* e) override {
    if (e->type() != QEvent::KeyPress) return false;
    const int key = static_cast<QKeyEvent*>(e)->key();
    if ((key != Qt::Key_Return && key != Qt::Key_Enter) || !m_tree->currentItem()) return false;
    emit m_tree->itemDoubleClicked(m_tree->currentItem(), 0);
    return true;
  }
private:
  QTreeWidget* m_tree;
};
}  // namespace

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent) {
  setWindowTitle("C64Wizard");
  resize(1300, 850);
  setAcceptDrops(true);

  m_tabs = new QTabWidget(this);
  m_tabs->setDocumentMode(true);
  m_tabs->setTabsClosable(true);
  m_tabs->setMovable(true);
  setCentralWidget(m_tabs);
  connect(m_tabs, &QTabWidget::currentChanged, this, [this] {
    if (m_editTools) m_editTools->updateVisibility();
    updateEmptyStates();   // the first tab opened, or the last one closed
  });
  connect(m_tabs, &QTabWidget::tabCloseRequested, this, [this](int index) {
    QWidget* w = m_tabs->widget(index);
    auto* ed = qobject_cast<CodeEditor*>(w);
    if (tabDirty(w)) {
      const auto r =
          QMessageBox::question(this, tr("Unsaved changes"), tr("Save changes to %1?").arg(QFileInfo(tabPath(w)).fileName()),
                                QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel);
      if (r == QMessageBox::Cancel) return;
      if (r == QMessageBox::Save && !saveTab(w)) return;
    }
    if (ed) {
      collectBreakpointsFromEditors();
      storeBreakpointsInProject();
    }
    m_tabs->removeTab(index);
    if (w) w->deleteLater();
  });

  m_tree = new QTreeWidget(this);
  m_tree->setHeaderHidden(true);
  auto* treeDock = new QDockWidget(tr("Project"), this);
  treeDock->setObjectName("ProjectExplorer");
  treeDock->setWidget(m_tree);
  addDockWidget(Qt::LeftDockWidgetArea, treeDock);
  connect(m_tree, &QTreeWidget::itemDoubleClicked, this, [this](QTreeWidgetItem* item) {
    const QString path = item->data(0, kPathRole).toString();
    if (!path.isEmpty()) openFile(path);
  });
  // Return / Enter opens too (Qt's item views on macOS only start editing on Return)
  m_tree->installEventFilter(new ReturnActivates(m_tree));
  m_tree->setContextMenuPolicy(Qt::CustomContextMenu);
  connect(m_tree, &QWidget::customContextMenuRequested, this, [this](const QPoint& pos) {
    if (!m_project) return;
    QMenu menu(this);
    QTreeWidgetItem* item = m_tree->itemAt(pos);
    const QString path = item ? item->data(0, kPathRole).toString() : QString();
    if (!path.isEmpty()) {
      m_tree->setCurrentItem(item);
      menu.addAction(tr("Open"), this, [this, path] { openFile(path); });
      QMenu* with = menu.addMenu(tr("Open With"));
      with->addAction(tr("Byte Editor"), this, [this, path] { openBytes(path); })->setObjectName("actionOpenWithByteEditor");
      menu.addAction(tr("Set as Main Document"), this, &MainWindow::onSetMainDocument);
      menu.addSeparator();
      // not for a file that isn't there (shown in gray)
      const bool exists = QFileInfo::exists(path);
      menu.addAction(tr("Open in Finder"), this, [this, path] { revealInFinder(path); })->setEnabled(exists);
      menu.addAction(tr("Rename…"), this, [this, path] { askRenameProjectFile(path); })->setEnabled(exists);
      menu.addSeparator();
      menu.addAction(tr("Remove from Project"), this, [this, path] { removeFromProject(path); });
      menu.addAction(tr("Delete…"), this, [this, path] { askDeleteProjectFile(path); })->setEnabled(exists);
      menu.addSeparator();
    }
    menu.addAction(tr("New File…"), this, &MainWindow::onNewFile);
    menu.addAction(tr("Add Files…"), this, &MainWindow::onAddFiles);
    menu.exec(m_tree->viewport()->mapToGlobal(pos));
  });

  m_problems = new QTreeWidget(this);
  m_problems->setObjectName("problemsList");
  m_problems->setHeaderLabels({tr("Message"), tr("File"), tr("Line")});
  m_problems->setRootIsDecorated(false);
  m_problems->header()->setSectionResizeMode(0, QHeaderView::Stretch);
  auto* problemsDock = new QDockWidget(tr("Problems"), this);
  problemsDock->setObjectName("Problems");
  problemsDock->setWidget(m_problems);
  addDockWidget(Qt::BottomDockWidgetArea, problemsDock);
  connect(m_problems, &QTreeWidget::itemActivated, this, &MainWindow::jumpToDiagnostic);
  connect(m_problems, &QTreeWidget::itemDoubleClicked, this, &MainWindow::jumpToDiagnostic);

  m_output = new QPlainTextEdit(this);
  m_output->setReadOnly(true);
  m_output->setFont(QFont("Menlo", 11));
  auto* outDock = new QDockWidget(tr("Output"), this);
  outDock->setObjectName("Output");
  outDock->setWidget(m_output);
  addDockWidget(Qt::BottomDockWidgetArea, outDock);
  tabifyDockWidget(problemsDock, outDock);

  // ---- debugger
  m_debug = new DebugSession(this);
  m_registersView = new RegistersView(m_debug, this);
  m_registersDock = new QDockWidget(tr("Registers"), this);
  m_registersDock->setObjectName("Registers");
  m_registersDock->setWidget(m_registersView);
  addDockWidget(Qt::RightDockWidgetArea, m_registersDock);
  m_memoryView = new MemoryView(m_debug, this);
  m_memoryDock = new QDockWidget(tr("Memory"), this);
  m_memoryDock->setObjectName("Memory");
  m_memoryDock->setWidget(m_memoryView);
  addDockWidget(Qt::RightDockWidgetArea, m_memoryDock);
  splitDockWidget(m_registersDock, m_memoryDock, Qt::Vertical);
  m_watchView = new WatchView(this);
  m_watchDock = new QDockWidget(tr("Watches"), this);
  m_watchDock->setObjectName("Watches");
  m_watchDock->setWidget(m_watchView);
  addDockWidget(Qt::RightDockWidgetArea, m_watchDock);
  splitDockWidget(m_registersDock, m_watchDock, Qt::Vertical);
  m_disasmView = new DisassemblyView(this);
  m_disasmDock = new QDockWidget(tr("Disassembly"), this);
  m_disasmDock->setObjectName("Disassembly");
  m_disasmDock->setWidget(m_disasmView);
  addDockWidget(Qt::RightDockWidgetArea, m_disasmDock);
  tabifyDockWidget(m_memoryDock, m_disasmDock);
  m_memoryDock->raise();
  m_breakpointsView = new BreakpointsView(this);
  m_breakpointsDock = new QDockWidget(tr("Breakpoints"), this);
  m_breakpointsDock->setObjectName("Breakpoints");
  m_breakpointsDock->setWidget(m_breakpointsView);
  addDockWidget(Qt::BottomDockWidgetArea, m_breakpointsDock);
  tabifyDockWidget(outDock, m_breakpointsDock);

  // Find in Project (Shift+Cmd+F)
  m_findPanel = new FindInProject;
  m_findDock = new QDockWidget(tr("Find in Project"), this);
  m_findDock->setObjectName("FindInProjectDock");
  m_findDock->setWidget(m_findPanel);
  addDockWidget(Qt::BottomDockWidgetArea, m_findDock);
  tabifyDockWidget(m_breakpointsDock, m_findDock);
  m_findDock->hide();
  m_findPanel->projectFiles = [this] {
    QStringList files;
    if (!m_project) return files;
    for (const auto& e : m_project->elements) {
      const QString f = qs(e.file);
      if (!f.isEmpty()) files << (QFileInfo(f).isAbsolute() ? f : QDir(m_baseDir).filePath(f));
    }
    return files;
  };
  m_findPanel->openFiles = [this] {
    QStringList files;
    for (int i = 0; i < m_tabs->count(); ++i)
      if (auto* ed = qobject_cast<CodeEditor*>(m_tabs->widget(i)); ed && !ed->filePath().isEmpty()) files << ed->filePath();
    return files;
  };
  m_findPanel->currentFolder = [this] {
    if (CodeEditor* ed = currentEditor(); ed && !ed->filePath().isEmpty()) return QFileInfo(ed->filePath()).absolutePath();
    return m_baseDir;
  };
  m_findPanel->openEditor = [this](const QString& path) -> CodeEditor* {
    const QString canonical = QFileInfo(path).canonicalFilePath();
    for (int i = 0; i < m_tabs->count(); ++i)
      if (auto* ed = qobject_cast<CodeEditor*>(m_tabs->widget(i));
          ed && (ed->filePath() == path || (!canonical.isEmpty() && QFileInfo(ed->filePath()).canonicalFilePath() == canonical)))
        return ed;
    return nullptr;
  };
  connect(m_findPanel, &FindInProject::openRequested, this, [this](const QString& path, int line, int column, int length) {
    CodeEditor* ed = openFile(path);
    if (!ed) return;
    QTextBlock block = ed->document()->findBlockByNumber(line - 1);
    if (!block.isValid()) return;
    QTextCursor c(ed->document());
    c.setPosition(std::min(block.position() + column, ed->document()->characterCount() - 1));
    c.setPosition(std::min(c.position() + length, ed->document()->characterCount() - 1), QTextCursor::KeepAnchor);
    ed->setTextCursor(c);
    ed->centerCursor();
    ed->setFocus();
  });
  outDock->raise();
  m_registersDock->hide();
  m_memoryDock->hide();
  m_watchDock->hide();
  m_disasmDock->hide();
  connect(m_debug, &DebugSession::stateChanged, this, &MainWindow::onDebugStateChanged);
  connect(m_debug, &DebugSession::stoppedAt, this, &MainWindow::onStoppedAt);
  connect(m_debug, &DebugSession::registersChanged, m_registersView, &RegistersView::refresh);
  connect(m_debug, &DebugSession::message, this, &MainWindow::log);
  connect(m_debug, &DebugSession::unresolvedBreakpoints, this, &MainWindow::showUnresolvedBreakpoints);
  connect(m_debug, &DebugSession::hitCountsChanged, this, &MainWindow::refreshBreakpointsView);
  connect(m_debug, &DebugSession::breakpointErrorsChanged, this, &MainWindow::refreshBreakpointsView);
  // watches
  connect(m_watchView, &WatchView::watchesChanged, this, [this] {
    storeWatchesInProject();
    if (m_debug->state() == DebugSession::State::Paused)
      m_watchView->refresh([this](quint16 s, quint16 e, auto done) { readMemoryForDocks(s, e, done); }, m_debug->debugInfo());
  });
  connect(m_watchView, &WatchView::watchpointRequested, this, [this](const QString& e, int length, bool load, bool store) {
    DebugSession::Watchpoint w;
    w.expression = e;
    w.length = length;
    w.onLoad = load;
    w.onStore = store;
    addWatchpoint(w);
  });
  // breakpoints dock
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
    for (int i = 0; i < m_tabs->count(); ++i)
      if (auto* ed = qobject_cast<CodeEditor*>(m_tabs->widget(i))) ed->setBreakpoints({});
    m_breakpoints.clear();
    m_watchpoints.clear();
    m_unresolved.clear();
    breakpointsChanged();
  });
  connect(m_breakpointsView, &BreakpointsView::showSource, this, [this](const QString& file, int line) {
    if (auto* ed = openFile(file)) ed->goToLine(line);
  });
  // disassembly
  // opened (View menu, its tab) while paused: show the code at the PC now, not at the next stop
  connect(m_disasmDock, &QDockWidget::visibilityChanged, this, [this](bool visible) {
    if (visible && m_debug->state() == DebugSession::State::Paused && m_disasmView->tree()->topLevelItemCount() == 0)
      m_disasmView->showAround(
          m_debug->pc(), m_debug->pc(), [this](quint16 s, quint16 e, auto done) { readMemoryForDocks(s, e, done); },
          m_debug->debugInfo());
  });
  connect(m_disasmView, &DisassemblyView::goToRequested, this, &MainWindow::showDisassembly);
  connect(m_disasmView, &DisassemblyView::followPcRequested, this, [this] { showDisassembly(m_debug->pc()); });
  connect(m_disasmView, &DisassemblyView::toggleBreakpointRequested, this, &MainWindow::toggleAddressBreakpoint);
  connect(m_disasmView, &DisassemblyView::runToRequested, this, [this](quint16 a) { m_debug->runTo({a}); });
  connect(m_disasmView, &DisassemblyView::showSourceRequested, this, &MainWindow::showSourceForAddress);
  // memory dock: a watchpoint on the address shown
  connect(m_memoryView, &MemoryView::memoryWritten, this, [this] {
    if (m_debug->state() != DebugSession::State::Paused) return;
    m_watchView->refresh([this](quint16 s, quint16 e, auto done) { readMemoryForDocks(s, e, done); }, m_debug->debugInfo());
    if (m_disasmDock->isVisible()) showDisassembly(m_debug->pc());
  });
  connect(m_memoryView, &MemoryView::watchpointRequested, this, [this](const QString& e) {
    DebugSession::Watchpoint w;
    w.expression = e;
    addWatchpoint(w);
  });

  // ---- menus
  QMenu* file = menuBar()->addMenu(tr("&File"));
  file->addAction(tr("&New Project…"), QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_N), this, &MainWindow::onNewProject)
      ->setObjectName("actionNewProject");
  file->addAction(tr("New &File…"), QKeySequence::New, this, &MainWindow::onNewFile)->setObjectName("actionNewFile");
  file->addSeparator();
  file->addAction(tr("New &Window"), this, [this] { newWindow(); })->setObjectName("actionNewWindow");
  file->addAction(tr("&Open Project…"), QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_O), this, &MainWindow::onOpen)
      ->setObjectName("actionOpenProject");
  m_recentMenu = file->addMenu(tr("Open &Recent"));
  m_recentMenu->setObjectName("menuOpenRecent");
  connect(m_recentMenu, &QMenu::aboutToShow, this, &MainWindow::fillRecentMenu);
  file->addAction(tr("Open F&ile…"), QKeySequence::Open, this, &MainWindow::onOpenFile)->setObjectName("actionOpenFile");
  file->addAction(tr("Open File in &Byte Editor…"), this,
                  [this] {
                    const QString f = QFileDialog::getOpenFileName(this, tr("Open in Byte Editor"),
                                                                   m_baseDir.isEmpty() ? QDir::homePath() : m_baseDir);
                    if (!f.isEmpty()) openBytes(f);
                  })
      ->setObjectName("actionOpenInByteEditor");
  file->addSeparator();
  file->addAction(tr("&Save"), QKeySequence::Save, this,
                  [this] {
                    if (QWidget* w = m_tabs->currentWidget(); w && !tabPath(w).isEmpty()) {
                      if (!saveTab(w)) QMessageBox::warning(this, tr("Save failed"), tr("Could not save %1").arg(tabPath(w)));
                    }
                    if (m_project && (m_projectDirty || m_projectPath.isEmpty())) saveProject();
                  })
      ->setObjectName("actionSave");
  file->addAction(tr("Save A&ll"), QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_S), this,
                  [this] {
                    saveAll();
                    if (m_project) saveProject();
                  })
      ->setObjectName("actionSaveAll");
  file->addSeparator();
  file->addAction(tr("Save Project &As…"), QKeySequence::SaveAs, this, &MainWindow::onSaveProjectAs)
      ->setObjectName("actionSaveProjectAs");
  file->addAction(tr("&Export as C64 Studio Project…"), this, &MainWindow::onExportForeignProject)
      ->setObjectName("actionExportForeignProject");
  file->addSeparator();
  QAction* prefs = file->addAction(tr("Preferences…"), QKeySequence::Preferences, this, [this] {
    PreferencesDialog dlg(this);
    if (dlg.exec() == QDialog::Accepted) {
      applyEditorSettings();
      applyUltimateSettings();
    }
  });
  prefs->setMenuRole(QAction::PreferencesRole);
  prefs->setObjectName("actionPreferences");
  // Cmd+W closes the tab in front, like its close button, and never the project; only a window with
  // neither tabs nor a project closes. Closing the project closes its window.
  file->addAction(tr("&Close Tab"), QKeySequence::Close, this,
                  [this] {
                    if (m_tabs->count() > 0) emit m_tabs->tabCloseRequested(m_tabs->currentIndex());
                    else if (!m_project) close();
                  })
      ->setObjectName("actionCloseTab");
  file->addAction(tr("Close Pro&ject"), QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_W), this, &QWidget::close)
      ->setObjectName("actionCloseProject");
  QAction* quit = file->addAction(tr("&Quit"), QKeySequence::Quit, this, &QWidget::close);
  quit->setMenuRole(QAction::QuitRole);
  quit->setObjectName("actionQuit");

  // Edit: undo/redo and copy/paste go to the current editor (text or graphics)
  QMenu* edit = menuBar()->addMenu(tr("&Edit"));
  QAction* undo = edit->addAction(tr("&Undo"), QKeySequence::Undo, this, [this] {
    if (auto* g = currentGraphicsEditor()) {
      if (!g->cancelGesture()) g->undoStack()->undo();
    } else if (auto* ed = currentEditor()) {
      ed->undo();
    }
  });
  undo->setObjectName("actionUndo");
  QAction* redo = edit->addAction(tr("&Redo"), QKeySequence::Redo, this, [this] {
    if (auto* g = currentGraphicsEditor()) {
      g->finishGesture();
      g->undoStack()->redo();
    } else if (auto* ed = currentEditor()) {
      ed->redo();
    }
  });
  redo->setObjectName("actionRedo");
  edit->addSeparator();
  QAction* cut = edit->addAction(tr("Cu&t"), QKeySequence::Cut, this, [this] {
    if (auto* ed = currentEditor()) ed->cut();
  });
  cut->setObjectName("actionCut");
  QAction* copy = edit->addAction(tr("&Copy"), QKeySequence::Copy, this, [this] {
    if (auto* g = currentGraphicsEditor()) g->copyItem();
    else if (auto* ed = currentEditor()) ed->copy();
  });
  copy->setObjectName("actionCopy");
  QAction* paste = edit->addAction(tr("&Paste"), QKeySequence::Paste, this, [this] {
    if (auto* g = currentGraphicsEditor()) g->pasteItem();
    else if (auto* ed = currentEditor()) ed->paste();
  });
  paste->setObjectName("actionPaste");
  edit->addSeparator();
  QMenu* findMenu = edit->addMenu(tr("&Find"));
  auto findAction = [&](const QString& text, const QKeySequence& key, const char* name, auto slot) {
    QAction* a = findMenu->addAction(text, key, this, slot);
    a->setObjectName(name);
    a->setMenuRole(QAction::NoRole);
    return a;
  };
  findAction(tr("Find…"), QKeySequence::Find, "actionFind", [this] {
    if (auto* b = currentByteEditor()) b->openFind();
    else showFindBar(false);
  });
  findAction(tr("Find Next"), QKeySequence::FindNext, "actionFindNext", [this] {
    if (auto* b = currentByteEditor()) {
      if (b->findEdit()->text().isEmpty()) b->openFind();
      else b->findNext();
    } else if (CodeEditor* ed = currentEditor()) {
      if (!ed->findBarVisible() && ed->findBar()->query().isEmpty()) showFindBar(false);
      else ed->findBar()->findNext();
    }
  });
  findAction(tr("Find Previous"), QKeySequence::FindPrevious, "actionFindPrevious", [this] {
    if (auto* b = currentByteEditor()) b->findPrevious();
    else if (CodeEditor* ed = currentEditor()) ed->findBar()->findPrevious();
  });
  findAction(tr("Use Selection for Find"), QKeySequence(Qt::CTRL | Qt::Key_E), "actionUseSelectionForFind", [this] {
    if (auto* b = currentByteEditor()) {
      b->useSelectionForFind();
      return;
    }
    CodeEditor* ed = currentEditor();
    if (!ed) return;
    const QString sel = ed->textCursor().selectedText();
    if (sel.isEmpty() || sel.contains(QChar::ParagraphSeparator)) return;
    ed->findBar()->setQuery(sel);
    if (m_findPanel) m_findPanel->setQuery(sel);
  });
  findAction(tr("Go to Line / Address…"), QKeySequence(Qt::CTRL | Qt::Key_L), "actionGoTo", [this] {
    if (auto* b = currentByteEditor()) {
      b->goToInteractive();
    } else if (CodeEditor* ed = currentEditor(); ed && sourceKind(ed->filePath()) == SourceKind::Basic) {
      m_editTools->goToBasicLineInteractive(ed);   // BASIC: by line number
    } else if (CodeEditor* ed = currentEditor()) {
      bool ok = false;
      const int line = QInputDialog::getInt(this, tr("Go to Line"), tr("Line:"), ed->textCursor().blockNumber() + 1, 1,
                                            ed->blockCount(), 1, &ok);
      if (ok) ed->goToLine(line);
    }
  });
  findMenu->addSeparator();
  findAction(tr("Replace…"), QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_F), "actionReplace", [this] { showFindBar(true); });
  findMenu->addSeparator();
  findAction(tr("Find in Project…"), QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_F), "actionFindInProject",
             [this] { showFindInProject(false); });
  findAction(tr("Replace in Project…"), QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::ALT | Qt::Key_F), "actionReplaceInProject",
             [this] { showFindInProject(true); });
  // BASIC and assembler tools: only the ones for the current editor are shown
  m_editTools = new EditTools(this, [this] { return currentEditor(); });
  m_editTools->showStatus = [this](const QString& m) { statusBar()->showMessage(m, 6000); };
  m_editTools->reportProblems = [this](const std::vector<c64::Diagnostic>& d) { showDiagnostics(d, {}); };
  m_editTools->addTo(edit);
  connect(edit, &QMenu::aboutToShow, this, [this, undo, redo, cut] {
    auto* g = currentGraphicsEditor();
    undo->setText(g && g->undoStack()->canUndo() ? tr("&Undo %1").arg(g->undoStack()->undoText()) : tr("&Undo"));
    redo->setText(g && g->undoStack()->canRedo() ? tr("&Redo %1").arg(g->undoStack()->redoText()) : tr("&Redo"));
    cut->setEnabled(currentEditor() != nullptr);
  });

  QMenu* projectMenu = menuBar()->addMenu(tr("&Project"));
  projectMenu->addAction(tr("&Add Files to Project…"), this, &MainWindow::onAddFiles)->setObjectName("actionAddFilesToProject");
  projectMenu->addAction(tr("Set Current File as &Main Document"), this, &MainWindow::onSetMainDocument)
      ->setObjectName("actionSetMainDocument");
  projectMenu->addSeparator();
  auto* settingsAction = projectMenu->addAction(tr("Project &Settings…"), this, &MainWindow::showProjectSettings);
  settingsAction->setObjectName("actionProjectSettings");

  QMenu* buildMenu = menuBar()->addMenu(tr("&Build"));
  m_buildAction = buildMenu->addAction(tr("&Build"), QKeySequence(Qt::CTRL | Qt::Key_B), this, [this] { build(); });
  m_runAction = buildMenu->addAction(tr("Build and &Run"), QKeySequence(Qt::CTRL | Qt::Key_R), this, &MainWindow::run);
  m_buildAction->setObjectName("actionBuild");
  m_runAction->setObjectName("actionBuildAndRun");

  QMenu* debugMenu = menuBar()->addMenu(tr("&Debug"));
  m_debugAction = debugMenu->addAction(toolbaricons::run(), tr("Start &Debugging"), QKeySequence(Qt::Key_F5), this,
                                       &MainWindow::startOrContinueDebugging);
  m_pauseAction = debugMenu->addAction(toolbaricons::pause(), tr("&Pause"), this, [this] { m_debug->pause(); });
  m_stopDebugAction =
      debugMenu->addAction(toolbaricons::stop(), tr("S&top Debugging"), QKeySequence(Qt::SHIFT | Qt::Key_F5), this, [this] {
        stopC64Debugger();
        m_debug->stop();
      });
  debugMenu->addSeparator();
  m_stepOverAction = debugMenu->addAction(toolbaricons::stepOver(), tr("Step &Over"), QKeySequence(Qt::Key_F10), this, [this] {
    if (m_debug->isBasic()) m_debug->stepBasicLine();
    else m_debug->stepOver();
  });
  m_stepIntoAction = debugMenu->addAction(toolbaricons::stepInto(), tr("Step &Into"), QKeySequence(Qt::Key_F11), this, [this] {
    if (m_debug->isBasic()) m_debug->stepBasicLine();
    else m_debug->stepInto();
  });
  m_stepOutAction = debugMenu->addAction(toolbaricons::stepOut(), tr("Step O&ut"), QKeySequence(Qt::SHIFT | Qt::Key_F11), this,
                                         [this] { m_debug->stepOut(); });
  m_stepBasicAction = debugMenu->addAction(tr("Step &BASIC Line"), this, [this] { m_debug->stepBasicLine(); });
  m_stepBasicAction->setObjectName("actionStepBasicLine");
  m_stepBasicAction->setToolTip(tr("Run until BASIC starts its next line (Step Over and Step Into do this in a BASIC program)"));
  m_stepBasicAction->setEnabled(false);
  // Cmd+F10 (Qt's Ctrl is the Command key on macOS)
  m_runToCursorAction =
      debugMenu->addAction(tr("&Run to Cursor"), QKeySequence(Qt::CTRL | Qt::Key_F10), this, &MainWindow::runToCursor);
  debugMenu->addSeparator();
  m_toggleBreakpointAction =
      debugMenu->addAction(tr("Toggle &Breakpoint"), QKeySequence(Qt::Key_F9), this, &MainWindow::toggleBreakpointAtCursor);
  m_debugAction->setObjectName("actionStartDebugging");
  m_pauseAction->setObjectName("actionPause");
  m_stopDebugAction->setObjectName("actionStopDebugging");
  m_stepOverAction->setObjectName("actionStepOver");
  m_stepIntoAction->setObjectName("actionStepInto");
  m_stepOutAction->setObjectName("actionStepOut");
  m_toggleBreakpointAction->setObjectName("actionToggleBreakpoint");
  m_runToCursorAction->setObjectName("actionRunToCursor");

  QMenu* help = menuBar()->addMenu(tr("&Help"));
  addWindowMenu(help->menuAction());   // Window: the open project windows (ProjectWindows.cpp)
  QAction* helpAction =
      help->addAction(tr("C64Wizard Help"), this, [this] { help::HelpWindow::showHelp(this, help::contextTopic(this)); });
  helpAction->setObjectName("actionHelp");
  helpAction->setShortcuts({QKeySequence::HelpContents, QKeySequence(Qt::Key_F1)});
  QMenu* samplesMenu = help->addMenu(tr("Open &Sample Project"));
  samplesMenu->setObjectName("menuSamples");
  for (const QString& sample : sampleProjectNames()) {
    QAction* a = samplesMenu->addAction(sample, this, [this, sample] {
      if (!ensureLibraryChoice()) return;   // asked here, before a new window opens
      openInWindow([sample](MainWindow* w) { return !w->openSampleProject(sample).isEmpty(); });
    });
    a->setObjectName("actionSample" + sample);
  }
  if (samplesMenu->isEmpty()) samplesMenu->addAction(tr("(no samples found)"))->setEnabled(false);
  for (const char* key : {"assembly", "basic"}) {
    const tutorials::Tutorial t = tutorials::load(key);
    QMenu* menu = help->addMenu(t.valid() ? t.title : QString(key) + " tutorial");
    menu->setObjectName(QString("menuTutorial_") + key);
    tutorials::fillMenu(menu, t, [this](const tutorials::Tutorial& tt, const tutorials::Lesson& l) {
      if (!ensureLibraryChoice()) return;
      openInWindow([&tt, &l](MainWindow* w) { return !w->openTutorialLesson(tt, l).isEmpty(); });
    });
  }
  help->addSeparator();
  QAction* setupAction = help->addAction(tr("Setup Wizard…"), this, &MainWindow::runSetupWizard);
  setupAction->setObjectName("actionSetupWizard");
  setupAction->setMenuRole(QAction::NoRole);   // macOS would take "Setup…" for Preferences and move it
  QAction* navigator =
      help->addAction(tr("Commodore Navigator"), this, [] { branding::openUrl(QUrl(branding::kCommodoreNavigatorUrl)); });
  navigator->setObjectName("actionCommodoreNavigator");
  navigator->setMenuRole(QAction::NoRole);
  navigator->setToolTip(branding::kCommodoreNavigatorUrl);
  QAction* about = help->addAction(tr("About C64Wizard"), this, [this] {
    branding::AboutDialog box(this);
    box.exec();
  });
  about->setObjectName("actionAbout");
  about->setMenuRole(QAction::AboutRole);

  QMenu* view = menuBar()->addMenu(tr("&View"));
  m_minimapAction = view->addAction(tr("Show Minimap"));
  m_minimapAction->setObjectName("actionShowMinimap");
  m_minimapAction->setCheckable(true);
  m_minimapAction->setChecked(CodeEditor::minimapSetting());
  connect(m_minimapAction, &QAction::toggled, this, [this](bool on) {
    QSettings().setValue("editor/minimap", on);
    applyMinimapSetting();
  });
  // quick switching; Preferences > Appearance has the rest (custom schemes, font, appearance)
  QMenu* schemes = view->addMenu(tr("Color Scheme"));
  schemes->setObjectName("menuColorScheme");
  auto fillSchemes = [this, schemes] {
    schemes->clear();
    auto* group = new QActionGroup(schemes);
    ThemeManager& tm = ThemeManager::instance();
    const QString current = tm.schemeKey();
    auto add = [&](const QString& key, const QString& text) {
      QAction* a = schemes->addAction(text, this, [key] { ThemeManager::instance().setSchemeKey(key); });
      a->setCheckable(true);
      a->setChecked(key == current);
      a->setData(key);
      group->addAction(a);
    };
    add("auto", tr("Automatic (Light or Dark)"));
    schemes->addSeparator();
    for (const auto& e : tm.schemes()) add(e.key, QString::fromStdString(e.scheme.name));
    schemes->addSeparator();
    schemes->addAction(tr("Appearance and Fonts…"), this, [this] {
      PreferencesDialog dlg(this);
      dlg.showAppearance();
      if (dlg.exec() == QDialog::Accepted) applyMinimapSetting();
    });
  };
  fillSchemes();   // (macOS shows an empty menu without its arrow)
  connect(schemes, &QMenu::aboutToShow, this, fillSchemes);
  view->addSeparator();
  for (QDockWidget* d :
       {treeDock, problemsDock, outDock, m_registersDock, m_memoryDock, m_watchDock, m_breakpointsDock, m_disasmDock})
    d->toggleViewAction()->setObjectName("actionShow" + d->objectName());
  view->addAction(treeDock->toggleViewAction());
  view->addAction(problemsDock->toggleViewAction());
  view->addAction(outDock->toggleViewAction());
  view->addAction(m_registersDock->toggleViewAction());
  view->addAction(m_memoryDock->toggleViewAction());
  view->addAction(m_watchDock->toggleViewAction());
  view->addAction(m_breakpointsDock->toggleViewAction());
  view->addAction(m_disasmDock->toggleViewAction());
  // a dock opened from the View menu comes to the front of its tab group
  for (QDockWidget* d : findChildren<QDockWidget*>())
    connect(d->toggleViewAction(), &QAction::triggered, d, [d](bool on) {
      if (on) d->raise();
    });

  // toolbar icons a little smaller than the style's default
  constexpr QSize kToolbarIconSize(20, 20);
  QToolBar* tb = addToolBar(tr("Build"));
  tb->setObjectName("BuildToolbar");
  tb->setIconSize(kToolbarIconSize);
  tb->addAction(m_buildAction);
  tb->addAction(m_runAction);
  setupUltimate(buildMenu, tb);

  QToolBar* dtb = addToolBar(tr("Debug"));
  dtb->setObjectName("DebugToolbar");
  dtb->setIconSize(kToolbarIconSize);
  dtb->addAction(m_debugAction);
  dtb->addAction(m_pauseAction);
  dtb->addAction(m_stopDebugAction);
  dtb->addSeparator();
  dtb->addAction(m_stepOverAction);
  dtb->addAction(m_stepIntoAction);
  dtb->addAction(m_stepOutAction);
  dtb->addAction(m_runToCursorAction);
  dtb->addSeparator();
  dtb->addAction(m_toggleBreakpointAction);
  onDebugStateChanged(DebugSession::State::Idle);

  // hints for an empty window and an empty project; their links do what they say
  m_noProjectHint = new EmptyStateLabel(tr("<a href=\"new\">Create</a> or <a href=\"open\">load</a> project"), m_tabs);
  m_noProjectHint->setObjectName("noProjectHint");
  connect(m_noProjectHint, &QLabel::linkActivated, this, [this](const QString& link) {
    if (link == "new") onNewProject();
    else onOpen();
  });
  m_noFilesHint = new EmptyStateLabel(tr("<a href=\"new\">Create</a> or <a href=\"add\">load</a> files"), m_tree->viewport());
  m_noFilesHint->setObjectName("noFilesHint");
  connect(m_noFilesHint, &QLabel::linkActivated, this, [this](const QString& link) {
    if (link == "new") onNewFile();
    else onAddFiles();
  });
  updateEmptyStates();

  // the menus are complete: the user's shortcuts (Preferences > Keybindings)
  keybindings::install(menuBar(), this, [this] {
    updateShortcutTips();
    updateUltimateActions();
  });

  statusBar()->showMessage(tr("Ready. File > New Project (%1) to start.").arg(keybindings::label("actionNewProject")));
}

void MainWindow::updateShortcutTips() {
  for (QAction* a : {m_debugAction, m_pauseAction, m_stopDebugAction, m_stepOverAction, m_stepIntoAction, m_stepOutAction,
                     m_runToCursorAction, m_toggleBreakpointAction})
    a->setToolTip(a->shortcut().isEmpty()
                      ? QString()   // Qt then shows the text
                      : a->text().remove('&') + " (" + a->shortcut().toString(QKeySequence::NativeText) + ")");
}

void MainWindow::log(const QString& line) { m_output->appendPlainText(line); }

// ====================================================================== project

QString MainWindow::resolve(const std::string& projectRelative) const {
  QString p = qs(projectRelative);
  p.replace('\\', '/');   // .c64 projects come from Windows
  if (QDir::isAbsolutePath(p)) return QDir::cleanPath(p);
  return QDir::cleanPath(QDir(m_baseDir).filePath(p));
}

bool MainWindow::openProject(const QString& path) {
  if (!maybeSaveAll()) return false;
  if (m_project && m_projectDirty && !m_projectPath.isEmpty()) saveProject();
  const std::string p = path.toStdString();
  if (path.endsWith(".c64", Qt::CaseInsensitive)) {
    auto r = c64::importForeignProjectFile(p);
    if (!r.project) {
      QMessageBox::warning(this, tr("Import failed"), qs(r.error));
      return false;
    }
    for (const auto& w : r.warnings) log(tr("Warning: %1").arg(qs(w)));
    m_project = std::move(r.project);
    m_projectPath.clear();
    log(tr("Imported C64 Studio project %1").arg(path));
  } else {
    auto r = c64::loadProjectFile(p);
    if (!r.project) {
      QMessageBox::warning(this, tr("Open failed"), qs(r.error));
      return false;
    }
    m_project = std::move(r.project);
    m_projectPath = path;
    log(tr("Opened %1").arg(path));
  }
  m_baseDir = QFileInfo(path).absolutePath();
  m_projectDirty = false;
  if (m_debug->isActive()) m_debug->stop();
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
  m_watchView->setWatches(m_project->watches);
  m_disasmView->clear();
  while (m_tabs->count() > 0) {
    QWidget* w = m_tabs->widget(0);
    m_tabs->removeTab(0);
    w->deleteLater();
  }
  updateProjectTitle();
  addRecentProject(path);
  refreshTree();
  refreshBreakpointsView();
  if (unsupportedMachine()) {
    const QString name = qs(c64::machines::displayName(m_project->machine));
    log(tr("This project is for the %1. This machine isn't supported (only machines VICE emulates): Run and Debug "
           "are off until you switch the project to the C64 (Project > Project Settings…).")
            .arg(name));
    const bool yes = askSwitchToC64 ? askSwitchToC64(name)
                                    : QMessageBox::question(this, tr("Machine not supported"),
                                                            tr("This project is for the %1. This machine isn't supported (only "
                                                               "machines VICE emulates).\n\nSwitch the project to the C64?")
                                                                .arg(name)) == QMessageBox::Yes;
    if (yes) setProjectMachine(c64::MachineType::C64, {});
  }

  // reopen documents that were open when the project was saved
  for (const auto& el : m_project->elements)
    if (el.open && (el.type == c64::ElementType::AsmSource || el.type == c64::ElementType::BasicSource ||
                    el.type == c64::ElementType::SpriteSet || el.type == c64::ElementType::CharacterSet ||
                    el.type == c64::ElementType::CharacterScreen || el.type == c64::ElementType::MapEditor ||
                    el.type == c64::ElementType::GraphicScreen || el.type == c64::ElementType::MediaManager ||
                    el.type == c64::ElementType::BinaryFile))
      openFile(resolve(el.file));

  // .c64 projects are mostly written for their IDE's own (ACME-like) assembler
  int foreign = 0;
  for (const auto& el : m_project->elements)
    foreign += el.type == c64::ElementType::AsmSource && el.assembler != c64::AssemblerType::KickAssembler &&
               el.assembler != c64::AssemblerType::Auto;
  if (path.endsWith(".c64", Qt::CaseInsensitive))
    log(
        tr("Note: this app builds with Kick Assembler. Sources written for C64 Studio's own assembler "
           "(ACME syntax) will not build until they are converted."));
  else if (foreign > 0)
    log(tr("Note: %n source(s) are set to another assembler and may not build with Kick Assembler.", nullptr, foreign));
  return true;
}

QString MainWindow::relativeToProject(const QString& absolutePath) const {
  if (m_baseDir.isEmpty()) return absolutePath;
  const QString rel = QDir(m_baseDir).relativeFilePath(absolutePath);
  return rel.startsWith("../../") ? absolutePath : rel;   // keep far-away files absolute
}

bool MainWindow::saveProject() {
  if (!m_project) return false;
  if (m_projectPath.isEmpty()) {
    onSaveProjectAs();
    return !m_projectPath.isEmpty();
  }
  // remember which documents are open
  for (auto& el : m_project->elements) {
    const QString full = resolve(el.file);
    bool open = false;
    for (int i = 0; i < m_tabs->count(); ++i)
      if (tabPath(m_tabs->widget(i)) == full) open = true;   // any editor: source, graphics, media, bytes
    el.open = open;
  }
  if (!c64::saveProjectFile(*m_project, m_projectPath.toStdString())) {
    QMessageBox::warning(this, tr("Save failed"), tr("Could not write %1").arg(m_projectPath));
    return false;
  }
  m_projectDirty = false;
  statusBar()->showMessage(tr("Saved project %1").arg(QFileInfo(m_projectPath).fileName()), 3000);
  return true;
}

void MainWindow::onNewProject() {
  QString start = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
  if (!QFileInfo::exists(start)) start = QDir::homePath();
  QString name;
  c64::MachineType machine = c64::MachineType::C64;
  QString memory;
  if (askNewProject) {
    if (!askNewProject(name, machine, memory)) return;
  } else {
    QDialog dlg(this);
    dlg.setObjectName("newProjectDialog");
    dlg.setWindowTitle(tr("New Project"));
    auto* form = new QFormLayout(&dlg);
    auto* nameEdit = new QLineEdit(tr("MyProgram"), &dlg);
    nameEdit->selectAll();
    auto* machineBox = new QComboBox(&dlg);
    auto* memoryBox = new QComboBox(&dlg);
    auto* note = new QLabel(&dlg);
    fillMachineCombos(machineBox, memoryBox, c64::MachineType::C64, {}, note);
    form->addRow(tr("Project name:"), nameEdit);
    form->addRow(tr("Machine:"), machineBox);
    form->addRow(tr("Model:"), memoryBox);
    form->addRow(note);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    connect(buttons, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    form->addRow(buttons);
    if (dlg.exec() != QDialog::Accepted) return;
    name = nameEdit->text().trimmed();
    machine = static_cast<c64::MachineType>(machineBox->currentData().toUInt());
    memory = memoryBox->currentData().toString();
  }
  if (name.isEmpty()) return;
  const QString parent = QFileDialog::getExistingDirectory(this, tr("Choose where to create the \"%1\" folder").arg(name), start);
  if (parent.isEmpty()) return;

  // a window that already has a project keeps it: the new one gets a window of its own
  MainWindow* target = m_project ? newWindow() : this;
  if (target->createProject(name, parent, machine, memory).isEmpty() && target != this) target->close();
}

void MainWindow::fillMachineCombos(QComboBox* machineBox, QComboBox* modelBox, c64::MachineType current, const QString& model,
                                   QLabel* note) {
  machineBox->setObjectName("comboMachine");
  modelBox->setObjectName("comboModel");
  for (auto m : c64::machines::supported()) machineBox->addItem(qs(c64::machines::displayName(m)), static_cast<unsigned>(m));
  machineBox->setCurrentIndex(std::max(0, machineBox->findData(static_cast<unsigned>(current))));
  if (note) {
    note->setObjectName("machineNote");
    note->setWordWrap(true);
  }
  // the models follow the machine; each says what VICE emulates and what it means for the code
  auto fill = [machineBox, modelBox, note](const QString& want) {
    const auto m = static_cast<c64::MachineType>(machineBox->currentData().toUInt());
    const QSignalBlocker block(modelBox);
    modelBox->clear();
    for (const auto& x : c64::machines::models(m)) modelBox->addItem(qs(x.name), qs(x.id));
    modelBox->setEnabled(modelBox->count() > 1);
    modelBox->setCurrentIndex(std::max(0, modelBox->findData(qs(c64::machines::normalizedModel(m, want.toStdString())))));
    if (note) {
      const std::string id = modelBox->currentData().toString().toStdString();
      QString text = tr("Runs in VICE's %1. BASIC: %2, programs start at $%3.")
                         .arg(qs(c64::machines::viceProgram(m, id)), qs(c64::machines::basicName(m, id)))
                         .arg(c64::machines::basicStart(m, id), 4, 16, QLatin1Char('0'));
      if (!c64::machines::kickAssSupportsFullCpu(m, id)) text += " " + tr("Kick Assembler has no 65816: write 6502 code.");
      if (m == c64::MachineType::CBM) text += " " + tr("The starter copies its code to bank 15, where the KERNAL is.");
      note->setText(text);
    }
  };
  fill(model);
  connect(machineBox, &QComboBox::currentIndexChanged, modelBox, [fill] { fill({}); });
  connect(modelBox, &QComboBox::currentIndexChanged, modelBox, [fill, modelBox] { fill(modelBox->currentData().toString()); });
}

bool MainWindow::unsupportedMachine() const { return m_project && !c64::machines::isSupported(m_project->machine); }

c64::MachineType MainWindow::machine() const {
  if (!m_project || !c64::machines::isSupported(m_project->machine)) return c64::MachineType::C64;
  // the Commodore 116 is a Plus/4 model (a C16 with another case)
  return m_project->machine == c64::MachineType::Commodore116 ? c64::MachineType::Plus4 : m_project->machine;
}

std::string MainWindow::model() const {
  if (!m_project || unsupportedMachine()) return {};
  return c64::machines::projectModel(*m_project);
}

c64::Vic20Memory MainWindow::vic20Memory() const {
  return m_project ? c64::vic20Memory(*m_project) : c64::Vic20Memory::Unexpanded;
}

void MainWindow::updateProjectTitle() {
  updateUltimateActions();
  if (m_breakpointsView) m_breakpointsView->setRasterAvailable(machineHasRaster());
  if (!m_project) {
    setWindowTitle("C64Wizard");
    return;
  }
  QString title = qs(m_project->name);
  const QString m = machineTitle();
  if (!m.isEmpty()) title += " (" + m + ")";
  setWindowTitle(title + " — C64Wizard");
}

QString MainWindow::machineTitle() const {
  if (!m_project) return {};
  const c64::MachineType m = machine();
  const std::string id = model();
  QString name = qs(c64::machines::displayName(m));
  switch (m) {
    case c64::MachineType::C64:
      return id == "dtv" ? tr("C64 DTV") : id == "scpu" ? tr("C64 with SuperCPU") : QString();
    case c64::MachineType::VIC20:
      return id.empty()
                 ? name
                 : name + " " +
                       qs(c64::machines::vic20MemoryName(c64::vic20MemoryFromString(id).value_or(c64::Vic20Memory::Unexpanded)));
    case c64::MachineType::C128:
      return id == "80" ? name + tr(", 80 columns") : name;
    case c64::MachineType::Plus4:
      return id == "c16" ? tr("C16") : tr("Plus/4");
    case c64::MachineType::PET:
      return tr("PET %1").arg(id.empty() ? QStringLiteral("4032") : qs(id));
    case c64::MachineType::CBM:
      return tr("CBM %1").arg(id.empty() ? QStringLiteral("610") : qs(id));
    default:
      return name;
  }
}

void MainWindow::setProjectMachine(c64::MachineType m, const QString& model) {
  if (!m_project) return;
  const std::string id = c64::machines::normalizedModel(m, model.toStdString());
  const std::string mem = m == c64::MachineType::VIC20 ? id : std::string();
  const std::string mod = m == c64::MachineType::VIC20 ? std::string() : id;
  if (m_project->machine == m && m_project->memory == mem && m_project->model == mod) return;
  m_project->machine = m;
  m_project->memory = mem;
  m_project->model = mod;
  m_projectDirty = true;
  saveProject();
  updateProjectTitle();
  log(tr("Machine: %1. Build, Run and Debug use %2.")
          .arg(machineTitle().isEmpty() ? qs(c64::machines::displayName(m)) : machineTitle(), emulatorName(m)));
}

QString MainWindow::emulatorName(c64::MachineType m) const {
  return tr("VICE (%1)").arg(qs(c64::machines::viceProgram(m, m == machine() ? model() : std::string())));
}

void MainWindow::showProjectSettings() {
  if (!m_project) {
    QMessageBox::information(this, tr("Project Settings"), tr("Open or create a project first."));
    return;
  }
  QDialog dlg(this);
  dlg.setObjectName("projectSettingsDialog");
  dlg.setWindowTitle(tr("Project Settings"));
  auto* form = new QFormLayout(&dlg);
  auto* machineBox = new QComboBox(&dlg);
  auto* memoryBox = new QComboBox(&dlg);
  auto* machineNote = new QLabel(&dlg);
  fillMachineCombos(machineBox, memoryBox, machine(), qs(model()), machineNote);
  form->addRow(tr("Machine:"), machineBox);
  form->addRow(tr("Model:"), memoryBox);
  form->addRow(machineNote);
  auto* note = new QLabel(tr("The machine sets where BASIC programs load, the BASIC version and the emulator for Run "
                             "and Debug. Your sources are not changed: a program written for another machine keeps "
                             "its own start address and CPU."),
                          &dlg);
  note->setWordWrap(true);
  form->addRow(note);
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
  connect(buttons, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
  connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
  form->addRow(buttons);
  if (projectSettingsHook) {
    projectSettingsHook(&dlg);
    if (dlg.result() != QDialog::Accepted) return;
  } else if (dlg.exec() != QDialog::Accepted) {
    return;
  }
  setProjectMachine(static_cast<c64::MachineType>(machineBox->currentData().toUInt()), memoryBox->currentData().toString());
}

QString MainWindow::createProject(const QString& name, const QString& parent, c64::MachineType machine, const QString& memory) {
  const QString dir = QDir(parent).filePath(name);
  const QString projPath = QDir(dir).filePath(name + ".c64proj");
  const QString mainPath = QDir(dir).filePath("main.asm");
  if (QFileInfo::exists(projPath)) {
    QMessageBox::warning(this, tr("New Project"), tr("%1 already exists.").arg(projPath));
    return {};
  }
  if (!QDir().mkpath(dir)) {
    QMessageBox::warning(this, tr("New Project"), tr("Could not create %1").arg(dir));
    return {};
  }
  const std::string id = c64::machines::normalizedModel(machine, memory.toStdString());
  if (!QFileInfo::exists(mainPath) &&
      !writeTextFile(mainPath, templatefolder::source(c64::templates::Kind::Project, machine, id, name.toStdString()))) {
    QMessageBox::warning(this, tr("New Project"), tr("Could not write %1").arg(mainPath));
    return {};
  }
  c64::Project p = c64::createKickAssProject(name.toStdString(), "main.asm");
  p.machine = machine;
  if (machine == c64::MachineType::VIC20) p.memory = id;
  else p.model = id;
  if (!c64::saveProjectFile(p, projPath.toStdString())) {
    QMessageBox::warning(this, tr("New Project"), tr("Could not write %1").arg(projPath));
    return {};
  }
  if (!openProject(projPath)) return {};
  log(tr("Created project %1. Press %2 to build and run it.").arg(projPath, keybindings::label("actionBuildAndRun")));
  return projPath;
}

void MainWindow::onNewFile() {
  struct Kind {
    QString label;
    const char* name;
    const char* suffix;
    QString filter;
    CharsetStart start = CharsetStart::RomUppercase;
  };
  const std::vector<Kind> kinds{
      {tr("Kick Assembler source (.asm)"), "untitled.asm", "asm", tr("Assembler source (*.asm)")},
      {tr("BASIC V2 program (.bas)"), "program.bas", "bas", tr("BASIC program (*.bas)")},
      {tr("Sprite set (.spriteproject)"), "sprites.spriteproject", "spriteproject", tr("Sprite set (*.spriteproject)")},
      {tr("Character set, C64 upper case / graphics (.charsetproject)"), "charset.charsetproject", "charsetproject",
       tr("Character set (*.charsetproject)"), CharsetStart::RomUppercase},
      {tr("Character set, C64 lower case / upper case (.charsetproject)"), "charset.charsetproject", "charsetproject",
       tr("Character set (*.charsetproject)"), CharsetStart::RomLowercase},
      {tr("Character set, empty (.charsetproject)"), "charset.charsetproject", "charsetproject",
       tr("Character set (*.charsetproject)"), CharsetStart::Empty},
      {tr("Character screen (.charscreen)"), "screen.charscreen", "charscreen", tr("Character screen (*.charscreen)")},
      {tr("Map (.mapproject)"), "level.mapproject", "mapproject", tr("Map (*.mapproject)")},
      {tr("Bitmap screen (.graphicscreen)"), "picture.graphicscreen", "graphicscreen", tr("Bitmap screen (*.graphicscreen)")},
      {tr("Disk image, 1541 (.d64)"), "disk.d64", "d64", tr("Disk image (*.d64)")},
      {tr("Disk image, 1541 GCR (.g64)"), "disk.g64", "g64", tr("GCR disk image (*.g64)")},
      {tr("Disk image, 1571 (.d71)"), "disk.d71", "d71", tr("Disk image (*.d71)")},
      {tr("Disk image, 1581 (.d81)"), "disk.d81", "d81", tr("Disk image (*.d81)")},
      {tr("Tape image (.t64)"), "tape.t64", "t64", tr("Tape image (*.t64)")},
      {tr("Datasette tape (.tap)"), "tape.tap", "tap", tr("Datasette tape (*.tap)")},
      {tr("Binary file (.bin)"), "data.bin", "bin", tr("Binary file (*.bin)")}};
  QStringList labels;
  for (const Kind& k : kinds) labels << k.label;
  bool ok = false;
  const QString label = QInputDialog::getItem(this, tr("New File"), tr("File type:"), labels, 0, false, &ok);
  if (!ok) return;
  const Kind& k = kinds[static_cast<std::size_t>(labels.indexOf(label))];
  const QString dir = m_baseDir.isEmpty() ? QDir::homePath() : m_baseDir;
  const QString path = QFileDialog::getSaveFileName(this, tr("New File"), QDir(dir).filePath(k.name), k.filter);
  if (path.isEmpty()) return;
  QString full = path;
  if (QFileInfo(full).suffix().isEmpty()) full += QString(".") + k.suffix;
  if (QString(k.suffix) == "bin") {
    bool okSize = false;
    const int size =
        QInputDialog::getInt(this, tr("New Binary File"), tr("Size in bytes:"), 256, 0, 16 * 1024 * 1024, 1, &okSize);
    if (!okSize) return;
    const QString fillText =
        QInputDialog::getText(this, tr("New Binary File"), tr("Fill with ($00-$ff):"), QLineEdit::Normal, "$00", &okSize);
    if (!okSize) return;
    QString err;
    if (!createBinaryFile(full, size, fillText, &err)) {
      QMessageBox::warning(this, tr("New File"), err);
      return;
    }
    if (m_project) addToProject(full);
    openBytes(full);
    return;
  }
  QString error;
  if (createNewFile(full, &error, k.start).isEmpty()) {
    QMessageBox::warning(this, tr("New File"), error);
    return;
  }
  if (m_project) addToProject(full);
  openFile(full);
}

void MainWindow::showFindBar(bool replace) {
  if (CodeEditor* ed = currentEditor()) ed->findBar()->open(replace);
}

void MainWindow::showFindInProject(bool replace) {
  if (CodeEditor* ed = currentEditor()) {
    const QString sel = ed->textCursor().selectedText();
    if (!sel.isEmpty() && !sel.contains(QChar::ParagraphSeparator)) m_findPanel->setQuery(sel);
  }
  m_findPanel->setReplaceMode(replace);
  m_findDock->show();
  m_findDock->raise();
  m_findPanel->focusQuery();
}

void MainWindow::applyMinimapSetting() {
  const bool on = CodeEditor::minimapSetting();
  if (m_minimapAction && m_minimapAction->isChecked() != on) {
    const QSignalBlocker block(m_minimapAction);
    m_minimapAction->setChecked(on);
  }
  for (CodeEditor* e : findChildren<CodeEditor*>()) e->setMinimapVisible(on);
}

void MainWindow::applyEditorSettings() {
  // every window's editors: the BASIC display is part of each editor's look
  for (MainWindow* w : windows()) {
    w->applyMinimapSetting();
    for (CodeEditor* e : w->findChildren<CodeEditor*>()) e->applyTheme();
  }
}

void MainWindow::runSetupWizard() {
  setup::SetupWizard w(this);
  w.exec();
}

bool MainWindow::createBinaryFile(const QString& path, int size, const QString& fill, QString* error) {
  bool ok = false;
  const qint64 v = bytes::parseNumber(fill.isEmpty() ? "0" : fill, &ok);
  if (!ok || v < 0 || v > 255) {
    if (error) *error = tr("%1 is not a byte value ($00-$ff)").arg(fill);
    return false;
  }
  return writeFileBytes(path, QByteArray(std::max(0, size), char(v)), error);
}

namespace {
// New graphics in another machine's project start in its mode, palette, colors and (from the
// VICE installed, when there is one) its own characters.
void charsetForMachine(c64::CharsetProject& p, c64::MachineType m, const std::string& model = {}, bool keepChars = false) {
  const std::string id = c64::machines::normalizedModel(m, model);
  auto colors = [&p](int background, int charColor) {
    p.colors.background = background;
    for (auto& ch : p.chars) ch.color = charColor;
  };
  c64::TextCharMode mode = p.mode;
  const bool tall = c64::machines::hasTallCharacters(m, id);   // the CBM-II 7x0's 8x14 characters
  if (tall) {
    // switching to 16-byte characters: their 8 rows first (kept when there's no ROM)
    for (auto& ch : p.chars) ch.data.resize(16, 0);
    mode = p.mode = c64::TextCharMode::CBM7x0;
    p.palettes.insert(p.palettes.begin(), c64::defaultPaletteForMode(mode));
  }
  if (!keepChars) {
    const std::vector<std::uint8_t> rom =
        c64::machines::characterRom(m, id, ToolPaths::load().viceDataDir().toStdString(), false);
    if (rom.size() == static_cast<std::size_t>(256 * c64::charBytesForMode(p.mode))) c64::importRawCharset(p, rom, 0);
  }
  switch (m == c64::MachineType::Commodore116 ? c64::MachineType::Plus4 : m) {
    case c64::MachineType::VIC20:
      mode = c64::TextCharMode::VIC20;
      colors(1, 6);               // blue on white, as the VIC-20 starts
      p.colors.multicolor1 = 3;   // the border (cyan)
      break;
    case c64::MachineType::Plus4:
      mode = c64::TextCharMode::TEDHires;
      colors(0x71, 0x00);   // black on white, as BASIC 3.5 starts
      p.colors.multicolor1 = 0x32;
      p.colors.multicolor2 = 0x55;
      break;
    case c64::MachineType::C128:
      if (id == "80") {
        mode = c64::TextCharMode::C128VDCHires;
        colors(0, 7);   // light cyan on black, as the 80-column screen starts
      } else {
        colors(11, 13);   // light green on dark gray, as the C128 starts
      }
      break;
    case c64::MachineType::PET:
      colors(0, 5);
      break;   // green on black
    case c64::MachineType::CBM:
      if (id == "510") colors(1, 6);
      else colors(0, 5);
      break;
    default:
      return;
  }
  if (mode != p.mode) {
    p.mode = mode;
    p.palettes.insert(p.palettes.begin(), c64::defaultPaletteForMode(mode));
  }
}
}  // namespace

QString MainWindow::createNewFile(const QString& path, QString* error, CharsetStart start) {
  const QString suffix = QFileInfo(path).suffix().toLower();
  const std::string title = QFileInfo(path).fileName().toStdString();
  bool ok = false;
  if (suffix == "spriteproject") {
    c64::SpriteProject p = c64::SpriteProject::createDefault();
    p.sprites.resize(8);   // a handful to start with; Add makes more
    p.totalSprites = 8;
    p.name = QFileInfo(path).completeBaseName().toStdString();
    ok = writeBytesFile(path, p.serialize());
  } else if (suffix == "charsetproject") {
    c64::CharsetProject p = c64::CharsetProject::createDefault();
    p.name = QFileInfo(path).completeBaseName().toStdString();
    p.colors.background = 6;
    // start from the C64's own characters (the ROM from VICE)
    const c64::Bytes rom = CharsetEditor::characterRom();
    if (start != CharsetStart::Empty && rom.size() == 4096) {
      const auto from = rom.begin() + (start == CharsetStart::RomLowercase ? 2048 : 0);
      c64::importRawCharset(p, c64::Bytes(from, from + 2048), 0);
    }
    charsetForMachine(p, machine(), model(), start == CharsetStart::Empty);
    ok = writeBytesFile(path, p.serialize());
  } else if (suffix == "d64" || suffix == "d71" || suffix == "d81") {
    QString diskName = QFileInfo(path).completeBaseName().toUpper().left(16);
    const c64::CbmDisk d = c64::CbmDisk::create(c64::diskFormatForPath(path.toStdString()), diskName.toStdString(), "01");
    ok = writeBytesFile(path, d.serialize());
  } else if (suffix == "g64") {
    const QString diskName = QFileInfo(path).completeBaseName().toUpper().left(16);
    ok = writeBytesFile(path, c64::encodeG64(c64::CbmDisk::create(diskName.toStdString(), "01"))->serialize());
  } else if (suffix == "tap") {
    ok = writeBytesFile(path, c64::Tap{}.serialize());   // a blank tape
  } else if (suffix == "t64") {
    c64::T64 t;
    t.tapeName = QFileInfo(path).completeBaseName().toUpper().left(24).toStdString();
    ok = writeBytesFile(path, t.serialize());
  } else if (suffix == "graphicscreen") {
    c64::GraphicScreenProject p = c64::GraphicScreenProject::createDefault(c64::GraphicMode::MulticolorBitmap);
    ok = writeBytesFile(path, p.serialize());
  } else if (suffix == "charscreen" || suffix == "mapproject") {
    // an empty screen / map with the C64's own characters (the ROM from VICE)
    c64::CharsetProject cs = c64::CharsetProject::createDefault();
    if (const c64::Bytes rom = CharsetEditor::characterRom(); rom.size() == 4096)
      c64::importRawCharset(cs, c64::Bytes(rom.begin(), rom.begin() + 2048), 0);
    if (suffix == "charscreen") {
      c64::CharScreenProject p;
      p.charset = cs;
      p.background = p.charset.colors.background = 6;
      p.screens[0].cells.assign(40 * 25, c64::makeCell(32, 14));
      if (machine() != c64::MachineType::C64) {
        charsetForMachine(p.charset, machine(), model());
        c64::TextMode mode = c64::TextMode::C64Hires;
        switch (p.charset.mode) {
          case c64::TextCharMode::VIC20:
            mode = c64::TextMode::VIC20_8x8;
            break;
          case c64::TextCharMode::TEDHires:
            mode = c64::TextMode::TEDHires;
            break;
          case c64::TextCharMode::C128VDCHires:
            mode = c64::TextMode::C128VDC_80x25;
            break;
          case c64::TextCharMode::CBM7x0:
            mode = c64::TextMode::CBM7x0_80x25;
            break;
          default:
            break;
        }
        p.mode = p.screens[0].mode = mode;
        p.background = p.charset.colors.background;
        p.multicolor1 = p.charset.colors.multicolor1;
        p.multicolor2 = p.charset.colors.multicolor2;
        // the machine's screen: 22 x 23 on the VIC-20, 80 columns on the PET 8032, CBM 6x0, VDC
        const int cols =
            mode == c64::TextMode::C64Hires ? c64::machines::screenColumns(machine(), model()) : c64::textModeColumns(mode);
        const int rows = mode == c64::TextMode::C64Hires ? 25 : c64::textModeRows(mode);
        c64::resizeScreen(p.screens[0], cols, rows);
        std::fill(p.screens[0].cells.begin(), p.screens[0].cells.end(),
                  c64::makeCell(32, p.charset.chars.empty() ? 1 : p.charset.chars[0].color));
      }
      ok = writeBytesFile(path, p.serialize());
    } else {
      c64::MapProject p;
      p.charset = cs;
      p.background = p.charset.colors.background = 0;
      c64::MapTile empty{"Tile 0", 2, 2, std::vector<c64::MapTileChar>(4, c64::MapTileChar{32, 1})};
      p.tiles.push_back(empty);
      c64::TileMap m;
      m.name = "Map 0";
      m.width = 20;
      m.height = 12;
      m.tiles.assign(20 * 12, 0);
      p.maps.push_back(m);
      ok = writeBytesFile(path, p.serialize());
    }
  } else if (suffix == "bas") {
    ok = writeTextFile(path, templatefolder::source(c64::templates::Kind::BasicFile, machine(), model(), title));
  } else {
    ok = writeTextFile(path, templatefolder::source(c64::templates::Kind::AsmFile, machine(), model(), title));
  }
  if (!ok) {
    if (error) *error = tr("Could not write %1").arg(path);
    return {};
  }
  return path;
}

void MainWindow::onAddFiles() {
  if (!m_project) {
    QMessageBox::information(this, tr("Add Files"), tr("Create or open a project first."));
    return;
  }
  const QStringList files = QFileDialog::getOpenFileNames(
      this, tr("Add Files to Project"), m_baseDir,
      tr("Sources, graphics and disks (*.asm *.s *.inc *.bas *.spriteproject *.charsetproject *.charscreen *.mapproject "
         "*.graphicscreen *.d64 *.g64 *.d71 *.d81 *.t64 *.tap);;All files (*)"));
  for (const auto& f : files) addToProject(QFileInfo(f).absoluteFilePath());
}

bool MainWindow::projectHas(const QString& absolutePath) const {
  if (!m_project) return false;
  for (const auto& el : m_project->elements)
    if (el.type != c64::ElementType::Folder && resolve(el.file) == QDir::cleanPath(absolutePath)) return true;
  return false;
}

void MainWindow::offerProjectForExports(DocumentEditor* editor) {
  editor->hasProject = [this] { return m_project.has_value(); };
  editor->addToProject = [this](const QStringList& paths) {
    for (const QString& p : paths) addToProject(p, false);
  };
}

void MainWindow::addToProject(const QString& absolutePath, bool canBeMain) {
  if (!m_project || projectHas(absolutePath)) return;
  const std::string rel = relativeToProject(absolutePath).toStdString();
  std::vector<std::string> configNames;
  for (const auto& c : m_project->configs) configNames.push_back(c.name);
  c64::ProjectElement el = c64::makeAsmElement(rel, configNames);
  if (isMediaFile(absolutePath)) {
    el.type = c64::ElementType::MediaManager;
    el.assembler = c64::AssemblerType::Auto;
    el.targetType = c64::CompileTarget::None;
  } else if (isGraphicsFile(absolutePath)) {
    const QString suffix = QFileInfo(absolutePath).suffix().toLower();
    el.type = suffix == "spriteproject"    ? c64::ElementType::SpriteSet
              : suffix == "charsetproject" ? c64::ElementType::CharacterSet
              : suffix == "charscreen"     ? c64::ElementType::CharacterScreen
              : suffix == "graphicscreen"  ? c64::ElementType::GraphicScreen
                                           : c64::ElementType::MapEditor;
    el.assembler = c64::AssemblerType::Auto;
    el.targetType = c64::CompileTarget::None;
  } else if (isBasicFile(absolutePath)) {
    el.type = c64::ElementType::BasicSource;
    el.assembler = c64::AssemblerType::Auto;
    el.basicDialect = "BASIC V2";
  } else if (!QStringList{"asm", "s", "inc", "a"}.contains(QFileInfo(absolutePath).suffix().toLower())) {
    el.type = c64::ElementType::BinaryFile;
    el.assembler = c64::AssemblerType::Auto;
    el.targetType = c64::CompileTarget::None;
  }
  m_project->elements.push_back(std::move(el));
  if (canBeMain && m_project->mainDocument.empty() && !isBasicFile(absolutePath) && !isGraphicsFile(absolutePath) &&
      !isMediaFile(absolutePath))
    m_project->mainDocument = rel;
  m_projectDirty = true;
  saveProject();
  refreshTree();
}

void MainWindow::onSetMainDocument() {
  if (!m_project) return;
  QString path;
  if (auto* item = m_tree->currentItem(); item && m_tree->hasFocus()) path = item->data(0, kPathRole).toString();
  if (path.isEmpty())
    if (auto* ed = currentEditor()) path = ed->filePath();
  if (path.isEmpty()) return;
  addToProject(path);   // no-op if already in the project
  m_project->mainDocument = relativeToProject(path).toStdString();
  m_projectDirty = true;
  saveProject();
  refreshTree();
  log(tr("Main document: %1").arg(qs(m_project->mainDocument)));
}

void MainWindow::onOpen() {
  const QString path =
      QFileDialog::getOpenFileName(this, tr("Open Project"), m_baseDir,
                                   tr("Projects (*.c64proj *.c64);;C64Wizard project (*.c64proj);;C64 Studio project (*.c64)"));
  if (!path.isEmpty()) openProjectWindow(path);
}

void MainWindow::onOpenFile() {
  const QString path =
      QFileDialog::getOpenFileName(this, tr("Open File"), m_baseDir,
                                   tr("Sources, graphics and disks (*.asm *.s *.inc *.bas *.spriteproject *.charsetproject "
                                      "*.charscreen *.mapproject *.graphicscreen *.d64 *.g64 *.d71 *.d81 *.t64 *.tap);;"
                                      "All files (*)"));
  if (!path.isEmpty()) openFile(path);
}

void MainWindow::onSaveProjectAs() {
  if (!m_project) return;
  QString suggestion = m_projectPath;
  if (suggestion.isEmpty()) suggestion = QDir(m_baseDir).filePath(qs(m_project->name) + ".c64proj");
  const QString path = QFileDialog::getSaveFileName(this, tr("Save Project"), suggestion, tr("C64Wizard project (*.c64proj)"));
  if (path.isEmpty()) return;
  if (QFileInfo(path).absolutePath() != m_baseDir) log(tr("Note: element paths stay relative to %1").arg(m_baseDir));
  if (!c64::saveProjectFile(*m_project, path.toStdString())) {
    QMessageBox::warning(this, tr("Save failed"), tr("Could not write %1").arg(path));
    return;
  }
  m_projectPath = path;
  log(tr("Saved %1").arg(path));
}

void MainWindow::onExportForeignProject() {
  if (!m_project) return;
  const QString path =
      QFileDialog::getSaveFileName(this, tr("Export C64 Studio Project"), m_baseDir, tr("C64 Studio project (*.c64)"));
  if (path.isEmpty()) return;
  if (!c64::exportForeignProjectFile(*m_project, path.toStdString())) {
    QMessageBox::warning(this, tr("Export failed"), tr("Could not write %1").arg(path));
    return;
  }
  log(tr("Exported %1").arg(path));
}

void MainWindow::refreshTree() {
  m_tree->clear();
  if (!m_project) {
    updateEmptyStates();
    return;
  }
  auto* root = new QTreeWidgetItem(m_tree, {qs(m_project->name)});
  QFont bold = root->font(0);
  bold.setBold(true);
  root->setFont(0, bold);

  std::map<std::vector<std::string>, QTreeWidgetItem*> folders;
  auto parentFor = [&](const std::vector<std::string>& path) -> QTreeWidgetItem* {
    QTreeWidgetItem* parent = root;
    std::vector<std::string> prefix;
    for (const auto& part : path) {
      prefix.push_back(part);
      auto it = folders.find(prefix);
      if (it == folders.end()) it = folders.emplace(prefix, new QTreeWidgetItem(parent, {qs(part)})).first;
      parent = it->second;
    }
    return parent;
  };

  for (const auto& el : m_project->elements) {
    if (el.type == c64::ElementType::Folder) {
      auto path = el.folder;
      path.push_back(el.name);
      parentFor(path);
      continue;
    }
    const QString full = resolve(el.file);
    auto* item = new QTreeWidgetItem(parentFor(el.folder), {QFileInfo(full).fileName()});
    item->setToolTip(0, full);
    item->setData(0, kPathRole, full);
    if (!QFileInfo::exists(full)) item->setForeground(0, Qt::gray);
    if (!m_project->mainDocument.empty() && full == resolve(m_project->mainDocument)) item->setFont(0, bold);
  }
  m_tree->expandAll();
  updateEmptyStates();
}

void MainWindow::updateEmptyStates() {
  if (!m_noProjectHint || !m_noFilesHint) return;   // still being built
  m_noProjectHint->setVisible(!m_project && m_tabs->count() == 0);
  bool files = false;
  if (m_project)
    for (const auto& el : m_project->elements) files |= el.type != c64::ElementType::Folder;
  m_noFilesHint->setVisible(m_project && !files);
  // below the project's own item (and its folders), which stay clickable
  int top = 0;
  for (QTreeWidgetItemIterator it(m_tree); *it; ++it) top = std::max(top, m_tree->visualItemRect(*it).bottom() + 1);
  m_noFilesHint->setTop(top);
  m_noFilesHint->raise();
  m_noProjectHint->raise();
}

// ====================================================================== editing

CodeEditor* MainWindow::currentEditor() const { return qobject_cast<CodeEditor*>(m_tabs->currentWidget()); }

DocumentEditor* MainWindow::currentGraphicsEditor() const { return qobject_cast<DocumentEditor*>(m_tabs->currentWidget()); }

// File path, dirty state and save of any editor tab (code or graphics).
QString MainWindow::tabPath(QWidget* w) {
  if (auto* ed = qobject_cast<CodeEditor*>(w)) return ed->filePath();
  if (auto* g = qobject_cast<DocumentEditor*>(w)) return g->filePath();
  return {};
}

bool MainWindow::tabDirty(QWidget* w) {
  if (auto* ed = qobject_cast<CodeEditor*>(w)) return ed->isDirty();
  if (auto* g = qobject_cast<DocumentEditor*>(w)) return g->isDirty();
  return false;
}

bool MainWindow::saveTab(QWidget* w) {
  bool ok = true;
  if (auto* ed = qobject_cast<CodeEditor*>(w)) {
    m_editTools->formatOnSave(ed);   // Preferences: format assembler sources on save
    ok = ed->saveFile();
  }
  if (auto* g = qobject_cast<DocumentEditor*>(w)) {
    QString error;
    ok = g->save(&error);
    if (!ok) log(error);
  }
  updateTabTitle(w);
  return ok;
}

bool MainWindow::isGraphicsFile(const QString& path) {
  const QString suffix = QFileInfo(path).suffix().toLower();
  return suffix == "spriteproject" || suffix == "charsetproject" || suffix == "charscreen" || suffix == "mapproject" ||
         suffix == "graphicscreen";
}

bool MainWindow::isMediaFile(const QString& path) {
  const QString suffix = QFileInfo(path).suffix().toLower();
  return suffix == "d64" || suffix == "g64" || suffix == "d71" || suffix == "d81" || suffix == "t64" || suffix == "tap";
}

DocumentEditor* MainWindow::openGraphics(const QString& path) {
  const QString clean = QFileInfo(path).absoluteFilePath();
  const QString canonical = QFileInfo(path).canonicalFilePath();
  for (int i = 0; i < m_tabs->count(); ++i) {
    auto* g = qobject_cast<DocumentEditor*>(m_tabs->widget(i));
    if (g && (g->filePath() == clean || (!canonical.isEmpty() && QFileInfo(g->filePath()).canonicalFilePath() == canonical))) {
      m_tabs->setCurrentIndex(i);
      return g;
    }
  }
  DocumentEditor* g = nullptr;
  const QString suffix = QFileInfo(clean).suffix().toLower();
  if (suffix == "spriteproject") g = new SpriteEditor(this);
  else if (suffix == "charsetproject") g = new CharsetEditor(this);
  else if (suffix == "charscreen") g = new CharScreenEditor(this);
  else if (suffix == "mapproject") g = new MapEditor(this);
  else if (suffix == "graphicscreen") {
    auto* b = new BitmapEditor(this);
    connect(b, &BitmapEditor::openRequested, this, [this](const QString& p) {
      if (m_project) addToProject(p);
      openFile(p);
    });
    g = b;
  } else if (isMediaFile(clean)) {
    if (!QFileInfo::exists(clean)) {
      QMessageBox::information(this, tr("Not built yet"),
                               tr("%1 does not exist yet. Build the project (%2) to create it.")
                                   .arg(QFileInfo(clean).fileName(), keybindings::label("actionBuild")));
      return nullptr;
    }
    auto* m = new MediaEditor(this);
    connect(m, &MediaEditor::editBytesRequested, this, [this, m](int row) { openImageEntryBytes(m, row); });
    connect(m, &MediaEditor::runRequested, this, [this, m](const QString& image, const QString& name) {
      if (m->isDirty()) saveTab(m);
      launchVice(name.isEmpty() ? image : image + ":" + name, {});
    });
    connect(m, &MediaEditor::runOnUltimateRequested, this,
            [this, m](const QString& image, const QByteArray& program, const QString& name) {
              if (m->isDirty()) saveTab(m);
              if (program.isEmpty()) mountAndRunOnUltimate(image);
              else runProgramOnUltimate(program, name);
            });
    g = m;
  }
  if (!g) return nullptr;
  connect(g, &DocumentEditor::message, this, &MainWindow::log);
  offerProjectForExports(g);
  g->setMachine(machine(), model());
  // screens, maps and bitmaps have no export file of their own: the project element's target is it
  if (m_project && (suffix == "charscreen" || suffix == "mapproject" || suffix == "graphicscreen"))
    for (const auto& el : m_project->elements)
      if (resolve(el.file) == QDir::cleanPath(clean) && !el.targetFile.empty()) g->setExportTarget(resolve(el.targetFile));
  QString error;
  if (!g->loadFile(clean, &error)) {
    delete g;
    QMessageBox::warning(this, tr("Open failed"), error);
    return nullptr;
  }
  const int idx = m_tabs->addTab(g, QFileInfo(clean).fileName());
  m_tabs->setTabToolTip(idx, clean);
  m_tabs->setCurrentIndex(idx);
  connect(g, &DocumentEditor::dirtyChanged, this, [this, g] { updateTabTitle(g); });
  addLiveBar(g);
  return g;
}

ByteEditor* MainWindow::currentByteEditor() const { return qobject_cast<ByteEditor*>(m_tabs->currentWidget()); }

void MainWindow::addEditorTab(DocumentEditor* g, const QString& title, const QString& tip) {
  connect(g, &DocumentEditor::message, this, &MainWindow::log);
  offerProjectForExports(g);
  const int idx = m_tabs->addTab(g, title);
  m_tabs->setTabToolTip(idx, tip);
  m_tabs->setCurrentIndex(idx);
  connect(g, &DocumentEditor::dirtyChanged, this, [this, g] { updateTabTitle(g); });
  g->setFocus();
}

ByteEditor* MainWindow::openBytes(const QString& path) {
  const QString clean = QFileInfo(path).absoluteFilePath();
  for (int i = 0; i < m_tabs->count(); ++i)
    if (auto* b = qobject_cast<ByteEditor*>(m_tabs->widget(i)); b && b->filePath() == clean) {
      m_tabs->setCurrentIndex(i);
      return b;
    }
  auto* b = new ByteEditor(this);
  QString error;
  if (!b->loadFile(clean, &error)) {
    delete b;
    QMessageBox::warning(this, tr("Open failed"), error);
    return nullptr;
  }
  addEditorTab(b, QFileInfo(clean).fileName(), clean);
  return b;
}

ByteEditor* MainWindow::openImageEntryBytes(MediaEditor* media, int row) {
  const c64::Bytes name = media->entryPetsciiName(row);
  const QString ascii = media->entryName(row);
  const QString title = media->filePath() + "/" + ascii;   // identifies the tab
  for (int i = 0; i < m_tabs->count(); ++i)
    if (auto* b = qobject_cast<ByteEditor*>(m_tabs->widget(i)); b && b->filePath() == title) {
      m_tabs->setCurrentIndex(i);
      return b;
    }
  const auto contents = media->entryData(row);
  if (!contents) {
    log(tr("\"%1\" could not be read").arg(ascii));
    return nullptr;
  }
  auto* b = new ByteEditor(this);
  QPointer<MediaEditor> image(media);
  b->loadBytes(title, QByteArray(reinterpret_cast<const char*>(contents->data()), static_cast<qsizetype>(contents->size())),
               media->entryType(row) == c64::CbmFileType::PRG, [image, name](const QByteArray& data, QString* error) {
                 if (!image) {
                   if (error) *error = tr("The disk image's tab was closed");
                   return false;
                 }
                 return image->replaceEntryData(name, c64::Bytes(data.begin(), data.end()), error);
               });
  addEditorTab(b, QString("%1 (%2)").arg(ascii, QFileInfo(media->filePath()).fileName()),
               tr("%1 in %2; saving writes it into the image (save the image to keep it)").arg(ascii, media->filePath()));
  return b;
}

CodeEditor* MainWindow::openFile(const QString& path) {
  const QString clean = QFileInfo(path).absoluteFilePath();
  // the same file may arrive through another path (Kick Assembler reports /private/var/...
  // for /var/..., symlinked folders): compare canonical paths
  const QString canonical = QFileInfo(path).canonicalFilePath();
  for (int i = 0; i < m_tabs->count(); ++i) {
    auto* ed = qobject_cast<CodeEditor*>(m_tabs->widget(i));
    if (ed && (ed->filePath() == clean || (!canonical.isEmpty() && QFileInfo(ed->filePath()).canonicalFilePath() == canonical))) {
      m_tabs->setCurrentIndex(i);
      return ed;
    }
  }
  const QString suffix = QFileInfo(clean).suffix().toLower();
  if (isGraphicsFile(clean) || isMediaFile(clean)) {
    openGraphics(clean);
    return nullptr;
  }
  if (!QStringList{"asm", "s", "inc", "a", "bas", "txt", "src", "sym", "lib", "md"}.contains(suffix)) {
    openBytes(clean);   // programs, binaries, anything else: the byte editor
    return nullptr;
  }
  auto* ed = new CodeEditor(this);
  ed->contextTools = [this] { return m_editTools->contextActions(); };
  if (!ed->loadFile(clean)) {
    delete ed;
    QMessageBox::warning(this, tr("Open failed"), tr("Could not read %1").arg(clean));
    return nullptr;
  }
  const int idx = m_tabs->addTab(ed, QFileInfo(clean).fileName());
  m_tabs->setTabToolTip(idx, clean);
  m_tabs->setCurrentIndex(idx);
  connect(ed->document(), &QTextDocument::modificationChanged, this, [this, ed] { updateTabTitle(ed); });
  applyBreakpointsToEditor(ed);
  connect(ed, &CodeEditor::breakpointToggled, this, [this, ed](int, bool) { onEditorBreakpointToggled(ed); });
  connect(ed, &CodeEditor::breakpointChanged, this, [this, ed](int) { onEditorBreakpointToggled(ed); });
  connect(ed, &CodeEditor::editBreakpointRequested, this, [this, ed](int line) { editBreakpointAtLine(ed, line); });
  connect(ed, &CodeEditor::runToCursorRequested, this, [this, ed](int line) {
    ed->goToLine(line);
    runToCursor();
  });
  connect(ed, &CodeEditor::addWatchRequested, this, &MainWindow::addWatchFromEditor);
  return ed;
}

void MainWindow::updateTabTitle(QWidget* w) {
  const int idx = m_tabs->indexOf(w);
  if (idx < 0) return;
  QString title = QFileInfo(tabPath(w)).fileName();
  if (tabDirty(w)) title += " •";
  m_tabs->setTabText(idx, title);
}

bool MainWindow::saveAll() {
  collectBreakpointsFromEditors();
  storeBreakpointsInProject();
  bool ok = true;
  for (int i = 0; i < m_tabs->count(); ++i) {
    QWidget* w = m_tabs->widget(i);
    if (tabDirty(w) && !saveTab(w)) {
      ok = false;
      log(tr("Could not save %1").arg(tabPath(w)));
    }
  }
  return ok;
}

bool MainWindow::maybeSaveAll() {
  bool dirty = false;
  for (int i = 0; i < m_tabs->count(); ++i) dirty |= tabDirty(m_tabs->widget(i));
  if (!dirty) return true;
  const auto r = QMessageBox::question(this, tr("Unsaved changes"), tr("Save all changes first?"),
                                       QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel);
  if (r == QMessageBox::Cancel) return false;
  if (r == QMessageBox::Save) return saveAll();
  return true;
}

namespace {
QStringList droppedFiles(const QMimeData* mime) {
  QStringList out;
  if (mime && mime->hasUrls())
    for (const QUrl& u : mime->urls())
      if (u.isLocalFile() && QFileInfo(u.toLocalFile()).isFile()) out << u.toLocalFile();
  return out;
}
}  // namespace

void MainWindow::dragEnterEvent(QDragEnterEvent* event) {
  if (!droppedFiles(event->mimeData()).isEmpty()) event->acceptProposedAction();
}

void MainWindow::dropEvent(QDropEvent* event) {
  const QStringList files = droppedFiles(event->mimeData());
  if (files.isEmpty()) return;
  event->acceptProposedAction();
  for (const QString& f : files) {
    const QString suffix = QFileInfo(f).suffix().toLower();
    if (suffix == "c64proj" || suffix == "c64") openProjectWindow(f);
    else openFile(f);
  }
}

void MainWindow::closeEvent(QCloseEvent* event) {
  if (!maybeSaveAll()) {
    event->ignore();
    return;
  }
  collectBreakpointsFromEditors();
  storeBreakpointsInProject();
  if (m_debug->isActive()) {
    m_debug->stop();
    QElapsedTimer t;
    t.start();
    while (m_debug->isActive() && t.elapsed() < 2000) QApplication::processEvents(QEventLoop::AllEvents, 50);
  }   // if it is still running, the session's destructor stops its process group
  stopC64Debugger();
  setProperty("c64wClosed", true);   // no longer one of windows(), though not deleted yet
  event->accept();
}

// ====================================================================== build & run

QString MainWindow::buildSource() const {
  // a BASIC listing in front is built on its own; otherwise the project's main document
  if (auto* ed = currentEditor(); ed && isBasicFile(ed->filePath())) return ed->filePath();
  if (m_project && !m_project->mainDocument.empty()) return resolve(m_project->mainDocument);
  if (auto* ed = currentEditor()) return ed->filePath();
  return {};
}

void MainWindow::build(std::function<void(bool, const QString&, const QString&)> done) {
  if (m_buildProcess) return;   // already building
  const QString source = buildSource();
  if (source.isEmpty()) {
    const auto r =
        QMessageBox::question(this, tr("Nothing to build"),
                              tr("There is no project or source file open. Create a new project with a starter program?"),
                              QMessageBox::Yes | QMessageBox::No);
    if (r == QMessageBox::Yes) onNewProject();
    return;
  }
  if (!QFileInfo::exists(source)) {
    QMessageBox::warning(this, tr("Build"), tr("The file to build does not exist:\n%1").arg(source));
    return;
  }
  if (isBasicFile(source)) {
    buildBasic(source, std::move(done));
    return;
  }
  if (m_project) {
    for (const auto& el : m_project->elements) {
      if (resolve(el.file) != source) continue;
      if (el.assembler != c64::AssemblerType::KickAssembler && el.assembler != c64::AssemblerType::Auto) {
        const auto r = QMessageBox::question(
            this, tr("Different assembler"),
            tr("%1 is written for %2, but this app builds with Kick Assembler, so it will probably fail.\n\n"
               "Build anyway?")
                .arg(QFileInfo(source).fileName(), qs(c64::toString(el.assembler))),
            QMessageBox::Yes | QMessageBox::No);
        if (r != QMessageBox::Yes) return;
      }
    }
  }
  const ToolPaths tools = ToolPaths::load();
  if (tools.kickAssJar.isEmpty() || !QFileInfo::exists(tools.kickAssJar)) {
    QMessageBox::warning(this, tr("Kick Assembler not found"), tr("Set the location of KickAss.jar in Preferences."));
    PreferencesDialog(this).exec();
    return;
  }
  saveAll();

  const QFileInfo src(source);
  const QString outDir = QDir(src.absolutePath()).filePath("build");
  QDir().mkpath(outDir);

  c64::KickAssBuild b;
  b.java = tools.java.toStdString();
  b.jar = tools.kickAssJar.toStdString();
  b.source = src.absoluteFilePath().toStdString();
  b.outputDir = outDir.toStdString();
  b.asmInfoFile = QDir(outDir).filePath(src.completeBaseName() + ".info").toStdString();
  if (m_project) {
    for (const auto& cfg : m_project->configs)
      if (cfg.name == m_project->currentConfig) b.defines = c64::splitDefines(cfg.defines);
  }
  QFile::remove(qs(b.asmInfoFile));
  QFile::remove(qs(b.programPath()));   // never mistake a stale program for a fresh build

  const auto argv = b.commandLine();
  QStringList args;
  for (std::size_t i = 1; i < argv.size(); ++i) args << qs(argv[i]);

  m_output->clear();
  m_problems->clear();
  for (int i = 0; i < m_tabs->count(); ++i)
    if (auto* ed = qobject_cast<CodeEditor*>(m_tabs->widget(i))) ed->setErrorLines({});
  log(qs(argv[0]) + " " + args.join(' '));
  statusBar()->showMessage(tr("Building %1…").arg(src.fileName()));
  m_buildAction->setEnabled(false);
  m_runAction->setEnabled(false);
  updateUltimateActions();

  m_buildProcess = new QProcess(this);
  m_buildProcess->setWorkingDirectory(src.absolutePath());
  m_buildProcess->setProcessChannelMode(QProcess::MergedChannels);
  connect(m_buildProcess, &QProcess::readyRead, this, [this] {
    m_output->moveCursor(QTextCursor::End);
    m_output->insertPlainText(QString::fromLocal8Bit(m_buildProcess->readAll()));
    m_output->moveCursor(QTextCursor::End);
  });
  auto finish = [this, b, done, srcDir = src.absolutePath(), source](bool started, int exitCode) {
    const QString rest = QString::fromLocal8Bit(m_buildProcess->readAll());
    if (!rest.isEmpty()) m_output->insertPlainText(rest);
    const std::string console = m_output->toPlainText().toStdString();
    m_buildProcess->deleteLater();
    m_buildProcess = nullptr;
    m_buildAction->setEnabled(true);
    m_runAction->setEnabled(true);
    updateUltimateActions();

    std::vector<c64::Diagnostic> diags;
    QFile info(qs(b.asmInfoFile));
    if (info.open(QIODevice::ReadOnly)) diags = c64::parseKickAssAsmInfo(info.readAll().toStdString());
    if (diags.empty()) diags = c64::parseKickAssOutput(console);
    showDiagnostics(diags, srcDir);

    int errors = 0;
    for (const auto& d : diags) errors += d.severity == c64::Diagnostic::Severity::Error;
    bool ok = started && exitCode == 0 && errors == 0 && QFileInfo::exists(qs(b.programPath()));
    if (!started) log(tr("Could not start Java (%1). Check Preferences.").arg(qs(b.java)));
    QString product = qs(b.programPath());
    if (ok) {   // a D64/D81/T64/TAP target: the program (and its extra files) go onto a disk or tape
      QString diskError;
      const QString disk = writeDiskTarget(source, product, &diskError);
      if (!diskError.isEmpty()) {
        log(diskError);
        ok = false;
      } else if (!disk.isEmpty()) {
        product = disk;
      }
    }
    log(ok ? tr("Build succeeded: %1").arg(product) : tr("Build failed."));
    statusBar()->showMessage(ok ? tr("Build succeeded") : tr("Build failed (%n error(s))", nullptr, errors), 5000);
    if (ok) remapBreakpoints(qs(b.debugDumpPath()), qs(b.viceSymbolPath()));
    if (done) done(ok, product, QFileInfo::exists(qs(b.viceSymbolPath())) ? qs(b.viceSymbolPath()) : QString());
  };
  connect(m_buildProcess, &QProcess::finished, this, [finish](int code, QProcess::ExitStatus) { finish(true, code); });
  connect(m_buildProcess, &QProcess::errorOccurred, this, [this, finish](QProcess::ProcessError e) {
    if (e == QProcess::FailedToStart && m_buildProcess) finish(false, -1);
  });
  m_buildProcess->start(qs(argv[0]), args);
}

QString MainWindow::writeDiskTarget(const QString& source, const QString& program, QString* error) {
  if (!m_project) return {};
  const c64::ProjectElement* el = nullptr;
  for (const auto& e : m_project->elements)
    if (resolve(e.file) == QDir::cleanPath(source)) el = &e;
  if (!el) return {};
  const auto type = el->targetType;
  if (type != c64::CompileTarget::D64 && type != c64::CompileTarget::D81 && type != c64::CompileTarget::TAP &&
      type != c64::CompileTarget::T64)
    return {};
  const QString extension = type == c64::CompileTarget::D81   ? ".d81"
                            : type == c64::CompileTarget::TAP ? ".tap"
                            : type == c64::CompileTarget::T64 ? ".t64"
                                                              : ".d64";
  QString target = el->targetFile.empty() ? QString() : resolve(el->targetFile);
  if (target.isEmpty() || QFileInfo(target).suffix().isEmpty())
    target = QDir(QFileInfo(program).absolutePath()).filePath(QFileInfo(program).completeBaseName() + extension);
  const std::string diskName = c64::diskNameForFile(target.toStdString());
  auto read = [](const QString& path, c64::Bytes& out) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return false;
    const QByteArray b = f.readAll();
    out.assign(b.begin(), b.end());
    return true;
  };
  std::vector<c64::DiskFile> files(1);
  files[0].name = diskName;   // the program is named like the disk, so LOAD"*" and RUN start it
  if (!read(program, files[0].contents)) {
    *error = tr("Could not read %1").arg(program);
    return {};
  }
  QStringList names{qs(diskName)};
  for (const auto& extra : el->diskFiles) {
    c64::DiskFile f;
    const QString path = resolve(extra);
    f.name = c64::diskNameForFile(path.toStdString());
    const QString suffix = QFileInfo(path).suffix().toLower();
    if (suffix == "seq") f.name += ",s";
    else if (suffix == "usr") f.name += ",u";
    if (!read(path, f.contents)) {
      *error = tr("The disk needs %1, which does not exist (target.diskFiles in the project)").arg(path);
      return {};
    }
    names << qs(c64::diskNameForFile(path.toStdString()));
    files.push_back(std::move(f));
  }
  std::string why;
  if (type == c64::CompileTarget::TAP || type == c64::CompileTarget::T64) {   // a tape: the files in order
    c64::T64 t64;
    t64.tapeName = diskName;
    for (const auto& f : files) {
      c64::T64Entry e;
      std::string name = f.name;
      e.fileType = c64::CbmFileType::PRG;
      if (name.size() > 2 && (name.ends_with(",s") || name.ends_with(",u"))) {
        e.fileType = name.ends_with(",s") ? c64::CbmFileType::SEQ : c64::CbmFileType::USR;
        name.resize(name.size() - 2);
      }
      e.name = c64::asciiToPetsciiName(name);
      e.data = f.contents;
      if (e.fileType == c64::CbmFileType::PRG) {
        if (auto prg = c64::Prg::parse(f.contents)) {
          e.startAddress = prg->loadAddress;
          e.data = prg->data;
        }
      }
      t64.entries.push_back(std::move(e));
    }
    const c64::Bytes bytes =
        type == c64::CompileTarget::TAP ? c64::encodeTape(c64::tapePrograms(t64)).serialize() : t64.serialize();
    QString writeError;
    if (!writeFileBytes(target, QByteArray(reinterpret_cast<const char*>(bytes.data()), static_cast<qsizetype>(bytes.size())),
                        &writeError)) {
      *error = writeError;
      return {};
    }
    log(tr("Wrote %1 (%2)").arg(target, names.join(", ")));
    refreshTree();
    for (int i = 0; i < m_tabs->count(); ++i)
      if (auto* m = qobject_cast<MediaEditor*>(m_tabs->widget(i));
          m && QFileInfo(m->filePath()).absoluteFilePath() == QFileInfo(target).absoluteFilePath()) {
        if (m->isDirty()) log(tr("%1 is open with unsaved changes; it was not reloaded").arg(QFileInfo(target).fileName()));
        else m->loadFile(m->filePath());
      }
    return target;
  }
  const auto disk = c64::makeDisk(c64::diskFormatForPath(target.toStdString()), diskName, "01", files, &why);
  if (!disk) {
    *error = tr("Could not write the disk %1: %2").arg(target, qs(why));
    return {};
  }
  const c64::Bytes bytes = disk->serialize();
  QString writeError;
  if (!writeFileBytes(target, QByteArray(reinterpret_cast<const char*>(bytes.data()), static_cast<qsizetype>(bytes.size())),
                      &writeError)) {
    *error = writeError;
    return {};
  }
  log(tr("Wrote %1 (%2), %3 blocks free").arg(target, names.join(", ")).arg(disk->freeBlocks()));
  refreshTree();   // the disk may be in the project, shown grey until it existed
  // an open tab of that disk shows the new contents (unless it has unsaved changes)
  for (int i = 0; i < m_tabs->count(); ++i)
    if (auto* m = qobject_cast<MediaEditor*>(m_tabs->widget(i));
        m && QFileInfo(m->filePath()).absoluteFilePath() == QFileInfo(target).absoluteFilePath()) {
      if (m->isDirty()) log(tr("%1 is open with unsaved changes; it was not reloaded").arg(QFileInfo(target).fileName()));
      else m->loadFile(m->filePath());
    }
  return target;
}

void MainWindow::buildBasic(const QString& source, std::function<void(bool, const QString&, const QString&)> done) {
  const ToolPaths tools = ToolPaths::load();
  c64::PetcatBuild b;
  b.petcat = c64::PetcatBuild::petcatNextTo(tools.vice.toStdString());
  b.version = c64::machines::petcatVersion(machine(), model());
  if (machine() != c64::MachineType::C64) b.loadAddress = c64::machines::basicStart(machine(), model());
  if (tools.vice.isEmpty() || !QFileInfo::exists(qs(b.petcat))) {
    QMessageBox::warning(this, tr("petcat not found"),
                         tr("BASIC programs are converted with VICE's petcat tool, which sits next to x64sc. "
                            "Set the location of x64sc in Preferences."));
    return;
  }
  saveAll();
  const QFileInfo src(source);
  const QString outDir = QDir(src.absolutePath()).filePath("build");
  QDir().mkpath(outDir);
  b.source = src.absoluteFilePath().toStdString();
  b.output = QDir(outDir).filePath(src.completeBaseName() + ".prg").toStdString();
  QFile::remove(qs(b.output));

  const auto argv = b.commandLine();
  QStringList args;
  for (std::size_t i = 1; i < argv.size(); ++i) args << qs(argv[i]);
  m_output->clear();
  m_problems->clear();
  for (int i = 0; i < m_tabs->count(); ++i)
    if (auto* ed = qobject_cast<CodeEditor*>(m_tabs->widget(i))) ed->setErrorLines({});
  log(qs(argv[0]) + " " + args.join(' '));
  statusBar()->showMessage(tr("Converting %1…").arg(src.fileName()));

  QProcess p;
  p.setWorkingDirectory(src.absolutePath());
  p.setProcessChannelMode(QProcess::MergedChannels);
  p.start(qs(argv[0]), args);
  const bool started = p.waitForStarted(5000);
  if (started) p.waitForFinished(30000);
  const QString console = QString::fromLocal8Bit(p.readAll());
  if (!console.isEmpty()) log(console.trimmed());

  auto diags = c64::parsePetcatOutput(console.toStdString(), b.source);
  if (!diags.empty()) {
    // map BASIC line numbers to file lines
    std::map<int, int> fileLineFor;
    QFile f(source);
    if (f.open(QIODevice::ReadOnly)) {
      int n = 0;
      static const QRegularExpression lead("^\\s*(\\d+)");
      for (const QString& line : QString::fromUtf8(f.readAll()).split('\n')) {
        ++n;
        const auto m = lead.match(line);
        if (m.hasMatch()) fileLineFor.emplace(m.captured(1).toInt(), n);
      }
    }
    for (auto& d : diags)
      if (d.line == 0 && d.basicLine > 0)
        if (auto it = fileLineFor.find(d.basicLine); it != fileLineFor.end()) d.line = it->second;
  }
  showDiagnostics(diags, src.absolutePath());

  int errors = 0;
  for (const auto& d : diags) errors += d.severity == c64::Diagnostic::Severity::Error;
  bool ok =
      started && p.exitStatus() == QProcess::NormalExit && p.exitCode() == 0 && errors == 0 && QFileInfo(qs(b.output)).size() > 2;
  if (!started) log(tr("Could not start petcat (%1).").arg(qs(b.petcat)));
  QString product = qs(b.output);
  if (ok) {   // a D64/D81/T64/TAP target: the program (and its extra files) go onto a disk or tape
    QString diskError;
    const QString disk = writeDiskTarget(source, product, &diskError);
    if (!diskError.isEmpty()) {
      log(diskError);
      ok = false;
    } else if (!disk.isEmpty()) {
      product = disk;
    }
  }
  log(ok ? tr("Build succeeded: %1").arg(product) : tr("Build failed."));
  statusBar()->showMessage(ok ? tr("Build succeeded") : tr("Build failed"), 5000);
  if (done) done(ok, product, QString());
}

void MainWindow::showDiagnostics(const std::vector<c64::Diagnostic>& diags, const QString& sourceDir) {
  m_problems->clear();
  std::map<QString, QList<int>> errorLines;
  for (const auto& d : diags) {
    QString file = qs(d.file);
    if (file.startsWith("KickAss.jar:")) file.clear();   // built-in include
    if (!file.isEmpty() && QDir::isRelativePath(file)) file = QDir(sourceDir).filePath(file);
    auto* item = new QTreeWidgetItem(m_problems,
                                     {qs(d.message), QFileInfo(file).fileName(), d.line ? QString::number(d.line) : QString()});
    item->setData(0, kPathRole, file);
    item->setData(0, kLineRole, d.line);
    item->setData(0, kColumnRole, d.column);
    item->setToolTip(1, file);
    item->setForeground(0, d.severity == c64::Diagnostic::Severity::Error ? ThemeManager::instance().errorText()
                                                                          : ThemeManager::instance().warningText());
    if (!file.isEmpty() && d.line > 0 && d.severity == c64::Diagnostic::Severity::Error)
      errorLines[QFileInfo(file).absoluteFilePath()].append(d.line);
  }
  for (int i = 0; i < m_tabs->count(); ++i) {
    auto* ed = qobject_cast<CodeEditor*>(m_tabs->widget(i));
    if (!ed) continue;
    auto it = errorLines.find(ed->filePath());
    ed->setErrorLines(it == errorLines.end() ? QList<int>{} : it->second);
  }
  if (!diags.empty()) {
    if (auto* dock = qobject_cast<QDockWidget*>(m_problems->parentWidget())) dock->raise();
    m_problems->setCurrentItem(m_problems->topLevelItem(0));
    jumpToDiagnostic(m_problems->topLevelItem(0));
  }
}

void MainWindow::jumpToDiagnostic(QTreeWidgetItem* item) {
  if (!item) return;
  const QString file = item->data(0, kPathRole).toString();
  if (file.isEmpty()) return;
  if (auto* ed = openFile(file)) {
    ed->goToLine(item->data(0, kLineRole).toInt(), item->data(0, kColumnRole).toInt());
    // errors may come from a file opened only now
    QList<int> lines;
    for (int i = 0; i < m_problems->topLevelItemCount(); ++i) {
      auto* it = m_problems->topLevelItem(i);
      if (QFileInfo(it->data(0, kPathRole).toString()).absoluteFilePath() == ed->filePath())
        lines.append(it->data(0, kLineRole).toInt());
    }
    ed->setErrorLines(lines);
  }
}

void MainWindow::run() {
  if (unsupportedMachine()) {
    runProgram({}, {});   // says why Run is off
    return;
  }
  build([this](bool ok, const QString& program, const QString& symbols) {
    if (!ok) return;
    runProgram(program, symbols);
  });
}

bool MainWindow::runProgram(const QString& program, const QString& symbols) {
  if (unsupportedMachine()) {
    log(tr("Run is off: this project is for the %1, which isn't supported (only machines VICE emulates). Switch it "
           "to the C64 in Project > Project Settings….")
            .arg(qs(c64::machines::displayName(m_project->machine))));
    return false;
  }
  switch (machine()) {
    case c64::MachineType::C64:
      if (model().empty() && ToolPaths::runWith() == ToolPaths::Emulator::C64Debugger)
        return launchC64Debugger(program, symbols, debugDumpFor(program), false);
      return launchVice(program, symbols);
    default:
      return launchVice(program, symbols);
  }
}

QString MainWindow::viceFor(c64::MachineType m) const {
  return ToolPaths::load().emulatorProgram(qs(c64::machines::viceProgram(m, m == machine() ? model() : std::string())));
}

QString MainWindow::debugDumpFor(const QString& program) const {
  const QFileInfo prg(c64::retrodebugger::mediaPath(program.toStdString()).c_str());
  const QString dbg = QDir(prg.absolutePath()).filePath(prg.completeBaseName() + ".dbg");
  return QFileInfo::exists(dbg) && !isBasicFile(buildSource()) ? dbg : QString();
}

bool MainWindow::c64DebuggerRunning() const { return m_c64Debugger && m_c64Debugger->state() != QProcess::NotRunning; }

void MainWindow::stopC64Debugger() {
  if (!c64DebuggerRunning()) return;
  // only what we started: its own process group
  const auto pid = static_cast<pid_t>(m_c64Debugger->processId());
  if (pid > 0) ::kill(-pid, SIGTERM);
  if (!m_c64Debugger->waitForFinished(3000) && pid > 0) ::kill(-pid, SIGKILL);
}

bool MainWindow::launchC64Debugger(const QString& program, const QString& symbols, const QString& debugInfo, bool debugging) {
  const ToolPaths tools = ToolPaths::load();
  const QString exe = c64debugger::executable(tools.c64Debugger);
  if (exe.isEmpty()) {
    QMessageBox::warning(this, tr("C64 65XE NES Debugger not found"),
                         tr("Set the location of C64 65XE NES Debugger (Retro Debugger.app) in Preferences, or choose "
                            "VICE there. You can get it from %1.")
                             .arg(c64debugger::kDownloadUrl));
    return false;
  }
  c64::retrodebugger::Launch l;
  l.program = program.toStdString();
  l.debugInfo = debugInfo.toStdString();
  if (!symbols.isEmpty() && QFileInfo::exists(symbols)) l.symbols = symbols.toStdString();
  // the project's breakpoints, at the addresses the .dbg gives their lines
  if (debugging) {
    std::vector<std::uint16_t> addresses;
    std::optional<c64::DebugInfo> info;
    if (!debugInfo.isEmpty()) info = c64::DebugInfo::loadKickAss(debugInfo.toStdString(), l.symbols);
    for (const auto& bp : breakpointList()) {
      if (!bp.enabled) continue;
      if (bp.isRaster()) {
        continue;   // the C64 Debugger gets address breakpoints only
      } else if (bp.file.isEmpty()) {
        if (bp.address >= 0) addresses.push_back(std::uint16_t(bp.address));
      } else if (info) {
        if (const auto r = info->resolveBreakpoint(bp.file.toStdString(), bp.line))
          addresses.insert(addresses.end(), r->addresses.begin(), r->addresses.end());
      }
    }
    const QFileInfo media(QString::fromStdString(c64::retrodebugger::mediaPath(l.program)));
    const QString bpFile = media.absoluteDir().filePath(media.completeBaseName() + ".breakpoints.txt");
    QSaveFile f(bpFile);
    if (f.open(QIODevice::WriteOnly)) {
      f.write(QByteArray::fromStdString(c64::retrodebugger::breakpointsText(addresses)));
      if (f.commit()) l.breakpoints = bpFile.toStdString();
    }
    if (!addresses.empty()) log(tr("%n breakpoint(s) passed to the debugger.", "", int(addresses.size())));
  }
  const auto argv = c64::retrodebugger::arguments(l);
  if (argv.empty()) {
    log(tr("C64 65XE NES Debugger can't load %1 (it takes PRG, D64/G64, TAP, CRT and VSF files).")
            .arg(QFileInfo(program).fileName()));
    return false;
  }
  QStringList args;
  for (const auto& a : argv) args << qs(a);
  const QString dir = QFileInfo(QString::fromStdString(c64::retrodebugger::mediaPath(l.program))).absolutePath();
  log(tr("Starting C64 65XE NES Debugger: %1 %2").arg(exe, args.join(' ')));
  if (!debugging) {
    const bool ok = startDetached ? startDetached(exe, args, dir) : QProcess::startDetached(exe, args, dir);
    if (!ok) log(tr("Could not start C64 65XE NES Debugger."));
    return ok;
  }
  stopC64Debugger();
  // remote control: its WebSocket server is read from its settings when it starts
  const bool remote = ToolPaths::c64DebuggerRemote();
  if (remote) {
    QString note;
    RetroDebuggerLink::turnServerOn(QString(), &note);
    if (!note.isEmpty()) log(note);
  }
  delete m_c64Debugger;
  m_c64Debugger = new QProcess(this);
  m_c64Debugger->setWorkingDirectory(dir);
  m_c64Debugger->setStandardOutputFile(QProcess::nullDevice());
  m_c64Debugger->setStandardErrorFile(QProcess::nullDevice());
  m_c64Debugger->setChildProcessModifier([] { ::setpgid(0, 0); });
  connect(m_c64Debugger, &QProcess::finished, this, [this] {
    log(tr("C64 65XE NES Debugger closed."));
    if (m_debug->isRetroDebugger()) m_debug->stop();
    onDebugStateChanged(m_debug->state());
  });
  m_c64Debugger->start(exe, args);
  if (!m_c64Debugger->waitForStarted(5000)) {
    log(tr("Could not start C64 65XE NES Debugger (%1).").arg(m_c64Debugger->errorString()));
    return false;
  }
  if (remote) {
    log(tr("Debugging in the C64 65XE NES Debugger: its window and C64Wizard's panels both control it. "
           "Stop Debugging (%1) closes it.")
            .arg(keybindings::label("actionStopDebugging")));
    m_registersDock->show();
    m_memoryDock->show();
    m_watchDock->show();
    m_memoryView->clear();
    m_watchView->clearValues();
    m_disasmView->clear();
    const quint16 port = RetroDebuggerLink::readSettings().port;
    QPointer<QProcess> proc = m_c64Debugger;
    m_debug->attachRetroDebugger(port, program, symbols, debugInfo, breakpointList(), m_watchpoints,
                                 [proc] { return proc && proc->state() != QProcess::NotRunning; });
  } else {
    log(tr("Debugging in the C64 65XE NES Debugger window: step, breakpoints and memory are there. "
           "Stop Debugging (%1) closes it.")
            .arg(keybindings::label("actionStopDebugging")));
  }
  onDebugStateChanged(m_debug->state());
  return true;
}

bool MainWindow::launchVice(const QString& program, const QString& symbols) {
  const ToolPaths tools = ToolPaths::load();
  const QString exe = viceFor(machine());
  if (exe.isEmpty() || !QFileInfo::exists(exe)) {
    QMessageBox::warning(this, tr("VICE not found"),
                         viceProgramName() != "x64sc"
                             ? tr("%1 programs run in VICE's %2, which comes with VICE next to x64sc. Set the "
                                  "location of x64sc in Preferences (or of %2 in Preferences > Machines).")
                                   .arg(qs(c64::machines::displayName(machine())), viceProgramName())
                             : tr("Set the location of x64sc in Preferences."));
    return false;
  }
  c64::ViceLaunch v;
  v.executable = exe.toStdString();
  v.extraArgs = c64::machines::viceArguments(machine(), model());
  v.program = program.toStdString();
  if (!symbols.isEmpty()) v.monitorCommands = symbols.toStdString();
  const auto argv = v.commandLine();
  QStringList args;
  for (std::size_t i = 1; i < argv.size(); ++i) args << qs(argv[i]);
  log(tr("Starting VICE: %1 %2").arg(qs(argv[0]), args.join(' ')));
  (void)tools;
  // "disk.d64:name" autostarts one file of a disk; the folder is the image's
  QString file = program;
  if (const int colon = static_cast<int>(file.lastIndexOf(':')); colon > 0 && !QFileInfo::exists(file)) file = file.left(colon);
  const bool ok = startDetached ? startDetached(qs(argv[0]), args, QFileInfo(file).absolutePath())
                                : QProcess::startDetached(qs(argv[0]), args, QFileInfo(file).absolutePath());
  if (!ok) log(tr("Could not start VICE."));
  return ok;
}

// ====================================================================== debugging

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

namespace {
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

void MainWindow::collectBreakpointsFromEditors() {
  for (int i = 0; i < m_tabs->count(); ++i) {
    auto* ed = qobject_cast<CodeEditor*>(m_tabs->widget(i));
    if (!ed) continue;
    const auto list = fromEditor(ed);
    if (list.isEmpty()) m_breakpoints.remove(ed->filePath());
    else m_breakpoints[ed->filePath()] = list;
  }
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
  m_watchDock->show();
  m_watchDock->raise();
  m_watchView->addWatch(expression);
}

void MainWindow::readMemoryForDocks(quint16 start, quint16 end, std::function<void(const QByteArray&)> done) {
  m_debug->readMemory(start, end, std::move(done));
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
  const auto list = fromEditor(ed);
  if (list.isEmpty()) m_breakpoints.remove(ed->filePath());
  else m_breakpoints[ed->filePath()] = list;
  breakpointsChanged();
}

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
    if (auto loc = info->locationFor(address)) {
      const QString file = qs(loc->file);
      const auto starts = info->addressesFor(loc->file, loc->line);
      if (!file.startsWith("KickAss.jar:") && QFileInfo::exists(file) &&
          std::find(starts.begin(), starts.end(), address) != starts.end()) {
        if (auto* ed = editorFor(file)) {
          ed->toggleBreakpoint(loc->line);
          return;
        }
        auto& list = m_breakpoints[file];
        const auto before = list.size();
        list.removeIf([&](const DebugSession::Breakpoint& b) { return b.line == loc->line; });
        if (list.size() == before) {
          DebugSession::Breakpoint b;
          b.file = file;
          b.line = loc->line;
          list.append(b);
        }
        if (list.isEmpty()) m_breakpoints.remove(file);
        breakpointsChanged();
        return;
      }
    }
  }
  auto& list = m_breakpoints[QString()];
  const auto before = list.size();
  list.removeIf([&](const DebugSession::Breakpoint& b) { return !b.isRaster() && b.address == address; });
  if (list.size() == before) {
    DebugSession::Breakpoint b;
    b.address = address;
    list.append(b);
  }
  if (list.isEmpty()) m_breakpoints.remove(QString());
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
  if (line < 0 || line > 511) return;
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
      m_breakpointsDock->show();
      m_breakpointsDock->raise();
      breakpointsChanged();
      return;
    }
  m_watchpoints.append(wp);
  m_breakpointsDock->show();
  m_breakpointsDock->raise();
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

void MainWindow::runToCursor() {
  CodeEditor* ed = currentEditor();
  if (!ed) return;
  const int line = ed->textCursor().blockNumber() + 1;
  if (m_debug->state() != DebugSession::State::Paused) {
    statusBar()->showMessage(tr("Run to Cursor works while the program is paused (start with %1, stop at a breakpoint).")
                                 .arg(keybindings::label("actionStartDebugging")),
                             5000);
    return;
  }
  if (!m_debug->runToLine(ed->filePath(), line))
    statusBar()->showMessage(tr("No code on or after line %1 to run to.").arg(line), 5000);
}

void MainWindow::showDisassembly(quint16 address) {
  m_disasmDock->show();
  m_disasmDock->raise();
  if (m_debug->state() != DebugSession::State::Paused) return;
  m_disasmView->showAround(
      address, m_debug->pc(), [this](quint16 s, quint16 e, auto done) { readMemoryForDocks(s, e, done); }, m_debug->debugInfo());
}

void MainWindow::showSourceForAddress(quint16 address) {
  const auto* info = m_debug->debugInfo();
  if (!info) return;
  const auto loc = info->locationFor(address);
  if (!loc || qs(loc->file).startsWith("KickAss.jar:") || !QFileInfo::exists(qs(loc->file))) {
    statusBar()->showMessage(tr("No source line for $%1").arg(address, 4, 16, QLatin1Char('0')), 4000);
    return;
  }
  if (auto* ed = openFile(qs(loc->file))) ed->goToLine(loc->line, loc->column);
}

void MainWindow::toggleBreakpointAtCursor() {
  if (auto* ed = currentEditor()) ed->toggleBreakpoint(ed->textCursor().blockNumber() + 1);
}

void MainWindow::showUnresolvedBreakpoints(const QMap<QString, QList<int>>& unresolved) {
  const bool same = unresolved == m_unresolved;
  m_unresolved = unresolved;
  for (int i = 0; i < m_tabs->count(); ++i) {
    auto* ed = qobject_cast<CodeEditor*>(m_tabs->widget(i));
    if (!ed) continue;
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
  if (machine() == c64::MachineType::C64 && model().empty() && ToolPaths::debugWith() == ToolPaths::Emulator::C64Debugger) {
    build([this](bool ok, const QString& program, const QString& symbols) {
      if (ok) launchC64Debugger(program, symbols, debugDumpFor(program), true);
    });
    return;
  }
  build([this](bool ok, const QString& program, const QString& symbols) {
    if (!ok) return;
    const QString vice = viceFor(machine());
    if (vice.isEmpty() || !QFileInfo::exists(vice)) {
      QMessageBox::warning(this, tr("VICE not found"),
                           viceProgramName() != "x64sc"
                               ? tr("%1 programs are debugged in VICE's %2, next to x64sc. Set the location of "
                                    "x64sc in Preferences (or of %2 in Preferences > Machines).")
                                     .arg(qs(c64::machines::displayName(machine())), viceProgramName())
                               : tr("Set the location of x64sc in Preferences."));
      return;
    }
    const QFileInfo prg(program);
    QString dbg = QDir(prg.absolutePath()).filePath(prg.completeBaseName() + ".dbg");
    if (!QFileInfo::exists(dbg) || isBasicFile(buildSource())) dbg.clear();
    m_registersDock->show();
    m_memoryDock->show();
    m_watchDock->show();
    m_memoryView->clear();
    m_watchView->clearValues();
    m_disasmView->clear();
    QStringList extra;
    for (const auto& a : c64::machines::viceArguments(machine(), model())) extra << qs(a);
    m_debug->setExtraArguments(extra);
    const QString source = buildSource();
    if (isBasicFile(source)) {
      QFile f(source);
      const std::string text = f.open(QIODevice::ReadOnly) ? f.readAll().toStdString() : std::string();
      const quint16 lineAddress = c64::machines::basicLineAddress(machine(), model());
      m_debug->setBasicProgram(lineAddress, source, c64::machines::basicLineNumbers(text));
      if (!lineAddress)
        log(tr("Stepping by BASIC line isn't available for %1: its BASIC's line number isn't in CPU memory.")
                .arg(machineTitle()));
    } else {
      m_debug->setBasicProgram(0, {}, {});
    }
    m_debug->start(vice, program, symbols, dbg, breakpointList(), m_watchpoints);
    refreshBreakpointsView();   // hit counts start again
  });
}

void MainWindow::clearExecutionLine() {
  for (int i = 0; i < m_tabs->count(); ++i)
    if (auto* ed = qobject_cast<CodeEditor*>(m_tabs->widget(i))) ed->setExecutionLine(0);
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
      else statusBar()->showMessage(tr("Debugging stopped"), 4000);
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
  if (m_debug->isBasic() && m_debug->basicLine() >= 0) {
    // a BASIC program: show the line BASIC is running
    const int number = m_debug->basicLine();
    const QString file = buildSource();
    int sourceLine = 0;
    if (QFile f(file); f.open(QIODevice::ReadOnly))
      for (const auto& [line, n] : c64::machines::basicLineNumbers(f.readAll().toStdString()))
        if (n == number) sourceLine = line;
    auto reader = [this](quint16 s, quint16 e, auto done) { readMemoryForDocks(s, e, done); };
    m_watchView->refresh(reader, nullptr);
    if (m_disasmDock->isVisible()) m_disasmView->showAround(pc, pc, reader, nullptr);
    if (sourceLine > 0)
      if (auto* ed = openFile(file)) {
        ed->setExecutionLine(sourceLine);
        ed->goToLine(sourceLine);
      }
    statusBar()->showMessage(tr("Paused in BASIC line %1 (the CPU at $%2)").arg(number).arg(pc, 4, 16, QLatin1Char('0')));
    m_registersView->refresh();
    if (m_memoryView->bankBox()->count() <= 1) m_memoryView->updateBanks();
    m_memoryView->refresh();
    return;
  }
  QString where = QString("$%1").arg(pc, 4, 16, QLatin1Char('0')).toUpper();
  const auto* info = m_debug->debugInfo();
  if (info) {
    const auto labels = info->labelsAt(pc);
    if (!labels.empty()) where += " (" + qs(labels.front()) + ")";
  }
  std::optional<c64::SourceLocation> loc;
  if (info) loc = info->locationFor(pc);
  const QString file = loc ? qs(loc->file) : QString();
  const bool hasSource = loc && !file.startsWith("KickAss.jar:") && QFileInfo::exists(file);
  auto reader = [this](quint16 s, quint16 e, auto done) { readMemoryForDocks(s, e, done); };
  m_watchView->refresh(reader, info);
  m_disasmView->setBreakpointAddresses(breakpointAddresses());
  if (!hasSource) {   // no source line here: the disassembly shows where the program is
    m_disasmDock->show();
    m_disasmDock->raise();
  }
  if (m_disasmDock->isVisible()) m_disasmView->showAround(pc, pc, reader, info);
  if (hasSource) {
    if (auto* ed = openFile(file)) {
      ed->setExecutionLine(loc->line);
      ed->goToLine(loc->line, loc->column);
    }
    statusBar()->showMessage(tr("Paused at %1 — %2:%3").arg(where, QFileInfo(file).fileName()).arg(loc->line));
  } else {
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
  m_registersView->refresh();
  if (m_memoryView->bankBox()->count() <= 1) m_memoryView->updateBanks();
  m_memoryView->refresh();
}

// ====================================================================== samples & recent

QString MainWindow::bundledSamplesDir() {
  // inside the app bundle (Contents/Resources/samples), else the source tree it was built from
  const QString bundled = QDir(QCoreApplication::applicationDirPath()).filePath("../Resources/samples");
  if (QFileInfo(bundled).isDir()) return QDir(bundled).canonicalPath();
#ifdef C64W_SOURCE_SAMPLES_DIR
  if (QFileInfo(C64W_SOURCE_SAMPLES_DIR).isDir()) return QDir(C64W_SOURCE_SAMPLES_DIR).canonicalPath();
#endif
  return {};
}

QString MainWindow::samplesHome() {
  const QString overridden = qEnvironmentVariable("C64W_SAMPLES_HOME");   // tests
  if (!overridden.isEmpty()) return overridden;
  return QDir(samplelibrary::folder()).filePath("C64Wizard Samples");
}

bool MainWindow::ensureLibraryChoice() {
  if (samplelibrary::overriddenByEnvironment() || samplelibrary::asked()) return true;
  bool copy = QSettings().value("library/copy", false).toBool();
  QString folder = samplelibrary::folder();
  if (askLibraryChoice) {
    if (!askLibraryChoice(copy, folder)) return false;
  } else {
    samplelibrary::FirstUseDialog dialog(this);
    if (dialog.exec() != QDialog::Accepted) return false;   // asked again next time
    copy = dialog.options()->copy();
    folder = dialog.options()->chosenFolder();
  }
  samplelibrary::save(copy, folder);
  samplelibrary::setAsked();
  return true;
}

QStringList MainWindow::sampleProjectNames() {
  QStringList names;
  const QString dir = bundledSamplesDir();
  if (dir.isEmpty()) return names;
  for (const QString& sub : QDir(dir).entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name))
    if (QFileInfo::exists(QDir(dir).filePath(sub + "/" + sub + ".c64proj"))) names << sub;
  // the debugger demo first: it is the one to start with
  if (names.removeOne("DebugDemo")) names.prepend("DebugDemo");
  return names;
}

namespace {
bool copyTree(const QString& from, const QString& to) {
  if (!QDir().mkpath(to)) return false;
  for (const QFileInfo& fi : QDir(from).entryInfoList(QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot)) {
    if (fi.fileName() == "build") continue;   // build output is recreated
    const QString target = QDir(to).filePath(fi.fileName());
    if (fi.isDir()) {
      if (!copyTree(fi.filePath(), target)) return false;
    } else if (!QFile::copy(fi.filePath(), target)) {
      return false;
    }
  }
  return true;
}
}  // namespace

namespace {
constexpr const char* kSampleStamp = ".c64wizard-sample";   // the bundled version a copy was made from

// relative path -> contents of every file of a sample (build output left out)
void collectTree(const QString& root, const QString& dir, QMap<QString, QByteArray>& out) {
  for (const QFileInfo& fi : QDir(dir).entryInfoList(QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot | QDir::Hidden)) {
    if (fi.fileName() == "build" || fi.fileName() == kSampleStamp || fi.fileName() == ".DS_Store") continue;
    if (fi.isDir()) {
      collectTree(root, fi.filePath(), out);
    } else {
      QFile f(fi.filePath());
      if (f.open(QIODevice::ReadOnly)) out.insert(QDir(root).relativeFilePath(fi.filePath()), f.readAll());
    }
  }
}

QString treeVersion(const QString& dir) {
  QMap<QString, QByteArray> files;
  collectTree(dir, dir, files);
  QCryptographicHash h(QCryptographicHash::Sha1);
  for (auto it = files.cbegin(); it != files.cend(); ++it) {
    h.addData(it.key().toUtf8());
    h.addData(QByteArray(1, '\0'));
    h.addData(it.value());
  }
  return QString::fromLatin1(h.result().toHex());
}

void writeStamp(const QString& dir, const QString& version) {
  QFile f(QDir(dir).filePath(kSampleStamp));
  if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) f.write(version.toLatin1() + "\n");
}

QString readStamp(const QString& dir) {
  QFile f(QDir(dir).filePath(kSampleStamp));
  return f.open(QIODevice::ReadOnly) ? QString::fromLatin1(f.readAll()).trimmed() : QString();
}

// every bundled file is in the copy with the same contents (the copy may have more)
bool copyMatches(const QString& source, const QString& copy) {
  QMap<QString, QByteArray> a, b;
  collectTree(source, source, a);
  collectTree(copy, copy, b);
  for (auto it = a.cbegin(); it != a.cend(); ++it)
    if (!b.contains(it.key()) || b.value(it.key()) != it.value()) return false;
  return true;
}
}  // namespace

QString MainWindow::sampleTreeVersion(const QString& dir) { return treeVersion(dir); }

QString MainWindow::freeOldSampleName(const QString& target, const QDate& date) {
  const QString base = target + "-old-" + date.toString("yyyy-MM-dd");
  QString name = base;
  for (int n = 2; QFileInfo::exists(name); ++n) name = base + "-" + QString::number(n);
  return name;
}

QString MainWindow::openSampleProject(const QString& name) {
  if (!ensureLibraryChoice()) return {};
  if (!samplelibrary::copyEnabled()) {
    // in place: the original in the C64Wizard folder; its build output is gitignored
    const QString proj = QDir(samplelibrary::originalSamplesDir()).filePath(name + "/" + name + ".c64proj");
    if (!QFileInfo::exists(proj)) {
      QMessageBox::warning(this, tr("Open Sample Project"), tr("The %1 sample is missing (%2).").arg(name, proj));
      return {};
    }
    return openProject(proj) ? proj : QString();
  }
  return openBundledCopy(QDir(bundledSamplesDir()).filePath(name), QDir(samplesHome()).filePath(name), name,
                         tr("Open Sample Project"), tr("sample"));
}

QString MainWindow::openTutorialLesson(const tutorials::Tutorial& t, const tutorials::Lesson& l) {
  if (!ensureLibraryChoice()) return {};
  if (!samplelibrary::copyEnabled()) {
    // in place: the lesson in the C64Wizard folder's tutorials/
    const QString proj = QDir(tutorials::lessonOriginal(t, l)).filePath(l.dir + ".c64proj");
    if (!QFileInfo::exists(proj)) {
      QMessageBox::warning(this, t.title, tr("The lesson %1 is missing (%2).").arg(l.dir, proj));
      return {};
    }
    if (!openProject(proj)) return {};
    tutorials::markOpened(t, l);
    return proj;
  }
  // a copy made before the folder's spelling changed ("colour"): it holds the user's work, open it as it is
  if (const QString old = tutorials::oldLessonProject(t, l); !old.isEmpty()) {
    if (!openProject(old)) return {};
    tutorials::markOpened(t, l);
    return old;
  }
  const QString proj = openBundledCopy(tutorials::lessonSource(t, l), tutorials::lessonCopy(t, l), l.dir, t.title, tr("lesson"));
  if (!proj.isEmpty()) tutorials::markOpened(t, l);
  return proj;
}

QString MainWindow::openBundledCopy(const QString& source, const QString& target, const QString& name, const QString& title,
                                    const QString& kind) {
  const QString version = QFileInfo(source).isDir() ? treeVersion(source) : QString();
  bool copyNow = !QFileInfo(target).isDir();
  if (!copyNow && !version.isEmpty() && readStamp(target) != version) {
    // the bundled sample changed since this copy was made (or the copy is from before stamps)
    const QString made = readStamp(target);
    if (copyMatches(source, target)) {
      writeStamp(target, version);
    } else if (!made.isEmpty() && treeVersion(target) == made) {
      // the copy is exactly what was bundled when it was made: nothing of the user's to keep, so
      // it is replaced by the new version without asking (its build output is made again)
      if (!QDir(target).removeRecursively()) {
        QMessageBox::warning(this, title, tr("Could not update %1.").arg(target));
        return {};
      }
      log(tr("Updated the %1 %2 to its latest version").arg(name, kind));
      copyNow = true;
    } else {
      const QString old = freeOldSampleName(target, QDate::currentDate());
      const auto answer = askSampleUpdate ? askSampleUpdate(name, old)
                                          : QMessageBox::question(this, title,
                                                                  tr("The %1 %2 has a newer version.\n\nUpdate to the latest "
                                                                     "version? Your copy will be moved to %3.")
                                                                      .arg(name, kind, QFileInfo(old).fileName()),
                                                                  QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes);
      if (answer == QMessageBox::Yes) {
        if (!QDir().rename(target, old)) {
          QMessageBox::warning(this, title, tr("Could not move %1 to %2.").arg(target, old));
          return {};
        }
        log(tr("Moved your copy of %1 to %2").arg(name, old));
        copyNow = true;
      } else {
        writeStamp(target, version);   // ask again only when the sample changes again
      }
    }
  }
  if (copyNow) {
    if (!QFileInfo(source).isDir() || !copyTree(source, target)) {
      QMessageBox::warning(this, title, tr("Could not copy the %1 %2 to %3.").arg(name, kind, target));
      return {};
    }
    writeStamp(target, version);
    log(tr("Copied the %1 %2 to %3").arg(name, kind, target));
  }
  // otherwise the existing copy is kept: it may hold your own changes
  const QString proj = QDir(target).filePath(name + ".c64proj");
  if (!openProject(proj)) return {};
  return proj;
}

void MainWindow::addRecentProject(const QString& path) {
  QSettings settings;
  QStringList recent = settings.value("recentProjects").toStringList();
  const QString abs = QFileInfo(path).absoluteFilePath();
  recent.removeAll(abs);
  recent.prepend(abs);
  while (recent.size() > 10) recent.removeLast();
  settings.setValue("recentProjects", recent);
}

void MainWindow::fillRecentMenu() {
  m_recentMenu->clear();
  const QStringList recent = QSettings().value("recentProjects").toStringList();
  for (const QString& path : recent) {
    QAction* a = m_recentMenu->addAction(QFileInfo(path).fileName(), this, [this, path] {
      if (!QFileInfo::exists(path)) {
        QMessageBox::warning(this, tr("Open Recent"), tr("%1 no longer exists.").arg(path));
        return;
      }
      openProjectWindow(path);
    });
    a->setToolTip(path);
    a->setStatusTip(path);
    a->setEnabled(QFileInfo::exists(path));
  }
  if (recent.isEmpty()) m_recentMenu->addAction(tr("(none)"))->setEnabled(false);
  m_recentMenu->addSeparator();
  m_recentMenu->addAction(tr("Clear Menu"), this, [] { QSettings().remove("recentProjects"); });
}
