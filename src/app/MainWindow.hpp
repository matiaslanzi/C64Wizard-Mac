#pragma once
// C64Wizard's main window: the project tree, the editor tabs, the docks (output, problems,
// debugger, find, Ultimate, hardware tests), the menus and toolbar, builds, running in VICE or
// Retro Debugger, and the debugger session.

#include "DebugDocks.hpp"
#include "DebugSession.hpp"
#include "NewFile.hpp"
#include "ToolPaths.hpp"

#include "c64core/DebugInfo.hpp"
#include "c64core/Machine.hpp"
#include "c64core/Project.hpp"
#include "c64core/RetroDebugger.hpp"
#include "c64core/Toolchain.hpp"

#include <QFileInfo>
#include <QMainWindow>
#include <QMap>
#include <QSet>
#include <QTabWidget>

#include <functional>
#include <optional>

class QTreeWidget;
class QTreeWidgetItem;
class QPlainTextEdit;
class QProcess;
class QAction;
class CodeEditor;
class DocumentEditor;
class QDockWidget;
class QMenu;
class QLabel;
namespace ultimate {
class Client;
}
class RegistersView;
class MemoryView;
namespace tutorials {
struct Tutorial;
struct Lesson;
}  // namespace tutorials

class MainWindow : public QMainWindow {
  Q_OBJECT
public:
  explicit MainWindow(QWidget* parent = nullptr);
  // Opens a project in this window, replacing the one it had.
  bool openProject(const QString& path);

  // ---- one window per project (ProjectWindows.cpp)
  // Each project opens in a window of its own, so several projects can be open side by side,
  // each with its own tabs, build, emulator and debugger. File > Open Project, Open Recent,
  // New Project, the samples, the tutorials and projects dropped from Finder use these.
  //
  // Opens the project here when this window has none, brings the window that already has it
  // to the front, or else opens it in a new window. Returns that window (null on failure).
  MainWindow* openProjectWindow(const QString& path);
  // A new, empty window (File > New Window), placed a little below and right of this one.
  // It shares this window's test hooks.
  MainWindow* newWindow();
  // Runs open on this window when it has no project, else on a new window. The new window is
  // closed again if open fails, or if another window already had the same project.
  MainWindow* openInWindow(const std::function<bool(MainWindow*)>& open);
  // every main window of the app, in the order they were opened
  static QList<MainWindow*> windows();
  QString projectPath() const { return m_projectPath; }   // empty: no project, or not saved yet
  bool saveProject();   // also remembers which documents are open
  CodeEditor* openFile(const QString& path);   // graphics files open a graphics editor (returns null)
  DocumentEditor* openGraphics(const QString& path);
  // the byte editor: any file, or a file inside a disk / tape image (saved back into it)
  class ByteEditor* openBytes(const QString& path);
  class ByteEditor* openImageEntryBytes(class MediaEditor* media, int row);
  class ByteEditor* currentByteEditor() const;
  // Help > Setup Wizard… (also shown at the first launch when a tool is missing)
  void runSetupWizard();
  // shows or hides every source editor's minimap after the setting changed
  void applyMinimapSetting();
  // after Preferences: the minimap and the BASIC display in every window's editors
  void applyEditorSettings();
  // Edit > Find: the current editor's find bar, and Find / Replace in Project
  CodeEditor* currentEditor() const;
  class EditTools* editTools() const { return m_editTools; }   // Edit menu tools for sources
  void showFindBar(bool replace);
  void showFindInProject(bool replace);
  class FindInProject* findInProject() const { return m_findPanel; }
  // Writes a new file for the project's machine, of the type its extension names (NewFile.hpp).
  // Returns the path, or empty with *error set.
  QString createNewFile(const QString& path, QString* error = nullptr,
                        newfile::CharsetStart start = newfile::CharsetStart::RomUppercase);
  // Starts VICE autostarting program (a .prg, a disk, or "disk.d64:name" for one file of it).
  bool launchVice(const QString& program, const QString& symbols);
  // Starts C64 65XE NES Debugger / Retro Debugger with the program, its Kick Assembler .dbg or
  // VICE labels and the project's breakpoints (for debugging: kept, Stop Debugging ends it; for
  // Run: on its own). False when it isn't set or the program can't be loaded in it.
  bool launchC64Debugger(const QString& program, const QString& symbols, const QString& debugInfo, bool debugging);
  bool c64DebuggerRunning() const;
  QString debugDumpFor(const QString& program) const;   // the build's Kick Assembler .dbg, if any
  void stopC64Debugger();
  // tests: called instead of QProcess::startDetached when set
  std::function<bool(const QString& program, const QStringList& args, const QString& dir)> startDetached;
  // Creates <parent>/<name>/<name>.c64proj with a starter main.asm and opens it (no dialogs).
  // Returns the project path, or empty on failure.
  QString createProject(const QString& name, const QString& parent, c64::MachineType machine = c64::MachineType::C64,
                        const QString& memory = {});
  // The open project's machine (C64 without a project), and its model (machines::models: the
  // VIC-20's memory, the PET 8032 ...).
  c64::MachineType machine() const;
  std::string model() const;
  // Changes the open project's machine (Project > Project Settings… does this). One step,
  // the project is marked changed.
  void setProjectMachine(c64::MachineType machine, const QString& model);
  void showProjectSettings();
  // tests: answers New Project's dialog (false = cancelled); sees Project Settings' dialog
  // before it opens (accept or reject it there to skip exec)
  std::function<bool(QString& name, c64::MachineType& machine, QString& memory)> askNewProject;
  std::function<void(class QDialog*)> projectSettingsHook;
  // ---- a file of the project, from the Project panel's right-click menu (ProjectFiles.cpp)
  // Renames it on disk (same folder, same extension) and in the project, its breakpoints and
  // open tabs. False with *error set when the name can't be used.
  bool renameProjectFile(const QString& path, const QString& newName, QString* error = nullptr);
  // Moves it to the Trash, takes it out of the project and closes its tabs, without asking.
  bool deleteProjectFile(const QString& path, QString* error = nullptr);
  void revealInFinder(const QString& path);
  // tests: called instead of QFile::moveToTrash when set
  std::function<bool(const QString& path)> moveToTrash;
  // Run: the program in the emulator of the project's machine (VICE x64sc or xvic).
  bool runProgram(const QString& program, const QString& symbols);
  // Builds the main document (or the BASIC listing in front); done(ok, program path, VICE
  // symbol path or empty)
  using BuildDone = std::function<void(bool ok, const QString& program, const QString& symbols)>;
  void build(BuildDone done = {});
  // The project's machine is one C64Wizard doesn't support (only machines VICE emulates, such
  // as the MEGA65 or Commander X16 of imported .c64 projects): Run and Debug are off for it.
  bool unsupportedMachine() const;
  // tests: answers "switch this project to the C64?" instead of a message box
  std::function<bool(const QString& machineName)> askSwitchToC64;
  // Opens a sample. Returns the project path or empty. As Preferences > General says
  // (SampleLibrary.hpp): in place, from the C64Wizard folder's samples/, or copied to
  // samplesHome() (C64W_SAMPLES_HOME overrides, for tests) on first use. When the bundled sample
  // has changed since the copy was made, asks whether to update; the old copy is moved to
  // <name>-old-<date>, never deleted.
  QString openSampleProject(const QString& name);
  // The first sample or lesson opened asks once how to open them (samplelibrary::FirstUseDialog);
  // false when the user cancels it. No question when a test's C64W_*_HOME is set.
  bool ensureLibraryChoice();
  // tests: answers that question instead of the dialog (false = Cancel)
  std::function<bool(bool& copy, QString& folder)> askLibraryChoice;
  // tests: answers the update question instead of a message box (QMessageBox::Yes / No)
  std::function<int(const QString& name, const QString& oldPath)> askSampleUpdate;
  static QStringList sampleProjectNames();
  static QString bundledSamplesDir();
  static QString samplesHome();
  // Help > Assembly Tutorial / BASIC Tutorial: opens the lesson project in place, or copies it
  // (as samples are copied) to tutorials::home() and opens the copy. Returns the project path or empty.
  QString openTutorialLesson(const tutorials::Tutorial& t, const tutorials::Lesson& l);
  DebugSession* debugSession() const { return m_debug; }
  WatchView* watchView() const { return m_watchView; }
  BreakpointsView* breakpointsView() const { return m_breakpointsView; }
  DisassemblyView* disassemblyView() const { return m_disasmView; }
  MemoryView* memoryView() const { return m_memoryView; }
  QList<DebugSession::Breakpoint> breakpointList() const;
  const QList<DebugSession::Watchpoint>& watchpoints() const { return m_watchpoints; }
  // Breakpoint editing as the docks and the editor's context menu do it.
  void editBreakpoint(const QString& key, const DebugSession::Breakpoint& changed);
  void removeBreakpoint(const QString& key);
  void toggleAddressBreakpoint(quint16 address);
  // Stops when the raster beam reaches the line (C64, VIC-20, C128, Plus/4).
  void addRasterBreakpoint(int line, const QString& condition = QString());
  bool machineHasRaster() const;
  void addWatchpoint(const DebugSession::Watchpoint& wp);
  void runToCursor();
  void showDisassembly(quint16 address);

  // ---- the Ultimate (Ultimate 64, C64 Ultimate, 1541 Ultimate-II+) through its REST API
  ultimate::Client* ultimateClient() const { return m_ultimate; }
  void applyUltimateSettings();   // after Preferences: host, password, timeout, rate limit
  // Build > Build & Run on Ultimate: builds, then runs the program (or the disk) on the Ultimate.
  void buildAndRunOnUltimate();
  // Runs a built product or any file on the Ultimate: .prg runs, a disk image is mounted (and
  // its first program run, as Preferences > Ultimate says), .crt and .sid run; tapes can't.
  // done(ok) when the Ultimate answered.
  bool runOnUltimate(const QString& path, std::function<void(bool)> done = {});
  // a program's bytes (from the media manager), with the disk it came from mounted when given
  void runProgramOnUltimate(const QByteArray& prg, const QString& name, std::function<void(bool)> done = {});
  void mountAndRunOnUltimate(const QString& image, std::function<void(bool)> done = {});
  void resetUltimate();
  // C64 projects only (not the DTV or SuperCPU models, nor other machines): *why says why not.
  bool ultimateSupported(QString* why = nullptr) const;
  // Writing memory on the Ultimate (memory dock, live editing, typing): asks once per session.
  bool allowUltimateWrites();
  // tests: answers that question instead of a message box
  std::function<bool()> confirmUltimateWrite;
  class UltimatePanel* ultimatePanel() const { return m_ultimatePanel; }
  class HardwareTestsPanel* hardwareTests() const { return m_hwTests; }
  class UltimateWatchPoller* watchPoller() const { return m_watchPoller; }
  QAction* runOnUltimateAction() const { return m_runUltimateAction; }
  QAction* resetUltimateAction() const { return m_resetUltimateAction; }
  void updateUltimateActions();
  void updateShortcutTips();   // the tool tips that show a shortcut (Keybindings.hpp)
  // Live on Ultimate: the bar above a sprite, charset or bitmap editor (C64 projects, shown when
  // an Ultimate is set up)
  void addLiveBar(DocumentEditor* editor);

protected:
  void closeEvent(QCloseEvent* event) override;
  void dragEnterEvent(QDragEnterEvent* event) override;   // files from Finder: open them
  void dropEvent(QDropEvent* event) override;

private:
  // item data of the Project panel and the Problems list
  static constexpr int kPathRole = Qt::UserRole + 1;
  static constexpr int kLineRole = Qt::UserRole + 2;
  static constexpr int kColumnRole = Qt::UserRole + 3;

  // ---- the window's parts, made once by the constructor (MainWindow.cpp, MainWindowMenus.cpp)
  void createTabs();
  void createProjectDock();
  void createOutputDocks();
  void createDebugDocks();
  void createFindDock();
  void createEmptyStateHints();
  QDockWidget* addDock(const QString& title, const QString& name, QWidget* content, Qt::DockWidgetArea area);
  static void showDock(QDockWidget* dock);   // in front of its tab group
  void createFileMenu();
  void createEditMenu();
  void createFindMenu(QMenu* edit);
  void createProjectMenu();
  QMenu* createBuildMenu();
  void createDebugMenu();
  void createHelpMenu();
  void addSamplesMenu(QMenu* help);
  void addTutorialMenus(QMenu* help);
  void createViewMenu();
  void addColorSchemeMenu(QMenu* view);
  void createToolbars(QMenu* buildMenu);
  void setupUltimate(QMenu* buildMenu, class QToolBar* buildToolbar);
  void addWindowMenu(QAction* before);
  void fillRecentMenu();

  // ---- menu commands
  void onNewProject();
  void onNewFile();
  void onOpen();
  void onOpenFile();
  void onOpenInByteEditor();
  void onSave();
  void onSaveProjectAs();
  void onExportForeignProject();
  void onAddFiles();
  void onSetMainDocument();
  void onFindNext();
  void onUseSelectionForFind();
  void onGoTo();

  // ---- project
  bool loadProject(const QString& path);
  void offerSupportedMachine();
  void logForeignAssemblers(bool imported);
  void newBinaryFile(const QString& path);
  // canBeMain: the file becomes the main document of a project that has none (not for exports,
  // which are data for a program).
  void addToProject(const QString& absolutePath, bool canBeMain = true);
  bool projectHas(const QString& absolutePath) const;
  void offerProjectForExports(DocumentEditor* editor);   // "Include the file in the project"
  QString relativeToProject(const QString& absolutePath) const;
  QString resolve(const std::string& projectRelative) const;
  // Copies source to target on first use, brings an outdated copy up to date (asking first when
  // it holds changes), then opens it.
  QString openBundledCopy(const QString& source, const QString& target, const QString& name, const QString& title,
                          const QString& kind);
  bool updateBundledCopy(const QString& source, const QString& target, const QString& name, const QString& title,
                         const QString& kind);
  void refreshTree();
  void showProjectPanelMenu(const QPoint& pos);
  void removeFromProject(const QString& path);   // the file stays on disk
  void askRenameProjectFile(const QString& path);
  void askDeleteProjectFile(const QString& path);
  QList<QWidget*> tabsOf(const QString& path) const;   // every editor of the file, or of a file inside it
  // "Create or load project" over the tabs with no project open, "Create or load files" in the
  // Project panel when the project has no files
  void updateEmptyStates();
  void updateProjectTitle();
  void fillMachineCombos(class QComboBox* machineBox, class QComboBox* modelBox, c64::MachineType current, const QString& model,
                         QLabel* note = nullptr);
  QString emulatorName(c64::MachineType m) const;
  QString machineTitle() const;   // "VIC-20 +8K", "PET 8032", "C64 DTV"; empty for a plain C64

  // ---- editor tabs
  // Every open editor of a type, in tab order.
  template <class Editor>
  QList<Editor*> openTabs() const {
    QList<Editor*> out;
    for (int i = 0; i < m_tabs->count(); ++i)
      if (auto* editor = qobject_cast<Editor*>(m_tabs->widget(i))) out << editor;
    return out;
  }
  // The open editor of a file, null when there is none. The same file may arrive through another
  // path (Kick Assembler reports /private/var/... for /var/..., symlinked folders), so canonical
  // paths are compared too.
  template <class Editor>
  Editor* findTab(const QString& path) const {
    const QString clean = QFileInfo(path).absoluteFilePath();
    const QString canonical = QFileInfo(path).canonicalFilePath();
    for (Editor* editor : openTabs<Editor>())
      if (editor->filePath() == clean || (!canonical.isEmpty() && QFileInfo(editor->filePath()).canonicalFilePath() == canonical))
        return editor;
    return nullptr;
  }
  void addTab(QWidget* editor, const QString& title, const QString& tip);
  void connectDocumentEditor(DocumentEditor* editor);
  DocumentEditor* createGraphicsEditor(const QString& path);
  DocumentEditor* createMediaEditor(const QString& path);
  void addByteEditorTab(class ByteEditor* editor, const QString& title, const QString& tip);
  class ByteEditor* openByteTab(const QString& path);
  void closeTab(int index);
  DocumentEditor* currentGraphicsEditor() const;
  // file path, unsaved changes and saving of any editor tab (code or graphics)
  static QString tabPath(QWidget* tab);
  static bool tabDirty(QWidget* tab);
  bool saveTab(QWidget* tab);
  bool saveAll();
  bool maybeSaveAll();
  void updateTabTitle(QWidget* tab);

  // ---- build
  QString buildSource() const;
  bool confirmAssembler(const QString& source);
  void clearBuildResults();
  void setBuilding(bool on);
  void finishKickAssBuild(const c64::KickAssBuild& build, const QString& source, bool started, int exitCode,
                          const BuildDone& done);
  void buildBasic(const QString& source, const BuildDone& done);
  bool putOnTarget(const QString& source, QString& product);
  // D64/D81/T64/TAP build target of source: writes the program and the element's diskFiles to the
  // image; returns its path (empty when the target is a program, or on error with *error set)
  QString writeImageTarget(const QString& source, const QString& program, QString* error);
  void reloadMediaTabs(const QString& image);
  void showDiagnostics(const std::vector<c64::Diagnostic>& diags, const QString& sourceDir);
  void jumpToDiagnostic(QTreeWidgetItem* item);
  void log(const QString& line);

  // ---- run
  void run();
  bool startProgram(const QString& program, const QStringList& args, const QString& dir);   // on its own
  QString viceFor(c64::MachineType m) const;   // the VICE emulator of the machine and model
  QString findVice();                          // the project's, or empty after saying it is missing
  QString viceProgramName() const { return QString::fromStdString(c64::machines::viceProgram(machine(), model())); }
  bool usesC64Debugger(ToolPaths::Emulator chosen) const;
  QString writeBreakpointsFile(const c64::retrodebugger::Launch& launch);
  bool debugInC64Debugger(const QString& exe, const QStringList& args, const QString& dir, const QString& program,
                          const QString& symbols, const QString& debugInfo);

  // ---- debugging
  void connectDebugger();
  MemoryReader memoryReader();
  void showDebugDocks();
  void startOrContinueDebugging();
  void debugInVice(const QString& program, const QString& symbols);
  void onDebugStateChanged(DebugSession::State state);
  void onStoppedAt(quint16 pc);
  void showStoppedInBasic(quint16 pc);
  void showStoppedInCode(quint16 pc);
  void clearExecutionLine();
  void showSourceForAddress(quint16 address);

  // ---- breakpoints and watches
  void connectWatches();
  void connectBreakpoints();
  void toggleBreakpointAtCursor();
  void toggleInList(const DebugSession::Breakpoint& breakpoint);
  void onEditorBreakpointToggled(CodeEditor* editor);
  void collectBreakpointsFromEditors();
  void collectBreakpointsFrom(CodeEditor* editor);
  void loadBreakpointsFromProject();
  void storeBreakpointsInProject();
  void applyBreakpointsToEditor(CodeEditor* editor);
  void showUnresolvedBreakpoints(const QMap<QString, QList<int>>& unresolved);
  void remapBreakpoints(const QString& debugDumpPath, const QString& symbolsPath);
  void breakpointsChanged();   // store, send to VICE, refresh the docks and markers
  void refreshBreakpointsView();
  QSet<quint16> breakpointAddresses() const;
  CodeEditor* editorFor(const QString& file) const;
  void editBreakpointAtLine(CodeEditor* editor, int line);
  void storeWatchesInProject();
  void addWatchFromEditor(const QString& expression);

  // ---- the Ultimate
  const c64::DebugInfo* currentLabels() const;   // the debugger's, else the last build's
  void logUltimate(const QString& line);

  // the project
  std::optional<c64::Project> m_project;
  QString m_projectPath;   // native project file, empty if imported and not saved yet
  QString m_baseDir;       // folder element paths are relative to
  bool m_projectDirty = false;

  // the window's parts
  QTabWidget* m_tabs = nullptr;
  QTreeWidget* m_tree = nullptr;       // the Project panel
  QTreeWidget* m_problems = nullptr;
  QPlainTextEdit* m_output = nullptr;
  class FindInProject* m_findPanel = nullptr;
  class EditTools* m_editTools = nullptr;
  class EmptyStateLabel* m_noProjectHint = nullptr;
  class EmptyStateLabel* m_noFilesHint = nullptr;
  QDockWidget* m_projectDock = nullptr;
  QDockWidget* m_problemsDock = nullptr;
  QDockWidget* m_outputDock = nullptr;
  QDockWidget* m_findDock = nullptr;
  QDockWidget* m_registersDock = nullptr;
  QDockWidget* m_memoryDock = nullptr;
  QDockWidget* m_watchDock = nullptr;
  QDockWidget* m_breakpointsDock = nullptr;
  QDockWidget* m_disasmDock = nullptr;
  QMenu* m_recentMenu = nullptr;
  QAction* m_minimapAction = nullptr;

  // build and run
  QProcess* m_buildProcess = nullptr;
  QProcess* m_c64Debugger = nullptr;   // started by Start Debugging; its own process group
  std::optional<c64::DebugInfo> m_buildInfo;   // the last build's labels (for the Ultimate's docks)
  QAction* m_buildAction = nullptr;
  QAction* m_runAction = nullptr;

  // debugging
  DebugSession* m_debug = nullptr;
  // absolute file path -> its breakpoints; key "" holds the address breakpoints
  QMap<QString, QList<DebugSession::Breakpoint>> m_breakpoints;
  QList<DebugSession::Watchpoint> m_watchpoints;
  QMap<QString, QList<int>> m_unresolved;   // breakpoints with no code after the last build
  RegistersView* m_registersView = nullptr;
  MemoryView* m_memoryView = nullptr;
  WatchView* m_watchView = nullptr;
  BreakpointsView* m_breakpointsView = nullptr;
  DisassemblyView* m_disasmView = nullptr;
  QAction* m_debugAction = nullptr;   // Start Debugging / Continue (F5)
  QAction* m_pauseAction = nullptr;
  QAction* m_stopDebugAction = nullptr;
  QAction* m_stepIntoAction = nullptr;
  QAction* m_stepOverAction = nullptr;
  QAction* m_stepOutAction = nullptr;
  QAction* m_stepBasicAction = nullptr;
  QAction* m_runToCursorAction = nullptr;
  QAction* m_toggleBreakpointAction = nullptr;

  // the Ultimate
  ultimate::Client* m_ultimate = nullptr;
  bool m_ultimateWritesAllowed = false;
  QLabel* m_ultimateStatus = nullptr;
  class UltimatePanel* m_ultimatePanel = nullptr;
  QDockWidget* m_ultimateDock = nullptr;
  class HardwareTestsPanel* m_hwTests = nullptr;
  QDockWidget* m_hwTestsDock = nullptr;
  QString m_hwTestsFolder;
  class UltimateWatchPoller* m_watchPoller = nullptr;
  QAction* m_runUltimateAction = nullptr;
  QAction* m_resetUltimateAction = nullptr;
};
