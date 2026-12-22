// Templates for new sources: New Project and New File read the user's templates folder
// (C64W_TEMPLATES_DIR here), and Preferences > General shows the folder (filled with the
// defaults) and resets it.
#include "Branding.hpp"
#include "MainWindow.hpp"
#include "Preferences.hpp"
#include "TemplateFolder.hpp"

#include "c64core/Machine.hpp"
#include "c64core/Templates.hpp"

#include <QDir>
#include <QFile>
#include <QPushButton>
#include <QSettings>
#include <QTemporaryDir>
#include <QTest>
#include <QUrl>

#include <memory>

namespace {
QString readAll(const QString& path) {
  QFile f(path);
  return f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.readAll()) : QString();
}
void writeAll(const QString& path, const QString& text) {
  QFile f(path);
  QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
  f.write(text.toUtf8());
}
}  // namespace

class TemplatesGuiTests : public QObject {
  Q_OBJECT
private slots:
  void initTestCase();
  void init();
  void cleanup();
  void defaultsWithoutAFolder();
  void theRepositoryFolderByDefault();
  void newProjectUsesTheUsersTemplate();
  void newFilesUseTheUsersTemplates();
  void preferencesShowAndReset();

private:
  std::unique_ptr<QTemporaryDir> m_tmp;
  std::unique_ptr<MainWindow> m_w;
  QString m_templates;
};

void TemplatesGuiTests::initTestCase() {
  QCoreApplication::setOrganizationName("C64Wizard");
  QCoreApplication::setApplicationName("C64Wizard Templates Tests");
}

void TemplatesGuiTests::init() {
  QSettings().clear();
  QSettings().setValue("setup/done", true);
  m_tmp = std::make_unique<QTemporaryDir>();
  QVERIFY(m_tmp->isValid());
  m_templates = m_tmp->filePath("Templates");
  qputenv("C64W_TEMPLATES_DIR", m_templates.toLocal8Bit());
  m_w = std::make_unique<MainWindow>();
  m_w->startDetached = [](const QString&, const QStringList&, const QString&) { return true; };
}

void TemplatesGuiTests::cleanup() {
  m_w.reset();
  qunsetenv("C64W_TEMPLATES_DIR");
  QSettings().clear();
}

void TemplatesGuiTests::defaultsWithoutAFolder() {
  QCOMPARE(templatefolder::path(), m_templates);
  const QString proj = m_w->createProject("Plain", m_tmp->path(), c64::MachineType::VIC20, "8k");
  QVERIFY(!proj.isEmpty());
  QCOMPARE(readAll(QDir(QFileInfo(proj).path()).filePath("main.asm")),
           QString::fromStdString(
               c64::templates::source(c64::templates::Kind::Project, c64::MachineType::VIC20, "8k", "Plain", "")));
  QVERIFY(!QFileInfo::exists(m_templates));   // nothing is written until the folder is shown
}

// without C64W_TEMPLATES_DIR: the repository's templates/, with every default file
void TemplatesGuiTests::theRepositoryFolderByDefault() {
  qunsetenv("C64W_TEMPLATES_DIR");
  const QString dir = templatefolder::path();
  QCOMPARE(QFileInfo(dir).fileName(), QString("templates"));
  QVERIFY(QFileInfo(QDir(dir).filePath("../CMakeLists.txt")).exists());   // the source tree, not Application Support
  for (const auto& f : c64::templates::defaultFiles())
    QVERIFY2(QFileInfo::exists(QDir(dir).filePath(QString::fromStdString(f.name))), f.name.c_str());
}

void TemplatesGuiTests::newProjectUsesTheUsersTemplate() {
  QVERIFY(QDir().mkpath(m_templates));
  writeAll(QDir(m_templates).filePath("project-c64.asm"), "// {{title}} by me\nBasicUpstart2(start)\nstart: rts\n");
  const QString proj = m_w->createProject("Mine", m_tmp->path(), c64::MachineType::C64);
  QVERIFY(!proj.isEmpty());
  QCOMPARE(readAll(QDir(QFileInfo(proj).path()).filePath("main.asm")),
           QString("// Mine by me\nBasicUpstart2(start)\nstart: rts\n"));
  // the C128 has no template of its own here: the built-in one
  const QString other = m_w->createProject("Other", m_tmp->path(), c64::MachineType::C128);
  QCOMPARE(readAll(QDir(QFileInfo(other).path()).filePath("main.asm")),
           QString::fromStdString(
               c64::templates::source(c64::templates::Kind::Project, c64::MachineType::C128, "", "Other", "")));
}

void TemplatesGuiTests::newFilesUseTheUsersTemplates() {
  QVERIFY(QDir().mkpath(m_templates));
  writeAll(QDir(m_templates).filePath("new-file.asm"), "// file {{title}}\n#import \"lib.asm\"\n");
  writeAll(QDir(m_templates).filePath("new-file-c64.bas"), "10 rem {{title}}\n20 print \"{clr}hi\"\n");
  QVERIFY(!m_w->createProject("Files", m_tmp->path(), c64::MachineType::C64).isEmpty());
  const QString dir = m_tmp->filePath("Files");
  const QString asmPath = QDir(dir).filePath("extra.asm");
  const QString basPath = QDir(dir).filePath("hello.bas");
  QCOMPARE(m_w->createNewFile(asmPath), asmPath);
  QCOMPARE(m_w->createNewFile(basPath), basPath);
  QCOMPARE(readAll(asmPath), QString("// file extra.asm\n#import \"lib.asm\"\n"));
  QCOMPARE(readAll(basPath), QString("10 rem hello.bas\n20 print \"{clr}hi\"\n"));
}

void TemplatesGuiTests::preferencesShowAndReset() {
  QList<QUrl> opened;
  auto saved = branding::urlOpener();
  branding::urlOpener() = [&opened](const QUrl& u) { opened << u; };
  PreferencesDialog dlg;
  auto* show = dlg.findChild<QPushButton*>("buttonShowTemplates");
  auto* reset = dlg.findChild<QPushButton*>("buttonResetTemplates");
  QVERIFY(show && reset);

  // Show fills the folder with the defaults and opens it in the Finder
  show->click();
  QCOMPARE(opened.size(), 1);
  QCOMPARE(opened[0], QUrl::fromLocalFile(m_templates));
  for (const auto& f : c64::templates::defaultFiles())
    QCOMPARE(readAll(QDir(m_templates).filePath(QString::fromStdString(f.name))), QString::fromStdString(f.content));

  // an edit stays when the folder is shown again, and when a reset is declined
  const QString c64 = QDir(m_templates).filePath("project-c64.asm");
  writeAll(c64, "// edited {{title}}\n");
  show->click();
  QCOMPARE(readAll(c64), QString("// edited {{title}}\n"));
  int asked = 0;
  dlg.confirmResetTemplates = [&asked] {
    ++asked;
    return false;
  };
  reset->click();
  QCOMPARE(asked, 1);
  QCOMPARE(readAll(c64), QString("// edited {{title}}\n"));
  // a confirmed reset puts the default back
  dlg.confirmResetTemplates = [] { return true; };
  reset->click();
  QCOMPARE(readAll(c64), QString::fromStdString(c64::templates::builtIn(c64::templates::Kind::Project, c64::MachineType::C64)));
  branding::urlOpener() = saved;
}

QTEST_MAIN(TemplatesGuiTests)
#include "test_templates_gui.moc"
