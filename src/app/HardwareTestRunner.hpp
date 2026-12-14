#pragma once
// Runs hardware tests (c64core/HardwareTest.hpp) on a machine: the C64 on the Ultimate
// (through its REST API) or VICE (started here with its binary monitor, and stopped at the
// end). Qt Core and Network only: the IDE's Hardware Tests dock and c64w-build --hwtest use it.

#include "c64core/DebugInfo.hpp"
#include "c64core/HardwareTest.hpp"

#include <QElapsedTimer>
#include <QObject>
#include <QPointer>
#include <QString>

#include <functional>
#include <memory>
#include <optional>

class QProcess;
class ViceConnection;
namespace ultimate {
class Client;
}

namespace hwtest {

using Done = std::function<void(const QString& error)>;   // empty error = it worked
using ReadDone = std::function<void(const QByteArray& bytes, const QString& error)>;

// A machine to test on.
class Target : public QObject {
  Q_OBJECT
public:
  using QObject::QObject;
  virtual QString name() const = 0;          // "Ultimate at http://...", "VICE (x64sc)"
  virtual void open(Done done) = 0;          // connect (and start VICE)
  virtual void close() {}                    // VICE: quit the one started
  virtual void run(const QString& file, Done done) = 0;
  virtual void mount(const QString& image, Done done) = 0;
  virtual void reset(Done done) = 0;
  virtual void read(quint16 address, int length, ReadDone done) = 0;
  virtual void write(quint16 address, const QByteArray& bytes, Done done) = 0;
  virtual void type(const QString& text, Done done) = 0;
};

class UltimateTarget : public Target {
  Q_OBJECT
public:
  explicit UltimateTarget(ultimate::Client* client, QObject* parent = nullptr);
  QString name() const override;
  void open(Done done) override;
  void run(const QString& file, Done done) override;
  void mount(const QString& image, Done done) override;
  void reset(Done done) override;
  void read(quint16 address, int length, ReadDone done) override;
  void write(quint16 address, const QByteArray& bytes, Done done) override;
  void type(const QString& text, Done done) override;
  QChar drive = 'a';

private:
  ultimate::Client* m_client;
};

class ViceTarget : public Target {
  Q_OBJECT
public:
  // x64sc (or the emulator of the machine) and extra arguments (the model's)
  ViceTarget(const QString& emulator, const QStringList& extraArgs, QObject* parent = nullptr);
  ~ViceTarget() override;
  QString name() const override;
  void open(Done done) override;
  void close() override;
  void run(const QString& file, Done done) override;
  void mount(const QString& image, Done done) override;
  void reset(Done done) override;
  void read(quint16 address, int length, ReadDone done) override;
  void write(quint16 address, const QByteArray& bytes, Done done) override;
  void type(const QString& text, Done done) override;
  bool warp = true;   // tests run faster than real time

private:
  QString m_emulator;
  QStringList m_extraArgs;
  QProcess* m_vice = nullptr;
  ViceConnection* m_conn = nullptr;
};

class Runner : public QObject {
  Q_OBJECT
public:
  explicit Runner(QObject* parent = nullptr);
  // Runs every test of the suite in order; finished() at the end. Only one run at a time.
  bool start(const c64::hwtest::Suite& suite, Target* target);
  void stop();   // the current step ends the run (the rest are skipped)
  bool running() const { return m_running; }
  const std::vector<c64::hwtest::CaseResult>& results() const { return m_results; }
  const c64::hwtest::Suite& suite() const { return m_suite; }
  int pollMs = 100;   // how often waitScreen / waitMemory look

signals:
  void caseStarted(int index, const QString& name);
  void caseFinished(int index, const c64::hwtest::CaseResult& result);
  void log(const QString& line);
  void finished(int passed, int failed);

private:
  void nextCase();
  void nextStep();
  void stepDone(const QString& error);
  void runStep(const c64::hwtest::Step& step);
  void poll(const c64::hwtest::Step& step, quint16 address, int length, std::function<bool(const QByteArray&)> ok,
            std::function<QString(const QByteArray&)> describe, qint64 startedAt);
  std::optional<quint16> resolve(const std::string& address, QString* error) const;

  c64::hwtest::Suite m_suite;
  std::optional<c64::DebugInfo> m_labels;
  QPointer<Target> m_target;
  std::vector<c64::hwtest::CaseResult> m_results;
  int m_case = -1;
  int m_step = -1;
  bool m_running = false;
  bool m_stop = false;
  QElapsedTimer m_caseClock;
  QElapsedTimer m_stepClock;
};

}  // namespace hwtest

// The first PRG of a disk image (D64/D71/D81, or G64/G71 decoded), as LOAD"*",8,1 finds it: its
// bytes and its name; nullopt if there is none.
std::optional<std::pair<QByteArray, QString>> firstDiskProgram(const QByteArray& image, const QString& type);
