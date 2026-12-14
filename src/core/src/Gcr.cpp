// G64 disk images and GCR encoding (see c64core/Gcr.hpp).

#include "c64core/Gcr.hpp"

#include <algorithm>
#include <cstring>
#include <map>

namespace c64 {

namespace {
constexpr char kSignature[] = "GCR-1541";
constexpr int kHalfTracks = 84;
constexpr int kHeaderSize = 12 + 2 * kHalfTracks * 4;   // $2AC
constexpr std::uint8_t kToGcr[16] = {0x0a, 0x0b, 0x12, 0x13, 0x0e, 0x0f, 0x16, 0x17,
                                     0x09, 0x19, 0x1a, 0x1b, 0x0d, 0x1d, 0x1e, 0x15};
constexpr int kSectorGap[4] = {9, 12, 17, 8};   // after a data block, by speed zone
constexpr int kHeaderGap = 9;
constexpr int kSync = 5;

int fromGcr(int code) {
  for (int i = 0; i < 16; ++i)
    if (kToGcr[i] == code) return i;
  return -1;
}

std::uint32_t le32(const Bytes& b, std::size_t at) {
  return b[at] | (b[at + 1] << 8) | (b[at + 2] << 16) | (std::uint32_t(b[at + 3]) << 24);
}
void put32(Bytes& b, std::size_t at, std::uint32_t v) {
  for (int i = 0; i < 4; ++i) b[at + static_cast<std::size_t>(i)] = static_cast<std::uint8_t>(v >> (8 * i));
}

// A track as a ring of bits.
class Bits {
public:
  explicit Bits(const Bytes& t) : m_t(t), m_n(t.size() * 8) {}
  int at(std::size_t i) const {
    i %= m_n;
    return (m_t[i >> 3] >> (7 - (i & 7))) & 1;
  }
  Bytes bytes(std::size_t from, std::size_t count) const {
    Bytes out(count, 0);
    for (std::size_t b = 0; b < count; ++b) {
      std::uint8_t v = 0;
      for (int k = 0; k < 8; ++k) v = static_cast<std::uint8_t>((v << 1) | at(from + b * 8 + static_cast<std::size_t>(k)));
      out[b] = v;
    }
    return out;
  }
  // where each block starts: the first 0 bit after 10 or more 1 bits
  std::vector<std::size_t> syncEnds() const {
    std::vector<std::size_t> out;
    if (m_n == 0) return out;
    std::size_t zero = 0;
    while (zero < m_n && at(zero)) ++zero;
    if (zero == m_n) return out;   // all ones: no data
    int ones = 0;
    for (std::size_t i = zero; i <= zero + m_n; ++i) {   // once round, and the first block again
      if (at(i)) {
        ++ones;
      } else {
        if (ones >= 10) out.push_back(i % m_n);
        ones = 0;
      }
    }
    std::sort(out.begin(), out.end());
    out.erase(std::unique(out.begin(), out.end()), out.end());
    return out;
  }

private:
  const Bytes& m_t;
  std::size_t m_n;
};
}  // namespace

const char* toString(GcrStatus s) {
  switch (s) {
    case GcrStatus::Ok:
      return "ok";
    case GcrStatus::Missing:
      return "sector header not found";
    case GcrStatus::HeaderChecksum:
      return "header checksum error";
    case GcrStatus::DataMissing:
      return "data block not found";
    case GcrStatus::DataChecksum:
      return "data checksum error";
    case GcrStatus::IdMismatch:
      return "disk ID mismatch";
    case GcrStatus::BadGcr:
      return "invalid GCR code";
  }
  return "?";
}

std::uint8_t d64ErrorCode(GcrStatus s) {
  switch (s) {
    case GcrStatus::Ok:
      return 0x01;
    case GcrStatus::Missing:
      return 0x02;          // 20 READ ERROR (header not found)
    case GcrStatus::DataMissing:
      return 0x04;      // 22
    case GcrStatus::DataChecksum:
      return 0x05;     // 23
    case GcrStatus::BadGcr:
      return 0x06;           // 24
    case GcrStatus::HeaderChecksum:
      return 0x09;   // 27
    case GcrStatus::IdMismatch:
      return 0x0b;       // 29
  }
  return 0x01;
}

namespace gcr {
int standardZone(int track) { return track <= 17 ? 3 : track <= 24 ? 2 : track <= 30 ? 1 : 0; }
int standardLength(int track) {
  static const int len[4] = {6250, 6666, 7142, 7692};
  return len[standardZone(track)];
}
int sectorsOn(int track) {
  static const int n[4] = {17, 18, 19, 21};
  return n[standardZone(track)];
}

Bytes encode(const Bytes& plain) {
  Bytes out;
  out.reserve(plain.size() / 4 * 5);
  for (std::size_t i = 0; i + 4 <= plain.size(); i += 4) {
    std::uint64_t bits = 0;
    for (int k = 0; k < 4; ++k) {
      bits = (bits << 5) | kToGcr[plain[i + static_cast<std::size_t>(k)] >> 4];
      bits = (bits << 5) | kToGcr[plain[i + static_cast<std::size_t>(k)] & 15];
    }
    for (int k = 4; k >= 0; --k) out.push_back(static_cast<std::uint8_t>(bits >> (8 * k)));
  }
  return out;
}

std::optional<Bytes> decode(const Bytes& code) {
  Bytes out;
  out.reserve(code.size() / 5 * 4);
  for (std::size_t i = 0; i + 5 <= code.size(); i += 5) {
    std::uint64_t bits = 0;
    for (int k = 0; k < 5; ++k) bits = (bits << 8) | code[i + static_cast<std::size_t>(k)];
    for (int k = 0; k < 4; ++k) {
      const int hi = fromGcr(static_cast<int>((bits >> (35 - 10 * k)) & 31));
      const int lo = fromGcr(static_cast<int>((bits >> (30 - 10 * k)) & 31));
      if (hi < 0 || lo < 0) return std::nullopt;
      out.push_back(static_cast<std::uint8_t>(hi << 4 | lo));
    }
  }
  return out;
}
}  // namespace gcr

namespace {
// the first `count` bytes of a GCR stream (bits beyond them may be anything)
std::optional<Bytes> decodePrefix(const Bytes& code, std::size_t count) {
  Bytes out;
  out.reserve(count);
  auto quintet = [&](std::size_t n) {
    int v = 0;
    for (std::size_t b = n * 5; b < n * 5 + 5; ++b) v = (v << 1) | ((code[b >> 3] >> (7 - (b & 7))) & 1);
    return fromGcr(v);
  };
  for (std::size_t i = 0; i < count; ++i) {
    if ((2 * i + 2) * 5 > code.size() * 8) return std::nullopt;
    const int hi = quintet(2 * i), lo = quintet(2 * i + 1);
    if (hi < 0 || lo < 0) return std::nullopt;
    out.push_back(static_cast<std::uint8_t>(hi << 4 | lo));
  }
  return out;
}
}  // namespace

// ------------------------------------------------------------------ file

std::optional<G64> G64::parse(const Bytes& file, std::string* error) {
  auto fail = [&](const char* why) -> std::optional<G64> {
    if (error) *error = why;
    return std::nullopt;
  };
  if (file.size() < 12 || std::memcmp(file.data(), kSignature, 8) != 0) return fail("not a G64 image (no GCR-1541 signature)");
  G64 g;
  g.version = file[8];
  const int count = std::min<int>(file[9], kHalfTracks);
  g.maxTrackSize = file[10] | (file[11] << 8);
  if (file.size() < static_cast<std::size_t>(12 + 8 * file[9])) return fail("the G64 track tables are cut off");
  for (int i = 0; i < count; ++i) {
    const std::uint32_t off = le32(file, 12 + 4 * static_cast<std::size_t>(i));
    std::uint32_t speed = le32(file, 12 + 4 * static_cast<std::size_t>(file[9]) + 4 * static_cast<std::size_t>(i));
    if (speed > 3) speed = gcr::standardZone(i / 2 + 1);   // a speed offset table (per byte zones): not kept
    g.speeds[static_cast<std::size_t>(i)] = static_cast<int>(speed);
    if (off == 0) continue;
    if (off + 2 > file.size()) return fail("a G64 track lies outside the file");
    const std::size_t len = file[off] | (file[off + 1] << 8);
    if (off + 2 + len > file.size()) return fail("a G64 track is cut off");
    g.tracks[static_cast<std::size_t>(i)].assign(file.begin() + off + 2,
                                                 file.begin() + static_cast<std::ptrdiff_t>(off + 2 + len));
  }
  return g;
}

Bytes G64::serialize() const {
  Bytes out(kHeaderSize, 0);
  std::memcpy(out.data(), kSignature, 8);
  out[8] = static_cast<std::uint8_t>(version);
  out[9] = kHalfTracks;
  int slot = maxTrackSize;
  for (const auto& t : tracks) slot = std::max<int>(slot, static_cast<int>(t.size()));
  out[10] = slot & 0xff;
  out[11] = static_cast<std::uint8_t>(slot >> 8);
  for (int i = 0; i < kHalfTracks; ++i) {
    const auto& t = tracks[static_cast<std::size_t>(i)];
    put32(out, 12 + 4 * static_cast<std::size_t>(kHalfTracks) + 4 * static_cast<std::size_t>(i),
          static_cast<std::uint32_t>(speeds[static_cast<std::size_t>(i)]));
    if (t.empty()) continue;
    put32(out, 12 + 4 * static_cast<std::size_t>(i), static_cast<std::uint32_t>(out.size()));
    out.push_back(t.size() & 0xff);
    out.push_back(static_cast<std::uint8_t>(t.size() >> 8));
    out.insert(out.end(), t.begin(), t.end());
    out.resize(out.size() + static_cast<std::size_t>(slot) - t.size(), 0);
  }
  return out;
}

// ------------------------------------------------------------------ encoding

std::optional<G64> encodeG64(const CbmDisk& disk, std::string* error) {
  if (disk.format() != DiskFormat::D64) {
    if (error) *error = "G64 images hold 1541 disks (D64) only";
    return std::nullopt;
  }
  const Bytes id = disk.diskIdPetscii();
  const std::uint8_t id1 = id.size() > 0 ? id[0] : 0xa0, id2 = id.size() > 1 ? id[1] : 0xa0;
  G64 g;
  for (int t = 1; t <= disk.trackCount(); ++t) {
    const int zone = gcr::standardZone(t);
    Bytes track;
    track.reserve(static_cast<std::size_t>(gcr::standardLength(t)));
    for (int s = 0; s < gcr::sectorsOn(t); ++s) {
      track.insert(track.end(), kSync, 0xff);
      const std::uint8_t checksum = static_cast<std::uint8_t>(s ^ t ^ id2 ^ id1);
      const Bytes header =
          gcr::encode({0x08, checksum, static_cast<std::uint8_t>(s), static_cast<std::uint8_t>(t), id2, id1, 0x0f, 0x0f});
      track.insert(track.end(), header.begin(), header.end());
      track.insert(track.end(), kHeaderGap, 0x55);
      track.insert(track.end(), kSync, 0xff);
      Bytes data{0x07};
      const std::uint8_t* sec = disk.sector(t, s);
      std::uint8_t x = 0;
      for (int i = 0; i < 256; ++i) data.push_back(sec[i]), x ^= sec[i];
      data.push_back(x);
      data.push_back(0);
      data.push_back(0);
      const Bytes block = gcr::encode(data);
      track.insert(track.end(), block.begin(), block.end());
      track.insert(track.end(), static_cast<std::size_t>(kSectorGap[zone]), 0x55);
    }
    track.resize(static_cast<std::size_t>(gcr::standardLength(t)), 0x55);
    g.tracks[static_cast<std::size_t>(2 * (t - 1))] = std::move(track);
    g.speeds[static_cast<std::size_t>(2 * (t - 1))] = zone;
  }
  return g;
}

// ------------------------------------------------------------------ decoding

G64Contents decodeG64(const G64& g64) {
  G64Contents out;
  struct Found {
    GcrStatus status = GcrStatus::Missing;
    Bytes data;
    Bytes id;   // id1, id2
  };
  // per full track: sector -> best result
  std::vector<std::map<int, Found>> found(42);
  std::map<Bytes, int> track18Ids;

  for (int h = 0; h < kHalfTracks; ++h) {
    const Bytes& raw = g64.tracks[static_cast<std::size_t>(h)];
    if (raw.empty()) continue;
    const Bits bits(raw);
    const auto syncs = bits.syncEnds();
    G64Track info;
    info.halfTrack = h;
    info.length = static_cast<int>(raw.size());
    info.speedZone = g64.speeds[static_cast<std::size_t>(h)];
    const int track = h / 2 + 1;
    const bool half = h % 2 == 1;
    std::vector<std::string> notes;
    int foreign = 0;
    for (std::size_t k = 0; k < syncs.size(); ++k) {
      const auto header = decodePrefix(bits.bytes(syncs[k], 10), 6);   // $08, checksum, sector, track, ID
      if (!header || (*header)[0] != 0x08) continue;
      const auto& hd = *header;
      const int sector = hd[2], htrack = hd[3];
      ++info.sectorsFound;
      if (half) continue;
      if (htrack != track || sector >= gcr::sectorsOn(track)) {
        ++foreign;
        continue;
      }
      Found f;
      f.id = {hd[5], hd[4]};
      const bool headerOk = static_cast<std::uint8_t>(hd[2] ^ hd[3] ^ hd[4] ^ hd[5]) == hd[1];
      if (!headerOk) {
        f.status = GcrStatus::HeaderChecksum;
      } else {
        // the data block follows at the next sync
        f.status = GcrStatus::DataMissing;
        if (k + 1 < syncs.size() || syncs.size() > 1) {
          const std::size_t next = syncs[(k + 1) % syncs.size()];
          // $07, 256 bytes, checksum: the 2 bytes after them are not read (a 1541 often cuts the
          // last one short when it writes a block)
          const Bytes code = bits.bytes(next, 325);
          const auto block = decodePrefix(code, 258);
          if (!block) {
            // a header followed by another header is a missing data block
            const auto probe = gcr::decode(bits.bytes(next, 5));
            f.status = probe && (*probe)[0] == 0x08 ? GcrStatus::DataMissing : GcrStatus::BadGcr;
          } else if ((*block)[0] != 0x07) {
            f.status = GcrStatus::DataMissing;
          } else {
            std::uint8_t x = 0;
            for (int i = 1; i <= 256; ++i) x ^= (*block)[static_cast<std::size_t>(i)];
            f.data.assign(block->begin() + 1, block->begin() + 257);
            f.status = x == (*block)[257] ? GcrStatus::Ok : GcrStatus::DataChecksum;
          }
        }
        if (track == 18) ++track18Ids[f.id];
      }
      auto& slot = found[static_cast<std::size_t>(track - 1)][sector];
      const bool have = found[static_cast<std::size_t>(track - 1)].count(sector) && slot.status != GcrStatus::Missing;
      if (!have || (slot.status != GcrStatus::Ok && f.status == GcrStatus::Ok)) slot = f;
    }
    // what makes it non-standard
    if (half) {
      ++out.halfTracks;
      info.nonStandard = true;
      notes.push_back("data on a half track");
    } else {
      if (info.speedZone != gcr::standardZone(track))
        notes.push_back("speed zone " + std::to_string(info.speedZone) + " (standard " +
                        std::to_string(gcr::standardZone(track)) + ")");
      const int std = gcr::standardLength(track);
      if (info.length < std * 97 / 100 || info.length > std * 103 / 100)
        notes.push_back("length " + std::to_string(info.length) + " bytes (standard " + std::to_string(std) + ")");
      if (foreign) notes.push_back(std::to_string(foreign) + " header(s) for other tracks or sectors");
      if (info.sectorsFound > gcr::sectorsOn(track)) notes.push_back("more sector headers than a standard track");
      if (info.sectorsFound == 0 && track <= 35) notes.push_back("no readable sectors");   // an empty track 36-42 is fine
      info.nonStandard = !notes.empty();
    }
    for (std::size_t i = 0; i < notes.size(); ++i) info.note += (i ? ", " : "") + notes[i];
    if (info.nonStandard) {
      ++out.nonStandardTracks;
      out.problems.push_back("track " + (half ? std::to_string(track) + ".5" : std::to_string(track)) + ": " + info.note);
    }
    out.tracks.push_back(info);
  }
  if (out.halfTracks) out.nonStandardTracks -= out.halfTracks;   // counted separately

  // the disk ID: what the headers of track 18 say
  int best = 0;
  for (const auto& [id, n] : track18Ids)
    if (n > best) best = n, out.diskId = id;

  // 35 or 40 tracks
  int tracks = 35;
  for (int t = 36; t <= 40; ++t)
    for (const auto& [s, f] : found[static_cast<std::size_t>(t - 1)])
      if (f.status == GcrStatus::Ok) tracks = 40;
  std::size_t total = 0;
  for (int t = 1; t <= tracks; ++t) total += static_cast<std::size_t>(gcr::sectorsOn(t));
  Bytes image(total * 256, 0);
  Bytes errors(total, 0x01);
  std::size_t index = 0;
  out.status.resize(static_cast<std::size_t>(tracks));
  for (int t = 1; t <= tracks; ++t) {
    auto& row = out.status[static_cast<std::size_t>(t - 1)];
    for (int s = 0; s < gcr::sectorsOn(t); ++s, ++index) {
      GcrStatus st = GcrStatus::Missing;
      const auto& m = found[static_cast<std::size_t>(t - 1)];
      if (auto it = m.find(s); it != m.end()) {
        st = it->second.status;
        if (!it->second.data.empty()) std::memcpy(image.data() + index * 256, it->second.data.data(), 256);
        if (st == GcrStatus::Ok && !out.diskId.empty() && it->second.id != out.diskId) st = GcrStatus::IdMismatch;
      }
      row.push_back(st);
      errors[index] = d64ErrorCode(st);
      if (st != GcrStatus::Ok) { ++out.badSectors; }
    }
  }
  if (out.badSectors) {
    out.problems.insert(out.problems.begin(), std::to_string(out.badSectors) + " sector(s) can't be read");
    image.insert(image.end(), errors.begin(), errors.end());
  }
  out.disk = CbmDisk::parse(image);
  return out;
}

}  // namespace c64
