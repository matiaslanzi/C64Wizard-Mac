#pragma once
// Commodore media formats: PRG files, T64 tape images, D64 disk images.

#include "c64core/BinaryIO.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace c64 {

// ------------------------------------------------------------------ PETSCII names

// Filenames are stored as raw PETSCII, padded to 16 bytes with 0xA0 on disk.
Bytes asciiToPetsciiName(const std::string& ascii);   // upper-cases a-z
std::string petsciiNameToAscii(const Bytes& petscii);        // strips 0xA0 padding

// ------------------------------------------------------------------ PRG

struct Prg {
  std::uint16_t loadAddress = 0x0801;
  Bytes data;

  static std::optional<Prg> parse(const Bytes& file);
  Bytes serialize() const;
  std::uint16_t endAddress() const { return static_cast<std::uint16_t>(loadAddress + data.size()); }
};

// ------------------------------------------------------------------ CBM file types

enum class CbmFileType : std::uint8_t { DEL = 0, SEQ = 1, PRG = 2, USR = 3, REL = 4 };
const char* toString(CbmFileType t);

// ------------------------------------------------------------------ T64

struct T64Entry {
  Bytes name;                       // PETSCII, unpadded
  CbmFileType fileType = CbmFileType::PRG;
  std::uint16_t startAddress = 0;
  Bytes data;                       // payload without load address
};

struct T64 {
  std::string tapeName = "C64WIZARD";
  std::vector<T64Entry> entries;

  static std::optional<T64> parse(const Bytes& file, std::string* error = nullptr);
  Bytes serialize() const;
};

// ------------------------------------------------------------------ disk images

// Commodore disk images: D64 (1541, 35 or 40 tracks), D71 (1571, 70 tracks), D81 (1581, 80
// tracks of 40 sectors). The image is edited in place, so an unchanged image is written back
// byte for byte; error bytes after the sectors are kept.
enum class DiskFormat { D64, D71, D81 };
const char* toString(DiskFormat f);

struct DirEntry {
  Bytes name;                       // PETSCII, unpadded
  CbmFileType type = CbmFileType::PRG;
  bool closed = true;
  bool locked = false;
  std::uint8_t track = 0;           // first data block
  std::uint8_t sector = 0;
  std::uint16_t blocks = 0;
  // position of the entry itself, for in-place updates
  std::uint8_t dirTrack = 0, dirSector = 0, dirSlot = 0;
  int index = 0;                    // position in directory()
  std::uint8_t rawType = 0x82;      // the type byte as stored
  // REL files: record length and the first side sector (D81: the super side sector)
  std::uint8_t recordLength = 0;
  std::uint8_t sideTrack = 0, sideSector = 0;
};

// Where a REL file's blocks are: the data chain, the side sectors that index it (up to 6 of
// 120 pointers each on a 1541 / 1571; groups of 6 under a super side sector on a 1581).
struct RelLayout {
  int recordLength = 0;
  std::vector<std::pair<int, int>> dataBlocks;
  std::vector<std::pair<int, int>> sideSectors;
  std::optional<std::pair<int, int>> superSideSector;
  std::vector<std::pair<int, int>> indexed;   // the data blocks as the side sectors list them
  std::size_t records = 0;                    // data bytes / record length
};

// What a sector is used for, in sectorMap().
namespace sectoruse {
constexpr int Free = -1;        // free in the BAM, used by nothing
constexpr int System = -2;      // header, BAM, directory
constexpr int Orphan = -3;      // allocated in the BAM but used by nothing (validate frees it)
constexpr int Unallocated = -4; // used by a file or the directory but free in the BAM
constexpr int CrossLinked = -5; // used by more than one file
}  // namespace sectoruse

struct DiskProblem {
  std::string message;
  int track = 0, sector = 0;
};

class CbmDisk {
public:
  static constexpr int kTrackDir = 18;   // D64 / D71
  static constexpr std::size_t kSize35 = 174848;
  static constexpr std::size_t kSize35Err = 175531;
  static constexpr std::size_t kSize40 = 196608;
  static constexpr std::size_t kSize40Err = 197376;
  static constexpr std::size_t kSizeD71 = 349696;
  static constexpr std::size_t kSizeD71Err = 351062;
  static constexpr std::size_t kSizeD81 = 819200;
  static constexpr std::size_t kSizeD81Err = 822400;

  // A freshly formatted D64 (35 or 40 tracks), as c1541 formats it.
  static CbmDisk create(const std::string& diskName = "EMPTY DISK", const std::string& diskId = "ID", int tracks = 35);
  static CbmDisk create(DiskFormat format, const std::string& diskName, const std::string& diskId);
  static std::optional<CbmDisk> parse(const Bytes& image, std::string* error = nullptr);
  Bytes serialize() const;   // includes error bytes if the source had them
  bool operator==(const CbmDisk&) const = default;

  DiskFormat format() const { return m_format; }
  int trackCount() const { return m_tracks; }
  int sectorsOn(int track) const;
  static int sectorsPerTrack(int track);   // 1541 zones (tracks 1-40)
  int directoryTrack() const { return m_format == DiskFormat::D81 ? 40 : kTrackDir; }
  int totalBlocks() const;   // all data blocks a formatted disk offers ("blocks free" when empty)

  std::string diskName() const;
  std::string diskId() const;
  Bytes diskNamePetscii() const;
  Bytes diskIdPetscii() const;
  std::string dosType() const;   // "2A", "3D"
  void setDiskName(const std::string& name);
  void setDiskId(const std::string& id);
  void setDiskNamePetscii(const Bytes& name);
  void setDiskIdPetscii(const Bytes& id);

  std::vector<DirEntry> directory() const;
  std::optional<DirEntry> find(const std::string& asciiName) const;
  std::optional<DirEntry> findPetscii(const Bytes& name) const;
  std::optional<Bytes> readFile(const DirEntry& entry) const;     // raw file contents
  std::optional<Bytes> readFile(const std::string& asciiName) const;
  std::vector<std::pair<int, int>> fileSectors(const DirEntry& entry) const;   // the chain (and REL side sectors)

  // Writes a file (contents include the load address for PRGs). Fails if the name exists,
  // the disk or the directory is full, or the type is REL (REL files are read only).
  bool writeFile(const std::string& asciiName, const Bytes& contents, CbmFileType type = CbmFileType::PRG,
                 std::string* error = nullptr);
  bool writeFilePetscii(const Bytes& name, const Bytes& contents, CbmFileType type = CbmFileType::PRG,
                        std::string* error = nullptr);
  // A REL file of records of recordLength bytes (1-254). `records` is the records one after
  // another (the last one padded with zeros); empty makes one empty record ($FF, then zeros,
  // as the drive initialises them). Laid out like the drive's DOS does it.
  bool writeRelFile(const Bytes& name, int recordLength, const Bytes& records, std::string* error = nullptr);
  std::optional<RelLayout> relLayout(const DirEntry& entry) const;
  static Bytes emptyRecords(int recordLength, std::size_t count);
  // One record (0-based) of a REL file; writing past the end adds empty records up to it, as
  // the drive does. Records are cut or padded with zeros to the record length.
  std::optional<Bytes> readRecord(const DirEntry& entry, std::size_t index) const;
  bool writeRecord(const Bytes& name, std::size_t index, const Bytes& record, std::string* error = nullptr);
  int maxRelDataBlocks() const;   // 720 on a 1541 / 1571
  bool deleteFile(const std::string& asciiName);
  bool deleteEntry(const DirEntry& entry);   // frees its blocks (scratch)
  bool rename(const DirEntry& entry, const Bytes& newName, std::string* error = nullptr);
  // type (DEL..REL), locked (shown "<"), closed (an open "splat" file is shown "*")
  void setFlags(const DirEntry& entry, CbmFileType type, bool locked, bool closed);
  // swaps entry `index` with the one before (up) or after it; false at either end
  bool moveEntry(int index, bool up);

  int freeBlocks() const;    // excludes the directory track, like the drive does
  bool isSectorFree(int track, int sector) const;
  // per track (index 0 = track 1), per sector: a directory index (>= 0) or a sectoruse value
  std::vector<std::vector<int>> sectorMap() const;
  // Checks every chain against the BAM. With repair, rebuilds the BAM from the directory
  // (like the drive's VALIDATE): orphaned blocks are freed, used blocks allocated, and open
  // ("splat") files deleted.
  std::vector<DiskProblem> validate(bool repair = false);

  std::uint8_t* sector(int track, int sector);
  const std::uint8_t* sector(int track, int sector) const;

private:
  CbmDisk() = default;
  std::size_t offsetOf(int track, int sector) const;
  std::uint8_t* freeCount(int track);
  std::uint8_t* bitmap(int track);
  const std::uint8_t* freeCount(int track) const;
  const std::uint8_t* bitmap(int track) const;
  std::uint8_t* header();
  const std::uint8_t* header() const;
  bool isSystemTrack(int track) const;   // excluded from "blocks free" and file allocation
  void setSectorUsed(int track, int sector, bool used);
  void formatBam();
  std::vector<std::pair<int, int>> dirChain() const;
  std::optional<std::pair<int, int>> allocateSector(int nearTrack, int nearSector);
  std::optional<std::pair<int, int>> allocateDirSlot(std::uint8_t& slot);
  std::uint8_t* entryBytes(const DirEntry& e);

  DiskFormat m_format = DiskFormat::D64;
  int m_tracks = 35;
  Bytes m_data;
  Bytes m_errors;    // empty or one byte per sector
};

using D64 = CbmDisk;   // the name the rest of the code used before D71/D81

// A disk with the given files, in order (a build's disk target). Names are ASCII, PRG type;
// a name ending in ",s" / ",u" is written as SEQ / USR.
struct DiskFile {
  std::string name;
  Bytes contents;
};
std::optional<CbmDisk> makeDisk(DiskFormat format, const std::string& diskName, const std::string& diskId,
                                const std::vector<DiskFile>& files, std::string* error = nullptr);
// The name a host file gets on a disk: base name without extension, upper case, 16 characters.
std::string diskNameForFile(const std::string& path);
// The format a file name's extension asks for (.d71, .d81; anything else D64).
DiskFormat diskFormatForPath(const std::string& path);   // the name the rest of the code used before D71/D81

}  // namespace c64
