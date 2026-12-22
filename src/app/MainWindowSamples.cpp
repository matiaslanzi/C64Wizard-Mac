// Help > Open Sample Project and the tutorials: opening a sample or a lesson in place, or as the
// user's own copy (see MainWindow.hpp, SampleLibrary.hpp and BundledCopy.hpp).

#include "BundledCopy.hpp"
#include "FileTypes.hpp"
#include "MainWindow.hpp"
#include "SampleLibrary.hpp"
#include "Tutorials.hpp"

#include <QCoreApplication>
#include <QDate>
#include <QDir>
#include <QFileInfo>
#include <QMessageBox>

namespace {
constexpr const char* kFirstSample = "DebugDemo";   // the one to start with, first in the menu
}  // namespace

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
  bool copy = samplelibrary::copyPreference();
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
    if (QFileInfo::exists(filetypes::projectFileIn(QDir(dir).filePath(sub), sub))) names << sub;
  if (names.removeOne(kFirstSample)) names.prepend(kFirstSample);
  return names;
}

QString MainWindow::openSampleProject(const QString& name) {
  if (!ensureLibraryChoice()) return {};
  if (!samplelibrary::copyEnabled()) {
    // in place: the original in the C64Wizard folder; its build output is gitignored
    const QString proj = filetypes::projectFileIn(QDir(samplelibrary::originalSamplesDir()).filePath(name), name);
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
    const QString proj = filetypes::projectFileIn(tutorials::lessonOriginal(t, l), l.dir);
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
  if (!updateBundledCopy(source, target, name, title, kind)) return {};
  const QString proj = filetypes::projectFileIn(target, name);
  return openProject(proj) ? proj : QString();
}

// Makes the user's copy, or brings it up to date with the bundled original. A copy that holds
// changes is kept, unless the user wants the new version: then it is moved aside.
bool MainWindow::updateBundledCopy(const QString& source, const QString& target, const QString& name, const QString& title,
                                   const QString& kind) {
  switch (bundledcopy::stateOf(source, target)) {
    case bundledcopy::State::Current:
      return true;
    case bundledcopy::State::Missing:
      break;
    case bundledcopy::State::Outdated:
      if (!QDir(target).removeRecursively()) {
        QMessageBox::warning(this, title, tr("Could not update %1.").arg(target));
        return false;
      }
      log(tr("Updated the %1 %2 to its latest version").arg(name, kind));
      break;
    case bundledcopy::State::OutdatedWithChanges: {
      const QString old = bundledcopy::freeOldName(target, QDate::currentDate());
      const auto answer = askSampleUpdate ? askSampleUpdate(name, old)
                                          : QMessageBox::question(this, title,
                                                                  tr("The %1 %2 has a newer version.\n\nUpdate to the latest "
                                                                     "version? Your copy will be moved to %3.")
                                                                      .arg(name, kind, QFileInfo(old).fileName()),
                                                                  QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes);
      if (answer != QMessageBox::Yes) {
        bundledcopy::stamp(source, target);   // ask again only when the sample changes again
        return true;
      }
      if (!QDir().rename(target, old)) {
        QMessageBox::warning(this, title, tr("Could not move %1 to %2.").arg(target, old));
        return false;
      }
      log(tr("Moved your copy of %1 to %2").arg(name, old));
      break;
    }
  }
  if (!bundledcopy::make(source, target)) {
    QMessageBox::warning(this, title, tr("Could not copy the %1 %2 to %3.").arg(name, kind, target));
    return false;
  }
  log(tr("Copied the %1 %2 to %3").arg(name, kind, target));
  return true;
}
