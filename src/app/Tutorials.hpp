#pragma once

// Help > Assembly Tutorial and Help > BASIC Tutorial.
//
// A tutorial is a folder of lesson projects plus a tutorial.json that names its parts
// and lessons in order:
//
//   tutorials/<key>/tutorial.json
//   tutorials/<key>/<lesson>/<lesson>.c64proj   (one ordinary project per lesson)
//
// Opening a lesson opens its project where it is, in the C64Wizard folder's tutorials/, or, when
// Preferences > General says to copy (SampleLibrary.hpp), copies it to
// <folder>/C64Wizard Tutorials/<title>/<lesson> (the same copy-once, ask-before-updating rules as
// the sample projects) and opens the copy.

#include <QList>
#include <QString>

#include <functional>

class QMenu;
class QWidget;

namespace tutorials {

struct Lesson {
  QString dir;     // folder name, also the project's base name
  QString title;   // as shown in the menu
};

struct Part {
  QString title;
  QList<Lesson> lessons;
};

struct Tutorial {
  QString key;     // folder name under tutorials/
  QString title;   // "Assembly Tutorial"
  QList<Part> parts;
  bool valid() const { return !parts.isEmpty(); }
};

// Contents/Resources/tutorials inside the app bundle, else the source tree it was built from.
QString bundledDir();
// <folder>/C64Wizard Tutorials, the folder chosen in Preferences (Documents by default);
// C64W_TUTORIALS_HOME overrides it, for tests. Used only when lessons are copied.
QString home();

// Reads tutorials/<key>/tutorial.json; an invalid Tutorial when it is missing or broken.
Tutorial load(const QString& key);
// The bundled lesson folder and where its copy lives.
QString lessonSource(const Tutorial& t, const Lesson& l);
QString lessonCopy(const Tutorial& t, const Lesson& l);
// The lesson folder opened in place: the source tree's tutorials/, else the bundle's.
QString lessonOriginal(const Tutorial& t, const Lesson& l);
// Lesson folders were spelled "colour" until December 2026 (a08-screen-colour-ram, b13-colours…):
// the old name of a lesson folder, or empty when it never had one.
QString oldSpelling(const QString& dir);
// The project of a copy made under the old folder name, when there is no copy under the new one.
QString oldLessonProject(const Tutorial& t, const Lesson& l);

// Lessons opened before show a tick in the menu.
bool wasOpened(const Tutorial& t, const Lesson& l);
void markOpened(const Tutorial& t, const Lesson& l);

// Adds one submenu per part to menu, one action per lesson. open() is called with the lesson.
void fillMenu(QMenu* menu, const Tutorial& t, const std::function<void(const Tutorial&, const Lesson&)>& open);

}  // namespace tutorials
