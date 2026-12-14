// VICE's binary monitor protocol (see c64core/ViceMonitor.hpp).

#include "c64core/ViceMonitor.hpp"

#include <algorithm>

namespace c64::vice {

namespace {

std::uint16_t rd16(const std::uint8_t* p) { return static_cast<std::uint16_t>(p[0] | (p[1] << 8)); }
std::uint32_t rd32(const std::uint8_t* p) {
  return static_cast<std::uint32_t>(p[0]) | (static_cast<std::uint32_t>(p[1]) << 8) | (static_cast<std::uint32_t>(p[2]) << 16) |
         (static_cast<std::uint32_t>(p[3]) << 24);
}

std::uint8_t lengthByte(std::size_t n) { return static_cast<std::uint8_t>(std::min<std::size_t>(n, 255)); }

}  // namespace

std::string errorText(std::uint8_t code) {
  switch (code) {
    case kErrOk:
      return "OK";
    case kErrObjectMissing:
      return "object does not exist";
    case kErrInvalidMemSpace:
      return "invalid memspace";
    case kErrBadLength:
      return "command length is not correct";
    case kErrInvalidParameter:
      return "invalid parameter value";
    case kErrBadApiVersion:
      return "API version not understood";
    case kErrUnknownCommand:
      return "command type not understood";
    case kErrGeneralFailure:
      return "general failure";
    default:
      return "error 0x" + [code] {
        static const char* hex = "0123456789abcdef";
        return std::string{hex[code >> 4], hex[code & 15]};
      }();
  }
}

ResponseType completingResponse(Command command) {
  switch (command) {
    case Command::CheckpointGet:
    case Command::CheckpointSet:
      return ResponseType::CheckpointInfo;
    case Command::RegistersGet:
    case Command::RegistersSet:
      return ResponseType::RegisterInfo;
    default:
      return static_cast<ResponseType>(command);
  }
}

// ---------------------------------------------------------------- requests

Bytes encodeRequest(std::uint32_t requestId, Command command, const Bytes& body) {
  ByteWriter w;
  w.u8(kStx);
  w.u8(kApiVersion);
  w.u32(static_cast<std::uint32_t>(body.size()));
  w.u32(requestId);
  w.u8(static_cast<std::uint8_t>(command));
  w.bytes(body);
  return w.take();
}

Bytes memoryGetBody(std::uint16_t start, std::uint16_t end, std::uint16_t bank, MemSpace space, bool sideEffects) {
  ByteWriter w;
  w.u8(sideEffects ? 1 : 0);
  w.u16(start);
  w.u16(end);
  w.u8(static_cast<std::uint8_t>(space));
  w.u16(bank);
  return w.take();
}

Bytes memorySetBody(std::uint16_t start, const Bytes& data, std::uint16_t bank, MemSpace space, bool sideEffects) {
  ByteWriter w;
  const std::size_t n = std::clamp<std::size_t>(data.size(), 1, 0x10000 - start);
  w.u8(sideEffects ? 1 : 0);
  w.u16(start);
  w.u16(static_cast<std::uint16_t>(start + n - 1));
  w.u8(static_cast<std::uint8_t>(space));
  w.u16(bank);
  if (data.empty()) w.u8(0);
  else w.bytes(data.data(), n);
  return w.take();
}

Bytes checkpointSetBody(std::uint16_t start, std::uint16_t end, bool stopWhenHit, bool enabled, std::uint8_t operation,
                        bool temporary, MemSpace space) {
  ByteWriter w;
  w.u16(start);
  w.u16(end);
  w.u8(stopWhenHit ? 1 : 0);
  w.u8(enabled ? 1 : 0);
  w.u8(operation);
  w.u8(temporary ? 1 : 0);
  w.u8(static_cast<std::uint8_t>(space));
  return w.take();
}

Bytes checkpointNumberBody(std::uint32_t number) {
  ByteWriter w;
  w.u32(number);
  return w.take();
}

Bytes checkpointToggleBody(std::uint32_t number, bool enabled) {
  ByteWriter w;
  w.u32(number);
  w.u8(enabled ? 1 : 0);
  return w.take();
}

Bytes conditionSetBody(std::uint32_t number, const std::string& expression) {
  ByteWriter w;
  w.u32(number);
  const std::uint8_t n = lengthByte(expression.size());
  w.u8(n);
  w.bytes(reinterpret_cast<const std::uint8_t*>(expression.data()), n);
  return w.take();
}

Bytes registersGetBody(MemSpace space) { return {static_cast<std::uint8_t>(space)}; }

Bytes registersSetBody(const std::vector<RegisterValue>& values, MemSpace space) {
  ByteWriter w;
  w.u8(static_cast<std::uint8_t>(space));
  w.u16(static_cast<std::uint16_t>(values.size()));
  for (const auto& v : values) {
    w.u8(3);   // item size excluding this byte: id + u16 value
    w.u8(v.id);
    w.u16(v.value);
  }
  return w.take();
}

Bytes registersAvailableBody(MemSpace space) { return {static_cast<std::uint8_t>(space)}; }

Bytes advanceInstructionsBody(bool stepOverSubroutines, std::uint16_t count) {
  ByteWriter w;
  w.u8(stepOverSubroutines ? 1 : 0);
  w.u16(count);
  return w.take();
}

Bytes resetBody(std::uint8_t what) { return {what}; }

Bytes autostartBody(const std::string& file, bool run, std::uint16_t fileIndex) {
  ByteWriter w;
  w.u8(run ? 1 : 0);
  w.u16(fileIndex);
  const std::uint8_t n = lengthByte(file.size());
  w.u8(n);
  w.bytes(reinterpret_cast<const std::uint8_t*>(file.data()), n);
  return w.take();
}

Bytes keyboardFeedBody(const std::string& petscii) {
  ByteWriter w;
  const std::uint8_t n = lengthByte(petscii.size());
  w.u8(n);
  w.bytes(reinterpret_cast<const std::uint8_t*>(petscii.data()), n);
  return w.take();
}

// ---------------------------------------------------------------- responses

Bytes encodeResponse(const Response& r) {
  ByteWriter w;
  w.u8(kStx);
  w.u8(r.api);
  w.u32(static_cast<std::uint32_t>(r.body.size()));
  w.u8(r.type);
  w.u8(r.error);
  w.u32(r.requestId);
  w.bytes(r.body);
  return w.take();
}

void ResponseDecoder::feed(const std::uint8_t* data, std::size_t size) { m_buffer.insert(m_buffer.end(), data, data + size); }

std::optional<Response> ResponseDecoder::next() {
  // resynchronise on STX
  while (!m_buffer.empty() && m_buffer.front() != kStx) {
    m_buffer.pop_front();
    ++m_skipped;
  }
  if (m_buffer.size() < kResponseHeaderSize) return std::nullopt;
  std::uint8_t h[kResponseHeaderSize];
  std::copy_n(m_buffer.begin(), kResponseHeaderSize, h);
  const std::uint32_t length = rd32(h + 2);
  if (m_buffer.size() < kResponseHeaderSize + length) return std::nullopt;
  Response r;
  r.api = h[1];
  r.type = h[6];
  r.error = h[7];
  r.requestId = rd32(h + 8);
  const auto bodyBegin = m_buffer.begin() + static_cast<std::ptrdiff_t>(kResponseHeaderSize);
  r.body.assign(bodyBegin, bodyBegin + static_cast<std::ptrdiff_t>(length));
  m_buffer.erase(m_buffer.begin(), bodyBegin + static_cast<std::ptrdiff_t>(length));
  return r;
}

std::optional<std::uint16_t> parsePc(const Bytes& body) {
  if (body.size() < 2) return std::nullopt;
  return rd16(body.data());
}

std::optional<std::vector<RegisterValue>> parseRegisterInfo(const Bytes& body) {
  if (body.size() < 2) return std::nullopt;
  const std::size_t count = rd16(body.data());
  std::vector<RegisterValue> out;
  std::size_t pos = 2;
  for (std::size_t i = 0; i < count; ++i) {
    if (pos >= body.size()) return std::nullopt;
    const std::size_t itemSize = body[pos];
    if (itemSize < 3 || pos + 1 + itemSize > body.size()) return std::nullopt;
    out.push_back({body[pos + 1], rd16(body.data() + pos + 2)});
    pos += 1 + itemSize;   // newer VICE may append fields: skip by item size
  }
  return out;
}

std::optional<Bytes> parseMemoryGet(const Bytes& body) {
  if (body.size() < 2) return std::nullopt;
  std::size_t length = rd16(body.data());
  // a full 64K read reports length 0
  if (length == 0 && body.size() >= 2 + 0x10000) length = 0x10000;
  if (body.size() < 2 + length) return std::nullopt;
  return Bytes(body.begin() + 2, body.begin() + 2 + static_cast<std::ptrdiff_t>(length));
}

std::optional<std::uint32_t> parseCheckpointList(const Bytes& body) {
  if (body.size() < 4) return std::nullopt;
  return rd32(body.data());
}

std::optional<CheckpointInfo> parseCheckpointInfo(const Bytes& body) {
  if (body.size() < 22) return std::nullopt;
  const std::uint8_t* p = body.data();
  CheckpointInfo c;
  c.number = rd32(p);
  c.hit = p[4] != 0;
  c.start = rd16(p + 5);
  c.end = rd16(p + 7);
  c.stopWhenHit = p[9] != 0;
  c.enabled = p[10] != 0;
  c.operation = p[11];
  c.temporary = p[12] != 0;
  c.hitCount = rd32(p + 13);
  c.ignoreCount = rd32(p + 17);
  c.hasCondition = p[21] != 0;
  if (body.size() > 22) c.space = static_cast<MemSpace>(p[22]);
  return c;
}

Bytes encodeCheckpointInfo(const CheckpointInfo& c) {
  ByteWriter w;
  w.u32(c.number);
  w.u8(c.hit ? 1 : 0);
  w.u16(c.start);
  w.u16(c.end);
  w.u8(c.stopWhenHit ? 1 : 0);
  w.u8(c.enabled ? 1 : 0);
  w.u8(c.operation);
  w.u8(c.temporary ? 1 : 0);
  w.u32(c.hitCount);
  w.u32(c.ignoreCount);
  w.u8(c.hasCondition ? 1 : 0);
  w.u8(static_cast<std::uint8_t>(c.space));
  return w.take();
}

std::optional<std::vector<RegisterDescription>> parseRegistersAvailable(const Bytes& body) {
  if (body.size() < 2) return std::nullopt;
  const std::size_t count = rd16(body.data());
  std::vector<RegisterDescription> out;
  std::size_t pos = 2;
  for (std::size_t i = 0; i < count; ++i) {
    if (pos >= body.size()) return std::nullopt;
    const std::size_t itemSize = body[pos];
    if (itemSize < 3 || pos + 1 + itemSize > body.size()) return std::nullopt;
    const std::uint8_t* item = body.data() + pos + 1;
    const std::size_t nameLength = item[2];
    if (3 + nameLength > itemSize) return std::nullopt;
    out.push_back({item[0], item[1], std::string(reinterpret_cast<const char*>(item + 3), nameLength)});
    pos += 1 + itemSize;
  }
  return out;
}

std::optional<std::vector<BankDescription>> parseBanksAvailable(const Bytes& body) {
  if (body.size() < 2) return std::nullopt;
  const std::size_t count = rd16(body.data());
  std::vector<BankDescription> out;
  std::size_t pos = 2;
  for (std::size_t i = 0; i < count; ++i) {
    if (pos >= body.size()) return std::nullopt;
    const std::size_t itemSize = body[pos];
    if (itemSize < 3 || pos + 1 + itemSize > body.size()) return std::nullopt;
    const std::uint8_t* item = body.data() + pos + 1;
    const std::size_t nameLength = item[2];
    if (3 + nameLength > itemSize) return std::nullopt;
    out.push_back({rd16(item), std::string(reinterpret_cast<const char*>(item + 3), nameLength)});
    pos += 1 + itemSize;
  }
  return out;
}

std::string formatFlags(std::uint8_t p) {
  static const char names[] = "NV-BDIZC";
  std::string s(8, '.');
  for (int i = 0; i < 8; ++i)
    if (p & (0x80 >> i)) s[static_cast<std::size_t>(i)] = names[i];
  return s;
}

}  // namespace c64::vice
