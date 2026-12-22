// What the Project panel's right-click menu does to a file of the project: Open in Finder,
// Rename, Remove from Project and Delete (see MainWindow.hpp).
//
// Rename and Delete change the file on disk and everything that names it: the project's
// elements and main document, breakpoints and open tabs. A renamed file's tab stays open with
// its unsaved changes; a deleted file goes to the Trash, so it can be put back.

#include "MainWindow.hpp"

#include "CodeEditor.hpp"
#include "DocumentEditor.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QInputDialog>
#include <QLineEdit>
#include <QMessageBox>
#include <QProcess>
#include <QPushButton>
#include <QTabWidget>
#include <QTimer>

#include <filesystem>

namespace {
bool sameFile(const QString& a, const QString& b) {
  if (a == b) return true;
  std::error_code ec;
  return std::filesystem::equivalent(a.toStdString(), b.toStdString(), ec) && !ec;
}
}  // namespace

void MainWindow::revealInFinder(const QString& path) {
  const QStringList args{"-R", path};   // opens the folder with the file selected
  const QString dir = QFileInfo(path).absolutePath();
  const bool ok = startDetached ? startDetached("/usr/bin/open", args, dir) : QProcess::startDetached("/usr/bin/open", args, dir);
  if (!ok) log(tr("Could not show %1 in Finder.").arg(path));
}

QList<QWidget*> MainWindow::tabsOf(const QString& path) const {
  QList<QWidget*> out;
  for (int i = 0; i < m_tabs->count(); ++i) {
    QWidget* w = m_tabs->widget(i);
    const QString p = tabPath(w);
    // a file inside a disk or tape image has the image's path in front of its own name
    if (!p.isEmpty() && (sameFile(p, path) || p.startsWith(path + "/"))) out << w;
  }
  return out;
}

void MainWindow::removeFromProject(const QString& path) {
  if (!m_project) return;
  auto& els = m_project->elements;
  for (auto it = els.begin(); it != els.end(); ++it)
    if (it->type != c64::ElementType::Folder && resolve(it->file) == path) {
      els.erase(it);
      break;
    }
  if (!m_project->mainDocument.empty() && resolve(m_project->mainDocument) == path) m_project->mainDocument.clear();
  m_projectDirty = true;
  saveProject();
  refreshTree();
}

// ---------------------------------------------------------------------- rename

bool MainWindow::renameProjectFile(const QString& path, const QString& newName, QString* error) {
  const auto fail = [error](const QString& why) {
    if (error) *error = why;
    return false;
  };
  if (!m_project) return fail(tr("No project is open."));
  const QFileInfo info(path);
  QString name = newName.trimmed();
  if (name.isEmpty() || name.startsWith('.') || name.contains('/') || name.contains(':'))
    return fail(tr("A file name can't be empty, start with a dot, or contain / or :"));
  // The extension decides the editor and how the file is built, so it stays.
  if (const QString suffix = info.suffix(); !suffix.isEmpty()) {
    if (!name.contains('.')) name += "." + suffix;
    if (QFileInfo(name).suffix().compare(suffix, Qt::CaseInsensitive) != 0)
      return fail(tr("Keep the .%1 extension: it tells C64Wizard what kind of file this is.").arg(suffix));
  }
  if (name == info.fileName()) return true;
  const QString target = QDir::cleanPath(info.dir().filePath(name));
  // main.asm -> Main.asm finds the file itself on a disk that ignores case
  const bool onlyCase = name.compare(info.fileName(), Qt::CaseInsensitive) == 0 && sameFile(path, target);
  if (!onlyCase && (QFileInfo::exists(target) || QFileInfo(target).isSymLink()))
    return fail(tr("There is already a file named %1 in this folder.").arg(name));
  for (const auto& el : m_project->elements)   // even one that isn't on disk
    if (!onlyCase && el.type != c64::ElementType::Folder && resolve(el.file) == target)
      return fail(tr("The project already has a file named %1 in this folder.").arg(name));

  collectBreakpointsFromEditors();
  const QList<QWidget*> tabs = tabsOf(path);   // while the old name still exists
  QStringList breakpointFiles;
  for (const QString& file : m_breakpoints.keys())
    if (!file.isEmpty() && sameFile(file, path)) breakpointFiles << file;
  QFile file(path);
  if (!file.rename(target)) return fail(tr("Could not rename %1: %2").arg(info.fileName(), file.errorString()));

  // the project
  const std::string rel = relativeToProject(target).toStdString();
  const auto follow = [&](std::string& s) {
    if (!s.empty() && resolve(s) == path) s = rel;
  };
  for (auto& el : m_project->elements) {
    if (el.type != c64::ElementType::Folder && resolve(el.file) == path) {
      if (el.name == info.fileName().toStdString()) el.name = name.toStdString();
      el.file = rel;
    }
    for (auto& f : el.diskFiles) follow(f);
    for (auto& d : el.dependencies)
      if (d.project.empty()) follow(d.file);
    for (auto& f : el.externalDependencies) follow(f);
  }
  follow(m_project->mainDocument);
  follow(m_project->activeElement);

  // breakpoints
  for (const QString& old : breakpointFiles) {
    auto list = m_breakpoints.take(old);
    for (auto& b : list) b.file = target;
    m_breakpoints[target] = list;
    if (m_unresolved.contains(old)) m_unresolved[target] = m_unresolved.take(old);
  }

  // open tabs, with whatever is unsaved in them
  for (QWidget* w : tabs) {
    const QString old = tabPath(w);
    const bool inside = old.startsWith(path + "/");
    const QString now = inside ? target + old.mid(path.size()) : target;
    if (auto* ed = qobject_cast<CodeEditor*>(w)) ed->setFilePath(now);
    if (auto* g = qobject_cast<DocumentEditor*>(w)) g->setFilePath(now);
    const int i = m_tabs->indexOf(w);
    if (inside) {
      m_tabs->setTabText(i, m_tabs->tabText(i).replace("(" + info.fileName() + ")", "(" + name + ")"));
      m_tabs->setTabToolTip(i, m_tabs->tabToolTip(i).replace(path, target));
    } else {
      m_tabs->setTabToolTip(i, target);
      updateTabTitle(w);
    }
  }

  m_projectDirty = true;
  breakpointsChanged();
  saveProject();
  refreshTree();
  log(tr("Renamed %1 to %2").arg(info.fileName(), name));
  return true;
}

void MainWindow::askRenameProjectFile(const QString& path) {
  const QString current = QFileInfo(path).fileName();
  QString name = current;
  for (;;) {   // a name that can't be used is explained, then asked again
    QInputDialog dialog(this);
    dialog.setObjectName("RenameFileDialog");
    dialog.setWindowTitle(tr("Rename"));
    dialog.setLabelText(tr("New name for %1:").arg(current));
    dialog.setOkButtonText(tr("Rename"));
    dialog.setTextValue(name);
    // select the name without its extension, as Finder does (the dialog selects all when shown)
    QTimer::singleShot(0, &dialog, [&dialog, &name] {
      if (auto* edit = dialog.findChild<QLineEdit*>())
        edit->setSelection(0, static_cast<int>(QFileInfo(name).completeBaseName().size()));
    });
    if (dialog.exec() != QDialog::Accepted) return;
    name = dialog.textValue();
    QString error;
    if (renameProjectFile(path, name, &error)) return;
    QMessageBox::warning(this, tr("Rename"), error);
  }
}

// ---------------------------------------------------------------------- delete

bool MainWindow::deleteProjectFile(const QString& path, QString* error) {
  const QString name = QFileInfo(path).fileName();
  const QList<QWidget*> tabs = tabsOf(path);
  collectBreakpointsFromEditors();
  QStringList breakpointFiles;
  for (const QString& file : m_breakpoints.keys())
    if (!file.isEmpty() && sameFile(file, path)) breakpointFiles << file;
  // Never deleted for good: on a volume without a Trash the file stays, and so does the project.
  if (!(moveToTrash ? moveToTrash(path) : QFile::moveToTrash(path))) {
    if (error) *error = tr("Could not move %1 to the Trash.").arg(name);
    return false;
  }
  for (QWidget* w : tabs) {
    m_tabs->removeTab(m_tabs->indexOf(w));
    w->deleteLater();
  }
  for (const QString& file : breakpointFiles) {
    m_breakpoints.remove(file);
    m_unresolved.remove(file);
  }
  breakpointsChanged();
  removeFromProject(path);
  log(tr("Moved %1 to the Trash").arg(name));
  return true;
}

void MainWindow::askDeleteProjectFile(const QString& path) {
  const QString name = QFileInfo(path).fileName();
  QStringList details{tr("It is removed from the project and moved to the Trash.")};
  if (m_project && !m_project->mainDocument.empty() && resolve(m_project->mainDocument) == path)
    details << tr("It is the project's main document, the one that is built.");
  for (QWidget* w : tabsOf(path))
    if (tabDirty(w)) {
      details << tr("Its unsaved changes are lost.");
      break;
    }
  QMessageBox box(QMessageBox::Warning, tr("Delete"), tr("Delete %1?").arg(name), QMessageBox::Cancel, this);
  box.setObjectName("DeleteFileDialog");
  box.setInformativeText(details.join("\n"));
  QPushButton* trash = box.addButton(tr("Move to Trash"), QMessageBox::DestructiveRole);
  box.setDefaultButton(QMessageBox::Cancel);
  box.exec();
  if (box.clickedButton() != trash) return;
  QString error;
  if (!deleteProjectFile(path, &error)) QMessageBox::warning(this, tr("Delete"), error);
}
