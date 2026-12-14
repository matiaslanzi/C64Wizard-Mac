// RetroDebuggerLink (the C64 65XE NES Debugger's WebSocket API) and DebugSession driving it,
// against a small fake server that answers like RetroDebugger's src/Remote does.

#include "DebugSession.hpp"
#include "RetroDebuggerLink.hpp"

#include <gtest/gtest.h>

#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTimer>

#include <functional>

namespace {

bool waitUntil(const std::function<bool()>& pred, int ms = 5000) {
  QElapsedTimer t;
  t.start();
  while (!pred()) {
    if (t.elapsed() > ms) return false;
    QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
  }
  return true;
}

QByteArray serverFrame(int opcode, const QByteArray& payload) {   // unmasked, as servers send
  QByteArray out;
  out.append(static_cast<char>(0x80 | opcode));
  const auto n = payload.size();
  if (n < 126) {
    out.append(static_cast<char>(n));
  } else {
    out.append(static_cast<char>(126));
    out.append(static_cast<char>(n >> 8));
    out.append(static_cast<char>(n));
  }
  return out + payload;
}

// A fake Retro Debugger: 64K of memory, a PC, breakpoints; "continue" hits the first breakpoint.
struct FakeRetroDebugger : QObject {
  QTcpServer server;
  QTcpSocket* client = nullptr;
  QByteArray in;
  bool upgraded = false;
  QByteArray mem = QByteArray(0x10000, '\0');
  quint16 pc = 0x0810;
  bool paused = true;
  QList<int> breakpoints;
  QStringList calls;

  FakeRetroDebugger() {
    server.listen(QHostAddress::LocalHost, 0);
    connect(&server, &QTcpServer::newConnection, this, [this] {
      client = server.nextPendingConnection();
      connect(client, &QTcpSocket::readyRead, this, [this] { onRead(); });
    });
  }
  quint16 port() const { return server.serverPort(); }
  void send(const QJsonObject& o, const QByteArray& binary = {}) {
    QByteArray data = QJsonDocument(o).toJson(QJsonDocument::Compact);
    if (!binary.isEmpty()) data += '\0' + binary;
    client->write(serverFrame(0x2, data));
  }
  void onRead() {
    in += client->readAll();
    if (!upgraded) {
      const auto end = in.indexOf("\r\n\r\n");
      if (end < 0) return;
      in.remove(0, end + 4);
      upgraded = true;
      client->write("HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n\r\n");
    }
    RetroDebuggerLink::Frame f;
    while (RetroDebuggerLink::decodeFrame(in, f)) {
      const auto nul = f.payload.indexOf('\0');
      const QJsonObject req = QJsonDocument::fromJson(nul >= 0 ? f.payload.left(nul) : f.payload).object();
      const QByteArray binary = nul >= 0 ? f.payload.mid(nul + 1) : QByteArray();
      answer(req, binary);
    }
  }
  void answer(const QJsonObject& req, const QByteArray& binary) {
    const QString fn = req.value("fn").toString();
    const QJsonObject p = req.value("params").toObject();
    calls << fn;
    QJsonObject resp{{"status", 200}, {"token", req.value("token")}};
    QJsonObject result;
    QByteArray out;
    if (fn == "c64/state") {
      result = {{"isPaused", paused}, {"cpuPC", pc}, {"isRunning", true}, {"platform", "c64"}};
    } else if (fn == "c64/cpu/status") {
      result = {{"pc", pc}, {"a", 1}, {"x", 2}, {"y", 3}, {"sp", 0xf6}, {"p", 0x20}, {"rasterY", 100}, {"rasterCycle", 7}};
    } else if (fn == "c64/cpu/breakpoint/list") {
      QJsonArray a;
      for (int b : breakpoints) a.append(QJsonObject{{"address", b}, {"isActive", true}});
      result = {{"breakpoints", a}};
    } else if (fn == "c64/cpu/breakpoint/add") {
      breakpoints.append(p.value("addr").toInt());
    } else if (fn == "c64/cpu/breakpoint/remove") {
      breakpoints.removeAll(p.value("addr").toInt());
    } else if (fn == "c64/cpu/memory/readBlock") {
      out = mem.mid(p.value("address").toInt(), p.value("size").toInt());
    } else if (fn == "c64/cpu/memory/writeBlock") {
      mem.replace(p.value("address").toInt(), binary.size(), binary);
    } else if (fn == "c64/step/instruction") {
      pc = static_cast<quint16>(pc + 2);
    } else if (fn == "c64/continue") {
      paused = false;
      if (!breakpoints.isEmpty())
        QTimer::singleShot(50, this, [this] {
          pc = static_cast<quint16>(breakpoints.first());
          paused = true;
          send({{"event", "breakpoint"}, {"addr", pc}, {"type", "addr"}, {"platform", "c64"}});
          send({{"event", "breakpoint"}, {"addr", pc}, {"type", "addr"}, {"platform", "c64"}});   // it repeats itself
        });
    } else if (fn == "c64/pause") {
      paused = true;
    }
    if (!result.isEmpty()) resp["result"] = result;
    send(resp, out);
  }
};

}  // namespace

TEST(RetroDebuggerLink, FramesRoundTrip) {
  for (int size : {0, 5, 125, 126, 300, 70000}) {
    QByteArray payload(size, 'x');
    for (int i = 0; i < size; ++i) payload[i] = static_cast<char>(i * 7);
    QByteArray buf = RetroDebuggerLink::encodeFrame(0x2, payload, 0x12345678);
    buf += "rest";
    RetroDebuggerLink::Frame f;
    ASSERT_TRUE(RetroDebuggerLink::decodeFrame(buf, f)) << size;
    EXPECT_EQ(f.payload, payload);
    EXPECT_EQ(f.opcode, 2);
    EXPECT_TRUE(f.fin);
    EXPECT_EQ(buf, QByteArray("rest"));
  }
  QByteArray partial = RetroDebuggerLink::encodeFrame(0x1, "hello", 1).left(4);
  RetroDebuggerLink::Frame f;
  EXPECT_FALSE(RetroDebuggerLink::decodeFrame(partial, f));
  EXPECT_EQ(partial.size(), 4);
}

TEST(RetroDebuggerLink, SettingsTurnTheServerOn) {
  QTemporaryDir dir;
  EXPECT_FALSE(RetroDebuggerLink::turnServerOn(dir.path()));   // no settings yet
  {
    QFile f(dir.filePath("settings.hjson"));
    ASSERT_TRUE(f.open(QIODevice::WriteOnly));
    f.write("{\n  RunDebuggerServerWebSockets: false\n  RunDebuggerServerWebSocketsPort: 4000\n  RunMCPServer: false\n}");
  }
  auto s = RetroDebuggerLink::readSettings(dir.path());
  EXPECT_FALSE(s.serverOn);
  EXPECT_EQ(s.port, 4000);
  QString note;
  EXPECT_TRUE(RetroDebuggerLink::turnServerOn(dir.path(), &note));
  EXPECT_TRUE(note.contains("before-c64wizard"));
  s = RetroDebuggerLink::readSettings(dir.path());
  EXPECT_TRUE(s.serverOn);
  EXPECT_EQ(s.port, 4000);
  QFile backup(dir.filePath("settings.hjson.before-c64wizard"));
  ASSERT_TRUE(backup.open(QIODevice::ReadOnly));
  EXPECT_TRUE(backup.readAll().contains("RunDebuggerServerWebSockets: false"));
  // without the key: it is added
  {
    QFile f(dir.filePath("settings.hjson"));
    ASSERT_TRUE(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
    f.write("{\n  MainWindowX: 0\n}");
  }
  EXPECT_TRUE(RetroDebuggerLink::turnServerOn(dir.path()));
  EXPECT_TRUE(RetroDebuggerLink::readSettings(dir.path()).serverOn);
  EXPECT_EQ(RetroDebuggerLink::readSettings(dir.path()).port, 3563);
}

TEST(RetroDebuggerLink, DebugSessionDrivesIt) {
  int argc = 1;
  char name[] = "test";
  char* argv[] = {name, nullptr};
  QCoreApplication app(argc, argv);
  FakeRetroDebugger fake;
  fake.mem[0xfb] = 5;
  DebugSession s;
  QList<quint16> stops;
  QObject::connect(&s, &DebugSession::stoppedAt, [&](quint16 pc) { stops << pc; });
  DebugSession::Breakpoint b;
  b.address = 0x0821;
  DebugSession::Breakpoint raster;
  raster.rasterLine = 50;
  QStringList messages;
  QObject::connect(&s, &DebugSession::message, [&](const QString& m) { messages << m; });
  ASSERT_TRUE(s.attachRetroDebugger(fake.port(), "/tmp/x.prg", {}, {}, {b, raster}, {}));
  ASSERT_TRUE(s.isRetroDebugger());
  // connects, sets the breakpoint, finds it paused
  ASSERT_TRUE(waitUntil([&] { return s.state() == DebugSession::State::Paused && !stops.isEmpty(); }));
  EXPECT_EQ(stops.last(), 0x0810);
  EXPECT_EQ(fake.breakpoints, QList<int>{0x0821});
  EXPECT_TRUE(fake.calls.contains("server/events/subscribe"));
  EXPECT_TRUE(messages.join('\n').contains("raster line 50"));   // left out, said once
  auto reg = [&](const QString& n) {
    for (const auto& r : s.registers())
      if (r.name == n) return static_cast<int>(r.value);
    return -1;
  };
  EXPECT_EQ(reg("X"), 2);
  EXPECT_EQ(reg("LIN"), 100);
  // memory
  QByteArray got;
  s.readMemory(0xfb, 0xfb, [&](const QByteArray& m) { got = m; });
  ASSERT_TRUE(waitUntil([&] { return !got.isEmpty(); }));
  EXPECT_EQ(got[0], 5);
  bool wrote = false;
  s.writeMemory(0xfb, QByteArray(1, 0x2a), [&](bool ok) { wrote = ok; });
  ASSERT_TRUE(waitUntil([&] { return wrote; }));
  EXPECT_EQ(fake.mem[0xfb], 0x2a);
  // step: the PC moves
  s.stepInto();
  ASSERT_TRUE(waitUntil([&] { return s.state() == DebugSession::State::Paused && s.pc() == 0x0812; }));
  // continue: stops at the breakpoint once, with a hit counted once
  s.resume();
  EXPECT_EQ(s.state(), DebugSession::State::Running);
  ASSERT_TRUE(waitUntil([&] { return s.state() == DebugSession::State::Paused && s.pc() == 0x0821; }));
  QCoreApplication::processEvents(QEventLoop::AllEvents, 100);
  EXPECT_EQ(s.hitCount(b.key()), 1);
  // run to an address: a breakpoint there for this run only
  s.runTo({0x0830});
  ASSERT_TRUE(waitUntil([&] { return fake.breakpoints.contains(0x0830); }));
  s.stop();
  EXPECT_EQ(s.state(), DebugSession::State::Idle);
  EXPECT_FALSE(s.isRetroDebugger());
}

TEST(RetroDebuggerLink, NoServerFailsCleanly) {
  int argc = 1;
  char name[] = "test";
  char* argv[] = {name, nullptr};
  QCoreApplication app(argc, argv);
  QTcpServer probe;
  probe.listen(QHostAddress::LocalHost, 0);
  const quint16 port = probe.serverPort();
  probe.close();   // nothing listens there now
  DebugSession s;
  QStringList messages;
  QObject::connect(&s, &DebugSession::message, [&](const QString& m) { messages << m; });
  int tries = 0;
  ASSERT_TRUE(s.attachRetroDebugger(port, "/tmp/x.prg", {}, {}, {}, {}, [&] { return ++tries < 3; }));
  ASSERT_TRUE(waitUntil([&] { return s.state() == DebugSession::State::Idle; }));
  EXPECT_TRUE(messages.join('\n').contains("WebSockets debugger server"));
}

// Against a running Retro Debugger with its server on (C64W_RETRODEBUGGER_PORT=3563).
TEST(RetroDebuggerLink, LiveAttach) {
  const QString port = qEnvironmentVariable("C64W_RETRODEBUGGER_PORT");
  if (port.isEmpty()) GTEST_SKIP() << "set C64W_RETRODEBUGGER_PORT to a running Retro Debugger's WebSocket port";
  int argc = 1;
  char name[] = "test";
  char* argv[] = {name, nullptr};
  QCoreApplication app(argc, argv);
  DebugSession s;
  DebugSession::Breakpoint b;
  b.address = 0x0821;
  QObject::connect(&s, &DebugSession::message, [](const QString& m) { qInfo("%s", qPrintable(m)); });
  ASSERT_TRUE(s.attachRetroDebugger(static_cast<quint16>(port.toUInt()), "/tmp/x.prg", {}, {}, {b}, {}));
  ASSERT_TRUE(waitUntil([&] { return s.state() == DebugSession::State::Paused; }, 10000));
  EXPECT_EQ(s.pc(), 0x0821);
  s.resume();
  ASSERT_TRUE(waitUntil([&] { return s.state() == DebugSession::State::Running; }, 5000));
  ASSERT_TRUE(waitUntil([&] { return s.state() == DebugSession::State::Paused; }, 10000));
  EXPECT_EQ(s.pc(), 0x0821);
  EXPECT_GE(s.hitCount(b.key()), 1);
  s.stepInto();
  ASSERT_TRUE(waitUntil([&] { return s.state() == DebugSession::State::Paused && s.pc() != 0x0821; }, 10000));
  s.stop();
}
