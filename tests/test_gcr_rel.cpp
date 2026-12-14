// G64 images (GCR encode / decode, sector status, c1541's own G64s) and REL files (side
// sectors on D64 / D71 / D81, validate), cross-checked against VICE's c1541 when installed.

#include "c64core/Gcr.hpp"
#include "c64core/Media.hpp"

#include <gtest/gtest.h>

#include <array>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <random>

namespace fs = std::filesystem;
using namespace c64;

namespace {

Bytes pattern(std::size_t n, std::uint32_t seed = 1) {
  std::mt19937 rng(seed);
  Bytes b(n);
  for (auto& v : b) v = static_cast<std::uint8_t>(rng());
  return b;
}

std::string c1541() {
  const char* custom = std::getenv("C64W_C1541");
  const std::string path = custom ? custom : "/Applications/vice-arm64-gtk3-3.10/bin/c1541";
  return fs::exists(path) ? path : std::string();
}

std::string run(const std::string& command) {
  std::string out;
  if (FILE* p = popen((command + " 2>&1").c_str(), "r")) {
    std::array<char, 512> buf{};
    while (fgets(buf.data(), static_cast<int>(buf.size()), p)) out += buf.data();
    pclose(p);
  }
  return out;
}

std::string quote(const fs::path& p) { return "'" + p.string() + "'"; }

struct TempDir {
  fs::path path;
  TempDir() {
    path = fs::temp_directory_path() / ("c64w-gcr-" + std::to_string(std::random_device{}()));
    fs::create_directories(path);
  }
  ~TempDir() {
    std::error_code ec;
    fs::remove_all(path, ec);
  }
};

CbmDisk sampleDisk(int tracks = 35) {
  CbmDisk d = CbmDisk::create("gcr test", "ab", tracks);
  EXPECT_TRUE(d.writeFile("prog", pattern(9000, 1)));
  EXPECT_TRUE(d.writeFile("text", pattern(300, 2), CbmFileType::SEQ));
  return d;
}

// a bit flipped inside the GCR data block of a sector (as encodeG64 lays out a zone 3 track)
void damageData(G64& g, int track, int sector) {
  Bytes& t = g.tracks[static_cast<std::size_t>(2 * (track - 1))];
  const std::size_t sectorSize = 5 + 10 + 9 + 5 + 325 + 8;
  const auto at = t.begin() + static_cast<std::ptrdiff_t>(static_cast<std::size_t>(sector) * sectorSize + 5 + 10 + 9 + 5);
  Bytes block = *gcr::decode(Bytes(at, at + 325));
  block[100] ^= 0x5a;   // a data byte changes, the checksum stays: still valid GCR
  const Bytes code = gcr::encode(block);
  std::copy(code.begin(), code.end(), at);
}

}  // namespace

// ---------------------------------------------------------------------- GCR

TEST(Gcr, NibbleCodes) {
  // the start of a header as c1541 writes it: $08, checksum, sector 0, track 1
  const auto head = gcr::decode({0x52, 0x54, 0xb5, 0x29, 0x4b});
  ASSERT_TRUE(head);
  EXPECT_EQ((*head)[0], 0x08);
  EXPECT_EQ((*head)[2], 0x00);
  EXPECT_EQ((*head)[3], 0x01);
  EXPECT_EQ(gcr::encode(*head), (Bytes{0x52, 0x54, 0xb5, 0x29, 0x4b}));
  const Bytes plain = pattern(256 + 4, 3);
  const Bytes code = gcr::encode(plain);
  EXPECT_EQ(code.size(), plain.size() / 4 * 5);
  EXPECT_EQ(gcr::decode(code), plain);
  EXPECT_FALSE(gcr::decode(Bytes{0x00, 0x00, 0x00, 0x00, 0x00}));   // 00000 is no GCR code
  EXPECT_EQ(gcr::sectorsOn(17), 21);
  EXPECT_EQ(gcr::sectorsOn(18), 19);
  EXPECT_EQ(gcr::standardLength(30), 6666);
  EXPECT_EQ(gcr::standardZone(31), 0);
}

TEST(Gcr, EncodeDecodeRoundTrip) {
  for (int tracks : {35, 40}) {
    SCOPED_TRACE(tracks);
    const CbmDisk d = sampleDisk(tracks);
    auto g = encodeG64(d);
    ASSERT_TRUE(g);
    EXPECT_EQ(g->tracks[0].size(), 7692u);
    EXPECT_EQ(g->tracks[2 * 17].size(), 7142u);
    EXPECT_TRUE(g->tracks[1].empty());   // no half tracks
    const Bytes file = g->serialize();
    EXPECT_EQ(file.size(), 0x2acu + static_cast<std::size_t>(tracks) * 7930);
    auto parsed = G64::parse(file);
    ASSERT_TRUE(parsed);
    const auto c = decodeG64(*parsed);
    EXPECT_TRUE(c.standard()) << (c.problems.empty() ? "" : c.problems[0]);
    ASSERT_TRUE(c.disk);
    EXPECT_EQ(c.disk->trackCount(), tracks);
    EXPECT_EQ(c.disk->serialize(), d.serialize());
    EXPECT_EQ(c.diskId, (Bytes{'A', 'B'}));
    EXPECT_EQ(c.status.size(), static_cast<std::size_t>(tracks));
    EXPECT_EQ(c.tracks.size(), static_cast<std::size_t>(tracks));
  }
  CbmDisk d81 = CbmDisk::create(DiskFormat::D81, "x", "y");
  std::string error;
  EXPECT_FALSE(encodeG64(d81, &error));
  EXPECT_NE(error.find("D64"), std::string::npos);
}

TEST(Gcr, DamagedSectorsAndProtection) {
  const CbmDisk d = sampleDisk();
  auto g = *encodeG64(d);
  damageData(g, 17, 3);
  // track 20: header of sector 5 gone (its sync overwritten)
  {
    Bytes& t = g.tracks[2 * 19];
    const std::size_t sectorSize = 5 + 10 + 9 + 5 + 325 + 17;
    for (std::size_t i = 0; i < 5; ++i) t[5 * sectorSize + i] = 0x55;
  }
  // a half track with data, and an odd track 36
  g.tracks[2 * 9 + 1] = g.tracks[2 * 9];
  g.tracks[2 * 35] = Bytes(5000, 0x55);
  g.speeds[2 * 35] = 3;
  const auto c = decodeG64(*G64::parse(g.serialize()));
  EXPECT_FALSE(c.standard());
  EXPECT_EQ(c.status[16][3], GcrStatus::DataChecksum);
  EXPECT_EQ(c.status[19][5], GcrStatus::Missing);
  EXPECT_EQ(c.status[16][2], GcrStatus::Ok);
  EXPECT_EQ(c.badSectors, 2);
  EXPECT_EQ(c.halfTracks, 1);
  EXPECT_EQ(c.nonStandardTracks, 1);   // track 36: no sectors, but speed zone 3
  ASSERT_TRUE(c.disk);
  EXPECT_EQ(c.disk->serialize().size(), CbmDisk::kSize35Err);   // the errors are kept in the D64
  EXPECT_EQ(c.disk->serialize()[CbmDisk::kSize35 + 16 * 21 + 3], 0x05);   // 23 READ ERROR
  // the files are still there (the damaged sectors are not theirs or are listed as errors)
  EXPECT_TRUE(c.disk->find("PROG"));
  bool mentionsHalf = false;
  for (const auto& p : c.problems) mentionsHalf = mentionsHalf || p.find("half track") != std::string::npos;
  EXPECT_TRUE(mentionsHalf);
}

TEST(GcrC1541, C1541G64sDecodeAndOurG64sMatchC1541) {
  const std::string tool = c1541();
  if (tool.empty()) GTEST_SKIP() << "c1541 not found (set C64W_C1541)";
  TempDir tmp;
  const fs::path prg = tmp.path / "p.prg", seq = tmp.path / "s.seq";
  ASSERT_TRUE(writeFile(prg.string(), pattern(7000, 5)));
  ASSERT_TRUE(writeFile(seq.string(), pattern(222, 6)));
  // c1541's G64: we read it
  const fs::path theirs = tmp.path / "theirs.g64";
  run(tool + " -format 'their disk,xy' g64 " + quote(theirs) + " -write " + quote(prg) + " game -write " + quote(seq) +
      " notes,s");
  const auto file = readFile(theirs.string());
  ASSERT_TRUE(file);
  auto g = G64::parse(*file);
  ASSERT_TRUE(g);
  const auto c = decodeG64(*g);
  EXPECT_TRUE(c.standard());
  ASSERT_TRUE(c.disk);
  EXPECT_EQ(c.disk->diskName(), "THEIR DISK");
  EXPECT_EQ(c.disk->readFile("GAME"), pattern(7000, 5));
  EXPECT_EQ(c.disk->readFile("NOTES"), pattern(222, 6));
  // and we write the same bytes c1541 does
  // and we write what c1541 does, except that our sector headers carry the disk ID (c1541
  // writes $A0 $A0 there, a real 1541 format writes the ID)
  const Bytes mine = encodeG64(*c.disk)->serialize();
  ASSERT_EQ(mine.size(), file->size());
  int outsideHeaders = 0;
  for (int tr = 1; tr <= 35; ++tr) {
    const std::size_t start = 0x2ac + static_cast<std::size_t>(tr - 1) * 7930;
    const std::size_t sectorSize = 5 + 10 + 9 + 5 + 325 + std::size_t(tr <= 17 ? 8 : tr <= 24 ? 17 : tr <= 30 ? 12 : 9);
    for (std::size_t i = start; i < start + 7930; ++i) {
      if (mine[i] == (*file)[i]) continue;
      const std::size_t inTrack = i - start - 2;
      const std::size_t inSector = inTrack % sectorSize;
      if (inTrack / sectorSize < static_cast<std::size_t>(gcr::sectorsOn(tr)) && inSector >= 5 && inSector < 15) continue;
      ++outsideHeaders;
    }
  }
  EXPECT_EQ(outsideHeaders, 0);
  EXPECT_TRUE(std::equal(mine.begin(), mine.begin() + 0x2ac, file->begin()));

  // our G64: c1541 lists and extracts it byte for byte
  const CbmDisk d = sampleDisk();
  const fs::path ours = tmp.path / "ours.g64";
  ASSERT_TRUE(writeFile(ours.string(), encodeG64(d)->serialize()));
  const std::string list = run(tool + " -attach " + quote(ours) + " -list");
  EXPECT_NE(list.find("\"prog\""), std::string::npos) << list;
  EXPECT_NE(list.find(std::to_string(d.freeBlocks()) + " blocks free"), std::string::npos) << list;
  const fs::path out = tmp.path / "out.bin";
  run(tool + " -attach " + quote(ours) + " -read prog " + quote(out));
  EXPECT_EQ(readFile(out.string()), pattern(9000, 1));
}

// ---------------------------------------------------------------------- REL

TEST(Rel, SmallFileLayout) {
  CbmDisk d = CbmDisk::create("rel", "01");
  Bytes records;
  for (int r = 0; r < 10; ++r) {
    Bytes rec(40, 0);
    rec[0] = static_cast<std::uint8_t>('A' + r);
    records.insert(records.end(), rec.begin(), rec.end());
  }
  const int freeBefore = d.freeBlocks();
  std::string error;
  ASSERT_TRUE(d.writeRelFile(asciiToPetsciiName("CUSTOMERS"), 40, records, &error)) << error;
  const auto e = d.find("CUSTOMERS");
  ASSERT_TRUE(e);
  EXPECT_EQ(e->type, CbmFileType::REL);
  EXPECT_EQ(e->rawType, 0x84);
  EXPECT_EQ(e->recordLength, 40);
  EXPECT_EQ(e->blocks, 3);   // 400 bytes: 2 data blocks + 1 side sector
  EXPECT_EQ(d.freeBlocks(), freeBefore - 3);
  const auto rel = d.relLayout(*e);
  ASSERT_TRUE(rel);
  EXPECT_EQ(rel->records, 10u);
  EXPECT_EQ(rel->dataBlocks.size(), 2u);
  ASSERT_EQ(rel->sideSectors.size(), 1u);
  EXPECT_EQ(rel->indexed, rel->dataBlocks);
  EXPECT_FALSE(rel->superSideSector);
  const std::uint8_t* ss = d.sector(rel->sideSectors[0].first, rel->sideSectors[0].second);
  EXPECT_EQ(ss[0], 0);
  EXPECT_EQ(ss[1], 16 + 2 * 2 - 1);
  EXPECT_EQ(ss[2], 0);
  EXPECT_EQ(ss[3], 40);
  EXPECT_EQ(ss[4], rel->sideSectors[0].first);
  EXPECT_EQ(ss[5], rel->sideSectors[0].second);
  EXPECT_EQ(d.readFile(*e), records);
  EXPECT_TRUE(d.validate().empty());
  // the sector map knows the side sector belongs to the file
  const auto map = d.sectorMap();
  EXPECT_EQ(map[static_cast<std::size_t>(rel->sideSectors[0].first - 1)][static_cast<std::size_t>(rel->sideSectors[0].second)],
            e->index);
  // deleting frees the side sector too
  ASSERT_TRUE(d.deleteFile("CUSTOMERS"));
  EXPECT_EQ(d.freeBlocks(), freeBefore);
  // empty: one empty record
  ASSERT_TRUE(d.writeRelFile(asciiToPetsciiName("EMPTY"), 10, {}, &error));
  EXPECT_EQ(d.readFile("EMPTY"), CbmDisk::emptyRecords(10, 1));
  EXPECT_FALSE(d.writeRelFile(asciiToPetsciiName("BAD"), 255, {}, &error));
  EXPECT_FALSE(d.writeRelFile(asciiToPetsciiName("BAD"), 0, {}, &error));
  EXPECT_FALSE(d.writeFile("X", {1}, CbmFileType::REL));
}

TEST(Rel, LargeFilesOnEveryDrive) {
  for (DiskFormat f : {DiskFormat::D64, DiskFormat::D71, DiskFormat::D81}) {
    SCOPED_TRACE(toString(f));
    CbmDisk d = CbmDisk::create(f, "rel", "01");
    // 650 data blocks: 6 side sectors on a 1541 (the most it has)
    const Bytes big = pattern(254 * 650 - 100, 9);
    std::string error;
    ASSERT_TRUE(d.writeRelFile(asciiToPetsciiName("BIG"), 127, big, &error)) << error;
    const auto e = d.find("BIG");
    const auto rel = d.relLayout(*e);
    ASSERT_TRUE(rel);
    EXPECT_EQ(rel->dataBlocks.size(), 650u);
    EXPECT_EQ(rel->sideSectors.size(), 6u);
    EXPECT_EQ(rel->indexed, rel->dataBlocks);
    EXPECT_EQ(rel->superSideSector.has_value(), f == DiskFormat::D81);
    EXPECT_EQ(e->blocks, 650 + 6 + (f == DiskFormat::D81 ? 1 : 0));
    Bytes padded = big;
    padded.resize((big.size() + 126) / 127 * 127, 0);
    EXPECT_EQ(d.readFile(*e), padded);
    for (std::size_t k = 0; k < 6; ++k) {
      const std::uint8_t* ss = d.sector(rel->sideSectors[k].first, rel->sideSectors[k].second);
      EXPECT_EQ(ss[2], k);
      for (std::size_t g = 0; g < 6; ++g) {
        EXPECT_EQ(ss[4 + 2 * g], rel->sideSectors[g].first);
        EXPECT_EQ(ss[5 + 2 * g], rel->sideSectors[g].second);
      }
    }
    EXPECT_TRUE(d.validate().empty());
    if (f != DiskFormat::D81) {
      EXPECT_FALSE(d.writeRelFile(asciiToPetsciiName("TOO BIG"), 254, pattern(254 * 721, 1), &error));
      EXPECT_NE(error.find("720"), std::string::npos) << error;
    }
  }
  // a 1581 file past 6 side sectors: a second group under the super side sector
  CbmDisk d81 = CbmDisk::create(DiskFormat::D81, "rel", "01");
  std::string error;
  ASSERT_TRUE(d81.writeRelFile(asciiToPetsciiName("HUGE"), 200, pattern(254 * 1000, 3), &error)) << error;
  const auto e = d81.find("HUGE");
  const auto rel = d81.relLayout(*e);
  ASSERT_TRUE(rel && rel->superSideSector);
  EXPECT_EQ(rel->sideSectors.size(), 9u);
  EXPECT_EQ(rel->indexed, rel->dataBlocks);
  const std::uint8_t* super = d81.sector(rel->superSideSector->first, rel->superSideSector->second);
  EXPECT_EQ(super[2], 0xfe);
  EXPECT_EQ(super[3], rel->sideSectors[0].first);
  EXPECT_EQ(super[5], rel->sideSectors[6].first);
  EXPECT_EQ(super[6], rel->sideSectors[6].second);
  const std::uint8_t* seventh = d81.sector(rel->sideSectors[6].first, rel->sideSectors[6].second);
  EXPECT_EQ(seventh[2], 0);   // numbered within its group
  EXPECT_EQ(seventh[4], rel->sideSectors[6].first);
  EXPECT_TRUE(d81.validate().empty());
}

TEST(Rel, ReadAndWriteRecordsExpandsTheFile) {
  CbmDisk d = CbmDisk::create("rel", "01");
  const Bytes name = asciiToPetsciiName("LOG");
  ASSERT_TRUE(d.writeRelFile(name, 100, CbmDisk::emptyRecords(100, 2)));
  EXPECT_EQ(d.readRecord(*d.find("LOG"), 1), CbmDisk::emptyRecords(100, 1));
  EXPECT_FALSE(d.readRecord(*d.find("LOG"), 2));
  std::string error;
  ASSERT_TRUE(d.writeRecord(name, 0, {'H', 'I'}, &error)) << error;
  // record 300 (0-based): 301 records of 100 bytes, 119 data blocks
  ASSERT_TRUE(d.writeRecord(name, 300, pattern(100, 7), &error)) << error;
  const auto e = d.find("LOG");
  const auto rel = d.relLayout(*e);
  EXPECT_EQ(rel->records, 301u);
  EXPECT_EQ(rel->dataBlocks.size(), 119u);
  EXPECT_EQ(rel->sideSectors.size(), 1u);
  EXPECT_EQ(d.readRecord(*e, 300), pattern(100, 7));
  EXPECT_EQ(d.readRecord(*e, 150), CbmDisk::emptyRecords(100, 1));
  Bytes hi(100, 0);
  hi[0] = 'H';
  hi[1] = 'I';
  EXPECT_EQ(d.readRecord(*e, 0), hi);
  // past 120 data blocks: a second side sector
  ASSERT_TRUE(d.writeRecord(name, 400, {1}, &error)) << error;
  EXPECT_EQ(d.relLayout(*d.find("LOG"))->sideSectors.size(), 2u);
  EXPECT_TRUE(d.validate().empty());
  EXPECT_FALSE(d.writeRecord(asciiToPetsciiName("NONE"), 0, {1}, &error));
}

TEST(Rel, ValidateFindsBrokenSideSectorsAndRebuildsTheBam) {
  CbmDisk d = CbmDisk::create("rel", "01");
  ASSERT_TRUE(d.writeRelFile(asciiToPetsciiName("R"), 50, pattern(5000, 2)));
  const auto e = d.find("R");
  const auto rel = d.relLayout(*e);
  // free the side sector in the BAM: validate reports it and repair allocates it again
  CbmDisk copy = d;
  {
    // mark it free by deleting another file that we make share... simpler: rewrite the BAM bit
    std::uint8_t* bam = copy.sector(18, 0);
    const int t = rel->sideSectors[0].first, s = rel->sideSectors[0].second;
    bam[4 * t + 1 + s / 8] |= static_cast<std::uint8_t>(1 << (s % 8));
    bam[4 * t] += 1;
  }
  EXPECT_FALSE(copy.validate().empty());
  copy.validate(true);
  EXPECT_TRUE(copy.validate().empty());
  EXPECT_EQ(copy.serialize(), d.serialize());
  // a wrong pointer in the side sector
  std::uint8_t* ss = copy.sector(rel->sideSectors[0].first, rel->sideSectors[0].second);
  ss[17] ^= 1;
  bool found = false;
  for (const auto& p : copy.validate()) found = found || p.message.find("side sectors") != std::string::npos;
  EXPECT_TRUE(found);
}

TEST(RelC1541, C1541ListsReadsAndValidatesOurRelFiles) {
  const std::string tool = c1541();
  if (tool.empty()) GTEST_SKIP() << "c1541 not found (set C64W_C1541)";
  TempDir tmp;
  for (const char* ext : {"d64", "d81"}) {
    SCOPED_TRACE(ext);
    CbmDisk d = CbmDisk::create(std::string(ext) == "d81" ? DiskFormat::D81 : DiskFormat::D64, "rel disk", "rd");
    ASSERT_TRUE(d.writeFile("prog", pattern(3000, 1)));
    ASSERT_TRUE(d.writeRelFile(asciiToPetsciiName("ADDRESSES"), 64, pattern(64 * 100, 4)));
    ASSERT_TRUE(d.writeRelFile(asciiToPetsciiName("BIG"), 254, pattern(254 * 300, 5)));
    const fs::path img = tmp.path / (std::string("rel.") + ext);
    ASSERT_TRUE(writeFile(img.string(), d.serialize()));
    const std::string list = run(tool + " -attach " + quote(img) + " -list");
    const auto a = d.find("ADDRESSES");
    const auto line = list.find("\"addresses\"");
    ASSERT_NE(line, std::string::npos) << list;
    EXPECT_NE(list.substr(line, 40).find("rel"), std::string::npos) << list;
    EXPECT_NE(list.rfind(std::to_string(a->blocks) + " ", line), std::string::npos) << list;
    EXPECT_NE(list.find("\"big\""), std::string::npos) << list;
    EXPECT_NE(list.find(std::to_string(d.freeBlocks()) + " blocks free"), std::string::npos) << list;
    const fs::path out = tmp.path / "out.bin";
    fs::remove(out);
    run(tool + " -attach " + quote(img) + " -read addresses,l " + quote(out));
    EXPECT_EQ(readFile(out.string()), pattern(64 * 100, 4));
    // c1541's validate keeps every block of our REL files
    const fs::path copy = tmp.path / (std::string("copy.") + ext);
    fs::copy_file(img, copy, fs::copy_options::overwrite_existing);
    run(tool + " -attach " + quote(copy) + " -validate");
    EXPECT_EQ(readFile(copy.string()), d.serialize());
  }
}
