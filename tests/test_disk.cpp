// Disk images (D64, D71, D81): formatting, files, directory edits, the sector map and
// validate; cross-checked against VICE's c1541 when it is installed.

#include "c64core/Media.hpp"

#include <gtest/gtest.h>

#include <array>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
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

// runs a shell command, returns its output (stdout + stderr)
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
    path = fs::temp_directory_path() / ("c64w-disk-" + std::to_string(std::random_device{}()));
    fs::create_directories(path);
  }
  ~TempDir() {
    std::error_code ec;
    fs::remove_all(path, ec);
  }
};

const char* ext(DiskFormat f) { return f == DiskFormat::D81 ? "d81" : f == DiskFormat::D71 ? "d71" : "d64"; }

}  // namespace

TEST(Disk, FormatsAndSizes) {
  struct {
    DiskFormat format;
    std::size_t size;
    int tracks, free;
    const char* dos;
  } cases[] = {{DiskFormat::D64, CbmDisk::kSize35, 35, 664, "2A"},
               {DiskFormat::D71, CbmDisk::kSizeD71, 70, 1328, "2A"},
               {DiskFormat::D81, CbmDisk::kSizeD81, 80, 3160, "3D"}};
  for (const auto& c : cases) {
    SCOPED_TRACE(toString(c.format));
    CbmDisk d = CbmDisk::create(c.format, "hello world", "ab");
    EXPECT_EQ(d.serialize().size(), c.size);
    EXPECT_EQ(d.trackCount(), c.tracks);
    EXPECT_EQ(d.freeBlocks(), c.free);
    EXPECT_EQ(d.totalBlocks(), c.free);
    EXPECT_EQ(d.diskName(), "HELLO WORLD");
    EXPECT_EQ(d.diskId(), "AB");
    EXPECT_EQ(d.dosType(), c.dos);
    EXPECT_TRUE(d.directory().empty());
    EXPECT_TRUE(d.validate().empty());
    auto back = CbmDisk::parse(d.serialize());
    ASSERT_TRUE(back);
    EXPECT_EQ(back->format(), c.format);
    EXPECT_EQ(*back, d);
  }
  EXPECT_EQ(CbmDisk::create("forty", "40", 40).freeBlocks(), 749);
}

TEST(Disk, D71UsesTheSecondSide) {
  CbmDisk d = CbmDisk::create(DiskFormat::D71, "big", "71");
  const Bytes big = pattern(254 * 700);
  ASSERT_TRUE(d.writeFile("big", big));
  EXPECT_EQ(d.freeBlocks(), 1328 - 700);
  bool side2 = false;
  for (auto [t, s] : d.fileSectors(*d.find("big"))) {
    side2 = side2 || t > 35;
    EXPECT_NE(t, 53);   // the second BAM track stays reserved
    EXPECT_NE(t, 18);
  }
  EXPECT_TRUE(side2);
  EXPECT_EQ(d.readFile("big"), big);
  EXPECT_TRUE(d.validate().empty());
}

TEST(Disk, D81FilesAndDirectoryOnTrack40) {
  CbmDisk d = CbmDisk::create(DiskFormat::D81, "eighty", "81");
  for (int i = 0; i < 20; ++i) ASSERT_TRUE(d.writeFile("file" + std::to_string(i), pattern(300 + i, i)));
  const auto dir = d.directory();
  ASSERT_EQ(dir.size(), 20u);
  EXPECT_EQ(dir[19].dirTrack, 40);
  EXPECT_GT(dir[19].dirSector, 3);   // the directory grew
  EXPECT_EQ(d.readFile("file7"), pattern(307, 7));
  EXPECT_TRUE(d.validate().empty());
  d.setDiskId("zz");
  EXPECT_EQ(d.sector(40, 1)[4], 'Z');   // the BAM copies of the ID follow
}

TEST(Disk, RenameFlagsMoveAndDelete) {
  CbmDisk d = CbmDisk::create();
  ASSERT_TRUE(d.writeFile("one", pattern(10)));
  ASSERT_TRUE(d.writeFile("two", pattern(600, 2)));
  ASSERT_TRUE(d.writeFile("three", pattern(20, 3), CbmFileType::SEQ));
  std::string err;
  EXPECT_FALSE(d.rename(*d.find("one"), asciiToPetsciiName("two"), &err));
  EXPECT_FALSE(err.empty());
  EXPECT_TRUE(d.rename(*d.find("one"), asciiToPetsciiName("first")));
  EXPECT_TRUE(d.find("first"));
  EXPECT_FALSE(d.find("one"));
  d.setFlags(*d.find("two"), CbmFileType::USR, true, true);
  auto two = d.find("two");
  EXPECT_EQ(two->type, CbmFileType::USR);
  EXPECT_TRUE(two->locked);
  EXPECT_EQ(two->rawType, 0xC3);
  EXPECT_EQ(d.readFile(*two), pattern(600, 2));
  // move "three" to the top
  EXPECT_TRUE(d.moveEntry(2, true));
  EXPECT_TRUE(d.moveEntry(1, true));
  EXPECT_FALSE(d.moveEntry(0, true));
  EXPECT_EQ(petsciiNameToAscii(d.directory()[0].name), "THREE");
  EXPECT_EQ(d.readFile("three"), pattern(20, 3));
  EXPECT_TRUE(d.validate().empty());
  // REL files are read only
  EXPECT_FALSE(d.writeFile("rel", pattern(10), CbmFileType::REL, &err));
  // delete frees the blocks
  const int before = d.freeBlocks();
  EXPECT_TRUE(d.deleteEntry(*d.find("two")));
  EXPECT_EQ(d.freeBlocks(), before + 3);
  EXPECT_TRUE(d.validate().empty());
}

TEST(Disk, SectorMapAndValidate) {
  CbmDisk d = CbmDisk::create();
  ASSERT_TRUE(d.writeFile("a", pattern(1000)));
  ASSERT_TRUE(d.writeFile("b", pattern(100, 9)));
  auto map = d.sectorMap();
  EXPECT_EQ(map[17][0], sectoruse::System);   // 18/0
  EXPECT_EQ(map[17][1], sectoruse::System);   // 18/1
  const auto a = *d.find("a");
  for (auto [t, s] : d.fileSectors(a)) EXPECT_EQ(map[static_cast<std::size_t>(t - 1)][static_cast<std::size_t>(s)], a.index);
  EXPECT_EQ(map[0][5], sectoruse::Free);
  // break the BAM: one of a's blocks marked free, one free block marked used
  const auto [t0, s0] = d.fileSectors(a)[1];
  d.sector(18, 0)[4 * t0 + 1 + s0 / 8] |= static_cast<std::uint8_t>(1 << (s0 % 8));
  d.sector(18, 0)[4 * 1 + 1] &= 0xFE;   // 1/0
  map = d.sectorMap();
  EXPECT_EQ(map[static_cast<std::size_t>(t0 - 1)][static_cast<std::size_t>(s0)], sectoruse::Unallocated);
  EXPECT_EQ(map[0][0], sectoruse::Orphan);
  auto problems = d.validate();
  EXPECT_EQ(problems.size(), 2u);
  // a splat file is reported and deleted on repair
  d.setFlags(*d.find("b"), CbmFileType::PRG, false, false);
  EXPECT_EQ(d.validate().size(), 3u);
  d.validate(true);
  EXPECT_TRUE(d.validate().empty());
  EXPECT_FALSE(d.find("b"));
  EXPECT_EQ(d.readFile("a"), pattern(1000));
  EXPECT_EQ(d.freeBlocks(), 664 - 4);
}

TEST(Disk, RejectsWrongSizes) {
  std::string err;
  EXPECT_FALSE(CbmDisk::parse(Bytes(1000), &err));
  EXPECT_NE(err.find("1000"), std::string::npos);
}

// ---------------------------------------------------------------------- c1541

TEST(DiskC1541, FreshImagesMatchC1541Format) {
  const std::string tool = c1541();
  if (tool.empty()) GTEST_SKIP() << "c1541 not found (set C64W_C1541)";
  TempDir tmp;
  for (DiskFormat f : {DiskFormat::D64, DiskFormat::D71, DiskFormat::D81}) {
    SCOPED_TRACE(toString(f));
    const fs::path img = tmp.path / (std::string("ref.") + ext(f));
    run(tool + " -format 'hello world,ab' " + ext(f) + " " + quote(img));
    const auto ref = readFile(img.string());
    ASSERT_TRUE(ref);
    EXPECT_EQ(CbmDisk::create(f, "hello world", "ab").serialize(), *ref);
  }
}

TEST(DiskC1541, C1541ReadsWhatWeWrite) {
  const std::string tool = c1541();
  if (tool.empty()) GTEST_SKIP() << "c1541 not found (set C64W_C1541)";
  TempDir tmp;
  for (DiskFormat f : {DiskFormat::D64, DiskFormat::D71, DiskFormat::D81}) {
    SCOPED_TRACE(toString(f));
    CbmDisk d = CbmDisk::create(f, "ours", "us");
    const Bytes big = pattern(f == DiskFormat::D64 ? 254 * 400 : 254 * 900, 4);
    ASSERT_TRUE(d.writeFile("prog", pattern(5000, 1)));
    ASSERT_TRUE(d.writeFile("text", pattern(77, 2), CbmFileType::SEQ));
    ASSERT_TRUE(d.writeFile("big", big));
    ASSERT_TRUE(d.writeFile("gone", pattern(900, 3)));
    ASSERT_TRUE(d.deleteFile("gone"));
    ASSERT_TRUE(d.rename(*d.find("text"), asciiToPetsciiName("notes")));
    const fs::path img = tmp.path / (std::string("ours.") + ext(f));
    ASSERT_TRUE(writeFile(img.string(), d.serialize()));
    const std::string list = run(tool + " -attach " + quote(img) + " -list");
    EXPECT_NE(list.find("\"prog\""), std::string::npos) << list;
    EXPECT_NE(list.find("\"notes\""), std::string::npos) << list;
    EXPECT_NE(list.find("seq"), std::string::npos) << list;
    EXPECT_EQ(list.find("\"gone\""), std::string::npos) << list;
    EXPECT_NE(list.find(std::to_string(d.freeBlocks()) + " blocks free"), std::string::npos) << list;
    struct {
      const char* name;
      Bytes data;
    } files[] = {{"prog", pattern(5000, 1)}, {"notes,s", pattern(77, 2)}, {"big", big}};
    for (const auto& file : files) {
      const fs::path out = tmp.path / "out.bin";
      fs::remove(out);
      run(tool + " -attach " + quote(img) + " -read '" + file.name + "' " + quote(out));
      EXPECT_EQ(readFile(out.string()), file.data) << file.name;
    }
    // c1541's own validate leaves our image as it is
    const fs::path copy = tmp.path / (std::string("copy.") + ext(f));
    fs::copy_file(img, copy, fs::copy_options::overwrite_existing);
    run(tool + " -attach " + quote(copy) + " -validate");
    EXPECT_EQ(readFile(copy.string()), d.serialize());
  }
}

TEST(DiskC1541, WeReadWhatC1541Writes) {
  const std::string tool = c1541();
  if (tool.empty()) GTEST_SKIP() << "c1541 not found (set C64W_C1541)";
  TempDir tmp;
  const fs::path a = tmp.path / "a.bin", b = tmp.path / "b.bin";
  ASSERT_TRUE(writeFile(a.string(), pattern(12345, 7)));
  ASSERT_TRUE(writeFile(b.string(), pattern(300, 8)));
  for (DiskFormat f : {DiskFormat::D64, DiskFormat::D71, DiskFormat::D81}) {
    SCOPED_TRACE(toString(f));
    const fs::path img = tmp.path / (std::string("theirs.") + ext(f));
    run(tool + " -format 'theirs,th' " + ext(f) + " " + quote(img) + " -write " + quote(a) + " game -write " + quote(b) +
        " 'data,s'");
    auto d = CbmDisk::parse(*readFile(img.string()));
    ASSERT_TRUE(d);
    EXPECT_EQ(d->diskName(), "THEIRS");
    ASSERT_EQ(d->directory().size(), 2u);
    EXPECT_EQ(d->readFile("game"), pattern(12345, 7));
    EXPECT_EQ(d->find("data")->type, CbmFileType::SEQ);
    EXPECT_EQ(d->readFile("data"), pattern(300, 8));
    EXPECT_TRUE(d->validate().empty());
    // and we can add to it
    ASSERT_TRUE(d->writeFile("more", pattern(800, 9)));
    ASSERT_TRUE(writeFile(img.string(), d->serialize()));
    const fs::path out = tmp.path / "more.bin";
    run(tool + " -attach " + quote(img) + " -read more " + quote(out));
    EXPECT_EQ(readFile(out.string()), pattern(800, 9));
  }
}

TEST(Disk, MakeDiskForABuild) {
  auto d = makeDisk(DiskFormat::D64, "diskdemo", "01",
                    {{"DISKDEMO", pattern(500, 1)}, {"PART2", pattern(40, 2)}, {"NOTES,s", pattern(9, 3)}});
  ASSERT_TRUE(d);
  const auto dir = d->directory();
  ASSERT_EQ(dir.size(), 3u);
  EXPECT_EQ(petsciiNameToAscii(dir[0].name), "DISKDEMO");   // the program comes first ("*" loads it)
  EXPECT_EQ(dir[2].type, CbmFileType::SEQ);
  EXPECT_EQ(d->readFile("PART2"), pattern(40, 2));
  std::string err;
  EXPECT_FALSE(makeDisk(DiskFormat::D64, "x", "01", {{"A", {}}, {"A", {}}}, &err));
  EXPECT_NE(err.find("\"A\""), std::string::npos);
  EXPECT_EQ(diskNameForFile("/game/build/part2.prg"), "PART2");
  EXPECT_EQ(diskNameForFile("a-very-long-file-name-here.bin"), "A-VERY-LONG-FILE");
  EXPECT_EQ(diskFormatForPath("x/Game.D81"), DiskFormat::D81);
  EXPECT_EQ(diskFormatForPath("x/game.d64"), DiskFormat::D64);
}
