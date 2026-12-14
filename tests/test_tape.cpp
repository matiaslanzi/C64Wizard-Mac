// Tests for TAP tape images.

#include "c64core/Tape.hpp"

#include <gtest/gtest.h>

using namespace c64;

namespace {

Bytes counting(std::size_t n, std::uint8_t start = 0) {
  Bytes b(n);
  for (std::size_t i = 0; i < n; ++i) b[i] = static_cast<std::uint8_t>(start + i * 7);
  return b;
}

std::vector<TapeProgram> sampleFiles() {
  std::vector<TapeProgram> files;
  files.push_back({asciiToPetsciiName("HELLO"), CbmFileType::PRG, 0x0801, counting(300)});
  files.push_back({asciiToPetsciiName("DATA AT C000"), CbmFileType::PRG, 0xc000, counting(1000, 3)});
  Bytes text;
  for (int i = 0; i < 400; ++i) text.push_back(static_cast<std::uint8_t>(0x41 + i % 26));
  files.push_back({asciiToPetsciiName("NOTES"), CbmFileType::SEQ, 0, text});
  return files;
}

// index of the n-th block of a kind
int blockIndex(const TapeContents& t, TapeBlock::Kind kind, int n) {
  for (int i = 0; i < static_cast<int>(t.blocks.size()); ++i)
    if (t.blocks[static_cast<std::size_t>(i)].kind == kind && n-- == 0) return i;
  return -1;
}

}  // namespace

TEST(Tape, EncodeAndDecodeRoundTrip) {
  const auto files = sampleFiles();
  const Tap tap = encodeTape(files);
  const TapeContents t = decodeTape(tap);
  ASSERT_EQ(t.files.size(), 3u);
  EXPECT_TRUE(t.standardOnly());
  EXPECT_EQ(t.unknownBlocks, 0);
  for (std::size_t i = 0; i < files.size(); ++i) {
    SCOPED_TRACE(i);
    EXPECT_EQ(t.files[i].name, files[i].name);
    EXPECT_EQ(t.files[i].type, files[i].type);
    EXPECT_EQ(t.files[i].data, files[i].data);
    EXPECT_TRUE(t.files[i].ok()) << (t.files[i].problems.empty() ? "" : t.files[i].problems[0]);
  }
  EXPECT_EQ(t.files[0].headerType, 1);   // BASIC start: relocatable
  EXPECT_EQ(t.files[1].headerType, 3);
  EXPECT_EQ(t.files[1].startAddress, 0xc000);
  EXPECT_EQ(t.files[1].endAddress, 0xc000 + 1000);
  EXPECT_EQ(t.files[2].headerType, 4);
  // every block twice, all good
  for (const auto& b : t.blocks) EXPECT_TRUE(b.ok()) << b.describe();
  const int h0 = blockIndex(t, TapeBlock::Kind::Header, 0);
  ASSERT_GE(h0, 0);
  EXPECT_FALSE(t.blocks[static_cast<std::size_t>(h0)].repeat);
  EXPECT_TRUE(t.blocks[static_cast<std::size_t>(h0) + 1].repeat);
  EXPECT_EQ(t.blocks[static_cast<std::size_t>(h0)].describe(), "Header (program) \"HELLO\" $0801-$092d, checksum ok");
  // the KERNAL's pilot: 0x6a00 shorts, then the countdown
  EXPECT_EQ(t.blocks[static_cast<std::size_t>(h0)].pulseCount, std::size_t(0x6a00 + 202 * 20 + 2));
}

TEST(Tape, FileLayoutAndVersions) {
  const Tap tap = encodeTape({sampleFiles()[0]});
  const Bytes v1 = tap.serialize();
  ASSERT_GT(v1.size(), 20u);
  EXPECT_EQ(std::string(v1.begin(), v1.begin() + 12), "C64-TAPE-RAW");
  EXPECT_EQ(v1[12], 1);
  const std::size_t size = v1[16] | (v1[17] << 8) | (v1[18] << 16) | (std::size_t(v1[19]) << 24);
  EXPECT_EQ(size, v1.size() - 20);
  EXPECT_EQ(v1[20], 0x30);   // pilot: short pulses
  // offsets point at each pulse's byte
  ASSERT_EQ(tap.offsets.size(), tap.pulses.size());
  EXPECT_EQ(tap.offsets[0], 20u);
  EXPECT_EQ(v1[tap.offsets[0x6a00]], 0x56);   // the first byte marker after the pilot
  EXPECT_EQ(v1[tap.offsets.back()], 0x00);   // the closing pause, in v1 as 0 + 3 bytes

  std::string error;
  auto parsed = Tap::parse(v1, &error);
  ASSERT_TRUE(parsed) << error;
  EXPECT_EQ(parsed->pulses, tap.pulses);
  EXPECT_EQ(parsed->offsets, tap.offsets);
  EXPECT_EQ(parsed->serialize(), v1);
  EXPECT_NEAR(parsed->seconds(), tap.seconds(), 1e-9);

  // version 0: pauses become zero bytes, the files survive
  Tap t0 = tap;
  t0.version = 0;
  auto p0 = Tap::parse(t0.serialize());
  ASSERT_TRUE(p0);
  EXPECT_EQ(p0->version, 0);
  const auto d0 = decodeTape(*p0);
  ASSERT_EQ(d0.files.size(), 1u);
  EXPECT_EQ(d0.files[0].data, sampleFiles()[0].data);

  // version 2 stores half waves
  Bytes v2 = v1;
  v2[12] = 2;
  v2.resize(20);
  for (std::size_t i = 0; i < 0x6a00 + 10 * 20 * 30; ++i) {
    const std::uint8_t b = static_cast<std::uint8_t>((tap.pulses[i] / 8) / 2);
    v2.push_back(b);
    v2.push_back(b);
  }
  const auto n2 = static_cast<std::uint32_t>(v2.size() - 20);
  v2[16] = n2 & 0xff, v2[17] = (n2 >> 8) & 0xff, v2[18] = (n2 >> 16) & 0xff, v2[19] = 0;
  auto p2 = Tap::parse(v2);
  ASSERT_TRUE(p2);
  EXPECT_EQ(p2->pulses.size(), std::size_t(0x6a00 + 10 * 20 * 30));
  EXPECT_EQ(p2->pulses[0], 0x30u * 8);

  EXPECT_FALSE(Tap::parse(Bytes(30, 0), &error));
  EXPECT_NE(error.find("C64-TAPE-RAW"), std::string::npos);
}

TEST(Tape, ChecksumErrorsAreReported) {
  Tap tap = encodeTape({sampleFiles()[1]});
  const auto clean = decodeTape(tap);
  const int data0 = blockIndex(clean, TapeBlock::Kind::Data, 0);
  const int data1 = blockIndex(clean, TapeBlock::Kind::Data, 1);
  ASSERT_GE(data0, 0);
  ASSERT_GE(data1, 0);
  // swap the two pulses of one bit in the first data copy: a 0 becomes a 1
  auto flipBit = [&](const TapeBlock& b) {
    std::size_t at = b.firstPulse;
    while (classifyPulse(tap.pulses[at]) == Pulse::Short) ++at;   // past the pilot
    at += 20 * 12 + 2;   // the first bit of payload byte 3 (after the 9 countdown bytes)
    std::swap(tap.pulses[at], tap.pulses[at + 1]);
  };
  flipBit(clean.blocks[static_cast<std::size_t>(data0)]);
  auto one = decodeTape(tap);
  ASSERT_EQ(one.files.size(), 1u);
  EXPECT_TRUE(one.files[0].ok()) << "the repeat copy is good";
  EXPECT_EQ(one.files[0].data, sampleFiles()[1].data);
  EXPECT_EQ(one.damagedBlocks, 1);
  EXPECT_FALSE(one.standardOnly());
  EXPECT_NE(one.blocks[static_cast<std::size_t>(data0)].describe().find("CHECKSUM ERROR"), std::string::npos);

  flipBit(one.blocks[static_cast<std::size_t>(data1)]);
  auto both = decodeTape(tap);
  ASSERT_EQ(both.files.size(), 1u);
  ASSERT_FALSE(both.files[0].ok());
  EXPECT_NE(both.files[0].problems[0].find("checksum"), std::string::npos);
  EXPECT_EQ(both.damagedBlocks, 2);
}

TEST(Tape, TurboBlocksAreListed) {
  Tap tap = encodeTape(sampleFiles());
  // a turbo loader's pulses between the files (pulses the KERNAL cannot read)
  std::vector<std::uint32_t> turbo;
  for (int i = 0; i < 5000; ++i) turbo.push_back(i % 3 ? 0x1a * 8 : 0x28 * 8);
  const auto clean = decodeTape(tap);
  const int pause = blockIndex(clean, TapeBlock::Kind::Pause, 0);
  ASSERT_GE(pause, 0);
  const std::size_t at = clean.blocks[static_cast<std::size_t>(pause)].firstPulse + 1;
  tap.pulses.insert(tap.pulses.begin() + static_cast<std::ptrdiff_t>(at), turbo.begin(), turbo.end());
  tap.pulses.insert(tap.pulses.begin() + static_cast<std::ptrdiff_t>(at + turbo.size()), 2000000u);
  tap.offsets.assign(tap.pulses.size(), 0);
  const auto t = decodeTape(tap);
  EXPECT_EQ(t.files.size(), 3u);
  EXPECT_EQ(t.unknownBlocks, 1);
  EXPECT_EQ(t.unknownPulses, turbo.size());
  EXPECT_FALSE(t.standardOnly());
  const int u = blockIndex(t, TapeBlock::Kind::Unknown, 0);
  ASSERT_GE(u, 0);
  EXPECT_EQ(t.blocks[static_cast<std::size_t>(u)].describe(), "Unknown block (turbo or noise), 5000 pulses");
}

TEST(Tape, Conversions) {
  T64 t64;
  t64.tapeName = "MY TAPE";
  t64.entries.push_back({asciiToPetsciiName("ONE"), CbmFileType::PRG, 0x0801, counting(50)});
  t64.entries.push_back({asciiToPetsciiName("TWO"), CbmFileType::PRG, 0x2000, counting(70)});
  const auto fromT64 = decodeTape(encodeTape(tapePrograms(t64)));
  const T64 back = tapeToT64(fromT64, "MY TAPE");
  ASSERT_EQ(back.entries.size(), 2u);
  EXPECT_EQ(back.entries[1].startAddress, 0x2000);
  EXPECT_EQ(back.entries[1].data, t64.entries[1].data);
  EXPECT_EQ(back.serialize(), t64.serialize());

  auto disk = CbmDisk::create("DISK", "01");
  Bytes prg{0x00, 0xc0};
  const Bytes body = counting(500);
  prg.insert(prg.end(), body.begin(), body.end());
  ASSERT_TRUE(disk.writeFile("CODE", prg));
  ASSERT_TRUE(disk.writeFile("TEXT", Bytes{'H', 'I'}, CbmFileType::SEQ));
  ASSERT_TRUE(disk.writeFile("JUNK", Bytes{1, 2}, CbmFileType::USR));
  const auto programs = tapePrograms(disk);
  ASSERT_EQ(programs.size(), 2u);   // USR has no tape form
  EXPECT_EQ(programs[0].loadAddress, 0xc000);
  EXPECT_EQ(programs[0].data, body);
  const auto t = decodeTape(encodeTape(programs));
  ASSERT_EQ(t.files.size(), 2u);
  EXPECT_EQ(t.files[1].type, CbmFileType::SEQ);
  EXPECT_EQ(t.files[1].data, (Bytes{'H', 'I'}));
  EXPECT_EQ(tapePrograms(t).size(), 2u);
}

TEST(Tape, PulseClasses) {
  EXPECT_EQ(classifyPulse(0x30 * 8), Pulse::Short);
  EXPECT_EQ(classifyPulse(0x2b * 8), Pulse::Short);
  EXPECT_EQ(classifyPulse(0x42 * 8), Pulse::Medium);
  EXPECT_EQ(classifyPulse(0x56 * 8), Pulse::Long);
  EXPECT_EQ(classifyPulse(0x1a * 8), Pulse::Other);
  EXPECT_EQ(classifyPulse(0x80 * 8), Pulse::Other);
}
