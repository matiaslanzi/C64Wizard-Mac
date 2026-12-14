// A small GIF89a writer (see c64core/Gif.hpp).

#include "c64core/Gif.hpp"

#include <unordered_map>

namespace c64::gif {
namespace {

void put16(std::vector<std::uint8_t>& out, int v) {
  out.push_back(static_cast<std::uint8_t>(v & 0xff));
  out.push_back(static_cast<std::uint8_t>((v >> 8) & 0xff));
}

// Variable-width LZW codes, least significant bit first, in sub-blocks of at most 255 bytes.
struct BitWriter {
  std::vector<std::uint8_t> bytes;
  std::uint32_t acc = 0;
  int bits = 0;
  void put(int code, int width) {
    acc |= static_cast<std::uint32_t>(code) << bits;
    bits += width;
    while (bits >= 8) {
      bytes.push_back(static_cast<std::uint8_t>(acc & 0xff));
      acc >>= 8;
      bits -= 8;
    }
  }
  void flush() {
    if (bits > 0) bytes.push_back(static_cast<std::uint8_t>(acc & 0xff));
    acc = 0;
    bits = 0;
  }
};

void lzw(std::vector<std::uint8_t>& out, const std::vector<std::uint8_t>& pixels, int minCodeSize) {
  const int clear = 1 << minCodeSize;
  const int end = clear + 1;
  BitWriter w;
  std::unordered_map<std::uint32_t, int> table;   // (prefix code << 8 | byte) -> code
  int next = end + 1;
  int width = minCodeSize + 1;
  auto reset = [&] {
    table.clear();
    next = end + 1;
    width = minCodeSize + 1;
  };
  w.put(clear, width);
  int prefix = -1;
  for (std::uint8_t px : pixels) {
    if (prefix < 0) {
      prefix = px;
      continue;
    }
    const std::uint32_t key = (static_cast<std::uint32_t>(prefix) << 8) | px;
    if (auto it = table.find(key); it != table.end()) {
      prefix = it->second;
      continue;
    }
    w.put(prefix, width);
    if (next < 4096) {
      table.emplace(key, next);
      // the decoder widens when its next code reaches 1 << width
      if (next == (1 << width) && width < 12) ++width;
      ++next;
    } else {
      w.put(clear, width);
      reset();
    }
    prefix = px;
  }
  if (prefix >= 0) w.put(prefix, width);
  w.put(end, width);
  w.flush();
  out.push_back(static_cast<std::uint8_t>(minCodeSize));
  for (size_t i = 0; i < w.bytes.size(); i += 255) {
    const size_t n = std::min<size_t>(255, w.bytes.size() - i);
    out.push_back(static_cast<std::uint8_t>(n));
    out.insert(out.end(), w.bytes.begin() + static_cast<std::ptrdiff_t>(i), w.bytes.begin() + static_cast<std::ptrdiff_t>(i + n));
  }
  out.push_back(0);
}

}  // namespace

std::vector<std::uint8_t> encode(int width, int height, const std::vector<std::uint32_t>& palette,
                                 const std::vector<Frame>& frames, bool loop, std::string* error) {
  auto fail = [&](const char* why) {
    if (error) *error = why;
    return std::vector<std::uint8_t>{};
  };
  if (width <= 0 || height <= 0 || width > 65535 || height > 65535) return fail("bad image size");
  if (palette.empty() || palette.size() > 256) return fail("a GIF palette holds 1 to 256 colors");
  if (frames.empty()) return fail("no frames");
  const size_t area = static_cast<size_t>(width) * static_cast<size_t>(height);
  for (const auto& f : frames) {
    if (f.pixels.size() != area) return fail("a frame has the wrong number of pixels");
    for (auto p : f.pixels)
      if (p >= palette.size()) return fail("a pixel uses a color outside the palette");
  }
  int bits = 1;   // global color table: 2^bits entries
  while ((1u << bits) < palette.size()) ++bits;
  std::vector<std::uint8_t> out = {'G', 'I', 'F', '8', '9', 'a'};
  put16(out, width);
  put16(out, height);
  out.push_back(static_cast<std::uint8_t>(0x80 | ((bits - 1) << 4) | (bits - 1)));
  out.push_back(0);   // background color index
  out.push_back(0);   // aspect
  for (int i = 0; i < (1 << bits); ++i) {
    const std::uint32_t c = i < static_cast<int>(palette.size()) ? palette[static_cast<size_t>(i)] : 0;
    out.push_back(static_cast<std::uint8_t>(c >> 16));
    out.push_back(static_cast<std::uint8_t>(c >> 8));
    out.push_back(static_cast<std::uint8_t>(c));
  }
  if (loop && frames.size() > 1) {
    const char app[] = "NETSCAPE2.0";
    out.insert(out.end(), {0x21, 0xff, 11});
    out.insert(out.end(), app, app + 11);
    out.insert(out.end(), {3, 1, 0, 0, 0});   // loop forever
  }
  const int minCodeSize = std::max(2, bits);
  for (const auto& f : frames) {
    out.insert(out.end(), {0x21, 0xf9, 4, 0x04});   // graphic control: keep the frame
    put16(out, std::max(0, f.delayCs));
    out.push_back(0);   // no transparent color
    out.push_back(0);
    out.push_back(0x2c);   // image descriptor
    put16(out, 0);
    put16(out, 0);
    put16(out, width);
    put16(out, height);
    out.push_back(0);   // no local table, not interlaced
    lzw(out, f.pixels, minCodeSize);
  }
  out.push_back(0x3b);
  return out;
}

}  // namespace c64::gif
