#pragma once
// A small GIF89a writer: indexed frames, one global palette, frame delays and looping.
// Enough for sprite animations and screens (at most 256 colors), with no image library.

#include <cstdint>
#include <string>
#include <vector>

namespace c64::gif {

struct Frame {
  std::vector<std::uint8_t> pixels;   // width * height palette indices
  int delayCs = 10;                   // hundredths of a second
};

// palette: 0xRRGGBB values, 1..256 of them. Returns the file; empty with *error on bad input.
std::vector<std::uint8_t> encode(int width, int height, const std::vector<std::uint32_t>& palette,
                                 const std::vector<Frame>& frames, bool loop = true, std::string* error = nullptr);

}  // namespace c64::gif
