// PRG, T64 and disk images (see c64core/Media.hpp).

#include "c64core/Media.hpp"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <set>

namespace c64 {

// ------------------------------------------------------------------ PETSCII names

Bytes asciiToPetsciiName(const std::string& ascii) {
  Bytes out;
  for (char ch : ascii) {
    auto c = static_cast<unsigned char>(ch);
    if (c >= 'a' && c <= 'z') c = static_cast<unsigned char>(c - 'a' + 'A');
    out.push_back(c);
    if (out.size() == 16) break;
  }
  return out;
}

std::string petsciiNameToAscii(const Bytes& petscii) {
  std::string out;
  for (auto c : petscii) {
    if (c == 0xA0) break;
    if (c >= 0x20 && c <= 0x5F) out += static_cast<char>(c);
    else if (c >= 0xC1 && c <= 0xDA) out += static_cast<char>(c - 0xC1 + 'A');
    else out += '?';
  }
  return out;
}

namespace {
Bytes trimPadding(const std::uint8_t* p, std::size_t n, std::uint8_t pad) {
  while (n > 0 && p[n - 1] == pad) --n;
  return Bytes(p, p + n);
}
}  // namespace

// ------------------------------------------------------------------ PRG

std::optional<Prg> Prg::parse(const Bytes& file) {
  if (file.size() < 2) return std::nullopt;
  Prg p;
  p.loadAddress = static_cast<std::uint16_t>(file[0] | (file[1] << 8));
  p.data.assign(file.begin() + 2, file.end());
  return p;
}

Bytes Prg::serialize() const {
  Bytes out;
  out.reserve(data.size() + 2);
  out.push_back(static_cast<std::uint8_t>(loadAddress & 0xFF));
  out.push_back(static_cast<std::uint8_t>(loadAddress >> 8));
  out.insert(out.end(), data.begin(), data.end());
  return out;
}

const char* toString(CbmFileType t) {
  switch (t) {
    case CbmFileType::DEL:
      return "DEL";
    case CbmFileType::SEQ:
      return "SEQ";
    case CbmFileType::PRG:
      return "PRG";
    case CbmFileType::USR:
      return "USR";
    case CbmFileType::REL:
      return "REL";
  }
  return "???";
}

// ------------------------------------------------------------------ T64

namespace {
constexpr std::size_t kT64Header = 64;
constexpr std::size_t kT64Entry = 32;
std::uint16_t rd16(const Bytes& b, std::size_t o) { return static_cast<std::uint16_t>(b[o] | (b[o + 1] << 8)); }
std::uint32_t rd32(const Bytes& b, std::size_t o) {
  return b[o] | (b[o + 1] << 8) | (b[o + 2] << 16) | (std::uint32_t(b[o + 3]) << 24);
}
void wr16(Bytes& b, std::size_t o, std::uint16_t v) {
  b[o] = v & 0xFF;
  b[o + 1] = v >> 8;
}
void wr32(Bytes& b, std::size_t o, std::uint32_t v) {
  for (int i = 0; i < 4; ++i) b[o + i] = static_cast<std::uint8_t>(v >> (8 * i));
}
}  // namespace

std::optional<T64> T64::parse(const Bytes& file, std::string* error) {
  auto fail = [&](const char* msg) -> std::optional<T64> {
    if (error) *error = msg;
    return std::nullopt;
  };
  if (file.size() < kT64Header) return fail("File too small for a T64 header");
  if (std::memcmp(file.data(), "C64", 3) != 0) return fail("Missing T64 signature");

  T64 t;
  const std::uint16_t maxEntries = rd16(file, 34);
  t.tapeName = petsciiNameToAscii(trimPadding(file.data() + 40, 24, 0x20));

  struct Raw {
    std::uint8_t c64Type;
    std::uint16_t start, end;
    std::uint32_t offset;
    Bytes name;
  };
  std::vector<Raw> raws;
  for (std::size_t i = 0; i < maxEntries; ++i) {
    const std::size_t o = kT64Header + i * kT64Entry;
    if (o + kT64Entry > file.size()) break;
    if (file[o] == 0) continue;   // free slot
    raws.push_back(
        {file[o + 1], rd16(file, o + 2), rd16(file, o + 4), rd32(file, o + 8), trimPadding(file.data() + o + 16, 16, 0x20)});
  }
  // Many tools write a bogus end address; bound each entry by the next entry's offset.
  std::vector<std::uint32_t> offsets;
  for (const auto& r : raws) offsets.push_back(r.offset);
  std::sort(offsets.begin(), offsets.end());

  for (const auto& r : raws) {
    if (r.offset >= file.size()) return fail("T64 entry points past end of file");
    std::uint32_t limit = static_cast<std::uint32_t>(file.size());
    auto next = std::upper_bound(offsets.begin(), offsets.end(), r.offset);
    if (next != offsets.end()) limit = *next;
    std::uint32_t size = limit - r.offset;
    if (r.end > r.start) size = std::min<std::uint32_t>(size, r.end - r.start);

    T64Entry e;
    e.name = r.name;
    e.startAddress = r.start;
    const std::uint8_t ty = r.c64Type & 0x07;
    e.fileType = (ty == 0 || ty > 4) ? CbmFileType::PRG : static_cast<CbmFileType>(ty);
    e.data.assign(file.begin() + r.offset, file.begin() + r.offset + size);
    t.entries.push_back(std::move(e));
  }
  return t;
}

Bytes T64::serialize() const {
  const std::size_t maxEntries = std::max<std::size_t>(entries.size(), 1);
  const std::size_t dataStart = kT64Header + maxEntries * kT64Entry;
  std::size_t total = dataStart;
  for (const auto& e : entries) total += e.data.size();

  Bytes out(total, 0);
  const char sig[] = "C64S tape image file";
  std::memcpy(out.data(), sig, sizeof sig - 1);
  wr16(out, 32, 0x0101);
  wr16(out, 34, static_cast<std::uint16_t>(maxEntries));
  wr16(out, 36, static_cast<std::uint16_t>(entries.size()));
  Bytes name = asciiToPetsciiName(tapeName);
  for (std::size_t i = 0; i < 24; ++i) out[40 + i] = i < name.size() ? name[i] : 0x20;

  std::size_t pos = dataStart;
  for (std::size_t i = 0; i < entries.size(); ++i) {
    const auto& e = entries[i];
    const std::size_t o = kT64Header + i * kT64Entry;
    out[o] = 1;
    out[o + 1] = static_cast<std::uint8_t>(0x80 | static_cast<std::uint8_t>(e.fileType));
    wr16(out, o + 2, e.startAddress);
    wr16(out, o + 4, static_cast<std::uint16_t>(e.startAddress + e.data.size()));
    wr32(out, o + 8, static_cast<std::uint32_t>(pos));
    for (std::size_t k = 0; k < 16; ++k) out[o + 16 + k] = k < e.name.size() ? e.name[k] : 0x20;
    std::copy(e.data.begin(), e.data.end(), out.begin() + static_cast<std::ptrdiff_t>(pos));
    pos += e.data.size();
  }
  return out;
}

// ------------------------------------------------------------------ disk images

namespace {
constexpr int kEntriesPerSector = 8;
std::uint8_t typeByte(CbmFileType t, bool locked, bool closed) {
  return static_cast<std::uint8_t>((closed ? 0x80 : 0) | (locked ? 0x40 : 0) | static_cast<std::uint8_t>(t));
}
}  // namespace

const char* toString(DiskFormat f) {
  switch (f) {
    case DiskFormat::D64:
      return "D64";
    case DiskFormat::D71:
      return "D71";
    case DiskFormat::D81:
      return "D81";
  }
  return "?";
}

int CbmDisk::sectorsPerTrack(int track) {
  if (track <= 17) return 21;
  if (track <= 24) return 19;
  if (track <= 30) return 18;
  return 17;
}

int CbmDisk::sectorsOn(int track) const {
  if (track < 1 || track > m_tracks) return 0;
  if (m_format == DiskFormat::D81) return 40;
  if (m_format == DiskFormat::D71 && track > 35) return sectorsPerTrack(track - 35);
  return sectorsPerTrack(track);
}

bool CbmDisk::isSystemTrack(int track) const {
  if (m_format == DiskFormat::D81) return track == 40;
  if (m_format == DiskFormat::D71) return track == 18 || track == 53;
  return track == 18;
}

int CbmDisk::totalBlocks() const {
  int n = 0;
  for (int t = 1; t <= m_tracks; ++t)
    if (!isSystemTrack(t)) n += sectorsOn(t);
  return n;
}

std::size_t CbmDisk::offsetOf(int track, int sec) const {
  std::size_t off = 0;
  for (int t = 1; t < track; ++t) off += static_cast<std::size_t>(sectorsOn(t)) * 256;
  return off + static_cast<std::size_t>(sec) * 256;
}

std::uint8_t* CbmDisk::sector(int track, int sec) {
  if (track < 1 || track > m_tracks || sec < 0 || sec >= sectorsOn(track)) return nullptr;
  return m_data.data() + offsetOf(track, sec);
}

const std::uint8_t* CbmDisk::sector(int track, int sec) const { return const_cast<CbmDisk*>(this)->sector(track, sec); }

std::uint8_t* CbmDisk::header() { return sector(directoryTrack(), 0); }
const std::uint8_t* CbmDisk::header() const { return sector(directoryTrack(), 0); }

// D64: tracks 1-35 at 18/0 $04, 36-40 in the SpeedDOS layout at $C0. D71: side 2 counts at
// 18/0 $DD, its bitmaps on 53/0. D81: 6 bytes per track on 40/1 (1-40) and 40/2 (41-80).
std::uint8_t* CbmDisk::freeCount(int track) {
  switch (m_format) {
    case DiskFormat::D81:
      return track <= 40 ? sector(40, 1) + 0x10 + 6 * (track - 1) : sector(40, 2) + 0x10 + 6 * (track - 41);
    case DiskFormat::D71:
      return track <= 35 ? sector(18, 0) + 4 * track : sector(18, 0) + 0xDD + (track - 36);
    case DiskFormat::D64:
    default:
      return track <= 35 ? sector(18, 0) + 4 * track : sector(18, 0) + 0xC0 + 4 * (track - 36);
  }
}

std::uint8_t* CbmDisk::bitmap(int track) {
  if (m_format == DiskFormat::D71 && track > 35) return sector(53, 0) + 3 * (track - 36);
  return freeCount(track) + 1;
}

const std::uint8_t* CbmDisk::freeCount(int track) const { return const_cast<CbmDisk*>(this)->freeCount(track); }
const std::uint8_t* CbmDisk::bitmap(int track) const { return const_cast<CbmDisk*>(this)->bitmap(track); }

bool CbmDisk::isSectorFree(int track, int sec) const {
  if (track < 1 || track > m_tracks || sec < 0 || sec >= sectorsOn(track)) return false;
  return (bitmap(track)[sec / 8] & (1 << (sec % 8))) != 0;
}

void CbmDisk::setSectorUsed(int track, int sec, bool used) {
  if (track < 1 || track > m_tracks || sec < 0 || sec >= sectorsOn(track)) return;
  std::uint8_t* b = bitmap(track);
  std::uint8_t* count = freeCount(track);
  const std::uint8_t mask = static_cast<std::uint8_t>(1 << (sec % 8));
  const bool wasFree = (b[sec / 8] & mask) != 0;
  if (used && wasFree) {
    b[sec / 8] = static_cast<std::uint8_t>(b[sec / 8] & ~mask);
    if (*count) --*count;
  }
  if (!used && !wasFree) {
    b[sec / 8] = static_cast<std::uint8_t>(b[sec / 8] | mask);
    ++*count;
  }
}

// every sector free, then the system sectors used
void CbmDisk::formatBam() {
  for (int t = 1; t <= m_tracks; ++t) {
    const int n = sectorsOn(t);
    std::uint8_t* b = bitmap(t);
    const int bytes = m_format == DiskFormat::D81 ? 5 : 3;
    for (int i = 0; i < bytes; ++i) b[i] = 0;
    for (int s = 0; s < n; ++s) b[s / 8] = static_cast<std::uint8_t>(b[s / 8] | (1 << (s % 8)));
    *freeCount(t) = static_cast<std::uint8_t>(n);
  }
  if (m_format == DiskFormat::D71)
    for (int s = 0; s < sectorsOn(53); ++s) setSectorUsed(53, s, true);
  if (m_format == DiskFormat::D81) {
    for (int s = 0; s < 3; ++s) setSectorUsed(40, s, true);
  } else {
    setSectorUsed(18, 0, true);
  }
}

CbmDisk CbmDisk::create(const std::string& diskName, const std::string& diskId, int tracks) {
  CbmDisk d = create(DiskFormat::D64, diskName, diskId);
  if (tracks == 40) {
    d.m_tracks = 40;
    d.m_data.resize(kSize40, 0);
    d.formatBam();
    d.setSectorUsed(18, 1, true);
  }
  return d;
}

CbmDisk CbmDisk::create(DiskFormat format, const std::string& diskName, const std::string& diskId) {
  CbmDisk d;
  d.m_format = format;
  d.m_tracks = format == DiskFormat::D81 ? 80 : format == DiskFormat::D71 ? 70 : 35;
  d.m_data.assign(format == DiskFormat::D81 ? kSizeD81 : format == DiskFormat::D71 ? kSizeD71 : kSize35, 0);
  if (format == DiskFormat::D81) {
    std::uint8_t* h = d.sector(40, 0);
    h[0] = 40;
    h[1] = 3;
    h[2] = 0x44;
    std::memset(h + 0x04, 0xA0, 0x19);   // $04-$1C
    h[0x19] = '3';
    h[0x1A] = 'D';
    for (int s : {1, 2}) {
      std::uint8_t* b = d.sector(40, s);
      b[0] = s == 1 ? 40 : 0;
      b[1] = s == 1 ? 2 : 0xFF;
      b[2] = 0x44;
      b[3] = 0xBB;
      b[6] = 0xC0;
    }
    std::uint8_t* dir = d.sector(40, 3);
    dir[1] = 0xFF;
  } else {
    std::uint8_t* h = d.sector(18, 0);
    h[0] = 18;
    h[1] = 1;
    h[2] = 0x41;
    if (format == DiskFormat::D71) h[3] = 0x80;
    std::memset(h + 0x90, 0xA0, 0x1B);   // $90-$AA
    h[0xA5] = '2';
    h[0xA6] = 'A';
    d.sector(18, 1)[1] = 0xFF;
  }
  d.formatBam();
  d.setSectorUsed(d.directoryTrack(), d.directoryTrack() == 40 ? 3 : 1, true);
  d.setDiskName(diskName);
  d.setDiskId(diskId);
  return d;
}

std::optional<CbmDisk> CbmDisk::parse(const Bytes& image, std::string* error) {
  CbmDisk d;
  std::size_t dataSize = 0;
  switch (image.size()) {
    case kSize35:
    case kSize35Err:
      d.m_tracks = 35;
      dataSize = kSize35;
      break;
    case kSize40:
    case kSize40Err:
      d.m_tracks = 40;
      dataSize = kSize40;
      break;
    case kSizeD71:
    case kSizeD71Err:
      d.m_format = DiskFormat::D71;
      d.m_tracks = 70;
      dataSize = kSizeD71;
      break;
    case kSizeD81:
    case kSizeD81Err:
      d.m_format = DiskFormat::D81;
      d.m_tracks = 80;
      dataSize = kSizeD81;
      break;
    default:
      if (error) *error = "Not a D64, D71 or D81 image (" + std::to_string(image.size()) + " bytes)";
      return std::nullopt;
  }
  d.m_data.assign(image.begin(), image.begin() + static_cast<std::ptrdiff_t>(dataSize));
  d.m_errors.assign(image.begin() + static_cast<std::ptrdiff_t>(dataSize), image.end());
  return d;
}

Bytes CbmDisk::serialize() const {
  Bytes out = m_data;
  out.insert(out.end(), m_errors.begin(), m_errors.end());
  return out;
}

namespace {
constexpr std::size_t kNameAt64 = 0x90, kIdAt64 = 0xA2, kNameAt81 = 0x04, kIdAt81 = 0x16;
}

Bytes CbmDisk::diskNamePetscii() const {
  return trimPadding(header() + (m_format == DiskFormat::D81 ? kNameAt81 : kNameAt64), 16, 0xA0);
}
Bytes CbmDisk::diskIdPetscii() const {
  return trimPadding(header() + (m_format == DiskFormat::D81 ? kIdAt81 : kIdAt64), 2, 0xA0);
}
std::string CbmDisk::diskName() const { return petsciiNameToAscii(diskNamePetscii()); }
std::string CbmDisk::diskId() const { return petsciiNameToAscii(diskIdPetscii()); }
std::string CbmDisk::dosType() const {
  const std::uint8_t* h = header() + (m_format == DiskFormat::D81 ? 0x19 : 0xA5);
  return std::string{static_cast<char>(h[0]), static_cast<char>(h[1])};
}

void CbmDisk::setDiskNamePetscii(const Bytes& name) {
  std::uint8_t* h = header() + (m_format == DiskFormat::D81 ? kNameAt81 : kNameAt64);
  for (std::size_t i = 0; i < 16; ++i) h[i] = i < name.size() ? name[i] : 0xA0;
}

void CbmDisk::setDiskIdPetscii(const Bytes& id) {
  std::uint8_t* h = header() + (m_format == DiskFormat::D81 ? kIdAt81 : kIdAt64);
  for (std::size_t i = 0; i < 2; ++i) h[i] = i < id.size() ? id[i] : 0xA0;
  if (m_format == DiskFormat::D81)   // the BAM sectors repeat the ID
    for (int s : {1, 2})
      for (std::size_t i = 0; i < 2; ++i) sector(40, s)[4 + i] = h[i];
}

void CbmDisk::setDiskName(const std::string& name) { setDiskNamePetscii(asciiToPetsciiName(name)); }
void CbmDisk::setDiskId(const std::string& id) { setDiskIdPetscii(asciiToPetsciiName(id)); }

std::vector<std::pair<int, int>> CbmDisk::dirChain() const {
  std::vector<std::pair<int, int>> out;
  std::set<std::pair<int, int>> visited;
  int t = header()[0], s = header()[1];
  while (t != 0 && visited.insert({t, s}).second) {
    const std::uint8_t* sec = sector(t, s);
    if (!sec) break;
    out.emplace_back(t, s);
    t = sec[0];
    s = sec[1];
  }
  return out;
}

std::vector<DirEntry> CbmDisk::directory() const {
  std::vector<DirEntry> out;
  for (auto [t, s] : dirChain()) {
    const std::uint8_t* sec = sector(t, s);
    for (int slot = 0; slot < kEntriesPerSector; ++slot) {
      const std::uint8_t* e = sec + slot * 32;
      if (e[2] == 0) continue;
      DirEntry d;
      d.rawType = e[2];
      d.type = static_cast<CbmFileType>(std::min<int>(e[2] & 0x07, 4));
      d.closed = (e[2] & 0x80) != 0;
      d.locked = (e[2] & 0x40) != 0;
      d.track = e[3];
      d.sector = e[4];
      d.name = trimPadding(e + 5, 16, 0xA0);
      d.blocks = static_cast<std::uint16_t>(e[30] | (e[31] << 8));
      if (d.type == CbmFileType::REL) {
        d.sideTrack = e[0x15];
        d.sideSector = e[0x16];
        d.recordLength = e[0x17];
      }
      d.dirTrack = static_cast<std::uint8_t>(t);
      d.dirSector = static_cast<std::uint8_t>(s);
      d.dirSlot = static_cast<std::uint8_t>(slot);
      d.index = static_cast<int>(out.size());
      out.push_back(std::move(d));
    }
  }
  return out;
}

std::optional<DirEntry> CbmDisk::findPetscii(const Bytes& want) const {
  for (auto& e : directory())
    if (e.name == want) return e;
  return std::nullopt;
}

std::optional<DirEntry> CbmDisk::find(const std::string& asciiName) const { return findPetscii(asciiToPetsciiName(asciiName)); }

std::vector<std::pair<int, int>> CbmDisk::fileSectors(const DirEntry& entry) const {
  std::vector<std::pair<int, int>> out;
  std::set<std::pair<int, int>> visited;
  auto follow = [&](int t, int s) {
    while (t != 0 && visited.insert({t, s}).second) {
      const std::uint8_t* sec = sector(t, s);
      if (!sec) break;
      out.emplace_back(t, s);
      t = sec[0];
      s = sec[1];
    }
  };
  follow(entry.track, entry.sector);
  if (entry.type == CbmFileType::REL) follow(entry.sideTrack, entry.sideSector);  // side sectors (D81: super side sector first)
  return out;
}

std::optional<Bytes> CbmDisk::readFile(const DirEntry& entry) const {
  Bytes out;
  std::set<std::pair<int, int>> visited;
  int t = entry.track, s = entry.sector;
  while (t != 0) {
    if (!visited.insert({t, s}).second) return std::nullopt;  // cyclic chain
    const std::uint8_t* sec = sector(t, s);
    if (!sec) return std::nullopt;
    if (sec[0] == 0) {
      const int last = sec[1];
      if (last >= 2) out.insert(out.end(), sec + 2, sec + last + 1);
      break;
    }
    out.insert(out.end(), sec + 2, sec + 256);
    t = sec[0];
    s = sec[1];
  }
  return out;
}

std::optional<Bytes> CbmDisk::readFile(const std::string& asciiName) const {
  auto e = find(asciiName);
  if (!e) return std::nullopt;
  return readFile(*e);
}

int CbmDisk::freeBlocks() const {
  int n = 0;
  for (int t = 1; t <= m_tracks; ++t)
    if (!isSystemTrack(t)) n += *freeCount(t);
  return n;
}

// Tracks nearest the directory first (17, 19, 16, 20 ... on a 1541); a 1571 fills side 1
// before side 2; on the same track the next sector is `interleave` further on.
std::optional<std::pair<int, int>> CbmDisk::allocateSector(int nearTrack, int nearSector) {
  const int interleave = m_format == DiskFormat::D81 ? 1 : m_format == DiskFormat::D71 ? 6 : 10;
  std::vector<int> order;
  if (nearTrack > 0 && !isSystemTrack(nearTrack)) order.push_back(nearTrack);
  auto outward = [&](int center, int lo, int hi) {
    for (int dist = 1; dist <= hi - lo; ++dist) {
      if (center - dist >= lo) order.push_back(center - dist);
      if (center + dist <= hi) order.push_back(center + dist);
    }
  };
  if (m_format == DiskFormat::D71) {
    outward(18, 1, 35);
    outward(53, 36, 70);
  } else {
    outward(directoryTrack(), 1, m_tracks);
  }
  for (int t : order) {
    if (isSystemTrack(t) || *freeCount(t) == 0) continue;
    const int n = sectorsOn(t);
    const int start = t == nearTrack ? (nearSector + interleave) % n : 0;
    for (int i = 0; i < n; ++i) {
      const int s = (start + i) % n;
      if (isSectorFree(t, s)) {
        setSectorUsed(t, s, true);
        return std::make_pair(t, s);
      }
    }
  }
  return std::nullopt;
}

std::optional<std::pair<int, int>> CbmDisk::allocateDirSlot(std::uint8_t& slotOut) {
  const auto chain = dirChain();
  for (auto [t, s] : chain) {
    std::uint8_t* sec = sector(t, s);
    for (int slot = 0; slot < kEntriesPerSector; ++slot)
      if (sec[slot * 32 + 2] == 0) {
        slotOut = static_cast<std::uint8_t>(slot);
        return std::make_pair(t, s);
      }
  }
  if (chain.empty()) return std::nullopt;
  // extend the chain on the directory track
  const int dt = directoryTrack(), n = sectorsOn(dt);
  const int interleave = m_format == DiskFormat::D81 ? 1 : 3;
  const auto [lastT, lastS] = chain.back();
  for (int i = 1; i <= n; ++i) {
    const int cand = (lastS + interleave * i) % n;
    if (isSectorFree(dt, cand)) {
      setSectorUsed(dt, cand, true);
      std::uint8_t* prev = sector(lastT, lastS);
      prev[0] = static_cast<std::uint8_t>(dt);
      prev[1] = static_cast<std::uint8_t>(cand);
      std::uint8_t* fresh = sector(dt, cand);
      std::memset(fresh, 0, 256);
      fresh[1] = 0xFF;
      slotOut = 0;
      return std::make_pair(dt, cand);
    }
  }
  return std::nullopt;
}

bool CbmDisk::writeFile(const std::string& asciiName, const Bytes& contents, CbmFileType type, std::string* error) {
  return writeFilePetscii(asciiToPetsciiName(asciiName), contents, type, error);
}

bool CbmDisk::writeFilePetscii(const Bytes& rawName, const Bytes& contents, CbmFileType type, std::string* error) {
  auto fail = [&](const char* msg) {
    if (error) *error = msg;
    return false;
  };
  const Bytes name(rawName.begin(), rawName.begin() + static_cast<std::ptrdiff_t>(std::min<std::size_t>(16, rawName.size())));
  if (type == CbmFileType::REL) return fail("REL files need a record length (writeRelFile)");
  if (name.empty()) return fail("The file needs a name");
  if (findPetscii(name)) return fail("A file with that name already exists");

  const std::size_t blocksNeeded = std::max<std::size_t>(1, (contents.size() + 253) / 254);
  if (static_cast<int>(blocksNeeded) > freeBlocks()) return fail("Disk full");

  const Bytes snapshot = m_data;  // roll back on failure
  std::uint8_t slot = 0;
  auto dirPos = allocateDirSlot(slot);
  if (!dirPos) {
    m_data = snapshot;
    return fail("Directory full");
  }
  std::vector<std::pair<int, int>> chain;
  int nearT = 0, nearS = 0;
  for (std::size_t i = 0; i < blocksNeeded; ++i) {
    auto ts = allocateSector(nearT, nearS);
    if (!ts) {
      m_data = snapshot;
      return fail("Disk full");
    }
    chain.push_back(*ts);
    nearT = ts->first;
    nearS = ts->second;
  }
  for (std::size_t i = 0; i < chain.size(); ++i) {
    std::uint8_t* sec = sector(chain[i].first, chain[i].second);
    std::memset(sec, 0, 256);
    const std::size_t off = i * 254;
    const std::size_t n = std::min<std::size_t>(254, contents.size() - std::min(off, contents.size()));
    if (n) std::memcpy(sec + 2, contents.data() + off, n);
    if (i + 1 < chain.size()) {
      sec[0] = static_cast<std::uint8_t>(chain[i + 1].first);
      sec[1] = static_cast<std::uint8_t>(chain[i + 1].second);
    } else {
      sec[0] = 0;
      sec[1] = static_cast<std::uint8_t>(n + 1);
    }
  }
  std::uint8_t* e = sector(dirPos->first, dirPos->second) + slot * 32;
  std::memset(e + 2, 0, 30);
  e[2] = typeByte(type, false, true);
  e[3] = static_cast<std::uint8_t>(chain.front().first);
  e[4] = static_cast<std::uint8_t>(chain.front().second);
  for (std::size_t i = 0; i < 16; ++i) e[5 + i] = i < name.size() ? name[i] : 0xA0;
  e[30] = static_cast<std::uint8_t>(chain.size() & 0xFF);
  e[31] = static_cast<std::uint8_t>(chain.size() >> 8);
  return true;
}

Bytes CbmDisk::emptyRecords(int recordLength, std::size_t count) {
  Bytes out(static_cast<std::size_t>(recordLength) * count, 0);
  for (std::size_t i = 0; i < count; ++i) out[i * static_cast<std::size_t>(recordLength)] = 0xff;
  return out;
}

int CbmDisk::maxRelDataBlocks() const { return m_format == DiskFormat::D81 ? 126 * 6 * 120 : 6 * 120; }

bool CbmDisk::writeRelFile(const Bytes& rawName, int recordLength, const Bytes& records, std::string* error) {
  auto fail = [&](const std::string& msg) {
    if (error) *error = msg;
    return false;
  };
  const Bytes name(rawName.begin(), rawName.begin() + static_cast<std::ptrdiff_t>(std::min<std::size_t>(16, rawName.size())));
  if (name.empty()) return fail("The file needs a name");
  if (recordLength < 1 || recordLength > 254) return fail("The record length must be 1 to 254");
  if (findPetscii(name)) return fail("A file with that name already exists");
  Bytes data = records.empty() ? emptyRecords(recordLength, 1) : records;
  if (const std::size_t rest = data.size() % static_cast<std::size_t>(recordLength))
    data.resize(data.size() + static_cast<std::size_t>(recordLength) - rest, 0);
  const std::size_t dataBlocks = (data.size() + 253) / 254;
  const std::size_t sideCount = (dataBlocks + 119) / 120;
  const bool d81 = m_format == DiskFormat::D81;
  if (static_cast<int>(dataBlocks) > maxRelDataBlocks())
    return fail("Too large for a REL file: at most " + std::to_string(maxRelDataBlocks()) + " data blocks on this drive");
  const std::size_t total = dataBlocks + sideCount + (d81 ? 1 : 0);
  if (static_cast<int>(total) > freeBlocks()) return fail("Disk full");

  const Bytes snapshot = m_data;
  auto rollback = [&](const char* why) {
    m_data = snapshot;
    return fail(why);
  };
  std::uint8_t slot = 0;
  auto dirPos = allocateDirSlot(slot);
  if (!dirPos) return rollback("Directory full");
  int nearT = 0, nearS = 0;
  auto next = [&]() -> std::optional<std::pair<int, int>> {
    auto ts = allocateSector(nearT, nearS);
    if (ts) nearT = ts->first, nearS = ts->second;
    return ts;
  };
  std::optional<std::pair<int, int>> super;
  if (d81 && !(super = next())) return rollback("Disk full");
  std::vector<std::pair<int, int>> chain, sides;
  for (std::size_t i = 0; i < dataBlocks; ++i) {
    if (i % 120 == 0) {  // a side sector before the blocks it lists, as the DOS does
      auto ss = next();
      if (!ss) return rollback("Disk full");
      sides.push_back(*ss);
    }
    auto ts = next();
    if (!ts) return rollback("Disk full");
    chain.push_back(*ts);
  }
  // data blocks: the records one after another
  for (std::size_t i = 0; i < chain.size(); ++i) {
    std::uint8_t* sec = sector(chain[i].first, chain[i].second);
    std::memset(sec, 0, 256);
    const std::size_t off = i * 254;
    const std::size_t n = std::min<std::size_t>(254, data.size() - off);
    std::memcpy(sec + 2, data.data() + off, n);
    if (i + 1 < chain.size()) {
      sec[0] = static_cast<std::uint8_t>(chain[i + 1].first);
      sec[1] = static_cast<std::uint8_t>(chain[i + 1].second);
    } else {
      sec[0] = 0;
      sec[1] = static_cast<std::uint8_t>(n + 1);
    }
  }
  // side sectors: link, number in the group, record length, the group's side sectors, 120 pointers
  for (std::size_t k = 0; k < sides.size(); ++k) {
    std::uint8_t* sec = sector(sides[k].first, sides[k].second);
    std::memset(sec, 0, 256);
    const std::size_t first = k * 120, count = std::min<std::size_t>(120, chain.size() - first);
    if (k + 1 < sides.size()) {
      sec[0] = static_cast<std::uint8_t>(sides[k + 1].first);
      sec[1] = static_cast<std::uint8_t>(sides[k + 1].second);
    } else {
      sec[0] = 0;
      sec[1] = static_cast<std::uint8_t>(16 + 2 * count - 1);
    }
    sec[2] = static_cast<std::uint8_t>(k % 6);
    sec[3] = static_cast<std::uint8_t>(recordLength);
    const std::size_t group = k / 6 * 6;
    for (std::size_t g = 0; g < 6 && group + g < sides.size(); ++g) {
      sec[4 + 2 * g] = static_cast<std::uint8_t>(sides[group + g].first);
      sec[5 + 2 * g] = static_cast<std::uint8_t>(sides[group + g].second);
    }
    for (std::size_t i = 0; i < count; ++i) {
      sec[16 + 2 * i] = static_cast<std::uint8_t>(chain[first + i].first);
      sec[17 + 2 * i] = static_cast<std::uint8_t>(chain[first + i].second);
    }
  }
  if (super) {  // 1581: the super side sector points at the first side sector of each group
    std::uint8_t* sec = sector(super->first, super->second);
    std::memset(sec, 0, 256);
    sec[0] = static_cast<std::uint8_t>(sides[0].first);
    sec[1] = static_cast<std::uint8_t>(sides[0].second);
    sec[2] = 0xfe;
    for (std::size_t g = 0; g * 6 < sides.size(); ++g) {
      sec[3 + 2 * g] = static_cast<std::uint8_t>(sides[g * 6].first);
      sec[4 + 2 * g] = static_cast<std::uint8_t>(sides[g * 6].second);
    }
  }
  std::uint8_t* e = sector(dirPos->first, dirPos->second) + slot * 32;
  std::memset(e + 2, 0, 30);
  e[2] = typeByte(CbmFileType::REL, false, true);
  e[3] = static_cast<std::uint8_t>(chain.front().first);
  e[4] = static_cast<std::uint8_t>(chain.front().second);
  for (std::size_t i = 0; i < 16; ++i) e[5 + i] = i < name.size() ? name[i] : 0xA0;
  const auto& side = super ? *super : sides.front();
  e[0x15] = static_cast<std::uint8_t>(side.first);
  e[0x16] = static_cast<std::uint8_t>(side.second);
  e[0x17] = static_cast<std::uint8_t>(recordLength);
  e[30] = static_cast<std::uint8_t>(total & 0xFF);
  e[31] = static_cast<std::uint8_t>(total >> 8);
  return true;
}

std::optional<Bytes> CbmDisk::readRecord(const DirEntry& entry, std::size_t index) const {
  if (entry.type != CbmFileType::REL || entry.recordLength == 0) return std::nullopt;
  const auto data = readFile(entry);
  const std::size_t length = entry.recordLength;
  if (!data || (index + 1) * length > data->size()) return std::nullopt;
  return Bytes(data->begin() + static_cast<std::ptrdiff_t>(index * length),
               data->begin() + static_cast<std::ptrdiff_t>((index + 1) * length));
}

bool CbmDisk::writeRecord(const Bytes& name, std::size_t index, const Bytes& record, std::string* error) {
  const auto entry = findPetscii(name);
  if (!entry || entry->type != CbmFileType::REL || entry->recordLength == 0) {
    if (error) *error = "No REL file of that name";
    return false;
  }
  auto data = readFile(*entry);
  if (!data) {
    if (error) *error = "The REL file can't be read";
    return false;
  }
  const std::size_t length = entry->recordLength;
  data->resize(data->size() / length * length);
  if (data->size() < (index + 1) * length) {
    const Bytes more = emptyRecords(entry->recordLength, index + 1 - data->size() / length);
    data->insert(data->end(), more.begin(), more.end());
  }
  Bytes r = record;
  r.resize(length, 0);
  std::copy(r.begin(), r.end(), data->begin() + static_cast<std::ptrdiff_t>(index * length));
  const Bytes snapshot = m_data;
  deleteEntry(*entry);
  if (!writeRelFile(name, entry->recordLength, *data, error)) {
    m_data = snapshot;
    return false;
  }
  return true;
}

std::optional<RelLayout> CbmDisk::relLayout(const DirEntry& entry) const {
  if (entry.type != CbmFileType::REL) return std::nullopt;
  RelLayout r;
  r.recordLength = entry.recordLength;
  std::set<std::pair<int, int>> seen;
  for (int t = entry.track, s = entry.sector; t != 0 && seen.insert({t, s}).second;) {
    const std::uint8_t* sec = sector(t, s);
    if (!sec) break;
    r.dataBlocks.emplace_back(t, s);
    t = sec[0];
    s = sec[1];
  }
  int t = entry.sideTrack, s = entry.sideSector;
  if (const std::uint8_t* first = sector(t, s); first && m_format == DiskFormat::D81 && first[2] == 0xfe) {
    r.superSideSector = std::make_pair(t, s);
    t = first[0];
    s = first[1];
  }
  seen.clear();
  while (t != 0 && seen.insert({t, s}).second) {
    const std::uint8_t* sec = sector(t, s);
    if (!sec) break;
    r.sideSectors.emplace_back(t, s);
    const int last = sec[0] == 0 ? sec[1] : 255;
    for (int i = 16; i + 1 <= last; i += 2) {
      if (sec[i] == 0) break;
      r.indexed.emplace_back(sec[i], sec[i + 1]);
    }
    t = sec[0];
    s = sec[1];
  }
  if (auto data = readFile(entry); data && r.recordLength > 0)
    r.records = data->size() / static_cast<std::size_t>(r.recordLength);
  return r;
}

std::uint8_t* CbmDisk::entryBytes(const DirEntry& e) {
  std::uint8_t* sec = sector(e.dirTrack, e.dirSector);
  return sec ? sec + e.dirSlot * 32 : nullptr;
}

bool CbmDisk::deleteEntry(const DirEntry& entry) {
  std::uint8_t* e = entryBytes(entry);
  if (!e || e[2] == 0) return false;
  // a file that never was closed has no valid chain to free (validate cleans it up)
  if (entry.closed)
    for (auto [t, s] : fileSectors(entry)) setSectorUsed(t, s, false);
  e[2] = 0;
  return true;
}

bool CbmDisk::deleteFile(const std::string& asciiName) {
  auto entry = find(asciiName);
  return entry && deleteEntry(*entry);
}

bool CbmDisk::rename(const DirEntry& entry, const Bytes& newName, std::string* error) {
  std::uint8_t* e = entryBytes(entry);
  if (!e || e[2] == 0) return false;
  const Bytes name(newName.begin(), newName.begin() + static_cast<std::ptrdiff_t>(std::min<std::size_t>(16, newName.size())));
  if (name.empty()) {
    if (error) *error = "The file needs a name";
    return false;
  }
  if (auto other = findPetscii(name); other && other->index != entry.index) {
    if (error) *error = "A file with that name already exists";
    return false;
  }
  for (std::size_t i = 0; i < 16; ++i) e[5 + i] = i < name.size() ? name[i] : 0xA0;
  return true;
}

void CbmDisk::setFlags(const DirEntry& entry, CbmFileType type, bool locked, bool closed) {
  if (std::uint8_t* e = entryBytes(entry); e && e[2] != 0)
    e[2] = static_cast<std::uint8_t>((e[2] & 0x30) | typeByte(type, locked, closed));  // keeps the unused bits
}

bool CbmDisk::moveEntry(int index, bool up) {
  const auto dir = directory();
  const int other = up ? index - 1 : index + 1;
  if (index < 0 || other < 0 || index >= static_cast<int>(dir.size()) || other >= static_cast<int>(dir.size())) return false;
  std::uint8_t* a = entryBytes(dir[static_cast<std::size_t>(index)]);
  std::uint8_t* b = entryBytes(dir[static_cast<std::size_t>(other)]);
  for (int i = 2; i < 32; ++i) std::swap(a[i], b[i]);  // bytes 0-1 are the sector link in slot 0
  return true;
}

std::vector<std::vector<int>> CbmDisk::sectorMap() const {
  std::vector<std::vector<int>> map(static_cast<std::size_t>(m_tracks));
  for (int t = 1; t <= m_tracks; ++t) {
    auto& row = map[static_cast<std::size_t>(t - 1)];
    row.resize(static_cast<std::size_t>(sectorsOn(t)));
    for (int s = 0; s < sectorsOn(t); ++s)
      row[static_cast<std::size_t>(s)] = isSectorFree(t, s) ? sectoruse::Free : sectoruse::Orphan;
  }
  auto at = [&](int t, int s) -> int& { return map[static_cast<std::size_t>(t - 1)][static_cast<std::size_t>(s)]; };
  auto claim = [&](int t, int s, int owner) {
    int& v = at(t, s);
    if (v == sectoruse::Orphan) v = owner;
    else if (v == sectoruse::Free) v = sectoruse::Unallocated;
    else v = sectoruse::CrossLinked;
  };
  // system: header, BAM, directory (D71: all of track 53)
  if (m_format == DiskFormat::D81) {
    for (int s = 0; s < 3; ++s) claim(40, s, sectoruse::System);
  } else {
    claim(18, 0, sectoruse::System);
    if (m_format == DiskFormat::D71)
      for (int s = 0; s < sectorsOn(53); ++s) claim(53, s, sectoruse::System);
  }
  for (auto [t, s] : dirChain()) claim(t, s, sectoruse::System);
  for (const auto& e : directory())
    if (e.closed)
      for (auto [t, s] : fileSectors(e)) claim(t, s, e.index);
  return map;
}

std::vector<DiskProblem> CbmDisk::validate(bool repair) {
  std::vector<DiskProblem> problems;
  const auto dir = directory();
  for (const auto& e : dir) {
    const std::string name = "\"" + petsciiNameToAscii(e.name) + "\"";
    if (!e.closed) {
      problems.push_back({name + " was never closed (a splat file)", e.track, e.sector});
      continue;
    }
    // the chain must end inside the disk and without a loop
    std::set<std::pair<int, int>> visited;
    int t = e.track, s = e.sector, count = 0;
    while (t != 0) {
      if (!sector(t, s)) {
        problems.push_back(
            {name + " links to track " + std::to_string(t) + " sector " + std::to_string(s) + ", which is not on the disk", t,
             s});
        break;
      }
      if (!visited.insert({t, s}).second) {
        problems.push_back({name + " has a loop in its chain", t, s});
        break;
      }
      ++count;
      const std::uint8_t* sec = sector(t, s);
      t = sec[0];
      s = sec[1];
    }
    if (e.type == CbmFileType::REL) {
      const auto rel = relLayout(e);
      const std::size_t used = count + rel->sideSectors.size() + (rel->superSideSector ? 1 : 0);
      if (rel->recordLength == 0) problems.push_back({name + " has no record length", e.track, e.sector});
      if (rel->sideSectors.empty()) problems.push_back({name + " has no side sectors", e.track, e.sector});
      else if (rel->indexed != rel->dataBlocks)
        problems.push_back({name + ": the side sectors don't list its data blocks", e.sideTrack, e.sideSector});
      if (used != e.blocks)
        problems.push_back({name + " uses " + std::to_string(used) + " blocks, the directory says " + std::to_string(e.blocks),
                            e.track, e.sector});
    } else if (count != e.blocks)
      problems.push_back({name + " uses " + std::to_string(count) + " blocks, the directory says " + std::to_string(e.blocks),
                          e.track, e.sector});
  }
  const auto map = sectorMap();
  int orphans = 0;
  for (int t = 1; t <= m_tracks; ++t)
    for (int s = 0; s < sectorsOn(t); ++s) {
      const int v = map[static_cast<std::size_t>(t - 1)][static_cast<std::size_t>(s)];
      if (v == sectoruse::Orphan) ++orphans;
      else if (v == sectoruse::Unallocated)
        problems.push_back(
            {"track " + std::to_string(t) + " sector " + std::to_string(s) + " is in use but free in the BAM", t, s});
      else if (v == sectoruse::CrossLinked)
        problems.push_back(
            {"track " + std::to_string(t) + " sector " + std::to_string(s) + " is used twice (cross-linked)", t, s});
    }
  if (orphans) problems.push_back({std::to_string(orphans) + " block(s) are allocated in the BAM but used by no file", 0, 0});
  if (repair) {
    for (const auto& e : dir)
      if (!e.closed) entryBytes(e)[2] = 0;  // the drive deletes splat files
    formatBam();
    for (auto [t, s] : dirChain()) setSectorUsed(t, s, true);
    for (const auto& e : directory())
      for (auto [t, s] : fileSectors(e)) setSectorUsed(t, s, true);
  }
  return problems;
}

std::optional<CbmDisk> makeDisk(DiskFormat format, const std::string& diskName, const std::string& diskId,
                                const std::vector<DiskFile>& files, std::string* error) {
  CbmDisk d = CbmDisk::create(format, diskName, diskId);
  for (const auto& f : files) {
    std::string name = f.name;
    CbmFileType type = CbmFileType::PRG;
    if (name.size() > 2 && name[name.size() - 2] == ',') {
      const char t = static_cast<char>(std::tolower(static_cast<unsigned char>(name.back())));
      type = t == 's' ? CbmFileType::SEQ : t == 'u' ? CbmFileType::USR : CbmFileType::PRG;
      name.resize(name.size() - 2);
    }
    std::string why;
    if (!d.writeFile(name, f.contents, type, &why)) {
      if (error) *error = "\"" + name + "\": " + why;
      return std::nullopt;
    }
  }
  return d;
}

std::string diskNameForFile(const std::string& path) {
  std::string base = path.substr(path.find_last_of("/\\") == std::string::npos ? 0 : path.find_last_of("/\\") + 1);
  if (auto dot = base.find_last_of('.'); dot != std::string::npos && dot > 0) base.resize(dot);
  std::string out;
  for (char c : base) {
    out += static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    if (out.size() == 16) break;
  }
  return out;
}

DiskFormat diskFormatForPath(const std::string& path) {
  std::string ext = path.size() >= 4 ? path.substr(path.size() - 4) : "";
  for (auto& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  return ext == ".d81" ? DiskFormat::D81 : ext == ".d71" ? DiskFormat::D71 : DiskFormat::D64;
}

}  // namespace c64
