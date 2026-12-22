#pragma once
// One debugging run: starts VICE with the binary monitor, sets the breakpoints, autostarts the
// program and drives it (pause, continue, step into/over/out, memory and registers).

#include "c64core/DebugInfo.hpp"
#include "c64core/ViceMonitor.hpp"

#include <QList>
#include <QMap>
#include <QObject>
#include <QSet>
#include <QString>
#include <functional>
#include <map>
#include <optional>

class QProcess;
class RetroDebuggerLink;
class QTimer;
class ViceConnection;

class DebugSession : public QObject {
  Q_OBJECT
public:
  enum class State { Idle, Starting, Running, Paused };

  struct Breakpoint {
    QString file;       // absolute path; empty: an address breakpoint
    int line = 0;       // 1-based
    int address = -1;   // address breakpoints
    int rasterLine = -1;   // raster-line breakpoints: stop when the beam reaches this line
    bool enabled = true;
    QString condition;  // as the user wrote it (labels, decimal numbers); see c64::toViceCondition
    int ignoreCount = 0;
    QString key() const;   // identifies it for hit counts: "file:line", "$c000" or "raster:100"
    bool isRaster() const { return file.isEmpty() && rasterLine >= 0; }
    bool operator==(const Breakpoint&) const = default;
  };

  struct Watchpoint {
    QString expression;   // "$d020", "counter", "screen+40"
    int length = 1;
    bool onLoad = false;
    bool onStore = true;
    bool enabled = true;
    QString condition;
    QString key() const;  // "watch:<expression>"
    bool operator==(const Watchpoint&) const = default;
  };

  struct Register {
    QString name;
    std::uint8_t id = 0;
    int bits = 8;
    quint16 value = 0;
  };

  explicit DebugSession(QObject* parent = nullptr);
  ~DebugSession() override;

  // debugDump may be empty (BASIC programs): breakpoints then cannot be placed.
  bool start(const QString& viceExecutable, const QString& program, const QString& viceSymbols, const QString& debugDump,
             const QList<Breakpoint>& breakpoints, const QList<Watchpoint>& watchpoints = {});
  void stop();
  // Drives Retro Debugger / C64 65XE NES Debugger (already started by the caller) through its
  // WebSocket server instead of VICE: pause, continue, step, registers, memory and address
  // breakpoints. alive() tells whether its process still runs (while connecting).
  bool attachRetroDebugger(quint16 port, const QString& program, const QString& viceSymbols, const QString& debugDump,
                           const QList<Breakpoint>& breakpoints, const QList<Watchpoint>& watchpoints,
                           std::function<bool()> alive = {});
  bool isRetroDebugger() const { return m_retro != nullptr; }
  // more VICE command line arguments for the next start (e.g. "+drive8truedrive")
  void setExtraArguments(const QStringList& args) { m_extraArgs = args; }
  // Debugging a BASIC program: where BASIC keeps its current line number (0: not BASIC), the
  // .bas file and its source lines' BASIC numbers. Breakpoints in that file stop when BASIC
  // starts the line (a store checkpoint on the number's high byte with a condition on it).
  void setBasicProgram(quint16 lineAddress, const QString& file, const std::map<int, int>& numbers);
  bool isBasic() const { return m_basicAddr != 0; }
  // The BASIC line running at the last stop (-1: none, or BASIC is in direct mode).
  int basicLine() const { return m_basicLine; }
  // Runs until BASIC starts its next line (the same line again counts).
  void stepBasicLine();

  void pause();
  void resume();
  void stepInto();
  void stepOver();
  void stepOut();

  // Replace the lists; synchronized with VICE right away when connected.
  void setBreakpoints(const QList<Breakpoint>& breakpoints);
  void setWatchpoints(const QList<Watchpoint>& watchpoints);
  const QList<Breakpoint>& breakpoints() const { return m_breakpoints; }
  const QList<Watchpoint>& watchpoints() const { return m_watchpoints; }

  // Continues until one of the addresses is reached (a temporary checkpoint), or any other stop.
  void runTo(const QList<quint16>& addresses);
  // The same for a source line (the line itself or the next with code); false if it has no code.
  bool runToLine(const QString& file, int line);

  int hitCount(const QString& key) const { return m_hits.value(key); }
  // Problems from the last synchronization (a condition with an unknown label...), by key.
  const QMap<QString, QString>& breakpointErrors() const { return m_errors; }

  // Memory as the CPU sees it, or the bank named (VICE's bank names: "ram", "rom", "io", the
  // C128's "vdc"...). Nothing happens unless paused.
  // VICE's condition for a raster-line breakpoint (the instructions starting early in the line).
  static std::string rasterCondition(int line);
  static constexpr int kRasterWindow = 16;    // cycles at the start of the line
  static constexpr int kRasterLeaveSteps = 8; // instructions stepped (raster checkpoints off) on resume

  void readMemory(quint16 start, quint16 end, std::function<void(const QByteArray&)> done, const QString& bank = QString());
  // Writes bytes while paused; done(ok) after VICE answers.
  void writeMemory(quint16 start, const QByteArray& bytes, std::function<void(bool)> done = {}, const QString& bank = QString());
  // The banks VICE offers for this machine (names), known once debugging has started.
  QStringList banks() const { return m_banks.keys(); }
  void setRegister(const QString& name, quint16 value);

  State state() const { return m_state; }
  bool isActive() const { return m_state != State::Idle; }
  quint16 pc() const { return m_pc; }
  const QList<Register>& registers() const { return m_registers; }
  const c64::DebugInfo* debugInfo() const { return m_info ? &*m_info : nullptr; }

signals:
  void stateChanged(DebugSession::State state);
  void stoppedAt(quint16 pc);   // paused at a breakpoint, after a step, or by Pause
  void registersChanged();
  void message(const QString& text);
  // file -> lines that have no code in the debug info (the breakpoint will not be hit)
  void unresolvedBreakpoints(const QMap<QString, QList<int>>& lines);
  void hitCountsChanged();
  void breakpointErrorsChanged();

private:
  void setState(State s);
  void onConnected();
  void onStopped(quint16 pc);
  void syncBreakpoints(std::function<void()> done, bool resumeAfter = false);
  // one checkpoint VICE should have, and all of them, with what can't be set and why
  struct Checkpoint;
  struct SyncPlan;
  std::optional<std::string> viceCondition(const QString& key, const QString& condition, SyncPlan& plan) const;
  void planBreakpoint(const Breakpoint& bp, SyncPlan& plan) const;
  void planWatchpoint(const Watchpoint& wp, SyncPlan& plan) const;
  void setCheckpoint(const Checkpoint& checkpoint, int generation, const std::function<void()>& step);
  void onCheckpointHit(const c64::vice::CheckpointInfo& info);
  void deleteTemporaryCheckpoints();
  void updateRegisters(const std::vector<c64::vice::RegisterValue>& values);
  void finish();
  QStringList m_extraArgs;

  QProcess* m_vice = nullptr;
  ViceConnection* m_conn = nullptr;
  QTimer* m_killTimer = nullptr;
  State m_state = State::Idle;
  QString m_program;
  std::optional<c64::DebugInfo> m_info;
  QList<Breakpoint> m_breakpoints;
  QList<Watchpoint> m_watchpoints;
  struct Owner {
    QString key;
    int ignoreCount = 0;
    bool watchpoint = false;
    bool raster = false;
    int basicLine = -1;
  };
  // Retro Debugger remote control (see attachRetroDebugger)
  RetroDebuggerLink* m_retro = nullptr;
  QMap<quint16, QString> m_retroAddresses;   // breakpoint address -> key
  QSet<quint16> m_retroSet;                  // addresses set there by us (run to cursor included)
  QSet<quint16> m_retroWatchSet;             // memory breakpoints set by us
  QSet<quint16> m_retroTemp;                 // run to cursor
  bool m_retroNoted = false;
  bool m_retroStopping = false;   // a stop is being read (its event may come twice)
  void retroSync(std::function<void()> done = {});
  void retroStopped(int expectedPc = -1, int tries = 0);
  void retroWaitForProgram(int tries);
  void retroStep(const QString& fn);
  void retroRunTo(const QList<quint16>& addresses);
  void retroFinish();
  quint16 m_basicAddr = 0;
  QString m_basicFile;
  std::map<int, int> m_basicNumbers;   // source line -> BASIC line number
  int m_basicLine = -1;
  bool m_basicStepping = false;
  std::optional<int> basicNumberFor(int sourceLine) const;   // the line or the next numbered one
  std::string basicLineCondition(int number) const;
  void runUntilBasicLine(const std::string& condition, const QString& what);
  bool m_rasterStop = false;
  bool m_syncing = false;            // checkpoints are being set
  bool m_resumeWhenSynced = false;   // Continue was asked for meanwhile
  void continueMachine();              // paused by a raster-line breakpoint
  std::function<void()> m_afterStep;      // runs at the next stop instead of pausing
  std::map<quint32, Owner> m_checkpoints;   // VICE checkpoint number -> what it belongs to
  QList<quint32> m_temporary;               // run-to-cursor checkpoints still in VICE
  QMap<QString, int> m_hits;
  QMap<QString, QString> m_errors;
  bool m_autoResume = false;                // the hit was an ignored one: continue silently
  // The program's bytes (a .prg) until a stop shows it is in memory: a hit before that is in
  // the machine's own code at the same address (the C64 DTV's flash menu) and is passed over.
  QByteArray m_prgData;
  quint16 m_prgLoad = 0;
  bool m_programSeen = true;
  QSet<QString> m_pcHits;   // the checkpoints counted for the stop being looked at
  void acceptStop();
  int m_syncGeneration = 0;
  QList<Register> m_registers;
  std::uint16_t m_cpuBank = 0;
  QMap<QString, std::uint16_t> m_banks;
  std::uint16_t bankId(const QString& name) const { return name.isEmpty() ? m_cpuBank : m_banks.value(name, m_cpuBank); }
  quint16 m_pc = 0;
  int m_holdStops = 0;     // > 0 while our own commands have stopped a running machine
  bool m_quitting = false;
};
