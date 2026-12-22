// The Hardware Tests dock (see HardwareTestsPanel.hpp).

#include "HardwareTestsPanel.hpp"

#include "HardwareTestRunner.hpp"
#include "UiStyle.hpp"

#include <QCheckBox>
#include <QComboBox>
#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QTreeWidget>
#include <QVBoxLayout>

HardwareTestsPanel::HardwareTestsPanel(QWidget* parent) : QWidget(parent), m_runner(new hwtest::Runner(this)) {
  setObjectName("HardwareTestsPanel");
  auto* l = new QVBoxLayout(this);
  l->setContentsMargins(4, 4, 4, 4);
  auto* fileRow = new QHBoxLayout;
  m_file = new QComboBox(this);
  m_file->setObjectName("comboHardwareTestFile");
  m_file->setToolTip(tr("A test file (*.hwtest.json): the project folder's are listed"));
  m_file->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
  m_file->setMinimumContentsLength(16);
  auto* open = new QPushButton(tr("Open…"), this);
  open->setObjectName("buttonHardwareTestOpen");
  open->setAutoDefault(false);
  fileRow->addWidget(m_file, 1);
  fileRow->addWidget(open);
  l->addLayout(fileRow);
  auto* runRow = new QHBoxLayout;
  m_target = new QComboBox(this);
  m_target->setObjectName("comboHardwareTestTarget");
  m_target->addItem(tr("on the Ultimate"), int(TargetKind::Ultimate));
  m_target->addItem(tr("in VICE"), int(TargetKind::Vice));
  m_buildFirst = new QCheckBox(tr("Build first"), this);
  m_buildFirst->setObjectName("checkHardwareTestBuild");
  m_buildFirst->setChecked(true);
  m_buildFirst->setToolTip(tr("Build the project before the tests run"));
  m_run = new QPushButton(tr("Run Tests"), this);
  m_run->setObjectName("buttonHardwareTestRun");
  m_run->setAutoDefault(false);
  m_stop = new QPushButton(tr("Stop"), this);
  m_stop->setObjectName("buttonHardwareTestStop");
  m_stop->setAutoDefault(false);
  m_stop->setEnabled(false);
  runRow->addWidget(m_target);
  runRow->addWidget(m_buildFirst);
  runRow->addStretch(1);
  runRow->addWidget(m_run);
  runRow->addWidget(m_stop);
  l->addLayout(runRow);
  m_tree = new QTreeWidget(this);
  m_tree->setObjectName("hardwareTestResults");
  m_tree->setColumnCount(4);
  m_tree->setHeaderLabels({tr("Test"), tr("Result"), tr("Time"), tr("Details")});
  m_tree->setRootIsDecorated(false);
  m_tree->header()->setStretchLastSection(true);
  l->addWidget(m_tree, 1);
  m_summary = new QLabel(tr("Open a test file (*.hwtest.json) to run it."), this);
  m_summary->setObjectName("labelHardwareTestSummary");
  m_summary->setWordWrap(true);
  m_summary->setTextInteractionFlags(Qt::TextSelectableByMouse);
  l->addWidget(m_summary);

  connect(open, &QPushButton::clicked, this, [this] {
    const QString f = chooseFile ? chooseFile()
                                 : QFileDialog::getOpenFileName(this, tr("Open Hardware Tests"), QFileInfo(file()).absolutePath(),
                                                                tr("Hardware tests (*.hwtest.json *.json)"));
    if (!f.isEmpty()) setFile(f);
  });
  connect(m_run, &QPushButton::clicked, this, &HardwareTestsPanel::run);
  connect(m_stop, &QPushButton::clicked, this, &HardwareTestsPanel::stop);
  connect(m_runner, &hwtest::Runner::log, this, [this](const QString& line) {
    if (log) log(line);
  });
  connect(m_runner, &hwtest::Runner::caseStarted, this, [this](int index, const QString&) {
    if (auto* item = m_tree->topLevelItem(index)) item->setText(1, tr("running…"));
  });
  connect(m_runner, &hwtest::Runner::caseFinished, this, [this](int index, const c64::hwtest::CaseResult& r) {
    auto* item = m_tree->topLevelItem(index);
    if (!item) return;
    item->setText(1, r.passed ? tr("✔ passed") : r.skipped ? tr("– skipped") : tr("✘ failed"));
    item->setForeground(1, r.passed ? uistyle::okColor() : r.skipped ? QColor(128, 128, 128) : uistyle::failedColor());
    item->setText(2, QString::number(r.seconds, 'f', 2) + " s");
    item->setText(3, QString::fromStdString(r.failure));
    item->setToolTip(3, QString::fromStdString(r.failure));
  });
  connect(m_runner, &hwtest::Runner::finished, this, [this](int passed, int failed) {
    m_run->setEnabled(true);
    m_stop->setEnabled(false);
    const auto& suite = m_runner->suite();
    m_junit = junitPathFor(QString::fromStdString(suite.path));
    QDir().mkpath(QFileInfo(m_junit).absolutePath());
    QFile out(m_junit);
    const QString target = m_current ? m_current->name() : QString();
    if (out.open(QIODevice::WriteOnly | QIODevice::Truncate))
      out.write(
          QByteArray::fromStdString(c64::hwtest::junitXml(suite, m_runner->results(), target.toStdString(),
                                                          QDateTime::currentDateTime().toString(Qt::ISODate).toStdString())));
    m_summary->setText(tr("%1 passed, %2 failed on %3. JUnit XML: %4").arg(passed).arg(failed).arg(target, m_junit));
    if (m_current) m_current->deleteLater();
    m_current = nullptr;
    emit runFinished(passed, failed);
  });
}

QString HardwareTestsPanel::junitPathFor(const QString& testFile) {
  const QFileInfo f(testFile);
  QString base = f.fileName();
  base.remove(QStringLiteral(".hwtest.json")).remove(QStringLiteral(".json"));
  return QDir(f.absolutePath()).filePath("build/" + base + "-junit.xml");
}

void HardwareTestsPanel::setFolder(const QString& folder) {
  const QString keep = file();
  m_file->clear();
  if (!folder.isEmpty()) {
    QDirIterator it(folder, {"*.hwtest.json"}, QDir::Files, QDirIterator::Subdirectories);
    QStringList found;
    while (it.hasNext()) {
      const QString f = it.next();
      if (QDir(folder).relativeFilePath(f).count('/') <= 3) found << f;
    }
    found.sort();
    for (const QString& f : found) m_file->addItem(QDir(folder).relativeFilePath(f), f);
  }
  if (!keep.isEmpty() && QFileInfo::exists(keep)) setFile(keep);
}

void HardwareTestsPanel::setFile(const QString& path) {
  const QString clean = QFileInfo(path).absoluteFilePath();
  int i = m_file->findData(clean);
  if (i < 0) {
    m_file->addItem(QFileInfo(clean).fileName(), clean);
    i = m_file->count() - 1;
  }
  m_file->setCurrentIndex(i);
}

QString HardwareTestsPanel::file() const { return m_file->currentData().toString(); }

void HardwareTestsPanel::setTarget(TargetKind kind) { m_target->setCurrentIndex(m_target->findData(int(kind))); }
void HardwareTestsPanel::setBuildFirst(bool on) { m_buildFirst->setChecked(on); }
bool HardwareTestsPanel::running() const { return m_runner->running() || !m_run->isEnabled(); }

void HardwareTestsPanel::stop() {
  m_runner->stop();
  m_summary->setText(tr("Stopping after this step…"));
}

bool HardwareTestsPanel::run() {
  if (running()) return false;
  const QString path = file();
  std::string error;
  const auto suite = path.isEmpty() ? std::nullopt : c64::hwtest::loadSuite(path.toStdString(), &error);
  if (!suite) {
    const QString why = path.isEmpty() ? tr("Open a test file (*.hwtest.json) first.")
                                       : tr("%1: %2").arg(QFileInfo(path).fileName(), QString::fromStdString(error));
    m_summary->setText(why);
    if (log) log(tr("Hardware tests: %1").arg(why));
    return false;
  }
  m_tree->clear();
  for (const auto& t : suite->tests) {
    auto* item = new QTreeWidgetItem(m_tree, {QString::fromStdString(t.name), tr("waiting"), QString(), QString()});
    item->setToolTip(0, item->text(0));
  }
  m_run->setEnabled(false);
  m_stop->setEnabled(true);
  if (m_buildFirst->isChecked() && build) {
    m_summary->setText(tr("Building…"));
    build([this, s = *suite](bool ok) {
      if (!ok) {
        m_summary->setText(tr("The build failed: the tests didn't run."));
        m_run->setEnabled(true);
        m_stop->setEnabled(false);
        emit runFinished(0, static_cast<int>(s.tests.size()));
        return;
      }
      startSuite(s);
    });
    return true;
  }
  startSuite(*suite);
  return true;
}

void HardwareTestsPanel::startSuite(const c64::hwtest::Suite& suite) {
  QString error;
  m_current = makeTarget ? makeTarget(TargetKind(m_target->currentData().toInt()), &error) : nullptr;
  if (!m_current) {
    m_summary->setText(error.isEmpty() ? tr("No machine to test on.") : error);
    if (log) log(tr("Hardware tests: %1").arg(m_summary->text()));
    m_run->setEnabled(true);
    m_stop->setEnabled(false);
    emit runFinished(0, static_cast<int>(suite.tests.size()));
    return;
  }
  m_current->setParent(this);
  m_summary->setText(tr("Running on %1…").arg(m_current->name()));
  m_runner->start(suite, m_current);
}
