// Help > Assembly Tutorial / BASIC Tutorial: the bundled lesson projects, the menus, opening a
// lesson (copy + open + tick), and every lesson building with the real tools when they're there.
#include "MainWindow.hpp"
#include "SampleLibrary.hpp"
#include "Tutorials.hpp"
#include "BundledCopy.hpp"

#include "c64core/ProjectFile.hpp"
#include "c64core/Toolchain.hpp"

#include <QAction>
#include <QCheckBox>
#include <QLineEdit>
#include <QPushButton>
#include <QApplication>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QProcess>
#include <QSettings>
#include <QTemporaryDir>
#include <QTest>

#include <memory>

class TutorialsGuiTests : public QObject {
  Q_OBJECT
private slots:
  void initTestCase();
  void init();
  void cleanup();
  void everyListedLessonExists();
  void lessonsFollowTheFormat();
  void helpMenuListsEveryLesson();
  void openingALessonCopiesOpensAndTicks();
  void oldColourCopiesStillOpen();
  void updatedLessonsAskOnlyWhenEdited();
  void inPlaceWhenCopyIsOff();
  void copiesToTheChosenFolder();
  void firstUseAsksOnce();
  void libraryOptionsWidget();
  void assemblyLessonsAssemble();
  void basicLessonsTokenize();

private:
  std::unique_ptr<QTemporaryDir> m_tmp;
  std::unique_ptr<MainWindow> m_w;
  // tools of the real app (or C64W_JAVA / C64W_KICKASS_JAR / C64W_VICE), empty when missing
  static QString tool(const char* env, const char* key);
  static int listedLessons(const QString& key);
};

void TutorialsGuiTests::initTestCase() {
  QCoreApplication::setOrganizationName("C64Wizard");
  QCoreApplication::setApplicationName("C64Wizard Tutorials Tests");
  QVERIFY2(!tutorials::bundledDir().isEmpty(), "no tutorials folder");
}

void TutorialsGuiTests::init() {
  QSettings().clear();
  m_tmp = std::make_unique<QTemporaryDir>();
  qputenv("C64W_TUTORIALS_HOME", m_tmp->filePath("tutorials").toUtf8());
  qputenv("C64W_SAMPLES_HOME", m_tmp->filePath("samples").toUtf8());
  m_w = std::make_unique<MainWindow>();
}

// Samples and Tutorials (SampleLibrary.hpp): without the tests' C64W_*_HOME the user's choice counts
static void useTheUsersChoice() {
  qunsetenv("C64W_TUTORIALS_HOME");
  qunsetenv("C64W_SAMPLES_HOME");
}

void TutorialsGuiTests::inPlaceWhenCopyIsOff() {
  useTheUsersChoice();
  QVERIFY(!samplelibrary::copyEnabled());   // off by default
  m_w->askLibraryChoice = [](bool& copy, QString&) {
    copy = false;
    return true;
  };
  const tutorials::Tutorial t = tutorials::load("assembly");
  const tutorials::Lesson l = t.parts.first().lessons.first();
  const QString proj = m_w->openTutorialLesson(t, l);
  QCOMPARE(proj, QDir(samplelibrary::originalTutorialsDir()).filePath("assembly/" + l.dir + "/" + l.dir + ".c64proj"));
  QVERIFY(QFileInfo(proj).canonicalFilePath().startsWith(QDir(C64W_SOURCE_TUTORIALS_DIR).canonicalPath()));
  QVERIFY(tutorials::wasOpened(t, l));
  QVERIFY(!QFileInfo::exists(QDir(proj).filePath("../.c64wizard-sample")));   // no copy, no stamp
  const QString sample = m_w->openSampleProject("HelloTest");
  QCOMPARE(sample, QDir(samplelibrary::originalSamplesDir()).filePath("HelloTest/HelloTest.c64proj"));
  QVERIFY(!QFileInfo::exists(QDir(samplelibrary::originalSamplesDir()).filePath("HelloTest/.c64wizard-sample")));
}

void TutorialsGuiTests::copiesToTheChosenFolder() {
  useTheUsersChoice();
  const QString lib = m_tmp->filePath("my library");
  m_w->askLibraryChoice = [&](bool& copy, QString& folder) {
    copy = true;
    folder = lib;
    return true;
  };
  const tutorials::Tutorial t = tutorials::load("basic");
  const tutorials::Lesson l = t.parts.first().lessons.first();
  const QString proj = m_w->openTutorialLesson(t, l);
  QCOMPARE(proj, QDir(lib).filePath("C64Wizard Tutorials/" + t.title + "/" + l.dir + "/" + l.dir + ".c64proj"));
  QVERIFY(QFileInfo::exists(proj));
  const QString sample = m_w->openSampleProject("HelloTest");
  QCOMPARE(sample, QDir(lib).filePath("C64Wizard Samples/HelloTest/HelloTest.c64proj"));
  QVERIFY(QFileInfo::exists(sample));
  QVERIFY(samplelibrary::copyEnabled());
  QCOMPARE(samplelibrary::folder(), lib);
}

void TutorialsGuiTests::firstUseAsksOnce() {
  useTheUsersChoice();
  int asked = 0;
  bool answer = false;   // Cancel first
  m_w->askLibraryChoice = [&](bool& copy, QString&) {
    ++asked;
    copy = false;
    return answer;
  };
  const tutorials::Tutorial t = tutorials::load("assembly");
  const tutorials::Lesson l = t.parts.first().lessons.first();
  QVERIFY(m_w->openTutorialLesson(t, l).isEmpty());   // cancelled: nothing opens ...
  QCOMPARE(asked, 1);
  QVERIFY(!samplelibrary::asked());   // ... and the question comes again
  answer = true;
  QVERIFY(!m_w->openTutorialLesson(t, l).isEmpty());
  QCOMPARE(asked, 2);
  QVERIFY(samplelibrary::asked());
  QVERIFY(!m_w->openSampleProject("HelloTest").isEmpty());
  QVERIFY(!m_w->openTutorialLesson(t, l).isEmpty());
  QCOMPARE(asked, 2);   // never again, for samples or lessons
  // the tests' own folders never ask
  QSettings().remove("library/asked");
  qputenv("C64W_SAMPLES_HOME", m_tmp->filePath("samples").toUtf8());
  QVERIFY(m_w->ensureLibraryChoice());
  QCOMPARE(asked, 2);
}

void TutorialsGuiTests::libraryOptionsWidget() {
  useTheUsersChoice();
  samplelibrary::FirstUseDialog dialog;
  auto* box = dialog.findChild<QCheckBox*>("checkLibraryCopy");
  auto* folder = dialog.findChild<QLineEdit*>("editLibraryFolder");
  auto* choose = dialog.findChild<QPushButton*>("buttonLibraryFolder");
  QVERIFY(box && folder && choose);
  QVERIFY(!box->isChecked());   // off by default, with Documents as the folder
  QCOMPARE(folder->text(), samplelibrary::defaultFolder());
  QVERIFY(!folder->isEnabled());
  QVERIFY(!choose->isEnabled());
  box->setChecked(true);
  QVERIFY(folder->isEnabled());
  QVERIFY(choose->isEnabled());
  const QString text = samplelibrary::FirstUseDialog::explanation();
  QVERIFY(text.contains("straight from the C64Wizard folder"));
  QVERIFY(text.contains("copy them to a folder you choose"));
  // the folder named is the one holding the samples and tutorials
  QVERIFY(text.contains(QDir::toNativeSeparators(QFileInfo(samplelibrary::originalSamplesDir()).absolutePath())));
}

void TutorialsGuiTests::cleanup() {
  m_w.reset();
  QSettings().clear();
}

QString TutorialsGuiTests::tool(const char* env, const char* key) {
  QString path = qEnvironmentVariable(env);
  if (path.isEmpty()) path = QSettings("C64Wizard", "C64Wizard").value(QString("tools/") + key).toString();
  return QFileInfo(path).isFile() ? path : QString();
}

int TutorialsGuiTests::listedLessons(const QString& key) {
  QFile f(QDir(tutorials::bundledDir()).filePath(key + "/tutorial.json"));
  if (!f.open(QIODevice::ReadOnly)) return -1;
  int n = 0;
  for (const QJsonValue& part : QJsonDocument::fromJson(f.readAll()).object().value("parts").toArray())
    n += part.toObject().value("lessons").toArray().size();
  return n;
}

void TutorialsGuiTests::everyListedLessonExists() {
  for (const QString key : {"assembly", "basic"}) {
    const tutorials::Tutorial t = tutorials::load(key);
    QVERIFY2(t.valid(), qPrintable(key));
    int loaded = 0;
    for (const auto& p : t.parts) loaded += p.lessons.size();
    // load() leaves out lessons whose project is missing: none may be missing
    QCOMPARE(loaded, listedLessons(key));
    for (const auto& p : t.parts)
      for (const auto& l : p.lessons) {
        const QString proj = QDir(tutorials::lessonSource(t, l)).filePath(l.dir + ".c64proj");
        const c64::LoadResult r = c64::loadProjectFile(proj.toStdString());
        QVERIFY2(r.project, qPrintable(proj + ": " + QString::fromStdString(r.error)));
        QCOMPARE(QString::fromStdString(r.project->name), l.dir);
      }
  }
}

void TutorialsGuiTests::lessonsFollowTheFormat() {
  // the comments are the lesson: each one has the parts the course promises
  for (const QString key : {"assembly", "basic"}) {
    const tutorials::Tutorial t = tutorials::load(key);
    const QString file = key == "assembly" ? "main.asm" : "main.bas";
    for (const auto& p : t.parts)
      for (const auto& l : p.lessons) {
        QFile f(QDir(tutorials::lessonSource(t, l)).filePath(file));
        QVERIFY2(f.open(QIODevice::ReadOnly), qPrintable(f.fileName()));
        const QString text = QString::fromUtf8(f.readAll()).toLower();
        QVERIFY2(text.contains("what you will see"), qPrintable(l.dir));
        QVERIFY2(text.contains("try this"), qPrintable(l.dir));
        if (key == "assembly") {
          QVERIFY2(text.contains("commodorenavigator.com/memory-map.html"), qPrintable(l.dir));
          // a Kick Assembler-only feature always comes with its plain 6502 version
          bool usesMacro = false;
          for (const QString& line : text.split('\n'))
            if (!line.trimmed().startsWith("//") && line.contains("basicupstart2")) usesMacro = true;
          if (usesMacro) QVERIFY2(text.contains("plain 6502 version"), qPrintable(l.dir));
        } else {
          // control codes inside a REM would act when the line is LISTed
          for (const QString& line : text.split('\n'))
            if (line.contains(" rem")) QVERIFY2(!line.contains('{'), qPrintable(l.dir + ": " + line));
        }
      }
  }
}

void TutorialsGuiTests::helpMenuListsEveryLesson() {
  for (const QString key : {"assembly", "basic"}) {
    auto* menu = m_w->findChild<QMenu*>("menuTutorial_" + key);
    QVERIFY2(menu, qPrintable(key));
    const tutorials::Tutorial t = tutorials::load(key);
    QCOMPARE(menu->title(), t.title);
    for (const auto& p : t.parts)
      for (const auto& l : p.lessons) QVERIFY2(m_w->findChild<QAction*>("actionLesson_" + key + "_" + l.dir), qPrintable(l.dir));
  }
  QCOMPARE(m_w->findChild<QMenu*>("menuTutorial_assembly")->title(), QString("Assembly Tutorial"));
  QCOMPARE(m_w->findChild<QMenu*>("menuTutorial_basic")->title(), QString("BASIC Tutorial"));
}

void TutorialsGuiTests::openingALessonCopiesOpensAndTicks() {
  const tutorials::Tutorial t = tutorials::load("assembly");
  const tutorials::Lesson l = t.parts.first().lessons.first();
  auto* action = m_w->findChild<QAction*>("actionLesson_assembly_" + l.dir);
  QVERIFY(action);
  QVERIFY(!action->isChecked());
  action->trigger();
  QApplication::processEvents();
  const QString copy = tutorials::lessonCopy(t, l);
  QVERIFY(copy.startsWith(m_tmp->filePath("tutorials/Assembly Tutorial/")));
  QVERIFY(QFileInfo::exists(QDir(copy).filePath(l.dir + ".c64proj")));
  QVERIFY(QFileInfo::exists(QDir(copy).filePath("main.asm")));
  QVERIFY(m_w->windowTitle().startsWith(l.dir));
  QVERIFY(action->isChecked());
  QVERIFY(tutorials::wasOpened(t, l));
  // your edits survive opening the lesson again
  QFile f(QDir(copy).filePath("main.asm"));
  QVERIFY(f.open(QIODevice::Append));
  f.write("// my note\n");
  f.close();
  QVERIFY(!m_w->openTutorialLesson(t, l).isEmpty());
  QFile g(QDir(copy).filePath("main.asm"));
  QVERIFY(g.open(QIODevice::ReadOnly));
  QVERIFY(g.readAll().endsWith("// my note\n"));
  // a new window shows the tick too
  m_w = std::make_unique<MainWindow>();
  QVERIFY(m_w->findChild<QAction*>("actionLesson_assembly_" + l.dir)->isChecked());
}

// "The <lesson> lesson has a newer version" came up for lessons that were never touched: the bundled
// lesson had changed since the copy was made. An unedited copy is now updated without a question.
void TutorialsGuiTests::updatedLessonsAskOnlyWhenEdited() {
  const tutorials::Tutorial t = tutorials::load("basic");
  const tutorials::Lesson l = t.parts.first().lessons.first();
  int asked = 0;
  m_w->askSampleUpdate = [&](const QString&, const QString&) {
    ++asked;
    return int(QMessageBox::No);
  };
  const QString copy = tutorials::lessonCopy(t, l);
  const QString main = QDir(copy).filePath("main.bas");
  QVERIFY(!m_w->openTutorialLesson(t, l).isEmpty());
  const QByteArray bundled = [&] {
    QFile f(QDir(tutorials::lessonSource(t, l)).filePath("main.bas"));
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
  }();
  QVERIFY(!bundled.isEmpty());
  // opening the same lesson again: no question
  QVERIFY(!m_w->openTutorialLesson(t, l).isEmpty());
  QVERIFY(!m_w->openTutorialLesson(t, l).isEmpty());
  QCOMPARE(asked, 0);
  auto write = [](const QString& path, const QByteArray& text) {
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) return false;
    return f.write(text) == text.size();
  };
  auto read = [](const QString& path) {
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
  };
  // a copy of an older version of the lesson, never edited: updated silently, no backup
  QVERIFY(write(main, "10 PRINT \"THE OLD LESSON\"\n"));
  QVERIFY(write(QDir(copy).filePath(".c64wizard-sample"), bundledcopy::treeVersion(copy).toLatin1() + "\n"));
  QVERIFY(!m_w->openTutorialLesson(t, l).isEmpty());
  QCOMPARE(asked, 0);
  QCOMPARE(read(main), bundled);
  const QStringList siblings = QDir(QFileInfo(copy).absolutePath()).entryList(QDir::Dirs | QDir::NoDotAndDotDot);
  QCOMPARE(siblings, QStringList{l.dir});
  QVERIFY(!m_w->openTutorialLesson(t, l).isEmpty());
  QCOMPARE(asked, 0);
  // an older version that you edited: asked once ("No" keeps your copy) ...
  QVERIFY(write(main, "10 PRINT \"THE OLD LESSON\"\n"));
  QVERIFY(write(QDir(copy).filePath(".c64wizard-sample"), bundledcopy::treeVersion(copy).toLatin1() + "\n"));
  QVERIFY(write(main, "10 PRINT \"MY OWN CHANGE\"\n"));
  QVERIFY(!m_w->openTutorialLesson(t, l).isEmpty());
  QCOMPARE(asked, 1);
  QCOMPARE(read(main), QByteArray("10 PRINT \"MY OWN CHANGE\"\n"));
  // ... and not again
  QVERIFY(!m_w->openTutorialLesson(t, l).isEmpty());
  QCOMPARE(asked, 1);
}

void TutorialsGuiTests::oldColourCopiesStillOpen() {
  QCOMPARE(tutorials::oldSpelling("a08-screen-color-ram"), QString("a08-screen-colour-ram"));
  QCOMPARE(tutorials::oldSpelling("b13-colors"), QString("b13-colours"));
  QVERIFY(tutorials::oldSpelling("a01-border-flash").isEmpty());
  const tutorials::Tutorial t = tutorials::load("assembly");
  tutorials::Lesson l;
  for (const auto& part : t.parts)
    for (const auto& lesson : part.lessons)
      if (lesson.dir == "a08-screen-color-ram") l = lesson;
  QCOMPARE(l.dir, QString("a08-screen-color-ram"));
  QVERIFY(tutorials::oldLessonProject(t, l).isEmpty());
  // a copy made with the old spelling, with the user's own change, and the old "opened" setting
  const QString oldDir = m_tmp->filePath("tutorials/Assembly Tutorial/a08-screen-colour-ram");
  QVERIFY(QDir().mkpath(oldDir));
  QFile src(QDir(tutorials::lessonSource(t, l)).filePath(l.dir + ".c64proj"));
  QVERIFY(src.open(QIODevice::ReadOnly));
  QFile proj(oldDir + "/a08-screen-colour-ram.c64proj");
  QVERIFY(proj.open(QIODevice::WriteOnly));
  proj.write(src.readAll().replace("a08-screen-color-ram", "a08-screen-colour-ram"));
  proj.close();
  QFile asmFile(oldDir + "/main.asm");
  QVERIFY(asmFile.open(QIODevice::WriteOnly));
  asmFile.write("// my old colour work\n* = $0810\n        rts\n");
  asmFile.close();
  QSettings().setValue("tutorials/opened/assembly", QStringList{"a08-screen-colour-ram"});
  QVERIFY(tutorials::wasOpened(t, l));
  QCOMPARE(tutorials::oldLessonProject(t, l), proj.fileName());
  // opening the lesson opens that copy as it is, and makes no new one
  QCOMPARE(m_w->openTutorialLesson(t, l), proj.fileName());
  QVERIFY(!QFileInfo::exists(tutorials::lessonCopy(t, l)));
  QFile again(oldDir + "/main.asm");
  QVERIFY(again.open(QIODevice::ReadOnly));
  QVERIFY(again.readAll().startsWith("// my old colour work"));
}

void TutorialsGuiTests::assemblyLessonsAssemble() {
  const QString jar = tool("C64W_KICKASS_JAR", "kickass");
  QString java = tool("C64W_JAVA", "java");
  if (jar.isEmpty()) QSKIP("KickAss.jar not configured");
  if (java.isEmpty()) java = "java";
  const tutorials::Tutorial t = tutorials::load("assembly");
  for (const auto& p : t.parts)
    for (const auto& l : p.lessons) {
      c64::KickAssBuild b;
      b.java = java.toStdString();
      b.jar = jar.toStdString();
      b.source = QDir(tutorials::lessonSource(t, l)).filePath("main.asm").toStdString();
      b.outputDir = m_tmp->filePath("out/" + l.dir).toStdString();
      const auto argv = b.commandLine();
      QStringList args;
      for (size_t i = 1; i < argv.size(); ++i) args << QString::fromStdString(argv[i]);
      QProcess proc;
      proc.setProcessChannelMode(QProcess::MergedChannels);
      proc.start(QString::fromStdString(argv[0]), args);
      QVERIFY(proc.waitForFinished(60000));
      const QString out = QString::fromUtf8(proc.readAll());
      QVERIFY2(proc.exitCode() == 0 && QFileInfo::exists(QString::fromStdString(b.programPath())),
               qPrintable(l.dir + ":\n" + out));
    }
}

void TutorialsGuiTests::basicLessonsTokenize() {
  const QString vice = tool("C64W_VICE", "vice");
  const QString petcat = vice.isEmpty() ? QString() : QString::fromStdString(c64::PetcatBuild::petcatNextTo(vice.toStdString()));
  if (petcat.isEmpty() || !QFileInfo(petcat).isFile()) QSKIP("petcat not found");
  const tutorials::Tutorial t = tutorials::load("basic");
  for (const auto& p : t.parts)
    for (const auto& l : p.lessons) {
      const QString out = m_tmp->filePath(l.dir + ".prg");
      QProcess proc;
      proc.setProcessChannelMode(QProcess::MergedChannels);
      proc.start(petcat, {"-w2", "-o", out, "--", QDir(tutorials::lessonSource(t, l)).filePath("main.bas")});
      QVERIFY(proc.waitForFinished(30000));
      const QString log = QString::fromUtf8(proc.readAll());
      QVERIFY2(!log.contains("error", Qt::CaseInsensitive) && QFileInfo(out).size() > 2, qPrintable(l.dir + ":\n" + log));
    }
}

QTEST_MAIN(TutorialsGuiTests)
#include "test_tutorials_gui.moc"
