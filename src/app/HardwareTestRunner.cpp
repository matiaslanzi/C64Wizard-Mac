// Runs hardware tests on the Ultimate or in VICE (see HardwareTestRunner.hpp).

#include "HardwareTestRunner.hpp"

#include "UltimateClient.hpp"
#include "ViceConnection.hpp"

#include "c64core/DebugTools.hpp"
#include "c64core/Gcr.hpp"
#include "c64core/Media.hpp"
#include "c64core/Toolchain.hpp"
#include "c64core/ViceMonitor.hpp"

#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QTcpServer>
#include <QTimer>

#include <fstream>
#include <signal.h>
#include <sstream>
#include <unistd.h>

std::optional<std::pair<QByteArray, QString>> firstDiskProgram(const QByteArray& image, const QString& type) {
  const c64::Bytes bytes(image.begin(), image.end());
  std::optional<c64::CbmDisk> disk;
  if (type == "g64" || type == "g71") {
    if (auto g = c64::G64::parse(bytes)) disk = c64::decodeG64(*g).disk;
  } else {
    disk = c64::CbmDisk::parse(bytes);
  }
  if (!disk) return std::nullopt;
  for (const auto& e : disk->directory()) {
    if (e.type != c64::CbmFileType::PRG || !e.closed) continue;
    if (auto data = disk->readFile(e); data && data->size() > 2) {
      QString name;
      for (auto c : e.name) name += QChar(c >= 0x20 && c < 0x7f ? c : '?');
      return std::make_pair(QByteArray(reinterpret_cast<const char*>(data->data()), static_cast<qsizetype>(data->size())), name);
    }
  }
  return std::nullopt;
}

namespace hwtest {

using namespace c64::hwtest;

namespace {

QString qs(const std::string& s) { return QString::fromStdString(s); }

QByteArray readFile(const QString& path, QString* error) {
  QFile f(path);
  if (!f.open(QIODevice::ReadOnly)) {
    *error = QObject::tr("can't read %1").arg(path);
    return {};
  }
  return f.readAll();
}

}  // namespace

// ======================================================================= Ultimate

UltimateTarget::UltimateTarget(ultimate::Client* client, QObject* parent) : Target(parent), m_client(client) {}

QString UltimateTarget::name() const { return tr("Ultimate at %1").arg(m_client->host()); }

void UltimateTarget::open(Done done) {
  m_client->identify([done](const ultimate::Reply& r, const ultimate::DeviceInfo&) { done(r.ok ? QString() : r.error); });
}

void UltimateTarget::run(const QString& file, Done done) {
  QString error;
  const QByteArray bytes = readFile(file, &error);
  if (!error.isEmpty()) return done(error);
  const QString suffix = QFileInfo(file).suffix().toLower();
  auto reply = [done](const ultimate::Reply& r) { done(r.ok ? QString() : r.error); };
  if (suffix == "crt") return m_client->runCrt(bytes, reply);
  if (suffix == "tap" || suffix == "t64") return done(tr("the Ultimate's REST API can't play tapes"));
  const QString type = ultimate::diskImageType(file);
  if (type.isEmpty()) return m_client->runPrg(bytes, reply);
  const auto first = firstDiskProgram(bytes, type);
  if (!first) return done(tr("%1 has no program to run").arg(QFileInfo(file).fileName()));
  m_client->mount(drive, bytes, type, "unlinked", [this, first, done, reply](const ultimate::Reply& r) {
    if (!r.ok) return done(r.error);
    m_client->runPrg(first->first, reply);
  });
}

void UltimateTarget::mount(const QString& image, Done done) {
  QString error;
  const QByteArray bytes = readFile(image, &error);
  if (!error.isEmpty()) return done(error);
  const QString type = ultimate::diskImageType(image);
  if (type.isEmpty()) return done(tr("%1 is not a disk image").arg(QFileInfo(image).fileName()));
  m_client->mount(drive, bytes, type, "unlinked", [done](const ultimate::Reply& r) { done(r.ok ? QString() : r.error); });
}

void UltimateTarget::reset(Done done) {
  m_client->reset([done](const ultimate::Reply& r) { done(r.ok ? QString() : r.error); });
}

void UltimateTarget::read(quint16 address, int length, ReadDone done) {
  m_client->readMemory(address, length, [done](const ultimate::Reply& r) { done(r.body, r.ok ? QString() : r.error); });
}

void UltimateTarget::write(quint16 address, const QByteArray& bytes, Done done) {
  m_client->writeMemory(address, bytes, [done](const ultimate::Reply& r) { done(r.ok ? QString() : r.error); });
}

void UltimateTarget::type(const QString& text, Done done) {
  m_client->typeText(text, [done](const ultimate::Reply& r) { done(r.ok ? QString() : r.error); });
}

// ======================================================================= VICE

using c64::vice::Command;
using c64::vice::Response;

ViceTarget::ViceTarget(const QString& emulator, const QStringList& extraArgs, QObject* parent)
    : Target(parent), m_emulator(emulator), m_extraArgs(extraArgs) {}

ViceTarget::~ViceTarget() { close(); }

QString ViceTarget::name() const { return tr("VICE (%1)").arg(QFileInfo(m_emulator).fileName()); }

void ViceTarget::open(Done done) {
  if (!QFileInfo::exists(m_emulator)) return done(tr("VICE not found at %1").arg(m_emulator));
  quint16 port = 6502;
  {
    QTcpServer probe;
    if (probe.listen(QHostAddress::LocalHost, 0)) port = probe.serverPort();
  }
  c64::ViceLaunch v;
  v.executable = m_emulator.toStdString();
  v.binaryMonitor = true;
  v.binaryMonitorPort = port;
  v.warp = warp;
  const auto argv = v.commandLine();
  QStringList args;
  for (std::size_t i = 1; i < argv.size(); ++i) args << qs(argv[i]);
  args << m_extraArgs;
  m_vice = new QProcess(this);
  m_vice->setStandardOutputFile(QProcess::nullDevice());
  m_vice->setStandardErrorFile(QProcess::nullDevice());
  m_vice->setChildProcessModifier([] { ::setpgid(0, 0); });   // its own process group: close() stops only it
  m_vice->start(m_emulator, args);
  m_conn = new ViceConnection(this);
  auto once = std::make_shared<bool>(false);
  connect(m_conn, &ViceConnection::connected, this, [done, once] {
    if (!*once) {
      *once = true;
      done({});
    }
  });
  connect(m_conn, &ViceConnection::connectFailed, this, [done, once](const QString& why) {
    if (!*once) {
      *once = true;
      done(tr("could not connect to VICE: %1").arg(why));
    }
  });
  m_conn->connectToVice(port, 20000, [this] { return m_vice && m_vice->state() != QProcess::NotRunning; });
}

void ViceTarget::close() {
  if (m_conn) m_conn->disconnectFromVice();
  if (m_vice && m_vice->state() != QProcess::NotRunning) {
    const auto pid = static_cast<pid_t>(m_vice->processId());
    if (pid > 0) ::kill(-pid, SIGTERM);
    if (!m_vice->waitForFinished(2000) && pid > 0) {
      ::kill(-pid, SIGKILL);
      m_vice->waitForFinished(1000);
    }
  }
}

namespace {
// a monitor command, then Exit (any command stops the emulation until Exit)
void sendThenExit(ViceConnection* conn, Command command, const c64::Bytes& body, std::function<void(const Response&)> done) {
  conn->send(command, body, [conn, done](const Response& r) {
    auto result = std::make_shared<Response>(r);
    conn->send(Command::Exit, {}, [done, result](const Response&) { done(*result); });
  });
}
}  // namespace

void ViceTarget::run(const QString& file, Done done) {
  if (!m_conn || !m_conn->isConnected()) return done(tr("VICE isn't running"));
  sendThenExit(m_conn, Command::Autostart, c64::vice::autostartBody(file.toStdString(), true),
               [done, file](const Response& r) { done(r.ok() ? QString() : tr("VICE could not autostart %1").arg(file)); });
}

void ViceTarget::mount(const QString& image, Done done) {
  if (!m_conn || !m_conn->isConnected()) return done(tr("VICE isn't running"));
  // the monitor has no attach: autostart without running attaches it (and loads its first file)
  sendThenExit(m_conn, Command::Autostart, c64::vice::autostartBody(image.toStdString(), false),
               [done, image](const Response& r) { done(r.ok() ? QString() : tr("VICE could not attach %1").arg(image)); });
}

void ViceTarget::reset(Done done) {
  if (!m_conn || !m_conn->isConnected()) return done(tr("VICE isn't running"));
  sendThenExit(m_conn, Command::Reset, c64::vice::resetBody(0),
               [done](const Response& r) { done(r.ok() ? QString() : tr("VICE did not reset")); });
}

void ViceTarget::read(quint16 address, int length, ReadDone done) {
  if (!m_conn || !m_conn->isConnected()) return done({}, tr("VICE isn't running"));
  const auto end = static_cast<quint16>(std::min(0xffff, address + length - 1));
  sendThenExit(m_conn, Command::MemoryGet, c64::vice::memoryGetBody(address, end), [done](const Response& r) {
    const auto bytes = c64::vice::parseMemoryGet(r.body);
    if (!r.ok() || !bytes) return done({}, tr("VICE did not send the memory"));
    done(QByteArray(reinterpret_cast<const char*>(bytes->data()), static_cast<qsizetype>(bytes->size())), {});
  });
}

void ViceTarget::write(quint16 address, const QByteArray& bytes, Done done) {
  if (!m_conn || !m_conn->isConnected()) return done(tr("VICE isn't running"));
  sendThenExit(m_conn, Command::MemorySet, c64::vice::memorySetBody(address, c64::Bytes(bytes.begin(), bytes.end())),
               [done](const Response& r) { done(r.ok() ? QString() : tr("VICE did not write the memory")); });
}

void ViceTarget::type(const QString& text, Done done) {
  if (!m_conn || !m_conn->isConnected()) return done(tr("VICE isn't running"));
  const QByteArray keys = ultimate::toPetsciiKeys(text);
  sendThenExit(m_conn, Command::KeyboardFeed, c64::vice::keyboardFeedBody(keys.toStdString()),
               [done](const Response& r) { done(r.ok() ? QString() : tr("VICE did not take the keys")); });
}

// ======================================================================= runner

Runner::Runner(QObject* parent) : QObject(parent) {}

bool Runner::start(const Suite& suite, Target* target) {
  if (m_running) return false;
  m_suite = suite;
  m_target = target;
  m_results.clear();
  m_labels.reset();
  if (!suite.symbols.empty()) {
    std::ifstream in(suite.symbols);
    if (in) {
      std::stringstream ss;
      ss << in.rdbuf();
      m_labels.emplace();
      m_labels->addViceSymbols(ss.str());
    }
  }
  m_case = -1;
  m_running = true;
  m_stop = false;
  emit log(tr("Running %1 on %2").arg(qs(suite.name), target->name()));
  target->open([this](const QString& error) {
    if (!error.isEmpty()) {
      emit log(tr("Can't start: %1").arg(error));
      for (std::size_t i = 0; i < m_suite.tests.size(); ++i) {
        CaseResult r;
        r.name = m_suite.tests[i].name;
        r.failure = error.toStdString();
        m_results.push_back(r);
        emit caseFinished(static_cast<int>(i), r);
      }
      m_running = false;
      if (m_target) m_target->close();
      emit finished(0, static_cast<int>(m_results.size()));
      return;
    }
    nextCase();
  });
  return true;
}

void Runner::stop() { m_stop = true; }

std::optional<quint16> Runner::resolve(const std::string& address, QString* error) const {
  std::string why;
  const auto a = c64::evaluateAddress(address, m_labels ? &*m_labels : nullptr, &why);
  if (!a) *error = tr("can't read the address \"%1\" (%2)").arg(qs(address), qs(why));
  return a;
}

void Runner::nextCase() {
  ++m_case;
  if (m_case >= static_cast<int>(m_suite.tests.size())) {
    m_running = false;
    int passed = 0, failed = 0;
    for (const auto& r : m_results) {
      if (r.passed) ++passed;
      else if (!r.skipped) ++failed;
    }
    if (m_target) m_target->close();
    emit log(tr("%1 passed, %2 failed").arg(passed).arg(failed));
    emit finished(passed, failed);
    return;
  }
  CaseResult r;
  r.name = m_suite.tests[static_cast<std::size_t>(m_case)].name;
  if (m_stop) {
    r.skipped = true;
    r.failure = "stopped";
    m_results.push_back(r);
    emit caseFinished(m_case, r);
    QTimer::singleShot(0, this, &Runner::nextCase);
    return;
  }
  m_results.push_back(r);
  emit caseStarted(m_case, qs(r.name));
  m_caseClock.start();
  m_step = -1;
  nextStep();
}

void Runner::nextStep() {
  ++m_step;
  const auto& steps = m_suite.tests[static_cast<std::size_t>(m_case)].steps;
  if (m_step >= static_cast<int>(steps.size())) {
    auto& r = m_results.back();
    r.passed = true;
    r.seconds = m_caseClock.elapsed() / 1000.0;
    emit caseFinished(m_case, r);
    QTimer::singleShot(0, this, &Runner::nextCase);
    return;
  }
  if (m_stop) return stepDone(tr("stopped"));
  m_stepClock.start();
  runStep(steps[static_cast<std::size_t>(m_step)]);
}

void Runner::stepDone(const QString& error) {
  const auto& step = m_suite.tests[static_cast<std::size_t>(m_case)].steps[static_cast<std::size_t>(m_step)];
  auto& r = m_results.back();
  const QString line = QString("%1 %2 (%3 ms)%4")
                           .arg(error.isEmpty() ? "ok  " : "FAIL", qs(step.describe()))
                           .arg(m_stepClock.elapsed())
                           .arg(error.isEmpty() ? QString() : ": " + error);
  r.log.push_back(line.toStdString());
  emit log(QString("  %1").arg(line));
  if (!error.isEmpty()) {
    r.passed = false;
    r.failure = (qs(step.describe()) + ": " + error).toStdString();
    r.seconds = m_caseClock.elapsed() / 1000.0;
    emit caseFinished(m_case, r);
    QTimer::singleShot(0, this, &Runner::nextCase);
    return;
  }
  QTimer::singleShot(0, this, &Runner::nextStep);
}

void Runner::poll(const Step& step, quint16 address, int length, std::function<bool(const QByteArray&)> ok,
                  std::function<QString(const QByteArray&)> describe, qint64 startedAt) {
  if (!m_target) return stepDone(tr("the machine went away"));
  m_target->read(address, length,
                 [this, step, address, length, ok, describe, startedAt](const QByteArray& bytes, const QString& error) {
                   if (!error.isEmpty()) return stepDone(error);
                   if (ok(bytes)) return stepDone({});
                   if (m_stop) return stepDone(tr("stopped"));
                   const bool waiting = step.action == Action::WaitScreen || step.action == Action::WaitMemory;
                   if (!waiting || m_stepClock.elapsed() - startedAt >= step.timeoutMs)
                     return stepDone(waiting ? tr("not there after %1 ms: %2").arg(step.timeoutMs).arg(describe(bytes))
                                             : describe(bytes));
                   QTimer::singleShot(pollMs, this, [this, step, address, length, ok, describe, startedAt] {
                     poll(step, address, length, ok, describe, startedAt);
                   });
                 });
}

void Runner::runStep(const Step& step) {
  if (!m_target) return stepDone(tr("the machine went away"));
  auto done = [this](const QString& e) { stepDone(e); };
  switch (step.action) {
    case Action::Run:
      return m_target->run(qs(step.file), done);
    case Action::Mount:
      return m_target->mount(qs(step.file), done);
    case Action::Reset:
      return m_target->reset(done);
    case Action::Type:
      return m_target->type(qs(step.text), done);
    case Action::Wait:
      QTimer::singleShot(step.ms, this, [this] { stepDone({}); });
      return;
    case Action::Write: {
      QString error;
      const auto a = resolve(step.address, &error);
      if (!a) return stepDone(error);
      return m_target->write(
          *a, QByteArray(reinterpret_cast<const char*>(step.bytes.data()), static_cast<qsizetype>(step.bytes.size())), done);
    }
    case Action::ExpectMemory:
    case Action::WaitMemory: {
      QString error;
      const auto a = resolve(step.address, &error);
      if (!a) return stepDone(error);
      const auto expected = step.bytes;
      const auto any = step.any;
      return poll(
          step, *a, static_cast<int>(expected.size()),
          [expected, any](const QByteArray& b) { return bytesMatch(c64::Bytes(b.begin(), b.end()), expected, any); },
          [](const QByteArray& b) { return tr("found %1").arg(qs(hex(c64::Bytes(b.begin(), b.end())))); }, 0);
    }
    case Action::ExpectScreen:
    case Action::WaitScreen: {
      const std::string text = step.text;
      const int row = step.row;
      return poll(
          step, m_suite.screen, 1000,
          [text, row](const QByteArray& b) { return screenShows(c64::Bytes(b.begin(), b.end()), text, row); },
          [row](const QByteArray& b) {
            const auto lines = screenLines(c64::Bytes(b.begin(), b.end()));
            QStringList shown;
            for (std::size_t i = 0; i < lines.size(); ++i)
              if ((row < 0 || static_cast<int>(i) == row) && QString::fromStdString(lines[i]).trimmed().size())
                shown << QString::fromStdString(lines[i]).trimmed();
            return tr("the screen shows: %1").arg(shown.isEmpty() ? tr("(nothing)") : shown.mid(0, 6).join(" | "));
          },
          0);
    }
  }
}

}  // namespace hwtest
