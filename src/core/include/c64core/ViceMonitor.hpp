#pragma once
// VICE binary monitor protocol (API version 2), as documented in the VICE manual,
// chapter "Binary monitor". Pure encoding/decoding: the app owns the socket.
//
// Request:  STX(0x02) | API(0x02) | u32 body length | u32 request id | u8 command | body
// Response: STX(0x02) | API(0x02) | u32 body length | u8 type | u8 error | u32 request id | body
// All multi-byte values are little endian. Events carry request id 0xffffffff.

#include "c64core/BinaryIO.hpp"

#include <cstddef>
#include <cstdint>
#include <deque>
#include <optional>
#include <string>
#include <vector>

namespace c64::vice {

inline constexpr std::uint8_t kStx = 0x02;
inline constexpr std::uint8_t kApiVersion = 0x02;
inline constexpr std::uint32_t kEventRequestId = 0xffffffffu;
inline constexpr std::size_t kRequestHeaderSize = 11;
inline constexpr std::size_t kResponseHeaderSize = 12;

enum class Command : std::uint8_t {
  MemoryGet = 0x01,
  MemorySet = 0x02,
  CheckpointGet = 0x11,
  CheckpointSet = 0x12,
  CheckpointDelete = 0x13,
  CheckpointList = 0x14,
  CheckpointToggle = 0x15,
  ConditionSet = 0x22,
  RegistersGet = 0x31,
  RegistersSet = 0x32,
  AdvanceInstructions = 0x71,
  KeyboardFeed = 0x72,
  ExecuteUntilReturn = 0x73,
  Ping = 0x81,
  BanksAvailable = 0x82,
  RegistersAvailable = 0x83,
  ViceInfo = 0x85,
  Exit = 0xaa,
  Quit = 0xbb,
  Reset = 0xcc,
  Autostart = 0xdd,
};

enum class ResponseType : std::uint8_t {
  Invalid = 0x00,
  MemoryGet = 0x01,
  MemorySet = 0x02,
  CheckpointInfo = 0x11,
  CheckpointDelete = 0x13,
  CheckpointList = 0x14,
  CheckpointToggle = 0x15,
  ConditionSet = 0x22,
  RegisterInfo = 0x31,
  Jam = 0x61,
  Stopped = 0x62,
  Resumed = 0x63,
  AdvanceInstructions = 0x71,
  KeyboardFeed = 0x72,
  ExecuteUntilReturn = 0x73,
  Ping = 0x81,
  BanksAvailable = 0x82,
  RegistersAvailable = 0x83,
  ViceInfo = 0x85,
  Exit = 0xaa,
  Quit = 0xbb,
  Reset = 0xcc,
  Autostart = 0xdd,
};

enum class MemSpace : std::uint8_t { Main = 0, Drive8 = 1, Drive9 = 2, Drive10 = 3, Drive11 = 4 };

// Checkpoint CPU operations (bit flags)
inline constexpr std::uint8_t kOpLoad = 0x01;
inline constexpr std::uint8_t kOpStore = 0x02;
inline constexpr std::uint8_t kOpExec = 0x04;

// Error codes in the response header
inline constexpr std::uint8_t kErrOk = 0x00;
inline constexpr std::uint8_t kErrObjectMissing = 0x01;
inline constexpr std::uint8_t kErrInvalidMemSpace = 0x02;
inline constexpr std::uint8_t kErrBadLength = 0x80;
inline constexpr std::uint8_t kErrInvalidParameter = 0x81;
inline constexpr std::uint8_t kErrBadApiVersion = 0x82;
inline constexpr std::uint8_t kErrUnknownCommand = 0x83;
inline constexpr std::uint8_t kErrGeneralFailure = 0x8f;
std::string errorText(std::uint8_t code);

// The response type that completes a request (checkpoint set/get answer with checkpoint info,
// checkpoint list sends several checkpoint infos first and then the list response).
ResponseType completingResponse(Command command);

// ---------------------------------------------------------------- requests

Bytes encodeRequest(std::uint32_t requestId, Command command, const Bytes& body = {});

Bytes memoryGetBody(std::uint16_t start, std::uint16_t end, std::uint16_t bank = 0, MemSpace space = MemSpace::Main,
                    bool sideEffects = false);
Bytes memorySetBody(std::uint16_t start, const Bytes& data, std::uint16_t bank = 0, MemSpace space = MemSpace::Main,
                    bool sideEffects = false);
Bytes checkpointSetBody(std::uint16_t start, std::uint16_t end, bool stopWhenHit = true, bool enabled = true,
                        std::uint8_t operation = kOpExec, bool temporary = false, MemSpace space = MemSpace::Main);
Bytes checkpointNumberBody(std::uint32_t number);   // checkpoint get / delete
Bytes checkpointToggleBody(std::uint32_t number, bool enabled);
Bytes conditionSetBody(std::uint32_t number, const std::string& expression);

struct RegisterValue {
  std::uint8_t id = 0;
  std::uint16_t value = 0;
  bool operator==(const RegisterValue&) const = default;
};
Bytes registersGetBody(MemSpace space = MemSpace::Main);
Bytes registersSetBody(const std::vector<RegisterValue>& values, MemSpace space = MemSpace::Main);
Bytes registersAvailableBody(MemSpace space = MemSpace::Main);
Bytes advanceInstructionsBody(bool stepOverSubroutines, std::uint16_t count = 1);
Bytes resetBody(std::uint8_t what = 0);   // 0 reset, 1 power cycle, 8..11 drives
Bytes autostartBody(const std::string& file, bool run = true, std::uint16_t fileIndex = 0);
Bytes keyboardFeedBody(const std::string& petscii);

// ---------------------------------------------------------------- responses

struct Response {
  std::uint8_t api = kApiVersion;
  std::uint8_t type = 0;   // ResponseType value (kept raw so unknown types survive)
  std::uint8_t error = 0;
  std::uint32_t requestId = 0;
  Bytes body;

  ResponseType responseType() const { return static_cast<ResponseType>(type); }
  bool isEvent() const { return requestId == kEventRequestId; }
  bool ok() const { return error == kErrOk; }
};

Bytes encodeResponse(const Response& r);   // for tests and fakes

// Streaming decoder: feed it whatever the socket delivered, take complete responses out.
// Copes with partial reads and several responses in one read; bytes before an STX are skipped.
class ResponseDecoder {
public:
  void feed(const std::uint8_t* data, std::size_t size);
  void feed(const Bytes& data) { feed(data.data(), data.size()); }
  std::optional<Response> next();
  std::size_t buffered() const { return m_buffer.size(); }
  std::size_t skippedBytes() const { return m_skipped; }
  void clear() { m_buffer.clear(); }

private:
  std::deque<std::uint8_t> m_buffer;
  std::size_t m_skipped = 0;
};

// Body parsers; nullopt if the body is too short.
std::optional<std::uint16_t> parsePc(const Bytes& body);   // stopped / resumed / JAM
std::optional<std::vector<RegisterValue>> parseRegisterInfo(const Bytes& body);
std::optional<Bytes> parseMemoryGet(const Bytes& body);
std::optional<std::uint32_t> parseCheckpointList(const Bytes& body);

struct CheckpointInfo {
  std::uint32_t number = 0;
  bool hit = false;
  std::uint16_t start = 0;
  std::uint16_t end = 0;
  bool stopWhenHit = true;
  bool enabled = true;
  std::uint8_t operation = kOpExec;
  bool temporary = false;
  std::uint32_t hitCount = 0;
  std::uint32_t ignoreCount = 0;
  bool hasCondition = false;
  MemSpace space = MemSpace::Main;
  bool operator==(const CheckpointInfo&) const = default;
};
std::optional<CheckpointInfo> parseCheckpointInfo(const Bytes& body);
Bytes encodeCheckpointInfo(const CheckpointInfo& info);   // for tests and fakes

struct RegisterDescription {
  std::uint8_t id = 0;
  std::uint8_t bits = 0;
  std::string name;
  bool operator==(const RegisterDescription&) const = default;
};
std::optional<std::vector<RegisterDescription>> parseRegistersAvailable(const Bytes& body);

struct BankDescription {
  std::uint16_t id = 0;
  std::string name;
  bool operator==(const BankDescription&) const = default;
};
std::optional<std::vector<BankDescription>> parseBanksAvailable(const Bytes& body);

// "NV-BDIZC" with '.' for clear bits, from the 6502 status register.
std::string formatFlags(std::uint8_t p);

}  // namespace c64::vice
