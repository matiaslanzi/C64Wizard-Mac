// TAP tape images (see c64core/Tape.hpp).

#include "c64core/Tape.hpp"

#include <algorithm>
#include <cstring>

namespace c64 {

using namespace tapetiming;

namespace {
constexpr char kMagic[] = "C64-TAPE-RAW";
constexpr std::size_t kHeaderSize = 20;
constexpr std::size_t kMinPilot = 32;          // shorts that may start a block (the repeat gap has 79)
constexpr std::size_t kNone = static_cast<std::size_t>(-1);

std::string hex4(unsigned v) {
  static const char* digits = "0123456789abcdef";
  std::string s = "$";
  for (int shift = 12; shift >= 0; shift -= 4) s += digits[(v >> shift) & 0xf];
  return s;
}

Bytes trimName(const std::uint8_t* p, std::size_t n) {
  Bytes name(p, p + n);
  while (!name.empty() && (name.back() == 0x20 || name.back() == 0xa0 || name.back() == 0x00)) name.pop_back();
  return name;
}
}  // namespace

// ------------------------------------------------------------------ TAP file

std::optional<Tap> Tap::parse(const Bytes& file, std::string* error) {
  auto fail = [&](const char* why) -> std::optional<Tap> {
    if (error) *error = why;
    return std::nullopt;
  };
  if (file.size() < kHeaderSize || std::memcmp(file.data(), kMagic, 12) != 0)
    return fail("not a TAP file (no C64-TAPE-RAW signature)");
  Tap t;
  t.version = file[12];
  t.machine = file[13];
  t.video = file[14];
  if (t.version > 2) return fail("unknown TAP version");
  std::size_t size = file[16] | (file[17] << 8) | (file[18] << 16) | (std::size_t(file[19]) << 24);
  size = std::min(size, file.size() - kHeaderSize);   // a cut-off tape plays what is there
  const std::size_t end = kHeaderSize + size;
  std::vector<std::uint32_t> raw, rawOffsets;
  raw.reserve(size);
  rawOffsets.reserve(size);
  for (std::size_t i = kHeaderSize; i < end;) {
    const auto at = static_cast<std::uint32_t>(i);
    const std::uint8_t b = file[i++];
    if (b != 0) {
      raw.push_back(b * 8u);
      rawOffsets.push_back(at);
    } else if (t.version == 0) {   // silence: merge a run of zeros
      std::uint32_t count = 1;
      while (i < end && file[i] == 0) ++i, ++count;
      raw.push_back(std::max<std::uint32_t>(count * 2048u, kPause));
      rawOffsets.push_back(at);
    } else {
      if (i + 3 > end) break;
      raw.push_back(file[i] | (file[i + 1] << 8) | (std::uint32_t(file[i + 2]) << 16));
      rawOffsets.push_back(at);
      i += 3;
    }
  }
  if (t.version == 2) {   // half waves: two make one pulse
    for (std::size_t i = 0; i + 1 < raw.size(); i += 2) {
      t.pulses.push_back(raw[i] + raw[i + 1]);
      t.offsets.push_back(rawOffsets[i]);
    }
  } else {
    t.pulses = std::move(raw);
    t.offsets = std::move(rawOffsets);
  }
  return t;
}

Bytes Tap::serialize() const {
  Bytes out(kMagic, kMagic + 12);
  const int v = version == 0 ? 0 : 1;
  out.push_back(static_cast<std::uint8_t>(v));
  out.push_back(static_cast<std::uint8_t>(machine));
  out.push_back(static_cast<std::uint8_t>(video));
  out.push_back(0);
  out.resize(kHeaderSize);
  for (std::uint32_t c : pulses) {
    const std::uint32_t units = (c + 4) / 8;
    if (units >= 1 && units <= 255) {
      out.push_back(static_cast<std::uint8_t>(units));
    } else if (units == 0) {
      out.push_back(1);
    } else if (v == 0) {
      for (std::uint32_t left = c; left > 0; left = left > 2048 ? left - 2048 : 0) out.push_back(0);
    } else {
      for (std::uint32_t left = c; left > 0;) {
        const std::uint32_t part = std::min<std::uint32_t>(left, 0xffffff);
        out.push_back(0);
        out.push_back(part & 0xff);
        out.push_back((part >> 8) & 0xff);
        out.push_back((part >> 16) & 0xff);
        left -= part;
      }
    }
  }
  const auto size = static_cast<std::uint32_t>(out.size() - kHeaderSize);
  out[16] = size & 0xff;
  out[17] = (size >> 8) & 0xff;
  out[18] = (size >> 16) & 0xff;
  out[19] = (size >> 24) & 0xff;
  return out;
}

double Tap::seconds() const {
  std::uint64_t total = 0;
  for (auto c : pulses) total += c;
  return double(total) / kPalClock;
}

Pulse classifyPulse(std::uint32_t c) {
  if (c >= 0x24 * 8 && c < 0x37 * 8) return Pulse::Short;
  if (c >= 0x37 * 8 && c < 0x4a * 8) return Pulse::Medium;
  if (c >= 0x4a * 8 && c < 0x64 * 8) return Pulse::Long;
  return Pulse::Other;
}

std::string TapeBlock::describe() const {
  switch (kind) {
    case Kind::Pause:
      return "Pause, " + std::to_string((cycles * 1000 + kPalClock / 2) / kPalClock) + " ms";
    case Kind::Unknown:
      return "Unknown block (turbo or noise), " + std::to_string(pulseCount) + " pulses";
    default:
      break;
  }
  std::string s;
  if (kind == Kind::Header && payload.size() >= 21) {
    static const char* types[] = {"?", "program", "?", "program", "data file", "end of tape"};
    const std::uint8_t t = payload[0];
    s = std::string("Header (") + (t <= 5 ? types[t] : "?") + ")";
    if (t != 5) {
      s += " \"" + petsciiNameToAscii(trimName(payload.data() + 5, 16)) + "\"";
      if (t == 1 || t == 3) s += " " + hex4(payload[1] | (payload[2] << 8)) + "-" + hex4(payload[3] | (payload[4] << 8));
    }
  } else {
    s = "Data, " + std::to_string(payload.size()) + " bytes";
  }
  if (repeat) s += " (repeat)";
  if (!complete) s += ", broken off";
  else if (!checksumOk) s += ", CHECKSUM ERROR";
  else if (parityErrors) s += ", " + std::to_string(parityErrors) + " parity error(s)";
  else s += ", checksum ok";
  return s;
}

// ------------------------------------------------------------------ decoding

namespace {

// Reads KERNAL bytes from pulse `pos` on. Returns false if they do not start with a countdown.
bool readCbmBlock(const std::vector<Pulse>& k, std::size_t pos, TapeBlock& b, std::size_t& end) {
  const std::size_t n = k.size();
  Bytes bytes;
  int parity = 0;
  bool complete = true;
  for (;;) {
    if (pos + 1 < n && k[pos] == Pulse::Long && k[pos + 1] == Pulse::Short) {   // end of data
      pos += 2;
      break;
    }
    if (!(pos + 1 < n && k[pos] == Pulse::Long && k[pos + 1] == Pulse::Medium)) break;   // runs into the trailer
    if (pos + 20 > n) {
      complete = false;
      break;
    }
    unsigned value = 0, ones = 0;
    bool bad = false;
    for (int bit = 0; bit < 9 && !bad; ++bit) {
      const Pulse a = k[pos + 2 + 2 * bit], c = k[pos + 3 + 2 * bit];
      unsigned v;
      if (a == Pulse::Short && c == Pulse::Medium) v = 0;
      else if (a == Pulse::Medium && c == Pulse::Short) v = 1;
      else {
        bad = true;
        break;
      }
      ones += v;
      if (bit < 8) value |= v << bit;
    }
    if (bad) {
      complete = false;
      break;
    }
    if ((ones & 1) == 0) ++parity;   // data bits plus check bit have odd parity
    bytes.push_back(static_cast<std::uint8_t>(value));
    pos += 20;
  }
  if (bytes.size() < 10) return false;
  const bool first = bytes[0] == 0x89, second = bytes[0] == 0x09;
  if (!first && !second) return false;
  for (int i = 0; i < 9; ++i)
    if (bytes[static_cast<std::size_t>(i)] != (first ? 0x89 : 0x09) - i) return false;
  b.repeat = second;
  b.payload.assign(bytes.begin() + 9, bytes.end() - 1);
  b.checksum = bytes.back();
  std::uint8_t x = 0;
  for (auto v : b.payload) x ^= v;
  b.checksumOk = x == b.checksum;
  b.parityErrors = parity;
  b.complete = complete;
  b.kind = TapeBlock::Kind::Data;   // decided with its neighbours
  end = pos;
  return true;
}

}  // namespace

TapeContents decodeTape(const Tap& tap) {
  const auto& p = tap.pulses;
  const std::size_t n = p.size();
  std::vector<Pulse> k(n);
  for (std::size_t i = 0; i < n; ++i) k[i] = classifyPulse(p[i]);

  TapeContents out;
  auto finish = [&](TapeBlock& b) {
    b.fileOffset = b.firstPulse < tap.offsets.size() ? tap.offsets[b.firstPulse] : 0;
    b.cycles = 0;
    for (std::size_t i = b.firstPulse; i < b.firstPulse + b.pulseCount; ++i) b.cycles += p[i];
    out.blocks.push_back(std::move(b));
  };
  std::size_t unknownStart = kNone;
  auto flushUnknown = [&](std::size_t end) {
    if (unknownStart == kNone) return;
    TapeBlock b;
    b.kind = TapeBlock::Kind::Unknown;
    b.firstPulse = unknownStart;
    b.pulseCount = end - unknownStart;
    unknownStart = kNone;
    finish(b);
  };
  auto lastIsCbmEndingAt = [&](std::size_t i) {
    if (unknownStart != kNone || out.blocks.empty()) return false;
    const auto& b = out.blocks.back();
    return (b.kind == TapeBlock::Kind::Header || b.kind == TapeBlock::Kind::Data) && b.firstPulse + b.pulseCount == i;
  };

  std::size_t i = 0;
  while (i < n) {
    if (p[i] >= kPause) {
      flushUnknown(i);
      std::size_t j = i;
      while (j < n && p[j] >= kPause) ++j;
      TapeBlock b;
      b.kind = TapeBlock::Kind::Pause;
      b.firstPulse = i;
      b.pulseCount = j - i;
      finish(b);
      i = j;
      continue;
    }
    if (k[i] == Pulse::Short) {
      std::size_t j = i;
      while (j < n && k[j] == Pulse::Short) ++j;
      TapeBlock b;
      std::size_t end = 0;
      if (j - i >= kMinPilot && readCbmBlock(k, j, b, end)) {
        flushUnknown(i);
        b.firstPulse = i;
        b.pulseCount = end - i;
        finish(b);
        i = end;
        continue;
      }
      if (lastIsCbmEndingAt(i)) {   // the trailer after a block
        auto& last = out.blocks.back();
        for (std::size_t q = i; q < j; ++q) last.cycles += p[q];
        last.pulseCount += j - i;
      } else if (unknownStart == kNone) {
        unknownStart = i;
      }
      i = j;
      continue;
    }
    if (unknownStart == kNone) unknownStart = i;
    ++i;
  }
  flushUnknown(n);

  // pair each block with its repeat, then read headers and data
  struct Group {
    int first = -1, second = -1;
    const Bytes* payload = nullptr;
    bool ok = false;
  };
  std::vector<Group> groups;
  for (int b = 0; b < static_cast<int>(out.blocks.size()); ++b) {
    auto& blk = out.blocks[static_cast<std::size_t>(b)];
    if (blk.kind == TapeBlock::Kind::Unknown) ++out.unknownBlocks, out.unknownPulses += blk.pulseCount;
    if (blk.kind != TapeBlock::Kind::Data) continue;
    if (!blk.ok()) ++out.damagedBlocks;
    if (blk.repeat && !groups.empty() && groups.back().second < 0 && groups.back().first >= 0) {
      const auto& prev = out.blocks[static_cast<std::size_t>(groups.back().first)];
      bool adjacent = true;
      for (int q = groups.back().first + 1; q < b; ++q)
        if (out.blocks[static_cast<std::size_t>(q)].kind != TapeBlock::Kind::Pause) adjacent = false;
      if (adjacent && prev.payload.size() == blk.payload.size()) {
        groups.back().second = b;
        continue;
      }
    }
    Group g;
    (blk.repeat ? g.second : g.first) = b;
    groups.push_back(g);
  }
  for (auto& g : groups) {
    const TapeBlock* a = g.first >= 0 ? &out.blocks[static_cast<std::size_t>(g.first)] : nullptr;
    const TapeBlock* c = g.second >= 0 ? &out.blocks[static_cast<std::size_t>(g.second)] : nullptr;
    if (a && a->ok()) g.payload = &a->payload, g.ok = true;
    else if (c && c->ok()) g.payload = &c->payload, g.ok = true;
    else g.payload = a ? &a->payload : &c->payload;
  }

  auto setKind = [&](const Group& g, TapeBlock::Kind kind) {
    if (g.first >= 0) out.blocks[static_cast<std::size_t>(g.first)].kind = kind;
    if (g.second >= 0) out.blocks[static_cast<std::size_t>(g.second)].kind = kind;
  };
  auto firstIndex = [](const Group& g) { return g.first >= 0 ? g.first : g.second; };
  bool expectData = false, seqOpen = false;
  for (const auto& g : groups) {
    const Bytes& pl = *g.payload;
    if (expectData) {
      auto& f = out.files.back();
      f.dataBlock = firstIndex(g);
      f.data = pl;
      if (!g.ok) f.problems.push_back("checksum error in both copies of the data");
      if (f.data.size() != std::size_t(std::uint16_t(f.endAddress - f.startAddress)))
        f.problems.push_back("the data is " + std::to_string(f.data.size()) + " bytes, the header says " +
                             std::to_string(std::uint16_t(f.endAddress - f.startAddress)));
      expectData = false;
      continue;
    }
    if (seqOpen && pl.size() == 192 && pl[0] == 2) {
      auto& f = out.files.back();
      if (f.dataBlock < 0) f.dataBlock = firstIndex(g);
      f.data.insert(f.data.end(), pl.begin() + 1, pl.end());
      if (!g.ok) f.problems.push_back("checksum error in both copies of a data block");
      continue;
    }
    if (seqOpen) {   // a data file ends at its first zero byte
      auto& d = out.files.back().data;
      while (!d.empty() && d.back() == 0) d.pop_back();
    }
    seqOpen = false;
    if (pl.size() == 192 && pl[0] >= 1 && pl[0] <= 5 && pl[0] != 2) {
      setKind(g, TapeBlock::Kind::Header);
      if (pl[0] == 5) continue;   // end-of-tape marker
      TapeFile f;
      f.headerType = pl[0];
      f.type = pl[0] == 4 ? CbmFileType::SEQ : CbmFileType::PRG;
      f.startAddress = static_cast<std::uint16_t>(pl[1] | (pl[2] << 8));
      f.endAddress = static_cast<std::uint16_t>(pl[3] | (pl[4] << 8));
      f.name = trimName(pl.data() + 5, 16);
      f.headerBlock = firstIndex(g);
      if (!g.ok) f.problems.push_back("checksum error in both copies of the header");
      out.files.push_back(std::move(f));
      if (pl[0] == 4) seqOpen = true;
      else expectData = true;
    }
  }
  if (seqOpen) {
    auto& d = out.files.back().data;
    while (!d.empty() && d.back() == 0) d.pop_back();
  }
  if (expectData) out.files.back().problems.push_back("the data block is missing");
  return out;
}

// ------------------------------------------------------------------ encoding

namespace {
struct Writer {
  std::vector<std::uint32_t> pulses;
  void shorts(int n) { pulses.insert(pulses.end(), static_cast<std::size_t>(n), kShort); }
  void bit(bool one) {
    pulses.push_back(one ? kMedium : kShort);
    pulses.push_back(one ? kShort : kMedium);
  }
  void byte(std::uint8_t v) {
    pulses.push_back(kLong);
    pulses.push_back(kMedium);
    bool check = true;
    for (int b = 0; b < 8; ++b) {
      const bool one = (v >> b) & 1;
      bit(one);
      check ^= one;
    }
    bit(check);
  }
  void copy(const Bytes& payload, std::uint8_t countdown) {
    for (int i = 0; i < 9; ++i) byte(static_cast<std::uint8_t>(countdown - i));
    std::uint8_t x = 0;
    for (auto v : payload) byte(v), x ^= v;
    byte(x);
    pulses.push_back(kLong);   // end of data
    pulses.push_back(kShort);
  }
  void block(const Bytes& payload, int pilot) {
    shorts(pilot);
    copy(payload, 0x89);
    shorts(kRepeatGap);
    copy(payload, 0x09);
    shorts(kTrailer);
  }
  void pause(double seconds) { pulses.push_back(static_cast<std::uint32_t>(seconds * kPalClock)); }
};

Bytes headerBlock(std::uint8_t type, std::uint16_t start, std::uint16_t end, const Bytes& name) {
  Bytes h(192, 0x20);
  h[0] = type;
  h[1] = start & 0xff;
  h[2] = start >> 8;
  h[3] = end & 0xff;
  h[4] = end >> 8;
  for (std::size_t i = 0; i < 16 && i < name.size(); ++i) h[5 + i] = name[i];
  return h;
}
}  // namespace

Tap encodeTape(const std::vector<TapeProgram>& files, int version) {
  Writer w;
  bool firstFile = true;
  for (const auto& f : files) {
    if (!firstFile) w.pause(1.0);
    firstFile = false;
    if (f.type == CbmFileType::SEQ) {
      w.block(headerBlock(4, 0x033c, 0x03fc, f.name), kHeaderPilot);
      for (std::size_t at = 0; at < f.data.size() || at == 0; at += 191) {
        Bytes b(192, 0);
        b[0] = 2;
        for (std::size_t i = 0; i < 191 && at + i < f.data.size(); ++i) b[1 + i] = f.data[at + i];
        w.block(b, kDataPilot);
        if (f.data.empty()) break;
      }
      continue;
    }
    const auto end = static_cast<std::uint16_t>(f.loadAddress + f.data.size());
    w.block(headerBlock(f.loadAddress == 0x0801 ? 1 : 3, f.loadAddress, end, f.name), kHeaderPilot);
    w.block(f.data, kDataPilot);
  }
  w.pause(0.5);
  Tap t;
  t.version = version == 0 ? 0 : 1;
  t.pulses = std::move(w.pulses);
  // offsets as serialize() lays the pulses out
  std::uint32_t at = 20;
  t.offsets.reserve(t.pulses.size());
  for (auto c : t.pulses) {
    t.offsets.push_back(at);
    const std::uint32_t units = (c + 4) / 8;
    if (units <= 255) at += 1;
    else if (t.version == 0) at += (c + 2047) / 2048;
    else at += 4 * ((c + 0xfffffe) / 0xffffff);
  }
  return t;
}

// ------------------------------------------------------------------ conversions

std::vector<TapeProgram> tapePrograms(const T64& t64) {
  std::vector<TapeProgram> out;
  for (const auto& e : t64.entries) {
    if (e.fileType != CbmFileType::PRG && e.fileType != CbmFileType::SEQ) continue;
    out.push_back({e.name, e.fileType, e.startAddress, e.data});
  }
  return out;
}

std::vector<TapeProgram> tapePrograms(const CbmDisk& disk) {
  std::vector<TapeProgram> out;
  for (const auto& e : disk.directory()) {
    if (e.type != CbmFileType::PRG && e.type != CbmFileType::SEQ) continue;
    auto data = disk.readFile(e);
    if (!data) continue;
    TapeProgram p;
    p.name = e.name;
    p.type = e.type;
    if (e.type == CbmFileType::PRG) {
      if (data->size() < 2) continue;
      p.loadAddress = static_cast<std::uint16_t>((*data)[0] | ((*data)[1] << 8));
      p.data.assign(data->begin() + 2, data->end());
    } else {
      p.data = *data;
    }
    out.push_back(std::move(p));
  }
  return out;
}

std::vector<TapeProgram> tapePrograms(const TapeContents& tape) {
  std::vector<TapeProgram> out;
  for (const auto& f : tape.files) out.push_back({f.name, f.type, f.startAddress, f.data});
  return out;
}

T64 tapeToT64(const TapeContents& tape, const std::string& tapeName) {
  T64 t;
  t.tapeName = tapeName;
  for (const auto& f : tape.files) {
    T64Entry e;
    e.name = f.name;
    e.fileType = f.type;
    e.startAddress = f.startAddress;
    e.data = f.data;
    t.entries.push_back(std::move(e));
  }
  return t;
}

}  // namespace c64
