// DebugSession driving Retro Debugger / C64 65XE NES Debugger through its WebSocket server
// (see RetroDebuggerLink.hpp): the same docks and actions as with VICE, within what its API
// offers (address breakpoints, write/read memory breakpoints, PC changes; no conditions).

#include "DebugSession.hpp"
#include "RetroDebuggerLink.hpp"
#include "c64core/DebugTools.hpp"

#include <QFileInfo>
#include <QJsonArray>
#include <QJsonObject>
#include <QTimer>

#include <algorithm>
#include <memory>

bool DebugSession::attachRetroDebugger(quint16 port, const QString& program, const QString& viceSymbols, const QString& debugDump,
                                       const QList<Breakpoint>& breakpoints, const QList<Watchpoint>& watchpoints,
                                       std::function<bool()> alive) {
  if (isActive()) return false;
  m_program = QFileInfo(program).absoluteFilePath();
  m_breakpoints = breakpoints;
  m_watchpoints = watchpoints;
  m_hits.clear();
  m_errors.clear();
  m_retroAddresses.clear();
  m_retroSet.clear();
  m_retroWatchSet.clear();
  m_retroTemp.clear();
  m_retroNoted = false;
  m_retroStopping = false;
  m_basicAddr = 0;
  m_info.reset();
  if (!debugDump.isEmpty() && QFileInfo::exists(debugDump)) {
    std::string error;
    m_info = c64::DebugInfo::loadKickAss(debugDump.toStdString(), viceSymbols.toStdString(), &error);
  }
  m_registers.clear();
  for (const char* r : {"PC", "A", "X", "Y", "SP", "FL", "LIN", "CYC"}) {
    const QString name = r;
    m_registers.append({name, 0, name == "PC" || name == "LIN" ? 16 : 8, 0});
  }
  m_retro = new RetroDebuggerLink(this);
  connect(m_retro, &RetroDebuggerLink::connected, this, [this] {
    emit message(
        tr("Connected to the C64 65XE NES Debugger: the Registers, Memory, Watches and Breakpoints panels "
           "follow it."));
    for (const char* e : {"breakpoint", "emulation.paused", "emulation.continued"}) {
      QJsonObject p;
      p["event"] = e;
      m_retro->call("server/events/subscribe", p);
    }
    retroWaitForProgram(0);
  });
  connect(m_retro, &RetroDebuggerLink::connectFailed, this, [this] {
    emit message(
        tr("Could not reach the C64 65XE NES Debugger's WebSocket server. Turn it on in its Settings menu "
           "(WebSockets debugger server), or leave \"Control it from C64Wizard\" on in Preferences."));
    retroFinish();
  });
  connect(m_retro, &RetroDebuggerLink::disconnected, this, [this] { retroFinish(); });
  connect(m_retro, &RetroDebuggerLink::eventReceived, this, [this](const QString& name, const QJsonObject& data) {
    if (name == "breakpoint") {
      // the same hit again, or while starting; a stop somewhere else while paused is a new one
      // (its "continued" may not have come)
      const auto at = static_cast<quint16>(data.value("addr").toInt());
      if (m_state == State::Starting || m_retroStopping || (m_state == State::Paused && at == m_pc)) return;
      const auto addr = static_cast<quint16>(data.value("addr").toInt());
      if (data.value("type").toString() == "addr" || !data.contains("access")) {
        if (const QString key = m_retroAddresses.value(addr); !key.isEmpty() && !m_retroTemp.contains(addr)) {
          ++m_hits[key];
          emit hitCountsChanged();
          emit message(tr("Breakpoint hit at $%1").arg(addr, 4, 16, QLatin1Char('0')));
        }
      } else {
        emit message(tr("Watchpoint $%1 hit (%2)").arg(addr, 4, 16, QLatin1Char('0')).arg(data.value("access").toString()));
      }
      retroStopped(addr);
    } else if (name == "emulation.paused") {
      if (m_state == State::Running && !m_retroStopping) retroStopped();
    } else if (name == "emulation.continued") {
      if (m_state == State::Paused) setState(State::Running);
    }
  });
  setState(State::Starting);
  m_retro->connectTo(port, 20000, std::move(alive));
  return true;
}

// It loads the program after its -wait, and loading clears its breakpoints: so the breakpoints
// are set once the program runs (the PC out of the ROMs), with the machine paused meanwhile.
void DebugSession::retroWaitForProgram(int tries) {
  if (!m_retro) return;
  m_retro->call("state", {}, [this, tries](int, const QJsonObject& r, const QByteArray&) {
    if (!m_retro) return;
    const int pc = r.value("cpuPC").toInt();
    const bool inRom = pc >= 0xa000 && !(pc >= 0xc000 && pc < 0xd000);
    const bool paused = r.value("isPaused").toBool();
    if (inRom && tries < 200) {   // up to 10 s (it may sit paused in the KERNAL while it loads)
      QTimer::singleShot(50, this, [this, tries] { retroWaitForProgram(tries + 1); });
      return;
    }
    auto synced = [this, paused] {
      if (paused) {
        retroStopped();
        return;
      }
      setState(State::Running);
      m_retro->call("continue");
    };
    if (paused) {
      retroSync(synced);
    } else {
      m_retro->call("pause", {}, [this, synced](int, const QJsonObject&, const QByteArray&) {
        if (m_retro) retroSync(synced);
      });
    }
  });
}

// The stop: fresh registers, then where it is. Run-to-cursor breakpoints go away.
void DebugSession::retroStopped(int expectedPc, int tries) {
  if (!m_retro) return;
  m_retroStopping = true;
  if (!m_retroTemp.isEmpty()) {
    for (quint16 a : std::as_const(m_retroTemp)) {
      if (m_retroAddresses.contains(a)) continue;   // a real breakpoint there too
      QJsonObject p;
      p["addr"] = a;
      m_retro->call("cpu/breakpoint/remove", p);
      m_retroSet.remove(a);
    }
    m_retroTemp.clear();
  }
  m_retro->call("cpu/status", {}, [this, expectedPc, tries](int status, const QJsonObject& r, const QByteArray&) {
    if (!m_retro) return;
    // right after a breakpoint its registers may still be the ones of a moment before
    if (status == 200 && expectedPc >= 0 && r.value("pc").toInt() != expectedPc && tries < 10) {
      QTimer::singleShot(30, this, [this, expectedPc, tries] { retroStopped(expectedPc, tries + 1); });
      return;
    }
    m_retroStopping = false;
    if (status != 200) return;
    auto set = [&](const QString& name, int v) {
      for (auto& reg : m_registers)
        if (reg.name == name) reg.value = static_cast<quint16>(v);
    };
    set("PC", r.value("pc").toInt());
    set("A", r.value("a").toInt());
    set("X", r.value("x").toInt());
    set("Y", r.value("y").toInt());
    set("SP", r.value("sp").toInt());
    set("FL", r.value("p").toInt());
    set("LIN", r.value("rasterY").toInt());
    set("CYC", r.value("rasterCycle").toInt());
    m_pc = static_cast<quint16>(r.value("pc").toInt());
    setState(State::Paused);
    emit registersChanged();
    emit stoppedAt(m_pc);
  });
}

// A step returns at once; the machine is paused again a moment later.
void DebugSession::retroStep(const QString& fn) {
  if (m_state != State::Paused) return;
  setState(State::Running);
  const quint16 before = m_pc;
  m_retro->call(fn, {}, [this, before](int, const QJsonObject&, const QByteArray&) {
    auto tries = std::make_shared<int>(0);
    auto poll = std::make_shared<std::function<void()>>();
    *poll = [this, before, tries, poll] {
      if (!m_retro) return;
      m_retro->call("state", {}, [this, before, tries, poll](int, const QJsonObject& r, const QByteArray&) {
        const bool done = r.value("isPaused").toBool() && (r.value("cpuPC").toInt() != before || *tries >= 4);
        if (done || ++*tries > 100) {   // 5 s: a step over a long subroutine
          retroStopped();
          return;
        }
        QTimer::singleShot(50, this, *poll);
      });
    };
    QTimer::singleShot(30, this, *poll);
  });
}

void DebugSession::retroRunTo(const QList<quint16>& addresses) {
  if (m_state != State::Paused || addresses.isEmpty()) return;
  auto left = std::make_shared<int>(static_cast<int>(addresses.size()));
  for (quint16 a : addresses) {
    m_retroTemp.insert(a);
    QJsonObject p;
    p["addr"] = a;
    m_retro->call("cpu/breakpoint/add", p, [this, left](int, const QJsonObject&, const QByteArray&) {
      if (--*left == 0) {
        setState(State::Running);
        m_retro->call("continue");
      }
    });
    m_retroSet.insert(a);
  }
}

// What the debugger should have: the enabled breakpoints' addresses and watchpoints (as memory
// breakpoints on any value). Removes ours, then sets them again.
void DebugSession::retroSync(std::function<void()> done) {
  if (!m_retro || !m_retro->isConnected()) {
    if (done) done();
    return;
  }
  QMap<quint16, QString> wanted;
  QMap<QString, QList<int>> unresolved;
  QStringList skipped;
  for (const auto& bp : m_breakpoints) {
    if (bp.isRaster()) {
      skipped << tr("raster line %1").arg(bp.rasterLine);
      continue;
    }
    std::vector<std::uint16_t> addresses;
    if (bp.file.isEmpty()) {
      if (bp.address >= 0 && bp.address <= 0xffff) addresses.push_back(static_cast<std::uint16_t>(bp.address));
    } else if (m_info) {
      const auto r = m_info->resolveBreakpoint(bp.file.toStdString(), bp.line);
      if (!r) {
        unresolved[bp.file].append(bp.line);
        continue;
      }
      addresses = r->addresses;
    }
    if (!bp.enabled) continue;
    if (!bp.condition.trimmed().isEmpty() || bp.ignoreCount > 0) skipped << tr("the condition of %1").arg(bp.key());
    for (auto a : addresses) wanted.insert(a, bp.key());
  }
  QList<QPair<quint16, QString>> watch;   // address, "write"/"read"
  for (const auto& wp : m_watchpoints) {
    if (!wp.enabled) continue;
    std::string error;
    const auto a = c64::evaluateAddress(wp.expression.toStdString(), m_info ? &*m_info : nullptr, &error);
    if (!a) continue;
    const int n = std::clamp(wp.length, 1, 16);
    for (int i = 0; i < n && *a + i <= 0xffff; ++i) {
      if (wp.onStore) watch.append({static_cast<quint16>(*a + i), QStringLiteral("write")});
      if (wp.onLoad) watch.append({static_cast<quint16>(*a + i), QStringLiteral("read")});
    }
  }
  emit unresolvedBreakpoints(unresolved);
  if (!skipped.isEmpty() && !m_retroNoted) {
    m_retroNoted = true;
    emit message(tr("The C64 65XE NES Debugger stops at addresses only, so these are left out: %1.").arg(skipped.join(", ")));
  }
  m_retroAddresses = wanted;
  // its list may hold breakpoints from the command line (the same addresses) or older ones of ours
  m_retro->call("cpu/breakpoint/list", {}, [this, wanted, watch, done](int, const QJsonObject& r, const QByteArray&) {
    QSet<quint16> remove = m_retroSet;
    for (const auto& v : r.value("breakpoints").toArray())
      remove.insert(static_cast<quint16>(v.toObject().value("address").toInt()));
    for (quint16 a : std::as_const(m_retroTemp)) remove.remove(a);
    auto left = std::make_shared<int>(1);
    auto step = [left, done] {
      if (--*left == 0 && done) done();
    };
    for (quint16 a : remove) {
      ++*left;
      QJsonObject p;
      p["addr"] = a;
      m_retro->call("cpu/breakpoint/remove", p, [step](int, const QJsonObject&, const QByteArray&) { step(); });
    }
    for (quint16 a : std::as_const(m_retroWatchSet)) {
      ++*left;
      QJsonObject p;
      p["addr"] = a;
      m_retro->call("cpu/memory/breakpoint/remove", p, [step](int, const QJsonObject&, const QByteArray&) { step(); });
    }
    m_retroSet.clear();
    m_retroWatchSet.clear();
    for (auto it = wanted.begin(); it != wanted.end(); ++it) {
      ++*left;
      QJsonObject p;
      p["addr"] = it.key();
      m_retroSet.insert(it.key());
      m_retro->call("cpu/breakpoint/add", p, [step](int, const QJsonObject&, const QByteArray&) { step(); });
    }
    for (const auto& [a, access] : watch) {
      ++*left;
      QJsonObject p;
      p["addr"] = a;
      p["value"] = 0;
      p["access"] = access;
      p["comparison"] = ">=";   // any value
      m_retroWatchSet.insert(a);
      m_retro->call("cpu/memory/breakpoint/add", p, [step](int, const QJsonObject&, const QByteArray&) { step(); });
    }
    step();
  });
}

void DebugSession::retroFinish() {
  if (!m_retro) return;
  RetroDebuggerLink* link = m_retro;
  m_retro = nullptr;
  link->disconnect(this);
  link->close();
  link->deleteLater();
  m_retroTemp.clear();
  if (m_state != State::Idle) emit message(tr("Debugging stopped."));
  setState(State::Idle);
}
