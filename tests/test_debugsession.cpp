// Drives the app's DebugSession (VICE process + ViceConnection) against a real x64sc.
// Opens a VICE window for a few seconds, so it only runs when asked:
//   C64W_VICE_TESTS=1 ctest -R DebugSession --output-on-failure

#include "DebugSession.hpp"

#include <gtest/gtest.h>

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QFileInfo>

#include <cstdlib>
#include <filesystem>
#include <functional>

namespace fs = std::filesystem;
using S = DebugSession::State;

namespace {

DebugSession::Breakpoint at(const QString& file, int line) {
  DebugSession::Breakpoint b;
  b.file = file;
  b.line = line;
  return b;
}

bool waitUntil(const std::function<bool()>& pred, int ms = 20000) {
  QElapsedTimer t;
  t.start();
  while (!pred()) {
    if (t.elapsed() > ms) return false;
    QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
  }
  return true;
}

quint16 reg(const DebugSession& s, const QString& name) {
  for (const auto& r : s.registers())
    if (r.name == name) return r.value;
  return 0xffff;
}

}  // namespace

TEST(DebugSession, BreakStepMemoryBreakpointsPauseStop) {
  const char* enabled = std::getenv("C64W_VICE_TESTS");
  if (!enabled || std::string(enabled) != "1") GTEST_SKIP() << "set C64W_VICE_TESTS=1 to run against VICE";
  const char* custom = std::getenv("C64W_X64SC");
  const QString x64sc = custom ? custom : "/Applications/vice-arm64-gtk3-3.10/bin/x64sc";
  if (!QFileInfo::exists(x64sc)) GTEST_SKIP() << "VICE not found";

  int argc = 1;
  char name[] = "test";
  char* argv[] = {name, nullptr};
  QCoreApplication app(argc, argv);

  const fs::path data = fs::path(C64W_TEST_DATA_DIR) / "HelloTest";
  const QString prg = QString::fromStdString((data / "main.prg").string());
  const QString vs = QString::fromStdString((data / "main.vs").string());
  const QString dbg = QString::fromStdString((data / "main.dbg").string());
  auto info = c64::DebugInfo::loadKickAss(dbg.toStdString());
  ASSERT_TRUE(info);
  const QString source = QString::fromStdString(info->sources()[1]);

  DebugSession s;
  QList<quint16> stops;
  QMap<QString, QList<int>> unresolved;
  QStringList messages;
  QObject::connect(&s, &DebugSession::stoppedAt, [&](quint16 pc) { stops.append(pc); });
  QObject::connect(&s, &DebugSession::unresolvedBreakpoints, [&](const auto& u) { unresolved = u; });
  QObject::connect(&s, &DebugSession::message, [&](const QString& m) { messages << m; });

  // line 36 is the "mainLoop:" label: the breakpoint moves to line 37 (lda #$80); line 2 is a comment
  ASSERT_TRUE(s.start(x64sc, prg, vs, dbg, {at(source, 36), at(source, 2)}));
  ASSERT_TRUE(waitUntil([&] { return !stops.isEmpty(); }, 30000)) << messages.join("\n").toStdString();
  EXPECT_EQ(s.state(), S::Paused);
  EXPECT_EQ(stops.last(), 0x082c);
  EXPECT_EQ(reg(s, "PC"), 0x082c);
  ASSERT_EQ(unresolved.value(source), QList<int>{2});

  // step over one instruction
  s.stepOver();
  ASSERT_TRUE(waitUntil([&] { return stops.size() == 2; }));
  EXPECT_EQ(stops.last(), 0x082e);
  EXPECT_EQ(reg(s, "A"), 0x80);

  // memory read while paused
  QByteArray mem;
  s.readMemory(0x0810, 0x0812, [&](const QByteArray& b) { mem = b; });
  ASSERT_TRUE(waitUntil([&] { return !mem.isEmpty(); }));
  EXPECT_EQ(mem, QByteArray("\x78\xa9\x00", 3));   // sei; lda #0

  // set a register
  s.setRegister("X", 0x42);
  ASSERT_TRUE(waitUntil([&] { return reg(s, "X") == 0x42; }));

  // remove all breakpoints, continue: it keeps running
  s.setBreakpoints({});
  s.resume();
  ASSERT_TRUE(waitUntil([&] { return s.state() == S::Running; }));
  QElapsedTimer t;
  t.start();
  waitUntil([&] { return t.elapsed() > 700; });
  EXPECT_EQ(s.state(), S::Running);
  EXPECT_EQ(stops.size(), 2);

  // pause anywhere
  s.pause();
  ASSERT_TRUE(waitUntil([&] { return stops.size() == 3; }));
  EXPECT_EQ(s.state(), S::Paused);
  s.resume();
  ASSERT_TRUE(waitUntil([&] { return s.state() == S::Running; }));

  // add a breakpoint while running: the silent stop is not reported, then it breaks there
  s.setBreakpoints({at(source, 37)});
  ASSERT_TRUE(waitUntil([&] { return stops.size() == 4; }));
  EXPECT_EQ(stops.last(), 0x082c);

  // step out of the main loop is not meaningful; step into clearScreen instead via PC change
  s.setRegister("PC", 0x081b);   // jsr clearScreen
  ASSERT_TRUE(waitUntil([&] { return stops.size() == 5; }));
  s.stepInto();
  ASSERT_TRUE(waitUntil([&] { return stops.size() == 6; }));
  EXPECT_EQ(stops.last(), 0x0864);
  s.stepOut();
  ASSERT_TRUE(waitUntil([&] { return stops.size() == 7; }));
  EXPECT_EQ(stops.last(), 0x081e);

  s.stop();
  ASSERT_TRUE(waitUntil([&] { return s.state() == S::Idle; }, 10000));
  bool killed = false;
  for (const auto& m : messages) killed |= m.contains("did not quit");
  EXPECT_FALSE(killed) << "VICE had to be killed instead of quitting";
}
