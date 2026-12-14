#pragma once
// G64 disk images: the raw GCR bit stream a 1541's read head sees on each track and half
// track ("GCR-1541", see the VICE manual, "The G64 GCR-encoded disk image format").
//
// A standard 1541 sector on the track: a sync (5 x $FF), the header block GCR-encoded ($08,
// checksum, sector, track, ID2, ID1, $0F, $0F), a gap of 9 x $55, a sync, the data block ($07,
// 256 bytes, checksum, $00, $00), and a gap (8, 17, 12 or 9 x $55 by speed zone). Speed zone
// 3 holds 21 sectors (tracks 1-17, 7692 bytes), zone 2 19 (18-24, 7142), zone 1 18 (25-30,
// 6666), zone 0 17 (31-42, 6250). encodeG64 writes exactly what VICE's c1541 writes.
//
// Decoding reads the bits (a sync is 10 or more 1 bits; a block starts at the first 0 after
// it), so images from real disks with unaligned syncs decode too. Every sector gets a status,
// and anything that a standard D64 can't hold (copy protection: odd track lengths or speed
// zones, extra sectors, data on half tracks) is listed, since writing such a disk back as a
// standard G64 or D64 loses it.

#include "c64core/BinaryIO.hpp"
#include "c64core/Media.hpp"

#include <optional>
#include <string>
#include <vector>

namespace c64 {

enum class GcrStatus { Ok, Missing, HeaderChecksum, DataMissing, DataChecksum, IdMismatch, BadGcr };
const char* toString(GcrStatus s);
std::uint8_t d64ErrorCode(GcrStatus s);   // the per-sector error byte of a D64 with errors (1 = ok)

namespace gcr {
int standardZone(int track);       // 3, 2, 1, 0
int standardLength(int track);     // 7692, 7142, 6666, 6250
int sectorsOn(int track);          // 21, 19, 18, 17
Bytes encode(const Bytes& plain);  // 4 bytes -> 5 GCR bytes (size must be a multiple of 4)
std::optional<Bytes> decode(const Bytes& gcr);   // 5 -> 4; nullopt on an invalid code
}  // namespace gcr

struct G64 {
  int version = 0;
  int maxTrackSize = 7928;
  std::vector<Bytes> tracks = std::vector<Bytes>(84);   // per half track (0 = track 1, 1 = 1.5 ...); empty = none
  std::vector<int> speeds = std::vector<int>(84, 0);    // speed zone per half track

  static std::optional<G64> parse(const Bytes& file, std::string* error = nullptr);
  Bytes serialize() const;
};

struct G64Track {
  int halfTrack = 0;                 // 0 = track 1.0
  int length = 0;
  int speedZone = 0;
  int sectorsFound = 0;              // with a readable header
  bool nonStandard = false;
  std::string note;                  // why it is non-standard
  double track() const { return 1 + halfTrack / 2.0; }
};

struct G64Contents {
  std::optional<CbmDisk> disk;       // the sectors as a D64 (with error bytes when some failed)
  std::vector<std::vector<GcrStatus>> status;   // per track (0 = track 1), per sector
  std::vector<G64Track> tracks;      // every track and half track that holds data
  Bytes diskId;                      // from the headers of track 18
  int badSectors = 0;
  int nonStandardTracks = 0;
  int halfTracks = 0;                // half tracks with data
  std::vector<std::string> problems; // in words, for "what writing a standard image loses"
  bool standard() const { return badSectors == 0 && nonStandardTracks == 0 && halfTracks == 0; }
};

G64Contents decodeG64(const G64& g64);
// A standard G64 of a D64 (35 or 40 tracks), as c1541 writes one. Fails for D71/D81.
std::optional<G64> encodeG64(const CbmDisk& disk, std::string* error = nullptr);

}  // namespace c64
