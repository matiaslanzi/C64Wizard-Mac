#pragma once
// The Hardware Tests dock (View > Hardware Tests): picks a *.hwtest.json file (those in the
// project folder are listed), runs it on the Ultimate or in VICE (after building the project,
// if asked), shows each test's result and writes JUnit XML next to the test file
// (build/<name>-junit.xml).

#include "c64core/HardwareTest.hpp"

#include <QWidget>

#include <functional>

class QCheckBox;
class QComboBox;
class QLabel;
class QPushButton;
class QTreeWidget;

namespace hwtest {
class Runner;
class Target;
}  // namespace hwtest

class HardwareTestsPanel : public QWidget {
  Q_OBJECT
public:
  enum class TargetKind { Ultimate, Vice };
  explicit HardwareTestsPanel(QWidget* parent = nullptr);

  // set by MainWindow
  std::function<void(std::function<void(bool ok)>)> build;           // Build first
  std::function<hwtest::Target*(TargetKind kind, QString* error)> makeTarget;
  std::function<void(const QString&)> log;
  std::function<QString()> chooseFile;   // tests: instead of the file dialog

  void setFolder(const QString& folder);   // lists the *.hwtest.json in it (and below, 3 levels)
  void setFile(const QString& path);       // adds and selects it
  QString file() const;
  void setTarget(TargetKind kind);
  void setBuildFirst(bool on);
  bool run();                              // false if it can't start (the reason is logged)
  void stop();
  bool running() const;
  QString lastJUnitPath() const { return m_junit; }
  QTreeWidget* results() const { return m_tree; }
  QLabel* summary() const { return m_summary; }
  hwtest::Runner* runner() const { return m_runner; }
  static QString junitPathFor(const QString& testFile);

signals:
  void runFinished(int passed, int failed);

private:
  void startSuite(const c64::hwtest::Suite& suite);
  QComboBox* m_file = nullptr;
  QComboBox* m_target = nullptr;
  QCheckBox* m_buildFirst = nullptr;
  QPushButton* m_run = nullptr;
  QPushButton* m_stop = nullptr;
  QTreeWidget* m_tree = nullptr;
  QLabel* m_summary = nullptr;
  hwtest::Runner* m_runner = nullptr;
  hwtest::Target* m_current = nullptr;
  QString m_junit;
};
