// The GIF writer, read back with a small decoder written from the GIF89a specification.

#include "c64core/Gif.hpp"

#include <gtest/gtest.h>

#include <map>

namespace {

struct Decoded {
  int width = 0, height = 0;
  std::vector<std::uint32_t> palette;
  std::vector<std::vector<std::uint8_t>> frames;
  std::vector<int> delays;
  bool loops = false;
};

std::vector<std::uint8_t> unlzw(const std::vector<std::uint8_t>& data, int minCodeSize, size_t count) {
  const int clear = 1 << minCodeSize, end = clear + 1;
  std::vector<std::vector<std::uint8_t>> table;
  auto reset = [&] {
    table.clear();
    for (int i = 0; i < clear; ++i) table.push_back({static_cast<std::uint8_t>(i)});
    table.push_back({});
    table.push_back({});
  };
  reset();
  int width = minCodeSize + 1;
  size_t bitPos = 0;
  std::vector<std::uint8_t> out;
  int prev = -1;
  while (true) {
    if ((bitPos + static_cast<size_t>(width)) > data.size() * 8) break;
    int code = 0;
    for (int i = 0; i < width; ++i, ++bitPos)
      if (data[bitPos / 8] & (1 << (bitPos % 8))) code |= 1 << i;
    if (code == clear) {
      reset();
      width = minCodeSize + 1;
      prev = -1;
      continue;
    }
    if (code == end) break;
    std::vector<std::uint8_t> entry;
    if (code < static_cast<int>(table.size())) {
      entry = table[static_cast<size_t>(code)];
      if (prev >= 0 && table.size() < 4096) {
        auto e = table[static_cast<size_t>(prev)];
        e.push_back(entry[0]);
        table.push_back(e);
      }
    } else {
      EXPECT_GE(prev, 0);
      entry = table[static_cast<size_t>(prev)];
      entry.push_back(entry[0]);
      table.push_back(entry);
    }
    out.insert(out.end(), entry.begin(), entry.end());
    prev = code;
    if (static_cast<int>(table.size()) == (1 << width) && width < 12) ++width;
  }
  EXPECT_EQ(out.size(), count);
  return out;
}

Decoded decode(const std::vector<std::uint8_t>& f) {
  Decoded d;
  EXPECT_EQ(std::string(f.begin(), f.begin() + 6), "GIF89a");
  d.width = f[6] | (f[7] << 8);
  d.height = f[8] | (f[9] << 8);
  const int bits = (f[10] & 7) + 1;
  size_t pos = 13;
  for (int i = 0; i < (1 << bits); ++i, pos += 3) d.palette.push_back((f[pos] << 16) | (f[pos + 1] << 8) | f[pos + 2]);
  int delay = 0;
  while (pos < f.size()) {
    const auto b = f[pos++];
    if (b == 0x3b) break;
    if (b == 0x21) {
      const auto label = f[pos++];
      if (label == 0xf9) delay = f[pos + 2] | (f[pos + 3] << 8);
      if (label == 0xff &&
          std::string(f.begin() + static_cast<long>(pos) + 1, f.begin() + static_cast<long>(pos) + 12) == "NETSCAPE2.0")
        d.loops = true;
      while (f[pos]) pos += f[pos] + 1u;
      ++pos;
    } else if (b == 0x2c) {
      pos += 9;
      const int mcs = f[pos++];
      std::vector<std::uint8_t> data;
      while (f[pos]) {
        data.insert(data.end(), f.begin() + static_cast<long>(pos) + 1, f.begin() + static_cast<long>(pos) + 1 + f[pos]);
        pos += f[pos] + 1u;
      }
      ++pos;
      d.frames.push_back(unlzw(data, mcs, static_cast<size_t>(d.width * d.height)));
      d.delays.push_back(delay);
    } else {
      ADD_FAILURE() << "unexpected block " << int(b);
      break;
    }
  }
  return d;
}

}  // namespace

TEST(Gif, RoundTripsFramesPaletteDelays) {
  const int w = 96, h = 84;   // a 4x sprite
  std::vector<std::uint32_t> pal = {0x000000, 0xffffff, 0x883932, 0x67b6bd, 0x8b3f96};
  std::vector<c64::gif::Frame> frames(3);
  for (int n = 0; n < 3; ++n) {
    frames[n].delayCs = 10 * (n + 1);
    for (int i = 0; i < w * h; ++i) frames[n].pixels.push_back(static_cast<std::uint8_t>((i / (n + 3) + n) % 5));
  }
  std::string error;
  const auto file = c64::gif::encode(w, h, pal, frames, true, &error);
  ASSERT_FALSE(file.empty()) << error;
  const Decoded d = decode(file);
  EXPECT_EQ(d.width, w);
  EXPECT_EQ(d.height, h);
  EXPECT_TRUE(d.loops);
  ASSERT_EQ(d.frames.size(), 3u);
  for (int n = 0; n < 3; ++n) {
    EXPECT_EQ(d.frames[n], frames[n].pixels) << n;
    EXPECT_EQ(d.delays[n], 10 * (n + 1));
  }
  EXPECT_EQ(d.palette.size(), 8u);   // padded to a power of two
  EXPECT_EQ(d.palette[2], 0x883932u);
}

TEST(Gif, FillsTheCodeTable) {
  // noise over 256 colors: the 4096-entry table fills and is cleared several times
  const int w = 320, h = 200;
  std::vector<std::uint32_t> pal(256);
  for (int i = 0; i < 256; ++i) pal[i] = static_cast<std::uint32_t>(i * 0x010101);
  c64::gif::Frame f;
  std::uint32_t x = 12345;
  for (int i = 0; i < w * h; ++i) {
    x = x * 1103515245 + 12345;
    f.pixels.push_back(static_cast<std::uint8_t>(i % 7 == 0 ? (x >> 16) : (i / 13)));
  }
  const auto file = c64::gif::encode(w, h, pal, {f});
  const Decoded d = decode(file);
  ASSERT_EQ(d.frames.size(), 1u);
  EXPECT_EQ(d.frames[0], f.pixels);
  EXPECT_FALSE(d.loops);   // one frame: no loop block
}

TEST(Gif, RefusesBadInput) {
  std::string error;
  EXPECT_TRUE(c64::gif::encode(2, 2, {}, {{{0, 0, 0, 0}, 1}}, true, &error).empty());
  EXPECT_TRUE(c64::gif::encode(2, 2, {0, 1}, {{{0, 0, 0}, 1}}, true, &error).empty());
  EXPECT_TRUE(c64::gif::encode(2, 2, {0, 1}, {{{0, 0, 0, 2}, 1}}, true, &error).empty());
  EXPECT_FALSE(error.empty());
  EXPECT_FALSE(c64::gif::encode(1, 1, {0x123456}, {{{0}, 1}}).empty());
}
