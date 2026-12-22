// One debugging run in VICE (see DebugSession.hpp).

#include "DebugSession.hpp"

#include "RetroDebuggerLink.hpp"
#include "ViceConnection.hpp"

#include "c64core/DebugTools.hpp"
#include "c64core/Toolchain.hpp"

#include <QFile>
#include <QFileInfo>
#include <QHostAddress>
#include <QJsonObject>
#include <QProcess>
#include <QTcpServer>
#include <QTimer>

#include <memory>
#include <set>
#include <signal.h>
#include <unistd.h>

using namespace c64::vice;

namespace {

quint16 freeLocalPort() {
  QTcpServer probe;
  if (!probe.listen(QHostAddress::LocalHost, 0)) return 6502;
  const quint16 port = probe.serverPort();
  probe.close();
  return port;
}

// bin/x64sc is a shell script that starts VICE.app, which starts the emulator: signal the whole
// process group VICE runs in (created for it in start(), so it only holds processes we started).
void signalVice(QProcess* p, int sig) {
  if (!p || p->state() == QProcess::NotRunning) return;
  const auto pid = static_cast<pid_t>(p->processId());
  if (pid > 0) ::kill(-pid, sig);
}

int registerOrder(const QString& name) {
  static const QStringList order{"PC", "A", "X", "Y", "SP", "FL"};
  const int i = static_cast<int>(order.indexOf(name));
  return i < 0 ? 100 : i;
}

}  // namespace

DebugSession::DebugSession(QObject* parent) : QObject(parent) {
  m_conn = new ViceConnection(this);
  connect(m_conn, &ViceConnection::connected, this, &DebugSession::onConnected);
  connect(m_conn, &ViceConnection::connectFailed, this, [this](const QString& why) {
    emit message(tr("Could not connect to VICE: %1").arg(why));
    stop();
  });
  connect(m_conn, &ViceConnection::disconnected, this, [this] {
    if (m_quitting || m_state == State::Idle) return;
    emit message(tr("Lost the connection to VICE."));
    stop();
  });
  connect(m_conn, &ViceConnection::stopped, this, &DebugSession::onStopped);
  connect(m_conn, &ViceConnection::resumed, this, [this](quint16 pc) {
    m_pc = pc;
    if (m_holdStops == 0 && m_state == State::Paused) setState(State::Running);
  });
  connect(m_conn, &ViceConnection::jammed, this,
          [this](quint16 pc) { emit message(tr("The CPU jammed at $%1.").arg(pc, 4, 16, QLatin1Char('0'))); });
  connect(m_conn, &ViceConnection::registersReported, this, &DebugSession::updateRegisters);
  connect(m_conn, &ViceConnection::checkpointHit, this, &DebugSession::onCheckpointHit);
  connect(m_conn, &ViceConnection::protocolError, this, [this](const QString& m) { emit message(m); });

  m_killTimer = new QTimer(this);
  m_killTimer->setSingleShot(true);
  connect(m_killTimer, &QTimer::timeout, this, [this] {
    // only the VICE this session started
    if (m_vice && m_vice->state() != QProcess::NotRunning) {
      emit message(tr("VICE did not quit; stopping it (pid %1).").arg(m_vice->processId()));
      signalVice(m_vice, SIGKILL);
    }
  });
}

DebugSession::~DebugSession() {
  if (m_vice && m_vice->state() != QProcess::NotRunning) {
    m_vice->disconnect(this);
    signalVice(m_vice, SIGTERM);
    if (!m_vice->waitForFinished(1500)) {
      signalVice(m_vice, SIGKILL);
      m_vice->waitForFinished(1000);
    }
  }
}

void DebugSession::setState(State s) {
  if (m_state == s) return;
  m_state = s;
  emit stateChanged(s);
}

bool DebugSession::start(const QString& viceExecutable, const QString& program, const QString& viceSymbols,
                         const QString& debugDump, const QList<Breakpoint>& breakpoints, const QList<Watchpoint>& watchpoints) {
  if (isActive()) return false;
  m_program = QFileInfo(program).absoluteFilePath();
  m_breakpoints = breakpoints;
  m_watchpoints = watchpoints;
  m_checkpoints.clear();
  m_temporary.clear();
  m_hits.clear();
  m_errors.clear();
  m_autoResume = false;
  m_rasterStop = false;
  m_afterStep = nullptr;
  m_syncing = false;
  m_resumeWhenSynced = false;
  m_prgData.clear();
  m_programSeen = true;
  if (QFile f(m_program); m_program.endsWith(".prg", Qt::CaseInsensitive) && f.open(QIODevice::ReadOnly)) {
    const QByteArray all = f.readAll();
    if (all.size() > 2) {
      m_prgLoad = static_cast<quint16>(static_cast<quint8>(all[0]) | static_cast<quint8>(all[1]) << 8);
      m_prgData = all.mid(2);
      m_programSeen = false;
    }
  }
  m_registers.clear();
  m_holdStops = 0;
  m_quitting = false;
  m_info.reset();
  if (!debugDump.isEmpty() && QFileInfo::exists(debugDump)) {
    std::string error;
    m_info = c64::DebugInfo::loadKickAss(debugDump.toStdString(), viceSymbols.toStdString(), &error);
    if (!m_info) emit message(tr("Could not read debug info: %1").arg(QString::fromStdString(error)));
  } else {
    emit message(tr("No debug info for this program: breakpoints and source lines are not available."));
  }

  c64::ViceLaunch v;
  v.executable = viceExecutable.toStdString();
  v.binaryMonitor = true;
  v.binaryMonitorPort = freeLocalPort();
  if (!viceSymbols.isEmpty() && QFileInfo::exists(viceSymbols)) v.monitorCommands = viceSymbols.toStdString();
  // no -autostart: the program is started through the monitor once breakpoints are set,
  // so even a breakpoint on its first instruction is hit
  const auto argv = v.commandLine();
  QStringList args;
  for (std::size_t i = 1; i < argv.size(); ++i) args << QString::fromStdString(argv[i]);
  args << m_extraArgs;

  m_vice = new QProcess(this);
  m_vice->setWorkingDirectory(QFileInfo(program).absolutePath());
  m_vice->setStandardOutputFile(QProcess::nullDevice());
  m_vice->setStandardErrorFile(QProcess::nullDevice());
  m_vice->setChildProcessModifier([] { ::setpgid(0, 0); });   // own process group, see signalVice
  connect(m_vice, &QProcess::finished, this, [this] { finish(); });
  connect(m_vice, &QProcess::errorOccurred, this, [this](QProcess::ProcessError e) {
    if (e == QProcess::FailedToStart) {
      emit message(tr("Could not start VICE (%1).").arg(m_vice->program()));
      finish();
    }
  });
  emit message(tr("Starting VICE: %1 %2").arg(viceExecutable, args.join(' ')));
  setState(State::Starting);
  m_vice->start(viceExecutable, args);
  m_conn->connectToVice(static_cast<quint16>(v.binaryMonitorPort), 20000,
                        [this] { return m_vice && m_vice->state() != QProcess::NotRunning; });
  return true;
}

void DebugSession::onConnected() {
  emit message(tr("Connected to the VICE monitor."));
  m_conn->send(Command::RegistersAvailable, registersAvailableBody(), [this](const Response& r) {
    auto regs = parseRegistersAvailable(r.body);
    if (!regs) return;
    m_registers.clear();
    for (const auto& d : *regs) m_registers.append({QString::fromStdString(d.name), d.id, d.bits, 0});
    std::stable_sort(m_registers.begin(), m_registers.end(),
                     [](const Register& a, const Register& b) { return registerOrder(a.name) < registerOrder(b.name); });
  });
  m_conn->send(Command::BanksAvailable, {}, [this](const Response& r) {
    m_banks.clear();
    if (auto banks = parseBanksAvailable(r.body))
      for (const auto& b : *banks) {
        m_banks.insert(QString::fromStdString(b.name), b.id);
        if (b.name == "cpu") m_cpuBank = b.id;   // memory as the CPU sees it
      }
  });
  syncBreakpoints([this] {
    m_conn->send(Command::Autostart, autostartBody(m_program.toStdString(), true), [this](const Response& r) {
      if (!r.ok()) {
        emit message(tr("VICE could not autostart %1.").arg(m_program));
        return;
      }
      m_conn->send(Command::Exit, {}, [this](const Response&) {
        if (m_state == State::Starting) setState(State::Running);
      });
    });
  });
}

void DebugSession::onStopped(quint16 pc) {
  m_pc = pc;
  if (m_afterStep) {   // resuming from a raster stop: out of the line's window now
    auto next = std::move(m_afterStep);
    m_afterStep = nullptr;
    next();
    return;
  }
  if (m_state == State::Starting || m_holdStops > 0 || m_quitting) return;   // our own commands stopped it
  if (m_autoResume) {   // an ignored hit: continue as if nothing happened
    m_autoResume = false;
    m_conn->send(Command::Exit);
    return;
  }
  const int offset = pc - m_prgLoad;
  if (!m_programSeen && offset >= 0 && offset < m_prgData.size()) {
    // is it the program's code at the PC, or other code there before the program was loaded?
    const quint16 end = static_cast<quint16>(std::min<int>(pc + 2, m_prgLoad + static_cast<int>(m_prgData.size()) - 1));
    m_conn->send(Command::MemoryGet, memoryGetBody(pc, end, m_cpuBank), [this, offset](const Response& r) {
      auto bytes = r.ok() ? parseMemoryGet(r.body) : std::nullopt;
      const QByteArray want = m_prgData.mid(offset, bytes ? static_cast<qsizetype>(bytes->size()) : 0);
      if (bytes && !bytes->empty() &&
          QByteArray(reinterpret_cast<const char*>(bytes->data()), static_cast<qsizetype>(bytes->size())) == want) {
        m_programSeen = true;
        acceptStop();
        return;
      }
      for (const QString& key : std::as_const(m_pcHits))   // that hit didn't count
        if (m_hits.value(key) > 0) --m_hits[key];
      m_pcHits.clear();
      emit hitCountsChanged();
      m_conn->send(Command::Exit);
    });
    return;
  }
  m_programSeen = true;
  acceptStop();
}

void DebugSession::acceptStop() {
  m_pcHits.clear();
  if (!m_temporary.isEmpty()) deleteTemporaryCheckpoints();   // run to cursor ended (there or elsewhere)
  // fresh registers first (and the BASIC line), then tell the UI where we are
  if (m_basicAddr) {
    m_conn->send(Command::MemoryGet, memoryGetBody(m_basicAddr, m_basicAddr + 1, m_cpuBank), [this](const Response& r) {
      const auto b = r.ok() ? parseMemoryGet(r.body) : std::nullopt;
      const bool direct = !b || b->size() < 2 || (*b)[1] == 0xff;
      m_basicLine = direct ? -1 : ((*b)[0] | (*b)[1] << 8);
      const bool stepping = m_basicStepping;
      m_basicStepping = false;
      if (direct && stepping) {   // the program ended: BASIC is back at READY.
        emit message(tr("The BASIC program has ended."));
        m_conn->send(Command::Exit);
        return;
      }
      setState(State::Paused);
      m_conn->send(Command::RegistersGet, registersGetBody(), [this](const Response&) { emit stoppedAt(m_pc); });
    });
    return;
  }
  setState(State::Paused);
  m_conn->send(Command::RegistersGet, registersGetBody(), [this](const Response&) { emit stoppedAt(m_pc); });
}

void DebugSession::stepBasicLine() {
  if (m_state != State::Paused || !m_basicAddr) return;
  runUntilBasicLine("A != $ff", tr("Stepping to the next BASIC line"));
}

void DebugSession::runUntilBasicLine(const std::string& condition, const QString& what) {
  m_rasterStop = false;
  m_basicStepping = true;
  setState(State::Running);
  emit message(what);
  ++m_holdStops;
  const auto hi = static_cast<quint16>(m_basicAddr + 1);
  m_conn->send(Command::CheckpointSet, checkpointSetBody(hi, hi, true, true, kOpStore, false),
               [this, condition](const Response& r) {
                 auto c = parseCheckpointInfo(r.body);
                 if (!c || !r.ok()) {
                   m_conn->send(Command::Exit, {}, [this](const Response&) { m_holdStops = std::max(0, m_holdStops - 1); });
                   return;
                 }
                 m_temporary.append(c->number);
                 m_conn->send(Command::ConditionSet, conditionSetBody(c->number, condition), [this](const Response&) {
                   m_conn->send(Command::Exit, {}, [this](const Response&) { m_holdStops = std::max(0, m_holdStops - 1); });
                 });
               });
}

void DebugSession::updateRegisters(const std::vector<RegisterValue>& values) {
  for (const auto& v : values)
    for (auto& r : m_registers)
      if (r.id == v.id) r.value = v.value;
  for (const auto& r : m_registers)
    if (r.name == "PC") m_pc = r.value;
  emit registersChanged();
}

void DebugSession::setBasicProgram(quint16 lineAddress, const QString& file, const std::map<int, int>& numbers) {
  m_basicAddr = lineAddress;
  m_basicFile = lineAddress ? QFileInfo(file).absoluteFilePath() : QString();
  m_basicNumbers = lineAddress ? numbers : std::map<int, int>{};
  m_basicLine = -1;
}

std::optional<int> DebugSession::basicNumberFor(int sourceLine) const {
  const auto it = m_basicNumbers.lower_bound(sourceLine);
  if (it == m_basicNumbers.end()) return std::nullopt;
  return it->second;
}

// True just after BASIC stored the high byte of this line number (the low byte comes first,
// and every ROM stores the high byte with STA, so A holds it).
std::string DebugSession::basicLineCondition(int number) const {
  char buf[96];
  std::snprintf(buf, sizeof buf, "(@cpu:$%04x == $%02x) && (A == $%02x)", m_basicAddr, number & 0xff, (number >> 8) & 0xff);
  return buf;
}

std::string DebugSession::rasterCondition(int line) {
  char buf[64];
  std::snprintf(buf, sizeof buf, "(RL == $%x) && (CY < $%x)", line & 0x1ff, kRasterWindow);
  return buf;
}

QString DebugSession::Breakpoint::key() const {
  if (isRaster()) return QString("raster:%1").arg(rasterLine);
  if (file.isEmpty()) return QString("$%1").arg(address & 0xffff, 4, 16, QLatin1Char('0'));
  return file + ":" + QString::number(line);
}

QString DebugSession::Watchpoint::key() const { return "watch:" + expression.trimmed(); }

namespace {
// Both conditions must hold; either may be empty.
std::string bothConditions(const std::string& a, const std::string& b) { return b.empty() ? a : "(" + a + ") && (" + b + ")"; }
}  // namespace

struct DebugSession::Checkpoint {
  quint16 start = 0, end = 0;
  std::uint8_t ops = kOpExec;
  std::string condition;   // VICE syntax
  Owner owner;
};

struct DebugSession::SyncPlan {
  std::vector<Checkpoint> wanted;             // one per enabled breakpoint address and watchpoint
  QMap<QString, QList<int>> unresolved;       // file -> lines without code
  QMap<QString, QString> errors;              // breakpoint or watchpoint key -> why it can't be set
};

// The condition in VICE's syntax (empty for none); nullopt, and noted in errors, when it can't be
// translated.
std::optional<std::string> DebugSession::viceCondition(const QString& key, const QString& condition, SyncPlan& plan) const {
  if (condition.trimmed().isEmpty()) return std::string();
  std::string error;
  auto translated = c64::toViceCondition(condition.toStdString(), debugInfo(), &error);
  if (!translated) plan.errors[key] = tr("Condition: %1").arg(QString::fromStdString(error));
  return translated;
}

// What VICE should have for a breakpoint: a checkpoint for each of its addresses.
void DebugSession::planBreakpoint(const Breakpoint& bp, SyncPlan& plan) const {
  const bool basic = !bp.isRaster() && m_basicAddr && QFileInfo(bp.file).absoluteFilePath() == m_basicFile;
  std::optional<int> basicNumber;
  std::vector<std::uint16_t> addresses;
  if (basic) {
    basicNumber = basicNumberFor(bp.line);
    if (!basicNumber) {
      plan.unresolved[bp.file].append(bp.line);
      return;
    }
  } else if (!bp.isRaster() && !bp.file.isEmpty()) {
    std::optional<c64::DebugInfo::Resolved> resolved;
    if (debugInfo()) resolved = debugInfo()->resolveBreakpoint(bp.file.toStdString(), bp.line);
    if (!resolved) {
      plan.unresolved[bp.file].append(bp.line);
      return;
    }
    addresses = resolved->addresses;
  } else if (!bp.isRaster() && bp.address >= 0 && bp.address <= 0xffff) {
    addresses.push_back(static_cast<std::uint16_t>(bp.address));
  }
  if (!bp.enabled) return;
  const auto condition = viceCondition(bp.key(), bp.condition, plan);
  if (!condition) return;
  if (bp.isRaster()) {
    // any instruction that starts early in the line: VICE's RL is the raster line, CY the
    // cycle in it. The window is wide enough for an instruction to start in it on a line
    // where the VIC-II steals cycles; resuming steps out of it (see resume()).
    plan.wanted.push_back({0x0000,
                           0xffff,
                           kOpExec,
                           bothConditions(rasterCondition(bp.rasterLine), *condition),
                           {bp.key(), bp.ignoreCount, false, true}});
  } else if (basic) {
    const auto hi = static_cast<quint16>(m_basicAddr + 1);
    plan.wanted.push_back({hi,
                           hi,
                           kOpStore,
                           bothConditions(basicLineCondition(*basicNumber), *condition),
                           {bp.key(), bp.ignoreCount, false, false, *basicNumber}});
  } else {
    for (auto a : addresses) plan.wanted.push_back({a, a, kOpExec, *condition, {bp.key(), bp.ignoreCount, false}});
  }
}

void DebugSession::planWatchpoint(const Watchpoint& wp, SyncPlan& plan) const {
  if (!wp.enabled || (!wp.onLoad && !wp.onStore)) return;
  std::string error;
  const auto address = c64::evaluateAddress(wp.expression.toStdString(), debugInfo(), &error);
  if (!address) {
    plan.errors[wp.key()] = QString::fromStdString(error);
    return;
  }
  const auto condition = viceCondition(wp.key(), wp.condition, plan);
  if (!condition) return;
  const int last = std::min(0xffff, *address + std::max(1, wp.length) - 1);
  const std::uint8_t ops = static_cast<std::uint8_t>((wp.onLoad ? kOpLoad : 0) | (wp.onStore ? kOpStore : 0));
  plan.wanted.push_back({*address, static_cast<quint16>(last), ops, *condition, {wp.key(), 0, true}});
}

void DebugSession::syncBreakpoints(std::function<void()> done, bool resumeAfter) {
  SyncPlan plan;
  for (const auto& bp : m_breakpoints) planBreakpoint(bp, plan);
  for (const auto& wp : m_watchpoints) planWatchpoint(wp, plan);
  emit unresolvedBreakpoints(plan.unresolved);
  if (plan.errors != m_errors) {
    m_errors = plan.errors;
    for (auto it = plan.errors.cbegin(); it != plan.errors.cend(); ++it) emit message(tr("%1: %2").arg(it.key(), it.value()));
    emit breakpointErrorsChanged();
  }
  if (!m_conn->isConnected()) {
    if (done) done();
    return;
  }

  // Simple and reliable: remove what we set before, then set everything again.
  std::vector<quint32> remove;
  for (const auto& [number, owner] : m_checkpoints) remove.push_back(number);
  m_checkpoints.clear();
  if (remove.empty() && plan.wanted.empty()) {
    if (done) done();
    return;
  }
  const int generation = ++m_syncGeneration;
  // Continue asked for while the checkpoints are being set waits for them: a command VICE gets
  // after Exit would stop the machine again.
  m_syncing = true;
  done = [this, generation, done] {
    if (generation == m_syncGeneration) {
      m_syncing = false;
      if (m_resumeWhenSynced) {
        m_resumeWhenSynced = false;
        continueMachine();
      }
    }
    if (done) done();
  };
  // Commands sent while the machine runs stop it; resume it afterwards without reporting
  // that stop to the user.
  if (resumeAfter) {
    ++m_holdStops;
    done = [this, done] {
      m_conn->send(Command::Exit, {}, [this](const Response&) { m_holdStops = std::max(0, m_holdStops - 1); });
      if (done) done();
    };
  }
  auto left = std::make_shared<int>(static_cast<int>(remove.size() + plan.wanted.size()));
  auto step = [left, done] {
    if (--*left == 0 && done) done();
  };
  for (quint32 number : remove)
    m_conn->send(Command::CheckpointDelete, checkpointNumberBody(number), [step](const Response&) { step(); });
  for (const auto& w : plan.wanted) setCheckpoint(w, generation, step);
}

// Sets one checkpoint, then its condition; step is called when VICE has answered.
void DebugSession::setCheckpoint(const Checkpoint& w, int generation, const std::function<void()>& step) {
  m_conn->send(Command::CheckpointSet, checkpointSetBody(w.start, w.end, true, true, w.ops),
               [this, w, step, generation](const Response& r) {
                 auto c = parseCheckpointInfo(r.body);
                 if (!c || !r.ok()) {
                   emit message(tr("VICE refused a checkpoint at $%1.").arg(w.start, 4, 16, QLatin1Char('0')));
                   step();
                   return;
                 }
                 if (generation != m_syncGeneration) {   // a newer synchronization took over: drop it
                   m_conn->send(Command::CheckpointDelete, checkpointNumberBody(c->number));
                   step();
                   return;
                 }
                 m_checkpoints[c->number] = w.owner;
                 if (w.condition.empty()) {
                   step();
                   return;
                 }
                 m_conn->send(Command::ConditionSet, conditionSetBody(c->number, w.condition),
                              [this, w, step](const Response& cr) {
                                if (!cr.ok()) {
                                  m_errors[w.owner.key] =
                                      tr("VICE did not accept the condition \"%1\"").arg(QString::fromStdString(w.condition));
                                  emit message(tr("%1: %2").arg(w.owner.key, m_errors[w.owner.key]));
                                  emit breakpointErrorsChanged();
                                }
                                step();
                              });
               });
}

void DebugSession::setBreakpoints(const QList<Breakpoint>& breakpoints) {
  if (m_retro) {
    m_breakpoints = breakpoints;
    retroSync();
    return;
  }
  if (breakpoints == m_breakpoints && m_state != State::Idle) return;
  m_breakpoints = breakpoints;
  if (m_state == State::Idle || !m_conn->isConnected()) return;   // set once connected
  syncBreakpoints({}, m_state == State::Running);
}

void DebugSession::setWatchpoints(const QList<Watchpoint>& watchpoints) {
  if (m_retro) {
    m_watchpoints = watchpoints;
    retroSync();
    return;
  }
  if (watchpoints == m_watchpoints && m_state != State::Idle) return;
  m_watchpoints = watchpoints;
  if (m_state == State::Idle || !m_conn->isConnected()) return;
  syncBreakpoints({}, m_state == State::Running);
}

void DebugSession::onCheckpointHit(const CheckpointInfo& c) {
  if (m_temporary.contains(c.number)) return;   // run to cursor arrived; onStopped deletes them
  if (m_state == State::Starting) return;       // while autostarting: that stop is passed over too
  const auto it = m_checkpoints.find(c.number);
  if (it == m_checkpoints.end()) return;
  const Owner& owner = it->second;
  const int hits = ++m_hits[owner.key];
  m_pcHits.insert(owner.key);
  emit hitCountsChanged();
  if (hits <= owner.ignoreCount) {
    m_autoResume = true;   // the stop that follows is passed over
    return;
  }
  if (owner.basicLine >= 0) {
    emit message(tr("Breakpoint hit at BASIC line %1").arg(owner.basicLine));
    return;
  }
  if (owner.raster) {
    m_rasterStop = true;
    emit message(tr("Raster line %1 reached (PC $%2)").arg(owner.key.mid(7)).arg(c.start, 4, 16, QLatin1Char('0')));
    return;
  }
  if (owner.watchpoint)
    emit message(tr("Watchpoint %1 hit (%2 at $%3)")
                     .arg(owner.key.mid(6), (c.operation & kOpStore) ? tr("write") : tr("read"))
                     .arg(c.start, 4, 16, QLatin1Char('0')));
  else emit message(tr("Breakpoint hit at $%1").arg(c.start, 4, 16, QLatin1Char('0')));
}

void DebugSession::deleteTemporaryCheckpoints() {
  for (quint32 n : m_temporary) m_conn->send(Command::CheckpointDelete, checkpointNumberBody(n));
  m_temporary.clear();
}

void DebugSession::runTo(const QList<quint16>& addresses) {
  if (m_retro) {
    retroRunTo(addresses);
    return;
  }
  if (m_state != State::Paused || addresses.isEmpty()) return;
  m_rasterStop = false;
  setState(State::Running);
  QStringList where;
  for (quint16 a : addresses) where << QString("$%1").arg(a, 4, 16, QLatin1Char('0'));
  emit message(tr("Running to %1").arg(where.join(", ")));
  // a stop VICE reports while the checkpoints are set is ours, not the end of the run
  ++m_holdStops;
  auto left = std::make_shared<int>(static_cast<int>(addresses.size()));
  for (quint16 a : addresses) {
    // ordinary checkpoints, deleted at the next stop: VICE 3.10 does not stop on ones set
    // with its "temporary" flag through the binary monitor
    m_conn->send(Command::CheckpointSet, checkpointSetBody(a, a, true, true, kOpExec, false), [this, left](const Response& r) {
      if (auto c = parseCheckpointInfo(r.body); c && r.ok()) m_temporary.append(c->number);
      if (--*left == 0) m_conn->send(Command::Exit, {}, [this](const Response&) { m_holdStops = std::max(0, m_holdStops - 1); });
    });
  }
}

bool DebugSession::runToLine(const QString& file, int line) {
  if (m_retro) {
    if (m_state != State::Paused || !m_info) return false;
    const auto r = m_info->resolveBreakpoint(file.toStdString(), line);
    if (!r || r->addresses.empty()) return false;
    QList<quint16> a;
    for (auto x : r->addresses) a.append(x);
    retroRunTo(a);
    return true;
  }
  if (m_state == State::Paused && m_basicAddr && QFileInfo(file).absoluteFilePath() == m_basicFile) {
    const auto number = basicNumberFor(line);
    if (!number) return false;
    runUntilBasicLine(basicLineCondition(*number), tr("Running to BASIC line %1").arg(*number));
    m_basicStepping = false;   // a stop elsewhere (READY.) is still a stop
    return true;
  }
  if (m_state != State::Paused || !m_info) return false;
  const auto r = m_info->resolveBreakpoint(file.toStdString(), line);
  if (!r || r->addresses.empty()) return false;
  QList<quint16> addresses;
  for (auto a : r->addresses) addresses.append(a);
  runTo(addresses);
  return true;
}

void DebugSession::pause() {
  if (m_retro) {
    if (m_state == State::Running)
      m_retro->call("pause", {}, [this](int, const QJsonObject&, const QByteArray&) { retroStopped(); });
    return;
  }
  if (m_state != State::Running) return;
  m_conn->send(Command::Ping);   // any command stops the machine and reports where
}

void DebugSession::resume() {
  if (m_retro) {
    if (m_state != State::Paused) return;
    setState(State::Running);
    m_retro->call("continue");
    return;
  }
  if (m_state != State::Paused) return;
  setState(State::Running);
  if (m_syncing) {
    m_resumeWhenSynced = true;
    return;
  }
  continueMachine();
}

void DebugSession::continueMachine() {
  if (!m_rasterStop) {
    m_conn->send(Command::Exit);
    return;
  }
  // Paused on a raster line: the next instructions start in the same line's window and would
  // stop again. Step past it with the raster checkpoints off, then turn them on and go.
  m_rasterStop = false;
  std::vector<quint32> raster;
  for (const auto& [number, owner] : m_checkpoints)
    if (owner.raster) raster.push_back(number);
  ++m_holdStops;
  for (quint32 n : raster) m_conn->send(Command::CheckpointToggle, checkpointToggleBody(n, false));
  m_afterStep = [this, raster] {
    for (quint32 n : raster) m_conn->send(Command::CheckpointToggle, checkpointToggleBody(n, true));
    m_conn->send(Command::Exit, {}, [this](const Response&) { m_holdStops = std::max(0, m_holdStops - 1); });
  };
  m_conn->send(Command::AdvanceInstructions, advanceInstructionsBody(false, kRasterLeaveSteps));
}

void DebugSession::stepInto() {
  if (m_retro) {
    retroStep("step/instruction");
    return;
  }
  if (m_state != State::Paused) return;
  m_rasterStop = false;
  setState(State::Running);
  m_conn->send(Command::AdvanceInstructions, advanceInstructionsBody(false, 1));
}

void DebugSession::stepOver() {
  if (m_retro) {
    retroStep("step/subroutine");
    return;
  }
  if (m_state != State::Paused) return;
  m_rasterStop = false;
  setState(State::Running);
  m_conn->send(Command::AdvanceInstructions, advanceInstructionsBody(true, 1));
}

void DebugSession::stepOut() {
  if (m_retro) {
    emit message(tr("Step Out isn't available in the C64 65XE NES Debugger's remote control: use Continue or Run to Cursor."));
    return;
  }
  if (m_state != State::Paused) return;
  m_rasterStop = false;
  setState(State::Running);
  m_conn->send(Command::ExecuteUntilReturn);
}

void DebugSession::writeMemory(quint16 start, const QByteArray& bytes, std::function<void(bool)> done, const QString& bank) {
  if (m_retro) {
    if (m_state != State::Paused || bytes.isEmpty() || !bank.isEmpty()) {
      if (done) done(false);
      return;
    }
    QJsonObject p;
    p["address"] = start;
    m_retro->call(
        "cpu/memory/writeBlock", p,
        [done](int status, const QJsonObject&, const QByteArray&) {
          if (done) done(status == 200);
        },
        bytes);
    return;
  }
  if (m_state != State::Paused || bytes.isEmpty() || start + bytes.size() > 0x10000) {
    if (done) done(false);
    return;
  }
  const c64::Bytes data(bytes.begin(), bytes.end());
  m_conn->send(Command::MemorySet, memorySetBody(start, data, bankId(bank)), [done](const Response& r) {
    if (done) done(r.ok());
  });
}

void DebugSession::readMemory(quint16 start, quint16 end, std::function<void(const QByteArray&)> done, const QString& bank) {
  if (m_retro) {
    if (m_state != State::Paused || end < start || !bank.isEmpty()) return;
    QJsonObject p;
    p["address"] = start;
    p["size"] = end - start + 1;
    m_retro->call("cpu/memory/readBlock", p, [done](int status, const QJsonObject&, const QByteArray& b) {
      if (status == 200) done(b);
    });
    return;
  }
  if (m_state != State::Paused || end < start) return;
  m_conn->send(Command::MemoryGet, memoryGetBody(start, end, bankId(bank)), [done](const Response& r) {
    if (!r.ok()) return;
    if (auto bytes = parseMemoryGet(r.body))
      done(QByteArray(reinterpret_cast<const char*>(bytes->data()), static_cast<qsizetype>(bytes->size())));
  });
}

void DebugSession::setRegister(const QString& name, quint16 value) {
  if (m_retro) {
    if (m_state != State::Paused) return;
    if (name != "PC") {
      emit message(tr("The C64 65XE NES Debugger's remote control can only change the PC."));
      emit registersChanged();
      return;
    }
    QJsonObject p;
    p["address"] = value;
    m_retro->call("cpu/makejmp", p, [this](int, const QJsonObject&, const QByteArray&) { retroStopped(); });
    return;
  }
  if (m_state != State::Paused) return;
  for (const auto& r : m_registers) {
    if (r.name != name) continue;
    m_conn->send(Command::RegistersSet, registersSetBody({{r.id, value}}), [this, name](const Response& resp) {
      if (resp.ok() && name == "PC") emit stoppedAt(m_pc);   // the current line moved
    });
    return;
  }
}

void DebugSession::stop() {
  if (m_retro) {
    retroFinish();
    return;
  }
  if (m_state == State::Idle) return;
  m_quitting = true;
  if (m_conn->isConnected()) m_conn->send(Command::Quit);
  else signalVice(m_vice, SIGTERM);
  m_killTimer->start(3000);
}

void DebugSession::finish() {
  m_killTimer->stop();
  m_conn->disconnectFromVice();
  if (m_vice) {
    m_vice->disconnect(this);
    m_vice->deleteLater();
    m_vice = nullptr;
  }
  m_checkpoints.clear();
  m_temporary.clear();
  m_autoResume = false;
  m_basicStepping = false;
  m_basicLine = -1;
  m_holdStops = 0;
  m_quitting = false;
  if (m_state != State::Idle) emit message(tr("Debugging stopped."));
  setState(State::Idle);
}
