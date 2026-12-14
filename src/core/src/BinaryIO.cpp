// Little-endian reading and writing, and the chunk container (see c64core/BinaryIO.hpp).

#include "c64core/BinaryIO.hpp"

#include <fstream>
#include <iterator>

namespace c64 {

std::optional<Bytes> readFile(const std::string& path) {
  std::ifstream f(path, std::ios::binary);
  if (!f) return std::nullopt;
  Bytes data((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
  return data;
}

bool writeFile(const std::string& path, const Bytes& data) {
  std::ofstream f(path, std::ios::binary | std::ios::trunc);
  if (!f) return false;
  f.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
  return static_cast<bool>(f);
}

void ByteWriter::u16(std::uint16_t v) {
  u8(static_cast<std::uint8_t>(v));
  u8(static_cast<std::uint8_t>(v >> 8));
}

void ByteWriter::u32(std::uint32_t v) {
  for (int i = 0; i < 4; ++i) u8(static_cast<std::uint8_t>(v >> (8 * i)));
}

void ByteWriter::str(std::string_view s) {
  u32(static_cast<std::uint32_t>(s.size()));
  bytes(reinterpret_cast<const std::uint8_t*>(s.data()), s.size());
}

std::uint8_t ByteReader::u8() {
  if (m_pos + 1 > m_data->size()) return 0;
  return (*m_data)[m_pos++];
}

std::uint16_t ByteReader::u16() {
  if (m_pos + 2 > m_data->size()) return 0;
  std::uint16_t v = (*m_data)[m_pos] | ((*m_data)[m_pos + 1] << 8);
  m_pos += 2;
  return v;
}

std::uint32_t ByteReader::u32() {
  if (m_pos + 4 > m_data->size()) return 0;
  std::uint32_t v = 0;
  for (int i = 0; i < 4; ++i) v |= std::uint32_t((*m_data)[m_pos + i]) << (8 * i);
  m_pos += 4;
  return v;
}

std::string ByteReader::str() {
  if (m_pos + 4 > m_data->size()) return {};
  const std::uint32_t len = u32();
  if (m_pos + len > m_data->size()) return {};
  std::string s(reinterpret_cast<const char*>(m_data->data() + m_pos), len);
  m_pos += len;
  return s;
}

Bytes ByteReader::block(std::size_t n) {
  const std::size_t avail = m_pos < m_data->size() ? m_data->size() - m_pos : 0;
  if (n > avail) n = avail;
  Bytes b(m_data->begin() + m_pos, m_data->begin() + m_pos + n);
  m_pos += n;
  return b;
}

Bytes Chunk::toBytes() const {
  ByteWriter w;
  appendChunk(w, type, data);
  return w.take();
}

std::optional<Chunk> readChunk(ByteReader& in) {
  if (in.position() + 6 >= in.size()) return std::nullopt;
  Chunk c;
  c.type = in.u16();
  const std::uint32_t len = in.u32();
  c.data = in.block(len);
  if (c.data.size() != len) return std::nullopt;
  return c;
}

void appendChunk(ByteWriter& out, std::uint16_t type, const Bytes& payload) {
  out.u16(type);
  out.u32(static_cast<std::uint32_t>(payload.size()));
  out.bytes(payload);
}

}  // namespace c64
