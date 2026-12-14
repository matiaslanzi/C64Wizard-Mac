// End-to-end check against a real VICE (x64sc) through the binary monitor.
//
// Opens a VICE window for a few seconds, so it only runs when asked:
//   C64W_VICE_TESTS=1 ctest -R ViceIntegration --output-on-failure
// C64W_X64SC overrides the emulator path. Without VICE the test is skipped.

#include "c64core/DebugInfo.hpp"
#include "c64core/Gcr.hpp"
#include "c64core/SourceTools.hpp"
#include "c64core/Toolchain.hpp"
#include "c64core/Tape.hpp"
#include "c64core/ViceMonitor.hpp"

#include <gtest/gtest.h>

#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <poll.h>
#include <signal.h>
#include <spawn.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>

#include <chrono>
#include <cstring>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <functional>
#include <thread>

extern char** environ;

using namespace c64;
using namespace c64::vice;
namespace fs = std::filesystem;
using Clock = std::chrono::steady_clock;

namespace {

int freePort() {
  const int s = ::socket(AF_INET, SOCK_STREAM, 0);
  sockaddr_in a{};
  a.sin_family = AF_INET;
  a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  a.sin_port = 0;
  ::bind(s, reinterpret_cast<sockaddr*>(&a), sizeof a);
  socklen_t len = sizeof a;
  ::getsockname(s, reinterpret_cast<sockaddr*>(&a), &len);
  ::close(s);
  return ntohs(a.sin_port);
}

class ViceProcess {
public:
  ~ViceProcess() { stop(); }
  bool start(const std::vector<std::string>& argv) {
    std::vector<char*> args;
    for (const auto& a : argv) args.push_back(const_cast<char*>(a.c_str()));
    args.push_back(nullptr);
    posix_spawn_file_actions_t fa;
    posix_spawn_file_actions_init(&fa);
    posix_spawn_file_actions_addopen(&fa, 1, "/dev/null", O_WRONLY, 0);
    posix_spawn_file_actions_addopen(&fa, 2, "/dev/null", O_WRONLY, 0);
    // own process group: bin/x64sc is a script that starts VICE.app, which starts the emulator
    posix_spawnattr_t attr;
    posix_spawnattr_init(&attr);
    posix_spawnattr_setflags(&attr, POSIX_SPAWN_SETPGROUP);
    posix_spawnattr_setpgroup(&attr, 0);
    const int rc = posix_spawn(&m_pid, args[0], &fa, &attr, args.data(), environ);
    posix_spawnattr_destroy(&attr);
    posix_spawn_file_actions_destroy(&fa);
    return rc == 0;
  }
  bool running() {
    if (m_pid <= 0) return false;
    int status = 0;
    if (::waitpid(m_pid, &status, WNOHANG) == m_pid) {
      m_pid = -1;
      return false;
    }
    return true;
  }
  bool waitExit(std::chrono::milliseconds timeout) {
    const auto until = Clock::now() + timeout;
    while (Clock::now() < until) {
      if (!running()) return true;
      std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    return false;
  }
  // only ever signals the process group of the VICE this test started
  void stop() {
    if (running()) {
      ::kill(-m_pid, SIGTERM);
      if (!waitExit(std::chrono::seconds(2))) {
        ::kill(-m_pid, SIGKILL);
        waitExit(std::chrono::seconds(2));
      }
    }
  }
  pid_t pid() const { return m_pid; }

private:
  pid_t m_pid = -1;
};

class Client {
public:
  ~Client() {
    if (m_fd >= 0) ::close(m_fd);
  }
  bool connect(int port, ViceProcess& vice, std::chrono::milliseconds timeout) {
    const auto until = Clock::now() + timeout;
    while (Clock::now() < until && vice.running()) {
      m_fd = ::socket(AF_INET, SOCK_STREAM, 0);
      sockaddr_in a{};
      a.sin_family = AF_INET;
      a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
      a.sin_port = htons(static_cast<std::uint16_t>(port));
      if (::connect(m_fd, reinterpret_cast<sockaddr*>(&a), sizeof a) == 0) return true;
      ::close(m_fd);
      m_fd = -1;
      std::this_thread::sleep_for(std::chrono::milliseconds(200));
    }
    return false;
  }
  std::uint32_t send(Command c, const Bytes& body = {}) {
    const std::uint32_t id = ++m_id;
    const Bytes wire = encodeRequest(id, c, body);
    ::write(m_fd, wire.data(), wire.size());
    return id;
  }
  // Reads until pred matches a response; every response seen is kept in log.
  std::optional<Response> waitFor(const std::function<bool(const Response&)>& pred,
                                  std::chrono::milliseconds timeout = std::chrono::seconds(10)) {
    const auto until = Clock::now() + timeout;
    for (;;) {
      while (auto r = m_decoder.next()) {
        log.push_back(*r);
        if (pred(*r)) return r;
      }
      const auto left = std::chrono::duration_cast<std::chrono::milliseconds>(until - Clock::now()).count();
      if (left <= 0) return std::nullopt;
      pollfd p{m_fd, POLLIN, 0};
      if (::poll(&p, 1, static_cast<int>(left)) <= 0) return std::nullopt;
      std::uint8_t buf[4096];
      const ssize_t n = ::read(m_fd, buf, sizeof buf);
      if (n <= 0) return std::nullopt;
      m_decoder.feed(buf, static_cast<std::size_t>(n));
    }
  }
  std::optional<Response> reply(std::uint32_t id, Command c) {
    return waitFor(
        [&](const Response& r) { return r.requestId == id && (r.responseType() == completingResponse(c) || !r.ok()); });
  }
  std::vector<Response> log;

private:
  int m_fd = -1;
  std::uint32_t m_id = 0;
  ResponseDecoder m_decoder;
};

std::uint16_t reg(const std::vector<RegisterValue>& regs, std::uint8_t id) {
  for (const auto& r : regs)
    if (r.id == id) return r.value;
  return 0xffff;
}

}  // namespace

TEST(ViceIntegration, BreakAtMainLoopStepReadMemoryAndQuit) {
  const char* enabled = std::getenv("C64W_VICE_TESTS");
  if (!enabled || std::string(enabled) != "1") GTEST_SKIP() << "set C64W_VICE_TESTS=1 to run against VICE";
  const char* custom = std::getenv("C64W_X64SC");
  const std::string x64sc = custom ? custom : "/Applications/vice-arm64-gtk3-3.10/bin/x64sc";
  if (!fs::exists(x64sc)) GTEST_SKIP() << "VICE not found at " << x64sc;

  const fs::path data = fs::path(C64W_TEST_DATA_DIR) / "HelloTest";
  auto info = DebugInfo::loadKickAss((data / "main.dbg").string(), (data / "main.vs").string());
  ASSERT_TRUE(info);
  const auto mainLoop = info->labelAddress("mainLoop");
  ASSERT_TRUE(mainLoop);

  const int port = freePort();
  ViceProcess vice;
  ASSERT_TRUE(vice.start({x64sc, "-default", "-sounddev", "dummy", "-binarymonitor", "-binarymonitoraddress",
                          "ip4://127.0.0.1:" + std::to_string(port), "-moncommands", (data / "main.vs").string(), "-autostart",
                          (data / "main.prg").string()}));
  Client c;
  ASSERT_TRUE(c.connect(port, vice, std::chrono::seconds(20))) << "could not connect to VICE";

  // register ids by name (VICE says not to rely on fixed ids)
  auto avail = c.reply(c.send(Command::RegistersAvailable, registersAvailableBody()), Command::RegistersAvailable);
  ASSERT_TRUE(avail && avail->ok());
  auto names = parseRegistersAvailable(avail->body);
  ASSERT_TRUE(names);
  std::uint8_t pcId = 0xff, aId = 0xff;
  for (const auto& r : *names) {
    if (r.name == "PC") pcId = r.id;
    if (r.name == "A") aId = r.id;
  }
  ASSERT_NE(pcId, 0xff);
  ASSERT_NE(aId, 0xff);

  auto cp = c.reply(c.send(Command::CheckpointSet, checkpointSetBody(*mainLoop, *mainLoop)), Command::CheckpointSet);
  ASSERT_TRUE(cp && cp->ok()) << (cp ? errorText(cp->error) : "no reply");
  auto cpInfo = parseCheckpointInfo(cp->body);
  ASSERT_TRUE(cpInfo);
  EXPECT_EQ(cpInfo->start, *mainLoop);
  EXPECT_EQ(cpInfo->operation, kOpExec);

  auto ex = c.reply(c.send(Command::Exit), Command::Exit);
  ASSERT_TRUE(ex && ex->ok());

  // autostart loads and RUNs the program, which soon reaches mainLoop
  auto stopped = c.waitFor(
      [&](const Response& r) { return r.isEvent() && r.responseType() == ResponseType::Stopped && parsePc(r.body) == *mainLoop; },
      std::chrono::seconds(30));
  ASSERT_TRUE(stopped) << "never stopped at mainLoop";
  bool sawHit = false;
  for (const auto& r : c.log)
    if (r.isEvent() && r.responseType() == ResponseType::CheckpointInfo)
      if (auto ci = parseCheckpointInfo(r.body); ci && ci->number == cpInfo->number && ci->hit) sawHit = true;
  EXPECT_TRUE(sawHit) << "no checkpoint-hit event";

  auto regs = c.reply(c.send(Command::RegistersGet, registersGetBody()), Command::RegistersGet);
  ASSERT_TRUE(regs && regs->ok());
  auto values = parseRegisterInfo(regs->body);
  ASSERT_TRUE(values);
  EXPECT_EQ(reg(*values, pcId), *mainLoop);

  // step one instruction: lda #$80 (2 bytes)
  c.log.clear();
  auto step = c.reply(c.send(Command::AdvanceInstructions, advanceInstructionsBody(false, 1)), Command::AdvanceInstructions);
  ASSERT_TRUE(step && step->ok());
  auto afterStep = c.waitFor([](const Response& r) { return r.isEvent() && r.responseType() == ResponseType::Stopped; });
  ASSERT_TRUE(afterStep);
  EXPECT_EQ(parsePc(afterStep->body), *mainLoop + 2);
  auto regs2 = c.reply(c.send(Command::RegistersGet, registersGetBody()), Command::RegistersGet);
  ASSERT_TRUE(regs2);
  EXPECT_EQ(reg(*parseRegisterInfo(regs2->body), aId), 0x80);
  auto loc = info->locationFor(*mainLoop + 2);
  ASSERT_TRUE(loc);
  EXPECT_EQ(loc->line, 38);   // "!wait:  cmp $d012"

  auto mem = c.reply(c.send(Command::MemoryGet, memoryGetBody(0xd020, 0xd020)), Command::MemoryGet);
  ASSERT_TRUE(mem && mem->ok());
  auto bytes = parseMemoryGet(mem->body);
  ASSERT_TRUE(bytes);
  ASSERT_EQ(bytes->size(), 1u);
  EXPECT_EQ((*bytes)[0] & 0xf0, 0xf0) << "VIC registers read back with the unused high nibble set";

  auto del = c.reply(c.send(Command::CheckpointDelete, checkpointNumberBody(cpInfo->number)), Command::CheckpointDelete);
  ASSERT_TRUE(del && del->ok());
  ASSERT_TRUE(c.reply(c.send(Command::Exit), Command::Exit));
  c.send(Command::Quit);
  if (!vice.waitExit(std::chrono::seconds(5))) {
    ADD_FAILURE() << "VICE did not quit; killing pid " << vice.pid();
    vice.stop();
  }
}

// The app's order: start VICE without a program, set breakpoints, then autostart through the
// monitor, so even a breakpoint on the first instruction is hit.
TEST(ViceIntegration, AutostartThroughMonitorHitsFirstInstruction) {
  const char* enabled = std::getenv("C64W_VICE_TESTS");
  if (!enabled || std::string(enabled) != "1") GTEST_SKIP() << "set C64W_VICE_TESTS=1 to run against VICE";
  const char* custom = std::getenv("C64W_X64SC");
  const std::string x64sc = custom ? custom : "/Applications/vice-arm64-gtk3-3.10/bin/x64sc";
  if (!fs::exists(x64sc)) GTEST_SKIP() << "VICE not found at " << x64sc;

  const fs::path data = fs::path(C64W_TEST_DATA_DIR) / "HelloTest";
  auto info = DebugInfo::loadKickAss((data / "main.dbg").string(), (data / "main.vs").string());
  ASSERT_TRUE(info);
  const auto start = info->labelAddress("start");
  ASSERT_TRUE(start);

  const int port = freePort();
  ViceProcess vice;
  ASSERT_TRUE(vice.start({x64sc, "-default", "-sounddev", "dummy", "-binarymonitor", "-binarymonitoraddress",
                          "ip4://127.0.0.1:" + std::to_string(port), "-moncommands", (data / "main.vs").string()}));
  Client c;
  ASSERT_TRUE(c.connect(port, vice, std::chrono::seconds(20))) << "could not connect to VICE";
  auto cp = c.reply(c.send(Command::CheckpointSet, checkpointSetBody(*start, *start)), Command::CheckpointSet);
  ASSERT_TRUE(cp && cp->ok());
  auto as = c.reply(c.send(Command::Autostart, autostartBody((data / "main.prg").string(), true)), Command::Autostart);
  ASSERT_TRUE(as && as->ok()) << (as ? errorText(as->error) : "no reply");
  ASSERT_TRUE(c.reply(c.send(Command::Exit), Command::Exit));
  auto stopped = c.waitFor(
      [&](const Response& r) { return r.isEvent() && r.responseType() == ResponseType::Stopped && parsePc(r.body) == *start; },
      std::chrono::seconds(30));
  EXPECT_TRUE(stopped) << "never stopped at start";

  // step out of nothing / step over a JSR: sei, then 4 macro instructions, then jsr clearScreen
  for (int i = 0; i < 5 && stopped; ++i) {
    c.log.clear();
    ASSERT_TRUE(c.reply(c.send(Command::AdvanceInstructions, advanceInstructionsBody(true, 1)), Command::AdvanceInstructions));
    ASSERT_TRUE(c.waitFor([](const Response& r) { return r.isEvent() && r.responseType() == ResponseType::Stopped; }));
  }
  c.log.clear();
  ASSERT_TRUE(c.reply(c.send(Command::AdvanceInstructions, advanceInstructionsBody(true, 1)), Command::AdvanceInstructions));
  auto overJsr = c.waitFor([](const Response& r) { return r.isEvent() && r.responseType() == ResponseType::Stopped; });
  ASSERT_TRUE(overJsr);
  EXPECT_EQ(parsePc(overJsr->body), 0x081e) << "step over should land after jsr clearScreen";

  // step into the JSR this time, then step out with execute-until-return
  // (reset to the jsr by setting PC)
  ASSERT_TRUE(c.reply(c.send(Command::RegistersSet, registersSetBody({{3, 0x081b}})), Command::RegistersSet));
  c.log.clear();
  ASSERT_TRUE(c.reply(c.send(Command::AdvanceInstructions, advanceInstructionsBody(false, 1)), Command::AdvanceInstructions));
  auto into = c.waitFor([](const Response& r) { return r.isEvent() && r.responseType() == ResponseType::Stopped; });
  ASSERT_TRUE(into);
  EXPECT_EQ(parsePc(into->body), *info->labelAddress("clearScreen"));
  c.log.clear();
  ASSERT_TRUE(c.reply(c.send(Command::ExecuteUntilReturn), Command::ExecuteUntilReturn));
  auto out = c.waitFor([](const Response& r) { return r.isEvent() && r.responseType() == ResponseType::Stopped; });
  ASSERT_TRUE(out);
  EXPECT_EQ(parsePc(out->body), 0x081e) << "step out should return after the jsr";

  c.send(Command::Quit);
  if (!vice.waitExit(std::chrono::seconds(5))) {
    ADD_FAILURE() << "VICE did not quit; killing pid " << vice.pid();
    vice.stop();
  }
}

// A tape written by encodeTape() loads in VICE through the KERNAL's own tape loader (VICE's
// tape traps off, so the emulated C64 reads the pulses), then RUNs: the program stores $2a at
// $c000 and loops at $0812, where a checkpoint catches it.
TEST(ViceIntegration, WrittenTapeLoadsThroughTheKernalLoader) {
  const char* enabled = std::getenv("C64W_VICE_TESTS");
  if (!enabled || std::string(enabled) != "1") GTEST_SKIP() << "set C64W_VICE_TESTS=1 to run against VICE";
  const char* custom = std::getenv("C64W_X64SC");
  const std::string x64sc = custom ? custom : "/Applications/vice-arm64-gtk3-3.10/bin/x64sc";
  if (!fs::exists(x64sc)) GTEST_SKIP() << "VICE not found at " << x64sc;

  // 10 SYS2061 / lda #$2a / sta $c000 / loop: inc $d020 / jmp loop
  const Bytes program{0x0b, 0x08, 0x0a, 0x00, 0x9e, '2',  '0',  '6',  '1',  0x00, 0x00, 0x00,
                      0xa9, 0x2a, 0x8d, 0x00, 0xc0, 0xee, 0x20, 0xd0, 0x4c, 0x12, 0x08};
  constexpr std::uint16_t loop = 0x0812;
  TapeProgram other{asciiToPetsciiName("SECOND"), CbmFileType::PRG, 0x4000, Bytes(100, 0xea)};
  const Bytes tap = encodeTape({{asciiToPetsciiName("TAPE TEST"), CbmFileType::PRG, 0x0801, program}, other}).serialize();
  const fs::path dir = fs::temp_directory_path() / ("c64w-tape-" + std::to_string(::getpid()));
  fs::create_directories(dir);
  const fs::path tapPath = dir / "test.tap";
  {
    std::ofstream out(tapPath, std::ios::binary);
    out.write(reinterpret_cast<const char*>(tap.data()), static_cast<std::streamsize>(tap.size()));
  }

  const int port = freePort();
  ViceProcess vice;
  ASSERT_TRUE(vice.start({x64sc, "-default", "-sounddev", "dummy", "-warp", "-autostart-warp", "+trapdevice1", "-binarymonitor",
                          "-binarymonitoraddress", "ip4://127.0.0.1:" + std::to_string(port), "-autostart", tapPath.string()}));
  Client c;
  ASSERT_TRUE(c.connect(port, vice, std::chrono::seconds(20))) << "could not connect to VICE";
  auto cp = c.reply(c.send(Command::CheckpointSet, checkpointSetBody(loop, loop)), Command::CheckpointSet);
  ASSERT_TRUE(cp && cp->ok());
  ASSERT_TRUE(c.reply(c.send(Command::Exit), Command::Exit));
  const auto t0 = Clock::now();
  auto stopped = c.waitFor(
      [&](const Response& r) { return r.isEvent() && r.responseType() == ResponseType::Stopped && parsePc(r.body) == loop; },
      std::chrono::seconds(120));
  ASSERT_TRUE(stopped) << "the program on the tape never ran";
  std::cout << "[ tape ] loaded and ran after "
            << std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - t0).count() << " ms (warp)\n";
  auto mem = c.reply(c.send(Command::MemoryGet, memoryGetBody(0xc000, 0xc000)), Command::MemoryGet);
  ASSERT_TRUE(mem && mem->ok());
  auto bytes = parseMemoryGet(mem->body);
  ASSERT_TRUE(bytes && bytes->size() == 1);
  EXPECT_EQ((*bytes)[0], 0x2a);
  c.send(Command::Quit);
  if (!vice.waitExit(std::chrono::seconds(5))) vice.stop();
  fs::remove_all(dir);
}

namespace {

std::string x64scPath() {
  const char* custom = std::getenv("C64W_X64SC");
  return custom ? custom : "/Applications/vice-arm64-gtk3-3.10/bin/x64sc";
}

bool viceTestsEnabled() {
  const char* enabled = std::getenv("C64W_VICE_TESTS");
  return enabled && std::string(enabled) == "1";
}

bool writeBytes(const fs::path& path, const Bytes& data) {
  std::ofstream out(path, std::ios::binary);
  out.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
  return bool(out);
}

Bytes readBytes(const fs::path& path) {
  std::ifstream in(path, std::ios::binary);
  return Bytes(std::istreambuf_iterator<char>(in), {});
}

// Starts VICE with true drive emulation (the emulated 1541 / 1581 runs its own DOS on the GCR
// or MFM data; VICE's disk traps off), autostarts `image` and waits for a store to `watch`.
struct TrueDriveRun {
  ViceProcess vice;
  Client c;
  bool start(const std::string& x64sc, const fs::path& image, int driveType, std::uint16_t watch, bool store) {
    const int port = freePort();
    std::vector<std::string> args{x64sc,
                                  "-default",
                                  "-sounddev",
                                  "dummy",
                                  "-warp",
                                  "-drive8type",
                                  std::to_string(driveType),
                                  "-drive8truedrive",
                                  "+trapdevice8",
                                  "+autostart-handle-tde",
                                  "-binarymonitor",
                                  "-binarymonitoraddress",
                                  "ip4://127.0.0.1:" + std::to_string(port)};
    if (const char* log = std::getenv("C64W_VICE_LOG")) args.insert(args.end(), {"-logfile", log});
    if (!vice.start(args)) return false;
    if (!c.connect(port, vice, std::chrono::seconds(20))) return false;
    auto cp = c.reply(c.send(Command::CheckpointSet, checkpointSetBody(watch, watch, true, true, store ? kOpStore : kOpExec)),
                      Command::CheckpointSet);
    if (!cp || !cp->ok()) return false;
    // autostart through the monitor (an -autostart on the command line stalls while the
    // monitor holds the machine at start)
    auto as = c.reply(c.send(Command::Autostart, autostartBody(image.string(), true)), Command::Autostart);
    if (!as || !as->ok()) return false;
    return bool(c.reply(c.send(Command::Exit), Command::Exit));
  }
  bool waitHit(std::chrono::seconds timeout) {
    return bool(c.waitFor([](const Response& r) { return r.isEvent() && r.responseType() == ResponseType::Stopped; }, timeout));
  }
  std::optional<Bytes> memory(std::uint16_t from, std::uint16_t to) {
    auto mem = c.reply(c.send(Command::MemoryGet, memoryGetBody(from, to)), Command::MemoryGet);
    if (!mem || !mem->ok()) return std::nullopt;
    return parseMemoryGet(mem->body);
  }
  void quit() {
    c.send(Command::Quit);
    if (!vice.waitExit(std::chrono::seconds(10))) vice.stop();
  }
};

}  // namespace

// A G64 written by encodeG64() boots in VICE with true drive emulation: the emulated 1541's
// DOS finds our syncs, headers and checksums and loads the program, which then runs.
TEST(ViceIntegration, WrittenG64BootsWithTrueDriveEmulation) {
  if (!viceTestsEnabled()) GTEST_SKIP() << "set C64W_VICE_TESTS=1 to run against VICE";
  const std::string x64sc = x64scPath();
  if (!fs::exists(x64sc)) GTEST_SKIP() << "VICE not found at " << x64sc;
  // 10 SYS2061 / lda #$2a / sta $c000 / loop: inc $d020 / jmp loop, padded to 9 blocks
  Bytes program{0x01, 0x08, 0x0b, 0x08, 0x0a, 0x00, 0x9e, '2',  '0',  '6',  '1',  0x00, 0x00,
                0x00, 0xa9, 0x2a, 0x8d, 0x00, 0xc0, 0xee, 0x20, 0xd0, 0x4c, 0x12, 0x08};
  for (int i = 0; i < 2200; ++i) program.push_back(static_cast<std::uint8_t>(i * 7));
  constexpr std::uint16_t loop = 0x0812;
  CbmDisk disk = CbmDisk::create("g64 boot", "gb");
  ASSERT_TRUE(disk.writeFile("boot", program));   // LOAD"*" loads the first file
  ASSERT_TRUE(disk.writeFile("other", Bytes(5000, 0x11)));
  const fs::path dir = fs::temp_directory_path() / ("c64w-g64-" + std::to_string(::getpid()));
  fs::create_directories(dir);
  const fs::path image = dir / "boot.g64";
  ASSERT_TRUE(writeBytes(image, encodeG64(disk)->serialize()));
  TrueDriveRun run;
  ASSERT_TRUE(run.start(x64sc, image, 1541, loop, false)) << "could not start VICE";
  const auto t0 = Clock::now();
  ASSERT_TRUE(run.waitHit(std::chrono::seconds(120))) << "the program on the G64 never ran";
  std::cout << "[ g64 ] loaded through the emulated 1541 and ran after "
            << std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - t0).count() << " ms (warp)\n";
  auto mem = run.memory(0xc000, 0xc000);
  ASSERT_TRUE(mem && mem->size() == 1);
  EXPECT_EQ((*mem)[0], 0x2a);
  run.quit();
  fs::remove_all(dir);
}

// samples/RelDemo in VICE with true drive emulation, on a D64, a G64 and a D81:
// the real DOS reads the REL file "planets" that writeRelFile() made, and writes "scores",
// which we then parse (side sectors, records) from the image VICE leaves behind.
class ViceRel : public ::testing::TestWithParam<const char*> {};

TEST_P(ViceRel, BasicReadsOurRelFileAndWritesOneWeRead) {
  if (!viceTestsEnabled()) GTEST_SKIP() << "set C64W_VICE_TESTS=1 to run against VICE";
  const std::string x64sc = x64scPath();
  if (!fs::exists(x64sc)) GTEST_SKIP() << "VICE not found at " << x64sc;
  std::string kind = GetParam();
  // "-renumbered": the listing renumbered (1000, 1007, ...) and crunched first, as the
  // editor's tools do it; the program must still do the same
  const bool renumbered = kind.find("-renumbered") != std::string::npos;
  if (renumbered) kind.resize(kind.find('-'));
  const fs::path dir = fs::temp_directory_path() / ("c64w-rel-" + kind + (renumbered ? "r-" : "-") + std::to_string(::getpid()));
  fs::create_directories(dir);
  PetcatBuild petcat;
  petcat.petcat = PetcatBuild::petcatNextTo(x64sc);
  petcat.source = (fs::path(C64W_SAMPLES_DIR) / "RelDemo" / "main.bas").string();
  if (renumbered) {
    std::ifstream in(petcat.source);
    const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    basic::RenumberOptions o;
    o.start = 1000;
    o.step = 7;
    const auto r = basic::renumber(text, o);
    ASSERT_TRUE(r.ok()) << r.error;
    ASSERT_GT(r.referencesChanged, 5);
    petcat.source = (dir / "reldemo.bas").string();
    std::ofstream(petcat.source) << basic::crunch(r.text);
  }
  petcat.output = (dir / "reldemo.prg").string();
  std::string command;
  for (const auto& a : petcat.commandLine()) command += "'" + a + "' ";
  ASSERT_EQ(std::system((command + ">/dev/null 2>&1").c_str()), 0) << command;
  const Bytes prg = readBytes(petcat.output);
  ASSERT_GT(prg.size(), 1000u);

  CbmDisk disk = kind == "d81" ? CbmDisk::create(DiskFormat::D81, "rel demo", "rd") : CbmDisk::create("rel demo", "rd");
  ASSERT_TRUE(disk.writeFile("reldemo", prg));
  const char* planets[] = {"MERCURY", "VENUS", "EARTH", "MARS", "JUPITER", "SATURN", "URANUS", "NEPTUNE"};
  Bytes records;
  for (const char* p : planets) {
    Bytes rec(20, 0);
    std::size_t n = std::strlen(p);
    std::memcpy(rec.data(), p, n);
    rec[n] = 0x0d;
    records.insert(records.end(), rec.begin(), rec.end());
  }
  ASSERT_TRUE(disk.writeRelFile(asciiToPetsciiName("PLANETS"), 20, records));
  const fs::path image = dir / ("rel." + kind);
  ASSERT_TRUE(writeBytes(image, kind == "g64" ? encodeG64(disk)->serialize() : disk.serialize()));

  TrueDriveRun run;
  ASSERT_TRUE(run.start(x64sc, image, kind == "d81" ? 1581 : 1541, 0xc000, true)) << "could not start VICE";
  ASSERT_TRUE(run.waitHit(std::chrono::seconds(240))) << "the BASIC program never finished";
  auto mem = run.memory(0xc001, 0xc001);
  ASSERT_TRUE(mem && mem->size() == 1);
  EXPECT_EQ((*mem)[0], 1 | 2) << "1 = scores ok, 2 = planets ok, 4 = planets missing";
  run.quit();

  // what the drive's DOS wrote
  const Bytes after = readBytes(image);
  std::optional<CbmDisk> back;
  if (kind == "g64") {
    auto g = G64::parse(after);
    ASSERT_TRUE(g);
    const auto contents = decodeG64(*g);
    EXPECT_TRUE(contents.standard()) << (contents.problems.empty() ? "" : contents.problems[0]);
    back = contents.disk;
  } else {
    back = CbmDisk::parse(after);
  }
  ASSERT_TRUE(back);
  const auto scores = back->find("SCORES");
  ASSERT_TRUE(scores);
  EXPECT_EQ(scores->type, CbmFileType::REL);
  EXPECT_EQ(scores->recordLength, 32);
  const auto rel = back->relLayout(*scores);
  ASSERT_TRUE(rel);
  EXPECT_FALSE(rel->sideSectors.empty());
  EXPECT_EQ(rel->indexed, rel->dataBlocks);
  EXPECT_EQ(rel->superSideSector.has_value(), kind == "d81");
  const auto data = back->readFile(*scores);
  ASSERT_TRUE(data);
  ASSERT_GE(rel->records, 20u);
  for (int r = 1; r <= 20; ++r) {
    const std::string want = "REC" + std::to_string(r) + "=" + std::to_string(r * r) + "\r";
    const std::string got(data->begin() + (r - 1) * 32, data->begin() + (r - 1) * 32 + static_cast<std::ptrdiff_t>(want.size()));
    EXPECT_EQ(got, want) << "record " << r;
  }
  for (const auto& p : back->validate()) ADD_FAILURE() << "validate: " << p.message;
  std::cout << "[ rel ] " << kind << ": the drive wrote " << rel->records << " records in " << rel->dataBlocks.size()
            << " blocks with " << rel->sideSectors.size() << " side sector(s)\n";
  fs::remove_all(dir);
}

INSTANTIATE_TEST_SUITE_P(Images, ViceRel, ::testing::Values("d64", "g64", "d81", "d64-renumbered"));

// A program that jumps with every kind of line reference (GOSUB, ON GOSUB, ON GOTO, GO TO,
// THEN <line>) gives the same result after Renumber Lines, Crunch and Add Spaces.
TEST(ViceBasicTools, RenumberedProgramRunsTheSame) {
  if (!viceTestsEnabled()) GTEST_SKIP() << "set C64W_VICE_TESTS=1 to run against VICE";
  const std::string x64sc = x64scPath();
  if (!fs::exists(x64sc)) GTEST_SKIP() << "VICE not found at " << x64sc;
  const std::string program =
      "10 rem renumber test: every kind of line reference\n"
      "20 s=0\n"
      "30 for i=1 to 3:on i gosub 200,300,400:next i\n"
      "40 go to 60\n"
      "50 s=s+1000\n"
      "60 if s=111 then 80\n"
      "70 s=s+5000\n"
      "80 j=2:on j goto 90,100\n"
      "90 s=s+20000:goto 110\n"
      "100 s=s+2\n"
      "110 restore:read a$:s=s+val(a$)\n"
      "120 if s<200 then gosub 500\n"
      "130 poke 49153,s and 255:poke 49154,s/256\n"
      "140 poke 49152,1\n"
      "150 end\n"
      "200 s=s+1:return\n"
      "300 s=s+10:return\n"
      "400 s=s+100:return\n"
      "500 s=s+64:return\n"
      "600 data 7\n";
  basic::RenumberOptions o;
  o.start = 3;
  o.step = 3;
  const auto r = basic::renumber(program, o);
  ASSERT_TRUE(r.ok()) << r.error;
  EXPECT_EQ(r.referencesChanged, 9);
  const std::pair<const char*, std::string> versions[] = {{"as written", program},
                                                          {"renumbered", r.text},
                                                          {"renumbered and crunched", basic::crunch(r.text)},
                                                          {"with spaces", basic::addSpaces(basic::crunch(program))}};
  const fs::path dir = fs::temp_directory_path() / ("c64w-renumber-" + std::to_string(::getpid()));
  fs::create_directories(dir);
  for (const auto& [name, text] : versions) {
    SCOPED_TRACE(name);
    PetcatBuild petcat;
    petcat.petcat = PetcatBuild::petcatNextTo(x64sc);
    petcat.source = (dir / "flow.bas").string();
    petcat.output = (dir / "flow.prg").string();
    std::ofstream(petcat.source) << text;
    std::string command;
    for (const auto& a : petcat.commandLine()) command += "'" + a + "' ";
    ASSERT_EQ(std::system((command + ">/dev/null 2>&1").c_str()), 0) << command;
    CbmDisk disk = CbmDisk::create("flow", "fl");
    ASSERT_TRUE(disk.writeFile("flow", readBytes(petcat.output)));
    const fs::path image = dir / "flow.d64";
    ASSERT_TRUE(writeBytes(image, disk.serialize()));
    TrueDriveRun run;
    ASSERT_TRUE(run.start(x64sc, image, 1541, 0xc000, true)) << "could not start VICE";
    ASSERT_TRUE(run.waitHit(std::chrono::seconds(120))) << "the program never finished";
    auto mem = run.memory(0xc001, 0xc002);
    ASSERT_TRUE(mem && mem->size() == 2);
    EXPECT_EQ((*mem)[0] | ((*mem)[1] << 8), 184) << "1+10+100 (gosubs) +2 (on goto) +7 (data) +64 (then gosub)";
    run.quit();
    std::cout << "[ basic ] " << name << ": 184 as expected\n";
  }
  fs::remove_all(dir);
}
