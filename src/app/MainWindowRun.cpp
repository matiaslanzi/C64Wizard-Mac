// Running programs from the main window: in VICE, or in the C64 65XE NES Debugger (Retro Debugger)
// (see MainWindow.hpp).

#include "DebugDocks.hpp"
#include "DebugViews.hpp"
#include "FileTypes.hpp"
#include "Keybindings.hpp"
#include "MainWindow.hpp"
#include "QtConversions.hpp"
#include "RetroDebuggerLink.hpp"
#include "ToolPaths.hpp"

#include "c64core/RetroDebugger.hpp"

#include <QDir>
#include <QDockWidget>
#include <QFileInfo>
#include <QMessageBox>
#include <QPointer>
#include <QProcess>

#include <csignal>
#include <unistd.h>

namespace {
constexpr int kStartTimeoutMs = 5000;
constexpr int kQuitTimeoutMs = 3000;   // after this the debugger is killed
}  // namespace

void MainWindow::run() {
  if (unsupportedMachine()) {
    runProgram({}, {});   // says why Run is off
    return;
  }
  build([this](bool ok, const QString& program, const QString& symbols) {
    if (!ok) return;
    runProgram(program, symbols);
  });
}

bool MainWindow::runProgram(const QString& program, const QString& symbols) {
  if (unsupportedMachine()) {
    log(tr("Run is off: this project is for the %1, which isn't supported (only machines VICE emulates). Switch it "
           "to the C64 in Project > Project Settings….")
            .arg(qs(c64::machines::displayName(m_project->machine))));
    return false;
  }
  if (usesC64Debugger(ToolPaths::runWith())) return launchC64Debugger(program, symbols, debugDumpFor(program), false);
  return launchVice(program, symbols);
}

// The C64 65XE NES Debugger only does the plain C64; everything else runs in VICE.
bool MainWindow::usesC64Debugger(ToolPaths::Emulator chosen) const {
  return chosen == ToolPaths::Emulator::C64Debugger && machine() == c64::MachineType::C64 && model().empty();
}

QString MainWindow::debugDumpFor(const QString& program) const {
  const QFileInfo prg(c64::retrodebugger::mediaPath(program.toStdString()).c_str());
  const QString dbg = QDir(prg.absolutePath()).filePath(prg.completeBaseName() + ".dbg");
  return QFileInfo::exists(dbg) && !filetypes::isBasic(buildSource()) ? dbg : QString();
}

bool MainWindow::startProgram(const QString& program, const QStringList& args, const QString& dir) {
  return startDetached ? startDetached(program, args, dir) : QProcess::startDetached(program, args, dir);
}

// ====================================================================== VICE

QString MainWindow::viceFor(c64::MachineType m) const {
  return ToolPaths::load().emulatorProgram(qs(c64::machines::viceProgram(m, m == machine() ? model() : std::string())));
}

QString MainWindow::findVice() {
  const QString exe = viceFor(machine());
  if (!exe.isEmpty() && QFileInfo::exists(exe)) return exe;
  QMessageBox::warning(this, tr("VICE not found"),
                       viceProgramName() == "x64sc"
                           ? tr("Set the location of x64sc in Preferences.")
                           : tr("%1 programs run in VICE's %2, which comes with VICE next to x64sc. Set the "
                                "location of x64sc in Preferences (or of %2 in Preferences > Machines).")
                                 .arg(qs(c64::machines::displayName(machine())), viceProgramName()));
  return {};
}

bool MainWindow::launchVice(const QString& program, const QString& symbols) {
  const QString exe = findVice();
  if (exe.isEmpty()) return false;
  c64::ViceLaunch v;
  v.executable = exe.toStdString();
  v.extraArgs = c64::machines::viceArguments(machine(), model());
  v.program = program.toStdString();
  if (!symbols.isEmpty()) v.monitorCommands = symbols.toStdString();
  const auto argv = v.commandLine();
  QStringList args;
  for (std::size_t i = 1; i < argv.size(); ++i) args << qs(argv[i]);
  log(tr("Starting VICE: %1 %2").arg(qs(argv[0]), args.join(' ')));
  // "disk.d64:name" autostarts one file of a disk; the folder is the image's
  QString file = program;
  if (const int colon = static_cast<int>(file.lastIndexOf(':')); colon > 0 && !QFileInfo::exists(file)) file = file.left(colon);
  const bool ok = startProgram(exe, args, QFileInfo(file).absolutePath());
  if (!ok) log(tr("Could not start VICE."));
  return ok;
}

// ====================================================================== C64 65XE NES Debugger

bool MainWindow::c64DebuggerRunning() const { return m_c64Debugger && m_c64Debugger->state() != QProcess::NotRunning; }

void MainWindow::stopC64Debugger() {
  if (!c64DebuggerRunning()) return;
  // only what we started: its own process group
  const auto pid = static_cast<pid_t>(m_c64Debugger->processId());
  if (pid > 0) ::kill(-pid, SIGTERM);
  if (!m_c64Debugger->waitForFinished(kQuitTimeoutMs) && pid > 0) ::kill(-pid, SIGKILL);
}

bool MainWindow::launchC64Debugger(const QString& program, const QString& symbols, const QString& debugInfo, bool debugging) {
  const QString exe = c64debugger::executable(ToolPaths::load().c64Debugger);
  if (exe.isEmpty()) {
    QMessageBox::warning(this, tr("C64 65XE NES Debugger not found"),
                         tr("Set the location of C64 65XE NES Debugger (Retro Debugger.app) in Preferences, or choose "
                            "VICE there. You can get it from %1.")
                             .arg(c64debugger::kDownloadUrl));
    return false;
  }
  c64::retrodebugger::Launch l;
  l.program = program.toStdString();
  l.debugInfo = debugInfo.toStdString();
  if (!symbols.isEmpty() && QFileInfo::exists(symbols)) l.symbols = symbols.toStdString();
  if (debugging) l.breakpoints = writeBreakpointsFile(l).toStdString();
  const auto argv = c64::retrodebugger::arguments(l);
  if (argv.empty()) {
    log(tr("C64 65XE NES Debugger can't load %1 (it takes PRG, D64/G64, TAP, CRT and VSF files).")
            .arg(QFileInfo(program).fileName()));
    return false;
  }
  QStringList args;
  for (const auto& a : argv) args << qs(a);
  const QString dir = QFileInfo(QString::fromStdString(c64::retrodebugger::mediaPath(l.program))).absolutePath();
  log(tr("Starting C64 65XE NES Debugger: %1 %2").arg(exe, args.join(' ')));
  if (debugging) return debugInC64Debugger(exe, args, dir, program, symbols, debugInfo);
  const bool ok = startProgram(exe, args, dir);
  if (!ok) log(tr("Could not start C64 65XE NES Debugger."));
  return ok;
}

// The project's breakpoints, at the addresses the .dbg gives their lines, in a file next to the
// program. Returns its path, empty when it can't be written.
QString MainWindow::writeBreakpointsFile(const c64::retrodebugger::Launch& launch) {
  std::vector<std::uint16_t> addresses;
  std::optional<c64::DebugInfo> info;
  if (!launch.debugInfo.empty()) info = c64::DebugInfo::loadKickAss(launch.debugInfo, launch.symbols);
  for (const auto& bp : breakpointList()) {
    if (!bp.enabled || bp.isRaster()) continue;   // the debugger's file has address breakpoints only
    if (bp.file.isEmpty()) {
      if (bp.address >= 0) addresses.push_back(std::uint16_t(bp.address));
    } else if (info) {
      if (const auto r = info->resolveBreakpoint(bp.file.toStdString(), bp.line))
        addresses.insert(addresses.end(), r->addresses.begin(), r->addresses.end());
    }
  }
  const QFileInfo media(qs(c64::retrodebugger::mediaPath(launch.program)));
  const QString path = media.absoluteDir().filePath(media.completeBaseName() + ".breakpoints.txt");
  const bool written = writeFileBytes(path, QByteArray::fromStdString(c64::retrodebugger::breakpointsText(addresses)));
  if (!addresses.empty()) log(tr("%n breakpoint(s) passed to the debugger.", "", int(addresses.size())));
  return written ? path : QString();
}

// Starts the debugger as our own process, which Stop Debugging ends; with remote control on, the
// session's panels drive it.
bool MainWindow::debugInC64Debugger(const QString& exe, const QStringList& args, const QString& dir, const QString& program,
                                    const QString& symbols, const QString& debugInfo) {
  stopC64Debugger();
  // remote control: its WebSocket server is read from its settings when it starts
  const bool remote = ToolPaths::c64DebuggerRemote();
  if (remote) {
    QString note;
    RetroDebuggerLink::turnServerOn(QString(), &note);
    if (!note.isEmpty()) log(note);
  }
  delete m_c64Debugger;
  m_c64Debugger = new QProcess(this);
  m_c64Debugger->setWorkingDirectory(dir);
  m_c64Debugger->setStandardOutputFile(QProcess::nullDevice());
  m_c64Debugger->setStandardErrorFile(QProcess::nullDevice());
  m_c64Debugger->setChildProcessModifier([] { ::setpgid(0, 0); });
  connect(m_c64Debugger, &QProcess::finished, this, [this] {
    log(tr("C64 65XE NES Debugger closed."));
    if (m_debug->isRetroDebugger()) m_debug->stop();
    onDebugStateChanged(m_debug->state());
  });
  m_c64Debugger->start(exe, args);
  if (!m_c64Debugger->waitForStarted(kStartTimeoutMs)) {
    log(tr("Could not start C64 65XE NES Debugger (%1).").arg(m_c64Debugger->errorString()));
    return false;
  }
  if (remote) {
    log(tr("Debugging in the C64 65XE NES Debugger: its window and C64Wizard's panels both control it. "
           "Stop Debugging (%1) closes it.")
            .arg(keybindings::label("actionStopDebugging")));
    showDebugDocks();
    const quint16 port = RetroDebuggerLink::readSettings().port;
    QPointer<QProcess> proc = m_c64Debugger;
    m_debug->attachRetroDebugger(port, program, symbols, debugInfo, breakpointList(), m_watchpoints,
                                 [proc] { return proc && proc->state() != QProcess::NotRunning; });
  } else {
    log(tr("Debugging in the C64 65XE NES Debugger window: step, breakpoints and memory are there. "
           "Stop Debugging (%1) closes it.")
            .arg(keybindings::label("actionStopDebugging")));
  }
  onDebugStateChanged(m_debug->state());
  return true;
}
