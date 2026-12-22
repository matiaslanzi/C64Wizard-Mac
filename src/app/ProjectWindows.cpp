// One window per project: opening or creating a project while a window already has one opens
// it in a new window, so several projects stay open side by side (see MainWindow.hpp). The
// Window menu, and Project > Open Projects, list every project window.
//
// Each window is a complete MainWindow with its own project, tabs, build process, emulator
// and debugger session (the debugger picks a free monitor port, so two windows can debug at
// the same time). Settings such as tool paths and the recent list are shared.

#include "MainWindow.hpp"

#include <QApplication>
#include <QFileInfo>
#include <QMenu>
#include <QMenuBar>
#include <QPointer>

#include <algorithm>

namespace {
// one spelling of a file's path (symbolic links resolved), to tell whether two windows have the same project
QString samePath(const QString& path) {
  const QString c = QFileInfo(path).canonicalFilePath();
  return c.isEmpty() ? QFileInfo(path).absoluteFilePath() : c;
}
}  // namespace

QList<MainWindow*> MainWindow::windows() {
  QList<MainWindow*> out;
  for (QWidget* w : QApplication::topLevelWidgets())
    if (auto* m = qobject_cast<MainWindow*>(w); m && !m->property("c64wClosed").toBool()) out << m;
  // topLevelWidgets() has no fixed order: sort by when each window was made
  std::sort(out.begin(), out.end(), [](MainWindow* a, MainWindow* b) {
    return a->property("c64wWindowNumber").toInt() < b->property("c64wWindowNumber").toInt();
  });
  return out;
}

MainWindow* MainWindow::newWindow() {
  auto* w = new MainWindow;
  w->setAttribute(Qt::WA_DeleteOnClose);   // the first window is main()'s; the others own themselves
  // tests answer the dialogs through these; a window opened from theirs must too
  w->startDetached = startDetached;
  w->moveToTrash = moveToTrash;
  w->askNewProject = askNewProject;
  w->projectSettingsHook = projectSettingsHook;
  w->askSwitchToC64 = askSwitchToC64;
  w->askSampleUpdate = askSampleUpdate;
  w->askLibraryChoice = askLibraryChoice;
  w->confirmUltimateWrite = confirmUltimateWrite;
  w->resize(size());
  w->move(pos() + QPoint(30, 30));   // cascaded, so both windows can be seen
  w->show();
  w->raise();
  w->activateWindow();
  return w;
}

MainWindow* MainWindow::openInWindow(const std::function<bool(MainWindow*)>& open) {
  MainWindow* target = m_project ? newWindow() : this;
  const bool opened = open(target);
  if (target == this) return opened ? this : nullptr;
  if (!opened) {
    target->close();
    return nullptr;
  }
  // the same project already open in another window: show that one instead of a second copy
  const QString path = target->projectPath();
  if (!path.isEmpty())
    for (MainWindow* w : windows())
      if (w != target && !w->projectPath().isEmpty() && samePath(w->projectPath()) == samePath(path)) {
        target->close();
        w->show();
        w->raise();
        w->activateWindow();
        return w;
      }
  return target;
}

MainWindow* MainWindow::openProjectWindow(const QString& path) {
  const QString wanted = samePath(path);
  for (MainWindow* w : windows())
    if (!w->projectPath().isEmpty() && samePath(w->projectPath()) == wanted) {
      w->show();
      w->raise();
      w->activateWindow();
      return w;
    }
  return openInWindow([path](MainWindow* w) { return w->openProject(path); });
}

void MainWindow::addWindowMenu(QAction* before) {
  static int counter = 0;
  setProperty("c64wWindowNumber", ++counter);

  // one item per window, named after its project, the front one checked
  auto fill = [this](QMenu* menu) {
    int n = 0;
    for (MainWindow* w : windows()) {
      const QString name = w->m_project ? QString::fromStdString(w->m_project->name) : tr("(no project)");
      QPointer<MainWindow> target = w;
      QAction* a = menu->addAction(name, this, [target] {
        if (!target) return;
        target->show();
        target->raise();
        target->activateWindow();
      });
      a->setCheckable(true);
      a->setChecked(w == this);
      a->setToolTip(w->projectPath());
      ++n;
    }
    if (n == 0) menu->addAction(tr("(none)"))->setEnabled(false);
  };

  auto* windowMenu = new QMenu(tr("&Window"), this);
  windowMenu->setObjectName("menuWindow");
  windowMenu->addAction(tr("Minimize"), QKeySequence(Qt::CTRL | Qt::Key_M), this, &QWidget::showMinimized)
      ->setObjectName("actionMinimize");
  windowMenu->addSeparator();
  const int fixed = static_cast<int>(windowMenu->actions().size());   // Minimize and the separator stay
  connect(windowMenu, &QMenu::aboutToShow, this, [fill, windowMenu, fixed] {
    const QList<QAction*> actions = windowMenu->actions();
    for (int i = fixed; i < actions.size(); ++i) {
      windowMenu->removeAction(actions[i]);
      actions[i]->deleteLater();
    }
    fill(windowMenu);
  });
  menuBar()->insertMenu(before, windowMenu);

  // Project > Open Projects: the same list where the project commands are
  for (QAction* a : menuBar()->actions())
    if (a->menu() && a->menu()->title() == tr("&Project")) {
      a->menu()->addSeparator();
      QMenu* projects = a->menu()->addMenu(tr("Open &Projects"));
      projects->setObjectName("menuOpenProjects");
      connect(projects, &QMenu::aboutToShow, this, [fill, projects] {
        projects->clear();
        fill(projects);
      });
    }
}
