// One window per project: opening or creating a project while one is open gives it its own
// window and leaves the first one as it was; the Window menu and Project > Open Projects list
// the open projects.
#include "CodeEditor.hpp"
#include "MainWindow.hpp"

#include "c64core/Machine.hpp"
#include "c64core/ProjectFile.hpp"

#include <QAction>
#include <QApplication>
#include <QDir>
#include <QDockWidget>
#include <QFile>
#include <QInputDialog>
#include <QLabel>
#include <QRegularExpression>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QPointer>
#include <QPushButton>
#include <QSettings>
#include <QTabWidget>
#include <QTemporaryDir>
#include <QTest>
#include <QTimer>
#include <QTreeWidget>

#include <memory>

namespace {
// Saves the window when C64W_SHOTS names a folder (for looking at it by eye).
void shot(QWidget* w, const QString& name) {
  const QString dir = qEnvironmentVariable("C64W_SHOTS");
  if (dir.isEmpty()) return;
  QDir().mkpath(dir);
  w->grab().save(QDir(dir).filePath(name + ".png"));
}

void write(const QString& path, const QByteArray& data) {
  QFile f(path);
  QVERIFY(f.open(QIODevice::WriteOnly) && f.write(data) == data.size());
}

// Right-clicks a file of the Project panel and picks an item of the menu (none for empty);
// returns the items, disabled ones in brackets.
QStringList fileMenu(MainWindow* w, const QString& fileName, const QString& pick = {}) {
  auto* tree = w->findChild<QDockWidget*>("ProjectExplorer")->findChild<QTreeWidget*>();
  const auto found = tree->findItems(fileName, Qt::MatchExactly | Qt::MatchRecursive);
  if (found.isEmpty()) return {"no such file"};
  QStringList items;
  QTimer::singleShot(100, [&] {
    auto* menu = qobject_cast<QMenu*>(QApplication::activePopupWidget());
    if (!menu) return;
    QAction* chosen = nullptr;
    for (QAction* a : menu->actions()) {
      if (a->isSeparator()) continue;
      items << (a->isEnabled() ? a->text() : "[" + a->text() + "]");
      if (a->text() == pick) chosen = a;
    }
    menu->close();
    if (chosen) chosen->trigger();
  });
  emit tree->customContextMenuRequested(tree->visualItemRect(found.first()).center());
  return items;
}
}  // namespace

class WindowsGuiTests : public QObject {
  Q_OBJECT
private slots:
  void initTestCase();
  void init();
  void cleanup();
  void openingAProjectKeepsTheFirstOne();
  void reopeningAnOpenProjectShowsItsWindow();
  void newProjectGetsItsOwnWindow();
  void samplesOpenBesideTheProject();
  void menusListTheOpenProjects();
  void eachWindowHasItsOwnMachine();
  void closingAWindowLeavesTheOthers();
  void closeTabKeepsTheProject();
  void emptyWindowAndProjectHints();
  void projectFileMenu();
  void renameProjectFile();
  void renameRefusesBadNames();
  void deleteProjectFile();

private:
  std::unique_ptr<QTemporaryDir> m_tmp;
  std::unique_ptr<MainWindow> m_w;
  QString m_a, m_b;   // Alpha (C64) and Beta (VIC-20)
  QList<MainWindow*> others() const;
};

void WindowsGuiTests::initTestCase() {
  QCoreApplication::setOrganizationName("C64Wizard");
  QCoreApplication::setApplicationName("C64Wizard Windows Tests");
}

void WindowsGuiTests::init() {
  QSettings().clear();
  QSettings().setValue("setup/done", true);
  m_tmp = std::make_unique<QTemporaryDir>();
  QVERIFY(m_tmp->isValid());
  qputenv("C64W_SAMPLES_HOME", m_tmp->filePath("samples").toLocal8Bit());
  m_w = std::make_unique<MainWindow>();
  m_w->startDetached = [](const QString&, const QStringList&, const QString&) { return true; };
  m_w->show();
  // two projects on disk (createProject opens each in this window, replacing the last)
  m_b = m_w->createProject("Beta", m_tmp->path(), c64::MachineType::VIC20);
  m_a = m_w->createProject("Alpha", m_tmp->path(), c64::MachineType::C64);
  QVERIFY(!m_a.isEmpty() && !m_b.isEmpty());
  QCOMPARE(MainWindow::windows().size(), 1);
}

void WindowsGuiTests::cleanup() {
  for (MainWindow* w : others()) delete w;
  m_w.reset();
  QSettings().clear();
}

QList<MainWindow*> WindowsGuiTests::others() const {
  QList<MainWindow*> out = MainWindow::windows();
  out.removeAll(m_w.get());
  return out;
}

void WindowsGuiTests::openingAProjectKeepsTheFirstOne() {
  CodeEditor* ed = m_w->openFile(QDir(QFileInfo(m_a).path()).filePath("main.asm"));
  QVERIFY(ed);
  MainWindow* second = m_w->openProjectWindow(m_b);
  QVERIFY(second);
  QVERIFY(second != m_w.get());
  QCOMPARE(MainWindow::windows().size(), 2);
  // the first window still has its project and its tab
  QCOMPARE(m_w->projectPath(), m_a);
  QVERIFY(m_w->windowTitle().startsWith("Alpha"));
  QVERIFY(qobject_cast<QTabWidget*>(m_w->centralWidget())->indexOf(ed) >= 0);
  QCOMPARE(second->projectPath(), m_b);
  QVERIFY(second->windowTitle().startsWith("Beta"));
  QVERIFY(second->testAttribute(Qt::WA_DeleteOnClose));
}

void WindowsGuiTests::reopeningAnOpenProjectShowsItsWindow() {
  MainWindow* second = m_w->openProjectWindow(m_b);
  QVERIFY(second);
  QCOMPARE(m_w->openProjectWindow(m_b), second);
  QCOMPARE(second->openProjectWindow(m_a), m_w.get());
  QCOMPARE(MainWindow::windows().size(), 2);
}

void WindowsGuiTests::newProjectGetsItsOwnWindow() {
  // New Project asks for the parent folder in a file dialog, then creates the project in a new
  // window when this one has a project; this is that step without the dialog
  MainWindow* target = m_w->openInWindow(
      [this](MainWindow* w) { return !w->createProject("Gamma", m_tmp->path(), c64::MachineType::C64).isEmpty(); });
  QVERIFY(target && target != m_w.get());
  QCOMPARE(m_w->projectPath(), m_a);
  QVERIFY(target->windowTitle().startsWith("Gamma"));
  QCOMPARE(MainWindow::windows().size(), 2);
}

void WindowsGuiTests::samplesOpenBesideTheProject() {
  QAction* hello = m_w->findChild<QAction*>("actionSampleHelloTest");
  QVERIFY(hello);
  hello->trigger();
  QCOMPARE(MainWindow::windows().size(), 2);
  QCOMPARE(m_w->projectPath(), m_a);
  QVERIFY(others().first()->projectPath().endsWith("HelloTest.c64proj"));
  // the same sample again: no third window
  hello->trigger();
  QCOMPARE(MainWindow::windows().size(), 2);
}

void WindowsGuiTests::menusListTheOpenProjects() {
  MainWindow* second = m_w->openProjectWindow(m_b);
  QVERIFY(second);
  for (const char* name : {"menuWindow", "menuOpenProjects"}) {
    QMenu* menu = m_w->findChild<QMenu*>(name);
    QVERIFY2(menu, name);
    emit menu->aboutToShow();
    QStringList names;
    QAction* checked = nullptr;
    for (QAction* a : menu->actions())
      if (a->isCheckable()) {
        names << a->text();
        if (a->isChecked()) checked = a;
      }
    QCOMPARE(names, (QStringList{"Alpha", "Beta"}));
    QVERIFY(checked && checked->text() == "Alpha");
    emit menu->aboutToShow();   // filled again, not twice
    int n = 0;
    for (QAction* a : menu->actions()) n += a->isCheckable();
    QCOMPARE(n, 2);
  }
}

void WindowsGuiTests::eachWindowHasItsOwnMachine() {
  MainWindow* second = m_w->openProjectWindow(m_b);
  QVERIFY(second);
  QVERIFY(m_w->machine() == c64::MachineType::C64);
  QVERIFY(second->machine() == c64::MachineType::VIC20);
  QVERIFY(m_w->debugSession() != second->debugSession());
}

void WindowsGuiTests::closingAWindowLeavesTheOthers() {
  QPointer<MainWindow> second = m_w->openProjectWindow(m_b);
  QVERIFY(second);
  second->findChild<QAction*>("actionCloseProject")->trigger();
  QTRY_VERIFY(second.isNull());   // deleted on close
  QCOMPARE(m_w->projectPath(), m_a);
  // File > New Window: an empty window, then a project opens in it rather than in a third one
  m_w->findChild<QAction*>("actionNewWindow")->trigger();
  QCOMPARE(MainWindow::windows().size(), 2);
  MainWindow* empty = others().first();
  QVERIFY(empty->projectPath().isEmpty());
  QCOMPARE(empty->openProjectWindow(m_b), empty);
  QCOMPARE(MainWindow::windows().size(), 2);
}

// Cmd+W closes the tab in front and leaves the project open; Shift+Cmd+W is Close Project
void WindowsGuiTests::closeTabKeepsTheProject() {
  QPointer<MainWindow> second = m_w->openProjectWindow(m_b);
  QVERIFY(second);
  auto* tabs = qobject_cast<QTabWidget*>(second->centralWidget());
  QVERIFY(second->openFile(QDir(QFileInfo(m_b).path()).filePath("main.asm")));
  CodeEditor* front = second->openFile(QDir(QFileInfo(m_a).path()).filePath("main.asm"));
  QVERIFY(front);
  QCOMPARE(tabs->count(), 2);
  auto* closeTab = second->findChild<QAction*>("actionCloseTab");
  auto* closeProject = second->findChild<QAction*>("actionCloseProject");
  QVERIFY(closeTab && closeProject);
  QCOMPARE(closeTab->shortcut(), QKeySequence(QKeySequence::Close));
  QCOMPARE(closeProject->shortcut(), QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_W));
  closeTab->trigger();
  QCOMPARE(tabs->count(), 1);
  QCOMPARE(tabs->indexOf(front), -1);
  closeTab->trigger();
  QCOMPARE(tabs->count(), 0);
  closeTab->trigger();   // no tabs left: the project stays
  QTest::qWait(50);
  QVERIFY(second && second->isVisible());
  QCOMPARE(second->projectPath(), m_b);
  // an empty window has nothing else to close
  QPointer<MainWindow> empty = m_w->newWindow();
  empty->findChild<QAction*>("actionCloseTab")->trigger();
  QTRY_VERIFY(empty.isNull());
}

// "Create or load project" over the tabs of a window without a project, "Create or load files"
// in the Project panel of a project without files
void WindowsGuiTests::emptyWindowAndProjectHints() {
  auto hint = [](MainWindow* w, const char* name) { return w->findChild<QLabel*>(name); };
  MainWindow* empty = m_w->newWindow();
  QLabel* noProject = hint(empty, "noProjectHint");
  QLabel* noFiles = hint(empty, "noFilesHint");
  QVERIFY(noProject && noFiles);
  QCOMPARE(noProject->text().remove(QRegularExpression("<[^>]*>")), QString("Create or load project"));
  QCOMPARE(noFiles->text().remove(QRegularExpression("<[^>]*>")), QString("Create or load files"));
  QVERIFY(noProject->isVisibleTo(empty));
  QVERIFY(!noFiles->isVisibleTo(empty));
  // a loose file covers it; closing it brings the hint back
  QVERIFY(empty->openFile(QDir(QFileInfo(m_a).path()).filePath("main.asm")));
  QVERIFY(!noProject->isVisibleTo(empty));
  auto* tabs = qobject_cast<QTabWidget*>(empty->centralWidget());
  emit tabs->tabCloseRequested(0);
  QVERIFY(noProject->isVisibleTo(empty));
  shot(empty, "no-project");

  // a project with files: no hints
  QVERIFY(!hint(m_w.get(), "noProjectHint")->isVisibleTo(m_w.get()));
  QVERIFY(!hint(m_w.get(), "noFilesHint")->isVisibleTo(m_w.get()));

  // a project without files: the files hint, below the project's own item
  const QString dir = m_tmp->filePath("Empty");
  QVERIFY(QDir().mkpath(dir));
  const QString proj = QDir(dir).filePath("Empty.c64proj");
  QVERIFY(c64::saveProjectFile(c64::Project::createDefault("Empty"), proj.toStdString()));
  QCOMPARE(empty->openProjectWindow(proj), empty);   // the empty window takes it
  QVERIFY(!noProject->isVisibleTo(empty));
  QVERIFY(noFiles->isVisibleTo(empty));
  QVERIFY(noFiles->geometry().top() > 0);
  shot(empty, "no-files");
}

// The right-click menu of a file in the Project panel
void WindowsGuiTests::projectFileMenu() {
  const QString main = QDir(QFileInfo(m_a).path()).filePath("main.asm");
  QStringList started;
  m_w->startDetached = [&](const QString& program, const QStringList& args, const QString&) {
    started = QStringList{program} + args;
    return true;
  };
  QCOMPARE(fileMenu(m_w.get(), "main.asm", "Open in Finder"),
           (QStringList{"Open", "Open With", "Set as Main Document", "Open in Finder", "Rename…", "Remove from Project",
                        "Delete…", "New File…", "Add Files…"}));
  QCOMPARE(started, (QStringList{"/usr/bin/open", "-R", main}));
  // a file that isn't on disk can only be taken out of the project
  QVERIFY(QFile::remove(main));
  const QStringList gone = fileMenu(m_w.get(), "main.asm", "Remove from Project");
  QVERIFY(gone.contains("[Open in Finder]") && gone.contains("[Rename…]") && gone.contains("[Delete…]"));
  QVERIFY(c64::loadProjectFile(m_a.toStdString()).project->elements.empty());
}

// Rename: the file, the project, the main document, the breakpoints and the open tab, whose
// unsaved text then goes to the new file
void WindowsGuiTests::renameProjectFile() {
  const QDir dir(QFileInfo(m_a).path());
  CodeEditor* ed = m_w->openFile(dir.filePath("main.asm"));
  QVERIFY(ed);
  ed->setBreakpoints({{3, true, "A == 1", 0}});
  ed->insertPlainText("// unsaved\n");
  QTimer::singleShot(400, [&] {
    auto* dialog = qobject_cast<QInputDialog*>(QApplication::activeModalWidget());
    QVERIFY(dialog);
    QCOMPARE(dialog->textValue(), QString("main.asm"));
    shot(dialog, "rename");
    dialog->setTextValue("game");   // the extension is added
    dialog->accept();
  });
  fileMenu(m_w.get(), "main.asm", "Rename…");
  QVERIFY(!QFile::exists(dir.filePath("main.asm")));
  QVERIFY(QFile::exists(dir.filePath("game.asm")));
  QCOMPARE(ed->filePath(), dir.filePath("game.asm"));
  QVERIFY(ed->isDirty());
  auto* tabs = qobject_cast<QTabWidget*>(m_w->centralWidget());
  QVERIFY(tabs->tabText(tabs->indexOf(ed)).startsWith("game.asm"));
  const auto saved = c64::loadProjectFile(m_a.toStdString()).project;
  QVERIFY(saved);
  QCOMPARE(saved->elements.size(), size_t(1));
  QCOMPARE(saved->elements[0].file, std::string("game.asm"));
  QCOMPARE(saved->elements[0].name, std::string("game.asm"));
  QVERIFY(saved->elements[0].open);
  QCOMPARE(saved->mainDocument, std::string("game.asm"));
  QCOMPARE(saved->breakpoints.size(), size_t(1));
  QCOMPARE(saved->breakpoints[0].file, std::string("game.asm"));
  QCOMPARE(saved->breakpoints[0].condition, std::string("A == 1"));
  m_w->findChild<QAction*>("actionSave")->trigger();
  QVERIFY(!QFile::exists(dir.filePath("main.asm")));   // not written under the old name again
  QFile f(dir.filePath("game.asm"));
  QVERIFY(f.open(QIODevice::ReadOnly) && f.readAll().contains("// unsaved"));
  // only the case changes
  QVERIFY(m_w->renameProjectFile(dir.filePath("game.asm"), "Game.asm"));
  QCOMPARE(dir.entryList({"*.asm"}, QDir::Files), QStringList{"Game.asm"});
}

void WindowsGuiTests::renameRefusesBadNames() {
  const QDir dir(QFileInfo(m_a).path());
  write(dir.filePath("other.asm"), "other");
  for (const char* name : {"", "  ", "a/b.asm", "a:b.asm", ".asm", "main.bas", "other.asm", "other"}) {
    QString error;
    QVERIFY2(!m_w->renameProjectFile(dir.filePath("main.asm"), name, &error), name);
    QVERIFY2(!error.isEmpty(), name);
  }
  QVERIFY(QFile::exists(dir.filePath("main.asm")));
  QFile other(dir.filePath("other.asm"));
  QVERIFY(other.open(QIODevice::ReadOnly));
  QCOMPARE(other.readAll(), QByteArray("other"));
}

// Delete: asks, then the file goes to the Trash (here a folder) and out of the project
void WindowsGuiTests::deleteProjectFile() {
  const QString main = QDir(QFileInfo(m_a).path()).filePath("main.asm");
  const QString trashed = m_tmp->filePath("trashed.asm");
  bool works = false;
  m_w->moveToTrash = [&](const QString& path) { return works && QFile::rename(path, trashed); };
  CodeEditor* ed = m_w->openFile(main);
  QVERIFY(ed);
  ed->setBreakpoints({{3, true, "", 0}});
  auto* tabs = qobject_cast<QTabWidget*>(m_w->centralWidget());
  const auto answer = [this](bool yes) {
    QTimer::singleShot(400, [yes] {
      auto* box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget());
      QVERIFY(box);
      shot(box, "delete");
      for (QAbstractButton* b : box->buttons())
        if ((box->buttonRole(b) == QMessageBox::DestructiveRole) == yes) {
          b->click();
          return;
        }
    });
    fileMenu(m_w.get(), "main.asm", "Delete…");
  };
  answer(false);   // Cancel
  QVERIFY(QFile::exists(main));
  QCOMPARE(tabs->count(), 1);
  // no Trash: nothing changes
  QString error;
  QVERIFY(!m_w->deleteProjectFile(main, &error) && !error.isEmpty());
  QCOMPARE(tabs->count(), 1);
  QCOMPARE(c64::loadProjectFile(m_a.toStdString()).project->elements.size(), size_t(1));
  works = true;
  answer(true);
  QVERIFY(!QFile::exists(main) && QFile::exists(trashed));
  QCOMPARE(tabs->count(), 0);
  const auto saved = c64::loadProjectFile(m_a.toStdString()).project;
  QVERIFY(saved && saved->elements.empty() && saved->mainDocument.empty() && saved->breakpoints.empty());
}

QTEST_MAIN(WindowsGuiTests)
#include "test_windows_gui.moc"
