// MainWindow: Build & Run on Ultimate, Reset Ultimate, the Ultimate dock and its status.
#include "MainWindow.hpp"

#include "DebugDocks.hpp"
#include "DebugViews.hpp"
#include "BitmapEditor.hpp"
#include "CharsetEditor.hpp"
#include "MediaEditor.hpp"
#include "SpriteEditor.hpp"
#include "UltimateLive.hpp"
#include "UltimateWatch.hpp"
#include "HardwareTestRunner.hpp"
#include "HardwareTestsPanel.hpp"
#include "Preferences.hpp"
#include "UltimateClient.hpp"
#include "UltimatePanel.hpp"
#include "UltimateSettings.hpp"

#include "c64core/Gcr.hpp"
#include "c64core/Media.hpp"

#include <QAction>
#include <QDockWidget>
#include <QFile>
#include <QFileInfo>
#include <QLabel>
#include <QLocale>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QPainter>
#include <QPainterPath>
#include <QStatusBar>
#include <QToolBar>

namespace {

QString sizeText(qint64 bytes) { return QLocale().toString(bytes) + QObject::tr(" bytes"); }

// The toolbar icon: a play triangle with a small "U".
QIcon ultimateIcon() {
  QPixmap pm(64, 64);
  pm.fill(Qt::transparent);
  QPainter p(&pm);
  p.setRenderHint(QPainter::Antialiasing);
  QPainterPath tri;
  tri.moveTo(10, 8);
  tri.lineTo(10, 56);
  tri.lineTo(50, 32);
  tri.closeSubpath();
  p.fillPath(tri, QColor(46, 157, 75));
  p.setPen(QPen(QColor(30, 60, 160), 6, Qt::SolidLine, Qt::RoundCap));
  QPainterPath u;
  u.moveTo(38, 36);
  u.lineTo(38, 50);
  u.quadTo(38, 60, 47, 60);
  u.quadTo(56, 60, 56, 50);
  u.lineTo(56, 36);
  p.drawPath(u);
  return QIcon(pm);
}

QByteArray readAll(const QString& path, QString* error) {
  QFile f(path);
  if (!f.open(QIODevice::ReadOnly)) {
    *error = QObject::tr("Could not read %1").arg(path);
    return {};
  }
  return f.readAll();
}

}  // namespace

void MainWindow::logUltimate(const QString& line) { log(tr("Ultimate: %1").arg(line)); }

void MainWindow::setupUltimate(QMenu* buildMenu, QToolBar* buildToolbar) {
  m_ultimate = new ultimate::Client(this);
  buildMenu->addSeparator();
  m_runUltimateAction =
      buildMenu->addAction(ultimateIcon(), tr("Build && Run on &Ultimate"), QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_R), this,
                           &MainWindow::buildAndRunOnUltimate);
  m_runUltimateAction->setObjectName("actionBuildAndRunOnUltimate");
  m_resetUltimateAction = buildMenu->addAction(tr("Reset Ultimate"), this, &MainWindow::resetUltimate);
  m_resetUltimateAction->setObjectName("actionResetUltimate");
  buildToolbar->addAction(m_runUltimateAction);

  m_ultimatePanel = new UltimatePanel(m_ultimate, this);
  m_ultimatePanel->log = [this](const QString& line) { log(line); };
  m_ultimatePanel->runFile = [this](const QString& path) { runOnUltimate(path); };
  m_ultimatePanel->allowWrites = [this] { return allowUltimateWrites(); };
  m_ultimateDock = new QDockWidget(tr("Ultimate"), this);
  m_ultimateDock->setObjectName("UltimateDock");
  m_ultimateDock->setWidget(m_ultimatePanel);
  addDockWidget(Qt::RightDockWidgetArea, m_ultimateDock);
  m_ultimateDock->hide();
  // Hardware Tests: *.hwtest.json run on the Ultimate or in VICE
  m_hwTests = new HardwareTestsPanel(this);
  m_hwTests->log = [this](const QString& line) { log(line); };
  m_hwTests->build = [this](std::function<void(bool)> done) {
    build([done](bool ok, const QString&, const QString&) { done(ok); });
  };
  m_hwTests->makeTarget = [this](HardwareTestsPanel::TargetKind kind, QString* error) -> hwtest::Target* {
    if (kind == HardwareTestsPanel::TargetKind::Vice) {
      const QString exe = viceFor(machine());
      if (exe.isEmpty() || !QFileInfo::exists(exe)) {
        *error = tr("VICE not found: set x64sc in Preferences.");
        return nullptr;
      }
      QStringList extra;
      for (const auto& a : c64::machines::viceArguments(machine(), model())) extra << QString::fromStdString(a);
      return new hwtest::ViceTarget(exe, extra);
    }
    QString why;
    if (!ultimateSupported(&why)) {
      *error = why;
      return nullptr;
    }
    const auto s = ultimate::Settings::load();
    if (!s.configured()) {
      *error = ultimate::Client::describe(ultimate::ErrorKind::NotConfigured, 0, {}, {}, {});
      return nullptr;
    }
    if (!allowUltimateWrites()) {
      *error = tr("Not allowed to write to the Ultimate.");
      return nullptr;
    }
    auto* t = new hwtest::UltimateTarget(m_ultimate);
    t->drive = s.drive;
    return t;
  };
  m_hwTestsDock = new QDockWidget(tr("Hardware Tests"), this);
  m_hwTestsDock->setObjectName("HardwareTestsDock");
  m_hwTestsDock->setWidget(m_hwTests);
  addDockWidget(Qt::BottomDockWidgetArea, m_hwTestsDock);
  m_hwTestsDock->hide();
  for (QDockWidget* d : {m_ultimateDock, m_hwTestsDock}) d->toggleViewAction()->setObjectName("actionShow" + d->objectName());
  for (QAction* a : menuBar()->actions())
    if (a->menu() && a->text().remove('&') == tr("View")) {
      a->menu()->addAction(m_ultimateDock->toggleViewAction());
      a->menu()->addAction(m_hwTestsDock->toggleViewAction());
    }

  m_ultimateStatus = new QLabel(this);
  m_ultimateStatus->setObjectName("ultimateStatusBar");
  statusBar()->addPermanentWidget(m_ultimateStatus);
  connect(m_ultimate, &ultimate::Client::replied, this, [this](bool ok, const QString& error) {
    const auto s = ultimate::Settings::load();
    const QString name = s.deviceName.isEmpty() ? s.host : s.deviceName;
    m_ultimateStatus->setText(
        QString("<span style=\"color:%1\">●</span> %2").arg(ok ? "#2e9d4b" : "#d23c3c", name.toHtmlEscaped()));
    m_ultimateStatus->setToolTip(ok ? tr("The Ultimate answered") : error);
  });
  // the Memory and Watches docks can read (and Memory write) the Ultimate's memory
  m_memoryView->setUltimate(m_ultimate, [this] { return allowUltimateWrites(); }, [this] { return currentLabels(); });
  m_watchPoller = new UltimateWatchPoller(m_ultimate, m_watchView, [this] { return currentLabels(); }, this);
  connect(m_watchView, &WatchView::ultimatePollToggled, m_watchPoller, &UltimateWatchPoller::setRunning);
  connect(m_watchPoller, &UltimateWatchPoller::polled, this, [this](bool ok, const QString& error) {
    if (!ok) statusBar()->showMessage(tr("Watches on the Ultimate: %1").arg(error), 5000);
  });
  applyUltimateSettings();
}

const c64::DebugInfo* MainWindow::currentLabels() const {
  if (const c64::DebugInfo* info = m_debug->debugInfo()) return info;
  return m_buildInfo ? &*m_buildInfo : nullptr;
}

void MainWindow::applyUltimateSettings() {
  if (!m_ultimate) return;
  const auto s = ultimate::Settings::load();
  s.apply(*m_ultimate);
  m_memoryView->setPollInterval(s.pollMs);
  m_watchPoller->setInterval(s.pollMs);
  m_watchPoller->setLogFile(s.watchLog);
  m_watchView->setUltimateAvailable(s.configured());
  if (m_ultimateStatus) {
    m_ultimateStatus->setText(s.configured() ? tr("Ultimate: %1").arg(s.deviceName.isEmpty() ? s.host : s.deviceName)
                                             : QString());
    m_ultimateStatus->setToolTip(s.configured() ? tr("Not checked yet in this session") : QString());
  }
  updateUltimateActions();
}

bool MainWindow::ultimateSupported(QString* why) const {
  QString reason;
  if (machine() != c64::MachineType::C64)
    reason = tr("The Ultimate is a C64: %1 programs don't run on it.")
                 .arg(QString::fromStdString(c64::machines::displayName(machine())));
  else if (model() == "dtv") reason = tr("C64 DTV programs need the DTV: the Ultimate is a plain C64.");
  else if (model() == "scpu") reason = tr("SuperCPU programs need a SuperCPU: the Ultimate is a plain C64.");
  else if (unsupportedMachine()) reason = tr("This project's machine isn't supported.");
  if (why) *why = reason;
  return reason.isEmpty();
}

void MainWindow::updateUltimateActions() {
  if (!m_runUltimateAction) return;
  QString why;
  const bool machineOk = ultimateSupported(&why);
  const bool building = m_buildAction && !m_buildAction->isEnabled();
  m_runUltimateAction->setEnabled(machineOk && !building);
  const QString key = m_runUltimateAction->shortcut().toString(QKeySequence::NativeText);
  const QString tip = key.isEmpty() ? tr("Build, then run on the Ultimate") : tr("Build, then run on the Ultimate (%1)").arg(key);
  m_runUltimateAction->setToolTip(machineOk ? tip : tr("Build & Run on Ultimate is off: %1").arg(why));
  m_runUltimateAction->setStatusTip(m_runUltimateAction->toolTip());
  if (m_hwTests && m_hwTestsFolder != m_baseDir) {   // another project: its test files
    m_hwTestsFolder = m_baseDir;
    m_hwTests->setFolder(m_baseDir);
  }
  const bool configured = ultimate::Settings::load().configured();
  for (auto* bar : findChildren<live::LiveBar*>()) {
    bar->setVisible(configured);
    bar->setEnabled(machineOk);
    bar->setToolTip(machineOk ? QString() : why);
    if (!machineOk && bar->isLive()) bar->setLive(false);
  }
}

bool MainWindow::allowUltimateWrites() {
  if (m_ultimateWritesAllowed) return true;
  const QString host = m_ultimate ? m_ultimate->host() : QString();
  const bool yes = confirmUltimateWrite
                       ? confirmUltimateWrite()
                       : QMessageBox::question(this, tr("Write to the Ultimate?"),
                                               tr("C64Wizard is about to write into the memory of the C64 at %1. "
                                                  "The program running there sees the change at once.\n\n"
                                                  "Allow writes to the Ultimate until you quit C64Wizard? (Its "
                                                  "settings and storage are never written.)")
                                                   .arg(host),
                                               QMessageBox::Yes | QMessageBox::No) == QMessageBox::Yes;
  m_ultimateWritesAllowed = yes;
  return yes;
}

void MainWindow::buildAndRunOnUltimate() {
  QString why;
  if (!ultimateSupported(&why)) {
    logUltimate(why);
    return;
  }
  if (!ultimate::Settings::load().configured()) {
    logUltimate(ultimate::Client::describe(ultimate::ErrorKind::NotConfigured, 0, {}, {}, {}));
    return;
  }
  build([this](bool ok, const QString& program, const QString&) {
    if (ok) runOnUltimate(program);
  });
}

void MainWindow::resetUltimate() {
  m_ultimate->reset([this](const ultimate::Reply& r) { logUltimate(r.ok ? tr("reset (%1 ms)").arg(r.elapsedMs) : r.error); });
}

bool MainWindow::runOnUltimate(const QString& path, std::function<void(bool)> done) {
  auto fail = [this, done](const QString& message) {
    logUltimate(message);
    if (done) done(false);
    return false;
  };
  const QString suffix = QFileInfo(path).suffix().toLower();
  if (suffix == "tap" || suffix == "t64")
    return fail(tr("%1 is a tape image: the Ultimate's REST API can't play tapes. Set the project's target to PRG or "
                   "D64 (Project > Project Settings…) to run it there.")
                    .arg(QFileInfo(path).fileName()));
  if (!ultimate::diskImageType(path).isEmpty()) {
    mountAndRunOnUltimate(path, std::move(done));
    return true;
  }
  QString error;
  const QByteArray bytes = readAll(path, &error);
  if (!error.isEmpty()) return fail(error);
  const QString name = QFileInfo(path).fileName();
  if (suffix == "crt") {
    logUltimate(tr("starting cartridge %1 (%2) on %3…").arg(name, sizeText(bytes.size()), m_ultimate->host()));
    m_ultimate->runCrt(bytes, [this, name, done](const ultimate::Reply& r) {
      logUltimate(r.ok ? tr("%1 started in %2 ms").arg(name).arg(r.elapsedMs) : r.error);
      if (done) done(r.ok);
    });
    return true;
  }
  if (suffix == "sid") {
    logUltimate(tr("playing %1 (%2) on %3…").arg(name, sizeText(bytes.size()), m_ultimate->host()));
    m_ultimate->sidPlay(bytes, 0, [this, name, done](const ultimate::Reply& r) {
      logUltimate(r.ok ? tr("%1 playing (%2 ms)").arg(name).arg(r.elapsedMs) : r.error);
      if (done) done(r.ok);
    });
    return true;
  }
  if (bytes.size() < 3) return fail(tr("%1 is not a program.").arg(name));
  runProgramOnUltimate(bytes, name, std::move(done));
  return true;
}

void MainWindow::runProgramOnUltimate(const QByteArray& prg, const QString& name, std::function<void(bool)> done) {
  const auto load = static_cast<quint16>(static_cast<unsigned char>(prg[0]) | static_cast<unsigned char>(prg[1]) << 8);
  logUltimate(tr("sending %1 (%2, loads at $%3) to %4…")
                  .arg(name, sizeText(prg.size()))
                  .arg(load, 4, 16, QLatin1Char('0'))
                  .arg(m_ultimate->host()));
  m_ultimate->runPrg(prg, [this, name, done](const ultimate::Reply& r) {
    logUltimate(r.ok ? tr("%1 is running (uploaded and started in %2 ms)").arg(name).arg(r.elapsedMs) : r.error);
    if (done) done(r.ok);
  });
}

void MainWindow::mountAndRunOnUltimate(const QString& image, std::function<void(bool)> done) {
  QString error;
  const QByteArray bytes = readAll(image, &error);
  if (!error.isEmpty()) {
    logUltimate(error);
    if (done) done(false);
    return;
  }
  const auto s = ultimate::Settings::load();
  const QString type = ultimate::diskImageType(image);
  const QString name = QFileInfo(image).fileName();
  const QString drive = QString(s.drive).toUpper();
  logUltimate(tr("mounting %1 (%2) on drive %3 of %4…").arg(name, sizeText(bytes.size()), drive, m_ultimate->host()));
  // "unlinked": the program may write to the disk, and nothing goes back to the Ultimate's storage
  m_ultimate->mount(s.drive, bytes, type, "unlinked", [this, bytes, type, name, drive, s, done](const ultimate::Reply& r) {
    if (!r.ok) {
      logUltimate(r.error);
      if (done) done(false);
      return;
    }
    logUltimate(tr("%1 mounted on drive %2 in %3 ms").arg(name, drive).arg(r.elapsedMs));
    if (s.diskAction == ultimate::DiskAction::MountOnly) {
      logUltimate(tr("type LOAD\"*\",8,1 and RUN on the C64 to start it (Preferences > Ultimate can run it for you)"));
      if (done) done(true);
      return;
    }
    // The API has no autostart: the disk's first program runs from memory, with the disk in
    // the drive for what it loads next.
    const auto first = firstDiskProgram(bytes, type);
    if (!first) {
      logUltimate(tr("%1 has no program to run; it stays mounted.").arg(name));
      if (done) done(false);
      return;
    }
    runProgramOnUltimate(first->first, first->second, done);
  });
}

void MainWindow::addLiveBar(DocumentEditor* editor) {
  std::optional<live::Kind> kind;
  if (qobject_cast<SpriteEditor*>(editor)) kind = live::Kind::Sprites;
  else if (qobject_cast<CharsetEditor*>(editor)) kind = live::Kind::Charset;
  else if (qobject_cast<BitmapEditor*>(editor)) kind = live::Kind::Bitmap;
  if (!kind || !m_ultimate) return;
  auto* bar = new live::LiveBar(*kind, editor, m_ultimate, [this] { return allowUltimateWrites(); }, editor);
  editor->addTopBar(bar);
  QString why;
  const bool c64 = ultimateSupported(&why);
  bar->setVisible(ultimate::Settings::load().configured());
  bar->setEnabled(c64);
  if (!c64) bar->setToolTip(why);
}
