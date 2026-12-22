#pragma once

// Where Help > Open Sample Project and the tutorial lessons open (Preferences > General,
// "Samples and Tutorials").
//
// Two ways, chosen by the user the first time they open a sample or a lesson:
//   - in place (the default): straight from the C64Wizard folder, the repository's samples/ and
//     tutorials/ (else the app bundle's copies). Edits change those originals.
//   - copy: to <folder>/C64Wizard Samples/<name> and <folder>/C64Wizard Tutorials/<title>/<lesson>,
//     copied once, with an update offered when the original changes (MainWindow::openBundledCopy).
//     The folder defaults to Documents.
// C64W_SAMPLES_HOME / C64W_TUTORIALS_HOME (tests) force copy mode into that folder and skip the
// first-time question.

#include <QDialog>
#include <QString>
#include <QWidget>

class QCheckBox;
class QLineEdit;
class QPushButton;

namespace samplelibrary {

// "library/copy": copy samples and lessons to folder() instead of opening them in place. The
// preference alone, and with the tests' override (overriddenByEnvironment).
bool copyPreference();
bool copyEnabled();
// "library/folder": the folder the copies go in; Documents when not set.
QString folder();
QString defaultFolder();
void save(bool copy, const QString& folder);
// "library/asked": the first-time question was answered.
bool asked();
void setAsked();
// A test set C64W_SAMPLES_HOME or C64W_TUTORIALS_HOME: copy mode there, no question.
bool overriddenByEnvironment();
// The originals: the source tree's samples/ and tutorials/ when they exist, else the bundle's.
QString originalSamplesDir();
QString originalTutorialsDir();

// The checkbox and the folder chooser, as Preferences and the first-time dialog show them.
class OptionsWidget : public QWidget {
  Q_OBJECT
public:
  explicit OptionsWidget(QWidget* parent = nullptr);
  bool copy() const;
  QString chosenFolder() const;
  void setValues(bool copy, const QString& folder);

private:
  void updateEnabled();
  QCheckBox* m_copy = nullptr;
  QLineEdit* m_folder = nullptr;
  QPushButton* m_choose = nullptr;
};

// Asked before the first sample or lesson opens: explains the two ways and offers the choice.
class FirstUseDialog : public QDialog {
  Q_OBJECT
public:
  explicit FirstUseDialog(QWidget* parent = nullptr);
  OptionsWidget* options() const { return m_options; }
  static QString explanation();

private:
  OptionsWidget* m_options = nullptr;
};

}  // namespace samplelibrary
