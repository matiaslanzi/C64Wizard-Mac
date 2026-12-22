// The Assembly and BASIC tutorials: their lessons and the copies opened from them (see Tutorials.hpp).

#include "Tutorials.hpp"

#include "FileTypes.hpp"
#include "SampleLibrary.hpp"

#include <QAction>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMenu>
#include <QSettings>

namespace tutorials {

QString bundledDir() {
  const QString bundled = QDir(QCoreApplication::applicationDirPath()).filePath("../Resources/tutorials");
  if (QFileInfo(bundled).isDir()) return QDir(bundled).canonicalPath();
#ifdef C64W_SOURCE_TUTORIALS_DIR
  if (QFileInfo(C64W_SOURCE_TUTORIALS_DIR).isDir()) return QDir(C64W_SOURCE_TUTORIALS_DIR).canonicalPath();
#endif
  return {};
}

QString home() {
  const QString overridden = qEnvironmentVariable("C64W_TUTORIALS_HOME");
  if (!overridden.isEmpty()) return overridden;
  return QDir(samplelibrary::folder()).filePath("C64Wizard Tutorials");
}

Tutorial load(const QString& key) {
  Tutorial t;
  t.key = key;
  const QString dir = bundledDir();
  if (dir.isEmpty()) return t;
  QFile f(QDir(dir).filePath(key + "/tutorial.json"));
  if (!f.open(QIODevice::ReadOnly)) return t;
  const QJsonObject root = QJsonDocument::fromJson(f.readAll()).object();
  t.title = root.value("title").toString(key);
  for (const QJsonValue& pv : root.value("parts").toArray()) {
    const QJsonObject po = pv.toObject();
    Part part;
    part.title = po.value("title").toString();
    for (const QJsonValue& lv : po.value("lessons").toArray()) {
      const QJsonObject lo = lv.toObject();
      Lesson l{lo.value("dir").toString(), lo.value("title").toString()};
      // only lessons whose project is really there
      if (!l.dir.isEmpty() && QFileInfo::exists(filetypes::projectFileIn(QDir(dir).filePath(key + "/" + l.dir), l.dir)))
        part.lessons << l;
    }
    if (!part.lessons.isEmpty()) t.parts << part;
  }
  return t;
}

QString lessonSource(const Tutorial& t, const Lesson& l) { return QDir(bundledDir()).filePath(t.key + "/" + l.dir); }

QString lessonCopy(const Tutorial& t, const Lesson& l) { return QDir(home()).filePath(t.title + "/" + l.dir); }

QString lessonOriginal(const Tutorial& t, const Lesson& l) {
  return QDir(samplelibrary::originalTutorialsDir()).filePath(t.key + "/" + l.dir);
}

QString oldSpelling(const QString& dir) {
  QString old = dir;
  old.replace("color", "colour");
  return old == dir ? QString() : old;
}

QString oldLessonProject(const Tutorial& t, const Lesson& l) {
  const QString old = oldSpelling(l.dir);
  if (old.isEmpty() || QFileInfo(lessonCopy(t, l)).isDir()) return {};
  const QString proj = filetypes::projectFileIn(QDir(home()).filePath(t.title + "/" + old), old);
  return QFileInfo::exists(proj) ? proj : QString();
}

namespace {
QString settingsKey(const Tutorial& t) { return "tutorials/opened/" + t.key; }
}  // namespace

bool wasOpened(const Tutorial& t, const Lesson& l) {
  const QStringList opened = QSettings().value(settingsKey(t)).toStringList();
  const QString old = oldSpelling(l.dir);
  return opened.contains(l.dir) || (!old.isEmpty() && opened.contains(old));
}

void markOpened(const Tutorial& t, const Lesson& l) {
  QSettings settings;
  QStringList opened = settings.value(settingsKey(t)).toStringList();
  if (!opened.contains(l.dir)) {
    opened << l.dir;
    settings.setValue(settingsKey(t), opened);
  }
}

void fillMenu(QMenu* menu, const Tutorial& t, const std::function<void(const Tutorial&, const Lesson&)>& open) {
  if (!t.valid()) {
    menu->addAction(QCoreApplication::translate("tutorials", "(no lessons found)"))->setEnabled(false);
    return;
  }
  for (const Part& part : t.parts) {
    QMenu* sub = menu->addMenu(part.title);
    for (const Lesson& lesson : part.lessons) {
      QAction* a = sub->addAction(lesson.title);
      a->setObjectName("actionLesson_" + t.key + "_" + lesson.dir);
      a->setCheckable(true);   // the tick says "opened before"
      a->setChecked(wasOpened(t, lesson));
      QObject::connect(a, &QAction::triggered, menu, [a, t, lesson, open] {
        a->setChecked(true);
        open(t, lesson);
      });
    }
  }
}

}  // namespace tutorials
