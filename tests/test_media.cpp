// Tests for PRG, T64 and D64 files.

#include "c64core/Media.hpp"

#include <gtest/gtest.h>

using namespace c64;

namespace {
Bytes pattern(std::size_t n, std::uint8_t seed = 1) {
  Bytes b(n);
  for (std::size_t i = 0; i < n; ++i) b[i] = static_cast<std::uint8_t>(seed + i * 7);
  return b;
}
}  // namespace

TEST(Prg, ParseAndSerialize) {
  Prg p{0xC000, {1, 2, 3}};
  Bytes file = p.serialize();
  EXPECT_EQ(file, (Bytes{0x00, 0xC0, 1, 2, 3}));
  auto back = Prg::parse(file);
  ASSERT_TRUE(back);
  EXPECT_EQ(back->loadAddress, 0xC000);
  EXPECT_EQ(back->endAddress(), 0xC003);
  EXPECT_FALSE(Prg::parse(Bytes{1}));
}

TEST(T64, RoundTrip) {
  T64 t;
  t.tapeName = "my tape";
  t.entries.push_back({asciiToPetsciiName("game"), CbmFileType::PRG, 0x0801, pattern(300)});
  t.entries.push_back({asciiToPetsciiName("data"), CbmFileType::SEQ, 0x2000, pattern(10, 5)});
  auto back = T64::parse(t.serialize());
  ASSERT_TRUE(back);
  EXPECT_EQ(back->tapeName, "MY TAPE");
  ASSERT_EQ(back->entries.size(), 2u);
  EXPECT_EQ(petsciiNameToAscii(back->entries[0].name), "GAME");
  EXPECT_EQ(back->entries[0].startAddress, 0x0801);
  EXPECT_EQ(back->entries[0].data, pattern(300));
  EXPECT_EQ(back->entries[1].fileType, CbmFileType::SEQ);
  EXPECT_EQ(back->entries[1].data, pattern(10, 5));
}

TEST(D64, FreshDiskLayout) {
  D64 d = D64::create("hello world", "ab");
  EXPECT_EQ(d.serialize().size(), D64::kSize35);
  EXPECT_EQ(d.freeBlocks(), 664);
  EXPECT_EQ(d.diskName(), "HELLO WORLD");
  EXPECT_EQ(d.diskId(), "AB");
  EXPECT_TRUE(d.directory().empty());
  EXPECT_FALSE(d.isSectorFree(18, 0));
  EXPECT_FALSE(d.isSectorFree(18, 1));
  EXPECT_TRUE(d.isSectorFree(1, 0));
}

TEST(D64, WriteReadDelete) {
  D64 d = D64::create();
  const Bytes small = Prg{0x0801, pattern(100)}.serialize();
  const Bytes big = Prg{0x1000, pattern(254 * 40 + 17)}.serialize();
  ASSERT_TRUE(d.writeFile("small", small));
  ASSERT_TRUE(d.writeFile("big", big));
  EXPECT_FALSE(d.writeFile("small", small));   // duplicate

  auto dir = d.directory();
  ASSERT_EQ(dir.size(), 2u);
  EXPECT_EQ(petsciiNameToAscii(dir[0].name), "SMALL");
  EXPECT_EQ(dir[0].blocks, 1);
  EXPECT_EQ(dir[1].blocks, 41);
  EXPECT_EQ(d.freeBlocks(), 664 - 42);

  EXPECT_EQ(d.readFile("small"), small);
  EXPECT_EQ(d.readFile("big"), big);

  // survives serialisation
  auto reloaded = D64::parse(d.serialize());
  ASSERT_TRUE(reloaded);
  EXPECT_EQ(reloaded->readFile("big"), big);

  ASSERT_TRUE(d.deleteFile("big"));
  EXPECT_EQ(d.directory().size(), 1u);
  EXPECT_EQ(d.freeBlocks(), 663);
}

TEST(D64, DirectoryGrowsPastOneSector) {
  D64 d = D64::create();
  for (int i = 0; i < 20; ++i) ASSERT_TRUE(d.writeFile("file" + std::to_string(i), Bytes{0x01, 0x08, 0x60}));
  auto dir = d.directory();
  ASSERT_EQ(dir.size(), 20u);
  EXPECT_EQ(petsciiNameToAscii(dir[19].name), "FILE19");
  EXPECT_EQ(d.freeBlocks(), 644);   // directory sectors live on track 18
}

TEST(D64, DiskFullIsRejectedCleanly) {
  D64 d = D64::create();
  std::string err;
  EXPECT_FALSE(d.writeFile("huge", pattern(254 * 700), CbmFileType::PRG, &err));
  EXPECT_EQ(err, "Disk full");
  EXPECT_EQ(d.freeBlocks(), 664);
  ASSERT_TRUE(d.writeFile("fits", pattern(254 * 664)));
  EXPECT_EQ(d.freeBlocks(), 0);
  EXPECT_EQ(d.readFile("fits"), pattern(254 * 664));
}

TEST(D64, FortyTracks) {
  D64 d = D64::create("forty", "40", 40);
  EXPECT_EQ(d.trackCount(), 40);
  EXPECT_EQ(d.serialize().size(), D64::kSize40);
  EXPECT_EQ(d.freeBlocks(), 664 + 5 * 17);
  EXPECT_EQ(d.diskName(), "FORTY");   // SpeedDOS BAM does not clobber the name
}

TEST(D64, RejectsWrongSize) {
  std::string err;
  EXPECT_FALSE(D64::parse(Bytes(1000), &err));
  EXPECT_FALSE(err.empty());
}
