#pragma once
// Little-endian binary reader/writer and the chunk container (type, size, data) used by
// the graphics files and .c64 projects.

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace c64 {

using Bytes = std::vector<std::uint8_t>;

std::optional<Bytes> readFile(const std::string& path);
bool writeFile(const std::string& path, const Bytes& data);

class ByteWriter {
public:
  void u8(std::uint8_t v) { m_data.push_back(v); }
  void u16(std::uint16_t v);
  void u32(std::uint32_t v);
  void i32(std::int32_t v) { u32(static_cast<std::uint32_t>(v)); }
  // String: u32 byte length followed by UTF-8 bytes.
  void str(std::string_view s);
  void bytes(const Bytes& b) { m_data.insert(m_data.end(), b.begin(), b.end()); }
  void bytes(const std::uint8_t* p, std::size_t n) { m_data.insert(m_data.end(), p, p + n); }

  const Bytes& data() const { return m_data; }
  Bytes&& take() { return std::move(m_data); }
  std::size_t size() const { return m_data.size(); }

private:
  Bytes m_data;
};

// Mirrors GR.IO.MemoryReader semantics: reading past the end never throws,
// it yields 0 / "" so older, shorter records load with defaults.
class ByteReader {
public:
  explicit ByteReader(const Bytes& data) : m_data(&data) {}

  std::uint8_t u8();
  std::uint16_t u16();
  std::uint32_t u32();
  std::int32_t i32() { return static_cast<std::int32_t>(u32()); }
  std::string str();
  Bytes block(std::size_t n);   // reads up to n bytes

  std::size_t position() const { return m_pos; }
  std::size_t size() const { return m_data->size(); }
  bool atEnd() const { return m_pos >= m_data->size(); }

private:
  const Bytes* m_data;
  std::size_t m_pos = 0;
};

struct Chunk {
  std::uint16_t type = 0;
  Bytes data;

  // Serialises as u16 type, u32 length, payload.
  Bytes toBytes() const;
};

// Reads the next chunk. Matches FileChunk.ReadFromStream, including its quirk of
// refusing a chunk when fewer than 7 bytes remain.
std::optional<Chunk> readChunk(ByteReader& in);

void appendChunk(ByteWriter& out, std::uint16_t type, const Bytes& payload);

}  // namespace c64
