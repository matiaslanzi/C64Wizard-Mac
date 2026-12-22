// One window per project: opening or creating a project while one is open gives it its own
// window and leaves the first one as it was; the Window menu and Project > Open Projects list
// the open projects.
#include "CodeEditor.hpp"
#include "MainWindow.hpp"

#include "c64core/Machine.hpp"
#include "c64core/ProjectFile.hpp"

#include <QAction>
#include <QDir>
#include <QLabel>
#include <QRegularExpression>
#include <QMenu>
#include <QMenuBar>
#include <QPointer>
#include <QSettings>
#include <QTabWidget>
#include <QTemporaryDir>
#include <QTest>

#include <memory>

namespace {
// Saves the window when C64W_SHOTS names a folder (for looking at it by eye).
void shot(QWidget* w, const QString& name) {
  const QString dir = qEnvironmentVariable("C64W_SHOTS");
  if (dir.isEmpty()) return;
  QDir().mkpath(dir);
  w->grab().save(QDir(dir).filePath(name + ".png"));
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

QTEST_MAIN(WindowsGuiTests)
#include "test_windows_gui.moc"
