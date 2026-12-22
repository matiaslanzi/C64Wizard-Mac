// Where samples and tutorial lessons open, and the controls that choose it (see SampleLibrary.hpp).

#include "SampleLibrary.hpp"

#include <QCheckBox>
#include <QCoreApplication>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSettings>
#include <QStandardPaths>
#include <QVBoxLayout>

namespace samplelibrary {

bool overriddenByEnvironment() {
  return !qEnvironmentVariable("C64W_SAMPLES_HOME").isEmpty() || !qEnvironmentVariable("C64W_TUTORIALS_HOME").isEmpty();
}

bool copyPreference() { return QSettings().value("library/copy", false).toBool(); }
bool copyEnabled() { return overriddenByEnvironment() || copyPreference(); }

QString defaultFolder() { return QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation); }

QString folder() {
  const QString f = QSettings().value("library/folder").toString().trimmed();
  return f.isEmpty() ? defaultFolder() : f;
}

void save(bool copy, const QString& f) {
  QSettings s;
  s.setValue("library/copy", copy);
  // the default is not stored, so it follows Documents if that ever moves
  if (f.trimmed().isEmpty() || QDir(f.trimmed()) == QDir(defaultFolder())) s.remove("library/folder");
  else s.setValue("library/folder", f.trimmed());
}

bool asked() { return QSettings().value("library/asked", false).toBool(); }
void setAsked() { QSettings().setValue("library/asked", true); }

namespace {
// the source tree the app was built from (the C64Wizard folder), else the bundle's Resources
QString original(const char* sourceDir, const char* bundled) {
  if (sourceDir && QFileInfo(sourceDir).isDir()) return QDir(sourceDir).canonicalPath();
  const QString b = QDir(QCoreApplication::applicationDirPath()).filePath(QString("../Resources/") + bundled);
  return QFileInfo(b).isDir() ? QDir(b).canonicalPath() : QString();
}
}  // namespace

QString originalSamplesDir() {
#ifdef C64W_SOURCE_SAMPLES_DIR
  return original(C64W_SOURCE_SAMPLES_DIR, "samples");
#else
  return original(nullptr, "samples");
#endif
}

QString originalTutorialsDir() {
#ifdef C64W_SOURCE_TUTORIALS_DIR
  return original(C64W_SOURCE_TUTORIALS_DIR, "tutorials");
#else
  return original(nullptr, "tutorials");
#endif
}

// ======================================================================= the controls

OptionsWidget::OptionsWidget(QWidget* parent) : QWidget(parent) {
  m_copy = new QCheckBox(tr("Copy samples and tutorials to a separate folder"), this);
  m_copy->setObjectName("checkLibraryCopy");
  m_copy->setToolTip(
      tr("Off: samples and lessons open straight from the C64Wizard folder, and your changes are "
         "saved there. On: they are copied to the folder below and you work on the copies."));
  m_folder = new QLineEdit(this);
  m_folder->setObjectName("editLibraryFolder");
  m_folder->setMinimumWidth(320);
  m_folder->setPlaceholderText(defaultFolder());
  m_choose = new QPushButton(tr("Choose…"), this);
  m_choose->setObjectName("buttonLibraryFolder");
  connect(m_choose, &QPushButton::clicked, this, [this] {
    const QString start = m_folder->text().trimmed().isEmpty() ? defaultFolder() : m_folder->text().trimmed();
    const QString f = QFileDialog::getExistingDirectory(this, tr("Folder for Samples and Tutorials"), start);
    if (!f.isEmpty()) m_folder->setText(QDir::toNativeSeparators(f));
  });
  connect(m_copy, &QCheckBox::toggled, this, &OptionsWidget::updateEnabled);
  auto* row = new QHBoxLayout;
  row->setContentsMargins(20, 0, 0, 0);   // under the checkbox's text
  row->addWidget(new QLabel(tr("Folder:"), this));
  row->addWidget(m_folder, 1);
  row->addWidget(m_choose);
  auto* layout = new QVBoxLayout(this);
  layout->setContentsMargins(0, 0, 0, 0);
  layout->addWidget(m_copy);
  layout->addLayout(row);
  setValues(copyPreference(), folder());
}

bool OptionsWidget::copy() const { return m_copy->isChecked(); }

QString OptionsWidget::chosenFolder() const {
  const QString f = m_folder->text().trimmed();
  return f.isEmpty() ? defaultFolder() : f;
}

void OptionsWidget::setValues(bool copy, const QString& f) {
  m_copy->setChecked(copy);
  m_folder->setText(f);
  updateEnabled();
}

void OptionsWidget::updateEnabled() {
  m_folder->setEnabled(m_copy->isChecked());
  m_choose->setEnabled(m_copy->isChecked());
}

QString FirstUseDialog::explanation() {
  return tr("C64Wizard can open samples and tutorial lessons in two ways.\n\n"
            "Open them straight from the C64Wizard folder (%1): you work on the originals, and your changes are "
            "saved there.\n\n"
            "Or copy them to a folder you choose: the originals stay as they are, you work on your own copy, and "
            "when a sample or lesson is updated C64Wizard offers the new version and keeps your old copy.")
      .arg(QDir::toNativeSeparators(QFileInfo(originalSamplesDir()).absolutePath()));
}

FirstUseDialog::FirstUseDialog(QWidget* parent) : QDialog(parent) {
  setObjectName("dialogLibraryFirstUse");
  setWindowTitle(tr("Samples and Tutorials"));
  auto* text = new QLabel(explanation(), this);
  text->setObjectName("labelLibraryExplanation");
  text->setWordWrap(true);
  text->setMinimumWidth(480);
  m_options = new OptionsWidget(this);
  auto* later = new QLabel(tr("You can change this later in Preferences > General."), this);
  later->setEnabled(false);   // a quieter note
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
  connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
  connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
  auto* layout = new QVBoxLayout(this);
  layout->addWidget(text);
  layout->addSpacing(8);
  layout->addWidget(m_options);
  layout->addSpacing(8);
  layout->addWidget(later);
  layout->addWidget(buttons);
}

}  // namespace samplelibrary
