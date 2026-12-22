// The main window's menus and toolbars (see MainWindow.hpp). Every menu command has an objectName
// "action…": Preferences > Keybindings lists it and stores its shortcut under that name.

#include "AppSettings.hpp"
#include "Branding.hpp"
#include "ByteEditor.hpp"
#include "CodeEditor.hpp"
#include "DocumentEditor.hpp"
#include "EditTools.hpp"
#include "FileTypes.hpp"
#include "FindBar.hpp"
#include "FindInProject.hpp"
#include "HelpWindow.hpp"
#include "MainWindow.hpp"
#include "Preferences.hpp"
#include "QtConversions.hpp"
#include "ThemeManager.hpp"
#include "ToolbarIcons.hpp"
#include "Tutorials.hpp"

#include <QActionGroup>
#include <QDir>
#include <QDockWidget>
#include <QFileDialog>
#include <QFileInfo>
#include <QInputDialog>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QStatusBar>
#include <QTabWidget>
#include <QToolBar>
#include <QUndoStack>
#include <QUrl>

namespace {
constexpr QSize kToolbarIconSize(20, 20);   // a little smaller than the style's default
constexpr int kStatusMessageMs = 6000;
constexpr const char* kTutorialKeys[] = {"assembly", "basic"};   // folders of tutorials/
}  // namespace

// ====================================================================== File

void MainWindow::createFileMenu() {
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
  file->addAction(tr("Open File in &Byte Editor…"), this, &MainWindow::onOpenInByteEditor)
      ->setObjectName("actionOpenInByteEditor");
  file->addSeparator();
  file->addAction(tr("&Save"), QKeySequence::Save, this, &MainWindow::onSave)->setObjectName("actionSave");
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
}

void MainWindow::onOpenInByteEditor() {
  const QString path =
      QFileDialog::getOpenFileName(this, tr("Open in Byte Editor"), m_baseDir.isEmpty() ? QDir::homePath() : m_baseDir);
  if (!path.isEmpty()) openBytes(path);
}

void MainWindow::onSave() {
  if (QWidget* w = m_tabs->currentWidget(); w && !tabPath(w).isEmpty()) {
    if (!saveTab(w)) QMessageBox::warning(this, tr("Save failed"), tr("Could not save %1").arg(tabPath(w)));
  }
  if (m_project && (m_projectDirty || m_projectPath.isEmpty())) saveProject();
}

void MainWindow::fillRecentMenu() {
  m_recentMenu->clear();
  const QStringList recent = settings::recentProjects();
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
  m_recentMenu->addAction(tr("Clear Menu"), this, &settings::clearRecentProjects);
}

// ====================================================================== Edit

// Undo, redo, copy and paste go to the editor in front, text or graphics.
void MainWindow::createEditMenu() {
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
  createFindMenu(edit);
  // BASIC and assembler tools: only the ones for the current editor are shown
  m_editTools = new EditTools(this, [this] { return currentEditor(); });
  m_editTools->showStatus = [this](const QString& m) { statusBar()->showMessage(m, kStatusMessageMs); };
  m_editTools->reportProblems = [this](const std::vector<c64::Diagnostic>& d) { showDiagnostics(d, {}); };
  m_editTools->addTo(edit);
  connect(edit, &QMenu::aboutToShow, this, [this, undo, redo, cut] {
    auto* g = currentGraphicsEditor();
    undo->setText(g && g->undoStack()->canUndo() ? tr("&Undo %1").arg(g->undoStack()->undoText()) : tr("&Undo"));
    redo->setText(g && g->undoStack()->canRedo() ? tr("&Redo %1").arg(g->undoStack()->redoText()) : tr("&Redo"));
    cut->setEnabled(currentEditor() != nullptr);
  });
}

void MainWindow::createFindMenu(QMenu* edit) {
  QMenu* find = edit->addMenu(tr("&Find"));
  auto add = [&](const QString& text, const QKeySequence& key, const char* name, auto slot) {
    QAction* a = find->addAction(text, key, this, slot);
    a->setObjectName(name);
    a->setMenuRole(QAction::NoRole);
  };
  add(tr("Find…"), QKeySequence::Find, "actionFind", [this] {
    if (auto* b = currentByteEditor()) b->openFind();
    else showFindBar(false);
  });
  add(tr("Find Next"), QKeySequence::FindNext, "actionFindNext", &MainWindow::onFindNext);
  add(tr("Find Previous"), QKeySequence::FindPrevious, "actionFindPrevious", [this] {
    if (auto* b = currentByteEditor()) b->findPrevious();
    else if (CodeEditor* ed = currentEditor()) ed->findBar()->findPrevious();
  });
  add(tr("Use Selection for Find"), QKeySequence(Qt::CTRL | Qt::Key_E), "actionUseSelectionForFind",
      &MainWindow::onUseSelectionForFind);
  add(tr("Go to Line / Address…"), QKeySequence(Qt::CTRL | Qt::Key_L), "actionGoTo", &MainWindow::onGoTo);
  find->addSeparator();
  add(tr("Replace…"), QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_F), "actionReplace", [this] { showFindBar(true); });
  find->addSeparator();
  add(tr("Find in Project…"), QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_F), "actionFindInProject",
      [this] { showFindInProject(false); });
  add(tr("Replace in Project…"), QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::ALT | Qt::Key_F), "actionReplaceInProject",
      [this] { showFindInProject(true); });
}

void MainWindow::onFindNext() {
  if (auto* b = currentByteEditor()) {
    if (b->findEdit()->text().isEmpty()) b->openFind();
    else b->findNext();
  } else if (CodeEditor* ed = currentEditor()) {
    if (!ed->findBarVisible() && ed->findBar()->query().isEmpty()) showFindBar(false);
    else ed->findBar()->findNext();
  }
}

void MainWindow::onUseSelectionForFind() {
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
}

// Bytes: an address; BASIC: a BASIC line number; other sources: a line of the file.
void MainWindow::onGoTo() {
  if (auto* b = currentByteEditor()) {
    b->goToInteractive();
    return;
  }
  CodeEditor* ed = currentEditor();
  if (!ed) return;
  if (sourceKind(ed->filePath()) == SourceKind::Basic) {
    m_editTools->goToBasicLineInteractive(ed);
    return;
  }
  bool ok = false;
  const int line =
      QInputDialog::getInt(this, tr("Go to Line"), tr("Line:"), ed->textCursor().blockNumber() + 1, 1, ed->blockCount(), 1, &ok);
  if (ok) ed->goToLine(line);
}

// ====================================================================== Project, Build, Debug

void MainWindow::createProjectMenu() {
  QMenu* projectMenu = menuBar()->addMenu(tr("&Project"));
  projectMenu->addAction(tr("&Add Files to Project…"), this, &MainWindow::onAddFiles)->setObjectName("actionAddFilesToProject");
  projectMenu->addAction(tr("Set Current File as &Main Document"), this, &MainWindow::onSetMainDocument)
      ->setObjectName("actionSetMainDocument");
  projectMenu->addSeparator();
  auto* settingsAction = projectMenu->addAction(tr("Project &Settings…"), this, &MainWindow::showProjectSettings);
  settingsAction->setObjectName("actionProjectSettings");
}

QMenu* MainWindow::createBuildMenu() {
  QMenu* buildMenu = menuBar()->addMenu(tr("&Build"));
  m_buildAction = buildMenu->addAction(tr("&Build"), QKeySequence(Qt::CTRL | Qt::Key_B), this, [this] { build(); });
  m_runAction = buildMenu->addAction(tr("Build and &Run"), QKeySequence(Qt::CTRL | Qt::Key_R), this, &MainWindow::run);
  m_buildAction->setObjectName("actionBuild");
  m_runAction->setObjectName("actionBuildAndRun");
  return buildMenu;
}

void MainWindow::createDebugMenu() {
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
}

// ====================================================================== Help

void MainWindow::createHelpMenu() {
  QMenu* help = menuBar()->addMenu(tr("&Help"));
  addWindowMenu(help->menuAction());   // Window: the open project windows (ProjectWindows.cpp)
  QAction* helpAction =
      help->addAction(tr("C64Wizard Help"), this, [this] { help::HelpWindow::showHelp(this, help::contextTopic(this)); });
  helpAction->setObjectName("actionHelp");
  helpAction->setShortcuts({QKeySequence::HelpContents, QKeySequence(Qt::Key_F1)});
  addSamplesMenu(help);
  addTutorialMenus(help);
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
}

void MainWindow::addSamplesMenu(QMenu* help) {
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
}

void MainWindow::addTutorialMenus(QMenu* help) {
  for (const char* key : kTutorialKeys) {
    const tutorials::Tutorial t = tutorials::load(key);
    QMenu* menu = help->addMenu(t.valid() ? t.title : QString(key) + " tutorial");
    menu->setObjectName(QString("menuTutorial_") + key);
    tutorials::fillMenu(menu, t, [this](const tutorials::Tutorial& tt, const tutorials::Lesson& l) {
      if (!ensureLibraryChoice()) return;
      openInWindow([&tt, &l](MainWindow* w) { return !w->openTutorialLesson(tt, l).isEmpty(); });
    });
  }
}

// ====================================================================== View

void MainWindow::createViewMenu() {
  QMenu* view = menuBar()->addMenu(tr("&View"));
  m_minimapAction = view->addAction(tr("Show Minimap"));
  m_minimapAction->setObjectName("actionShowMinimap");
  m_minimapAction->setCheckable(true);
  m_minimapAction->setChecked(settings::minimap());
  connect(m_minimapAction, &QAction::toggled, this, [this](bool on) {
    settings::setMinimap(on);
    applyMinimapSetting();
  });
  addColorSchemeMenu(view);
  view->addSeparator();
  for (QDockWidget* d : {m_projectDock, m_problemsDock, m_outputDock, m_registersDock, m_memoryDock, m_watchDock,
                         m_breakpointsDock, m_disasmDock}) {
    d->toggleViewAction()->setObjectName("actionShow" + d->objectName());
    view->addAction(d->toggleViewAction());
  }
  // a dock opened from the View menu comes to the front of its tab group
  for (QDockWidget* d : findChildren<QDockWidget*>())
    connect(d->toggleViewAction(), &QAction::triggered, d, [d](bool on) {
      if (on) d->raise();
    });
}

// Quick switching; Preferences > Appearance has the rest (custom schemes, font, appearance).
void MainWindow::addColorSchemeMenu(QMenu* view) {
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
}

// ====================================================================== toolbars

void MainWindow::createToolbars(QMenu* buildMenu) {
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
}

void MainWindow::updateShortcutTips() {
  for (QAction* a : {m_debugAction, m_pauseAction, m_stopDebugAction, m_stepOverAction, m_stepIntoAction, m_stepOutAction,
                     m_runToCursorAction, m_toggleBreakpointAction})
    a->setToolTip(a->shortcut().isEmpty()
                      ? QString()   // Qt then shows the text
                      : a->text().remove('&') + " (" + a->shortcut().toString(QKeySequence::NativeText) + ")");
}
