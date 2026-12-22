// The main window: its docks, editor area, status and closing (see MainWindow.hpp). The rest of
// the class is split by subject:
//   MainWindowMenus.cpp        menus, toolbars, Open Recent
//   MainWindowProject.cpp      opening, saving and changing a project, the Project panel
//   ProjectWindows.cpp         one window per project, the Window menu
//   ProjectFiles.cpp           Rename, Delete and Open in Finder in the Project panel
//   MainWindowTabs.cpp         the editor tabs
//   MainWindowBuild.cpp        builds, disk and tape targets, the Problems list
//   MainWindowRun.cpp          running in VICE or the C64 65XE NES Debugger
//   MainWindowDebug.cpp        the debugging session
//   MainWindowBreakpoints.cpp  breakpoints, watchpoints and watches
//   MainWindowSamples.cpp      sample projects and tutorial lessons
//   MainWindowUltimate.cpp     the Ultimate

#include "MainWindow.hpp"

#include "AppSettings.hpp"
#include "Branding.hpp"
#include "CodeEditor.hpp"
#include "DebugDocks.hpp"
#include "DebugViews.hpp"
#include "EditTools.hpp"
#include "EmptyStateLabel.hpp"
#include "FileTypes.hpp"
#include "FindBar.hpp"
#include "FindInProject.hpp"
#include "Keybindings.hpp"
#include "QtConversions.hpp"
#include "SetupWizard.hpp"
#include "UiStyle.hpp"

#include <QApplication>
#include <QCloseEvent>
#include <QDir>
#include <QDockWidget>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QHeaderView>
#include <QKeyEvent>
#include <QMenu>
#include <QMimeData>
#include <QPlainTextEdit>
#include <QStatusBar>
#include <QTabWidget>
#include <QTextBlock>
#include <QTreeWidget>
#include <QTreeWidgetItemIterator>
#include <QUrl>

namespace {
constexpr QSize kInitialSize(1300, 850);
constexpr int kDebuggerStopTimeoutMs = 2000;   // when closing the window while debugging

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

QStringList droppedFiles(const QMimeData* mime) {
  QStringList out;
  if (mime && mime->hasUrls())
    for (const QUrl& u : mime->urls())
      if (u.isLocalFile() && QFileInfo(u.toLocalFile()).isFile()) out << u.toLocalFile();
  return out;
}
}  // namespace

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent) {
  setWindowTitle(branding::appName());
  resize(kInitialSize);
  setAcceptDrops(true);

  createTabs();
  createProjectDock();
  createOutputDocks();
  createDebugDocks();
  createFindDock();
  m_outputDock->raise();
  connectDebugger();

  createFileMenu();
  createEditMenu();
  createProjectMenu();
  QMenu* buildMenu = createBuildMenu();
  createDebugMenu();
  createHelpMenu();
  createViewMenu();
  createToolbars(buildMenu);
  onDebugStateChanged(DebugSession::State::Idle);
  createEmptyStateHints();

  // the menus are complete: the user's shortcuts (Preferences > Keybindings)
  keybindings::install(menuBar(), this, [this] {
    updateShortcutTips();
    updateUltimateActions();
  });

  statusBar()->showMessage(tr("Ready. File > New Project (%1) to start.").arg(keybindings::label("actionNewProject")));
}

void MainWindow::log(const QString& line) { m_output->appendPlainText(line); }

// ====================================================================== docks and tabs

QDockWidget* MainWindow::addDock(const QString& title, const QString& name, QWidget* content, Qt::DockWidgetArea area) {
  auto* dock = new QDockWidget(title, this);
  dock->setObjectName(name);
  dock->setWidget(content);
  addDockWidget(area, dock);
  return dock;
}

void MainWindow::showDock(QDockWidget* dock) {
  dock->show();
  dock->raise();
}

void MainWindow::createTabs() {
  m_tabs = new QTabWidget(this);
  m_tabs->setDocumentMode(true);
  m_tabs->setTabsClosable(true);
  m_tabs->setMovable(true);
  setCentralWidget(m_tabs);
  connect(m_tabs, &QTabWidget::currentChanged, this, [this] {
    if (m_editTools) m_editTools->updateVisibility();
    updateEmptyStates();   // the first tab opened, or the last one closed
  });
  connect(m_tabs, &QTabWidget::tabCloseRequested, this, &MainWindow::closeTab);
}

void MainWindow::createProjectDock() {
  m_tree = new QTreeWidget(this);
  m_tree->setHeaderHidden(true);
  m_projectDock = addDock(tr("Project"), "ProjectExplorer", m_tree, Qt::LeftDockWidgetArea);
  connect(m_tree, &QTreeWidget::itemDoubleClicked, this, [this](QTreeWidgetItem* item) {
    const QString path = item->data(0, kPathRole).toString();
    if (!path.isEmpty()) openFile(path);
  });
  // Return / Enter opens too (Qt's item views on macOS only start editing on Return)
  m_tree->installEventFilter(new ReturnActivates(m_tree));
  m_tree->setContextMenuPolicy(Qt::CustomContextMenu);
  connect(m_tree, &QWidget::customContextMenuRequested, this, &MainWindow::showProjectPanelMenu);
}

void MainWindow::showProjectPanelMenu(const QPoint& pos) {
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
}

void MainWindow::createOutputDocks() {
  m_problems = new QTreeWidget(this);
  m_problems->setObjectName("problemsList");
  m_problems->setHeaderLabels({tr("Message"), tr("File"), tr("Line")});
  m_problems->setRootIsDecorated(false);
  m_problems->header()->setSectionResizeMode(0, QHeaderView::Stretch);
  m_problemsDock = addDock(tr("Problems"), "Problems", m_problems, Qt::BottomDockWidgetArea);
  connect(m_problems, &QTreeWidget::itemActivated, this, &MainWindow::jumpToDiagnostic);
  connect(m_problems, &QTreeWidget::itemDoubleClicked, this, &MainWindow::jumpToDiagnostic);

  m_output = new QPlainTextEdit(this);
  m_output->setReadOnly(true);
  m_output->setFont(uistyle::monospace());
  m_outputDock = addDock(tr("Output"), "Output", m_output, Qt::BottomDockWidgetArea);
  tabifyDockWidget(m_problemsDock, m_outputDock);
}

void MainWindow::createDebugDocks() {
  m_debug = new DebugSession(this);
  m_registersView = new RegistersView(m_debug, this);
  m_registersDock = addDock(tr("Registers"), "Registers", m_registersView, Qt::RightDockWidgetArea);
  m_memoryView = new MemoryView(m_debug, this);
  m_memoryDock = addDock(tr("Memory"), "Memory", m_memoryView, Qt::RightDockWidgetArea);
  splitDockWidget(m_registersDock, m_memoryDock, Qt::Vertical);
  m_watchView = new WatchView(this);
  m_watchDock = addDock(tr("Watches"), "Watches", m_watchView, Qt::RightDockWidgetArea);
  splitDockWidget(m_registersDock, m_watchDock, Qt::Vertical);
  m_disasmView = new DisassemblyView(this);
  m_disasmDock = addDock(tr("Disassembly"), "Disassembly", m_disasmView, Qt::RightDockWidgetArea);
  tabifyDockWidget(m_memoryDock, m_disasmDock);
  m_memoryDock->raise();
  m_breakpointsView = new BreakpointsView(this);
  m_breakpointsDock = addDock(tr("Breakpoints"), "Breakpoints", m_breakpointsView, Qt::BottomDockWidgetArea);
  tabifyDockWidget(m_outputDock, m_breakpointsDock);
  for (QDockWidget* dock : {m_registersDock, m_memoryDock, m_watchDock, m_disasmDock}) dock->hide();
}

// Find in Project (Shift+Cmd+F)
void MainWindow::createFindDock() {
  m_findPanel = new FindInProject;
  m_findDock = addDock(tr("Find in Project"), "FindInProjectDock", m_findPanel, Qt::BottomDockWidgetArea);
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
    for (CodeEditor* ed : openTabs<CodeEditor>())
      if (!ed->filePath().isEmpty()) files << ed->filePath();
    return files;
  };
  m_findPanel->currentFolder = [this] {
    if (CodeEditor* ed = currentEditor(); ed && !ed->filePath().isEmpty()) return QFileInfo(ed->filePath()).absolutePath();
    return m_baseDir;
  };
  m_findPanel->openEditor = [this](const QString& path) { return findTab<CodeEditor>(path); };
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
}

void MainWindow::createEmptyStateHints() {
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

// ====================================================================== find, settings, setup

void MainWindow::showFindBar(bool replace) {
  if (CodeEditor* ed = currentEditor()) ed->findBar()->open(replace);
}

void MainWindow::showFindInProject(bool replace) {
  if (CodeEditor* ed = currentEditor()) {
    const QString sel = ed->textCursor().selectedText();
    if (!sel.isEmpty() && !sel.contains(QChar::ParagraphSeparator)) m_findPanel->setQuery(sel);
  }
  m_findPanel->setReplaceMode(replace);
  showDock(m_findDock);
  m_findPanel->focusQuery();
}

void MainWindow::applyMinimapSetting() {
  const bool on = settings::minimap();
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

// ====================================================================== files from Finder, closing

void MainWindow::dragEnterEvent(QDragEnterEvent* event) {
  if (!droppedFiles(event->mimeData()).isEmpty()) event->acceptProposedAction();
}

void MainWindow::dropEvent(QDropEvent* event) {
  const QStringList files = droppedFiles(event->mimeData());
  if (files.isEmpty()) return;
  event->acceptProposedAction();
  for (const QString& f : files) {
    if (filetypes::isProject(f)) openProjectWindow(f);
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
    while (m_debug->isActive() && t.elapsed() < kDebuggerStopTimeoutMs) QApplication::processEvents(QEventLoop::AllEvents, 50);
  }   // if it is still running, the session's destructor stops its process group
  stopC64Debugger();
  setProperty("c64wClosed", true);   // no longer one of windows(), though not deleted yet
  event->accept();
}
