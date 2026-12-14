#pragma once
// Commodore datasette tapes as TAP images (C64-TAPE-RAW): the pulses a tape plays, decoded
// into the blocks the KERNAL's own loader writes (header and data, each recorded twice with a
// checksum), and written back from programs with the same standard encoding (PAL timing).
//
// A TAP file is a 20-byte header ("C64-TAPE-RAW", version, machine, video standard, data
// size) and one byte per pulse: the pulse length in CPU cycles / 8. A zero byte is a pause:
// in version 0 it stands for 256 * 8 cycles, in version 1 and 2 the next three bytes hold the
// length in cycles. Version 2 (C16/Plus4) stores half waves; two make one pulse.
//
// The KERNAL encoding: short, medium and long pulses (TAP bytes $30, $42, $56). A byte is a
// long+medium marker, eight bits (low bit first; 0 = short+medium, 1 = medium+short) and an
// odd-parity bit. A block is a pilot tone of short pulses, the countdown $89..$81 (the repeat
// copy has $09..$01), the payload, an XOR checksum and a long+short end marker. Anything else
// on a tape (turbo loaders, noise) is kept as an "unknown" block of pulses.

#include "c64core/BinaryIO.hpp"
#include "c64core/Media.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace c64 {

namespace tapetiming {
constexpr std::uint32_t kPalClock = 985248;     // cycles per second
constexpr std::uint32_t kShort = 0x30 * 8;      // 384 cycles
constexpr std::uint32_t kMedium = 0x42 * 8;     // 528 cycles
constexpr std::uint32_t kLong = 0x56 * 8;       // 688 cycles
constexpr std::uint32_t kPause = 20000;         // anything this long or longer is silence
constexpr int kHeaderPilot = 0x6a00;            // short pulses before a header
constexpr int kDataPilot = 0x1a00;              // short pulses before a data block
constexpr int kRepeatGap = 0x4f;                // short pulses between a block and its repeat
constexpr int kTrailer = 0x4e;                  // short pulses after the repeat
}  // namespace tapetiming

struct Tap {
  int version = 1;          // 0, 1 or 2
  int machine = 0;          // 0 C64, 1 VIC-20, 2 C16/Plus4
  int video = 0;            // 0 PAL, 1 NTSC
  std::vector<std::uint32_t> pulses;    // lengths in cycles
  std::vector<std::uint32_t> offsets;   // where each pulse starts in the file (for the byte editor)

  static std::optional<Tap> parse(const Bytes& file, std::string* error = nullptr);
  Bytes serialize() const;              // in this->version (0 or 1; 2 is written as 1)
  double seconds() const;
};

enum class Pulse { Short, Medium, Long, Other };
Pulse classifyPulse(std::uint32_t cycles);

struct TapeBlock {
  enum class Kind { Header, Data, Unknown, Pause };
  Kind kind = Kind::Unknown;
  std::size_t firstPulse = 0;       // index into Tap::pulses, pilot included
  std::size_t pulseCount = 0;
  std::uint32_t fileOffset = 0;     // in the .tap file
  bool repeat = false;              // the second copy ($09..$01)
  Bytes payload;                    // header / data bytes without countdown and checksum
  std::uint8_t checksum = 0;        // as recorded
  bool checksumOk = false;
  int parityErrors = 0;
  bool complete = true;             // false when the block breaks off in the middle of a byte
  std::uint64_t cycles = 0;         // its length in time
  bool ok() const { return kind == Kind::Pause || kind == Kind::Unknown || (checksumOk && complete && parityErrors == 0); }
  std::string describe() const;     // "Header \"NAME\", checksum ok", "Unknown (turbo?) block, 1234 pulses"
};

// One file of a tape: a header block (PRG or SEQ) and its data.
struct TapeFile {
  Bytes name;                        // PETSCII, padding removed
  std::uint8_t headerType = 3;       // 1 relocatable program, 3 program, 4 SEQ data, 5 end of tape
  CbmFileType type = CbmFileType::PRG;
  std::uint16_t startAddress = 0;
  std::uint16_t endAddress = 0;      // exclusive
  Bytes data;                        // without load address
  std::vector<std::string> problems; // checksum errors, missing data, length mismatch
  int headerBlock = -1;              // indices into TapeContents::blocks
  int dataBlock = -1;
  bool ok() const { return problems.empty(); }
};

struct TapeContents {
  std::vector<TapeBlock> blocks;
  std::vector<TapeFile> files;
  int unknownBlocks = 0;
  std::size_t unknownPulses = 0;
  int damagedBlocks = 0;             // checksum, parity or broken off
  // true when writing the files back as a standard tape keeps everything on it
  bool standardOnly() const { return unknownBlocks == 0 && damagedBlocks == 0; }
};

TapeContents decodeTape(const Tap& tap);

// A file to record on a tape. PRG data excludes the load address.
struct TapeProgram {
  Bytes name;                        // PETSCII, up to 16 characters
  CbmFileType type = CbmFileType::PRG;
  std::uint16_t loadAddress = 0x0801;
  Bytes data;
};

// A standard tape with these files in order, as the KERNAL's SAVE records them (PRGs at
// $0801 as relocatable programs, others at their address; SEQ files as data blocks).
Tap encodeTape(const std::vector<TapeProgram>& files, int version = 1);

// conversions
std::vector<TapeProgram> tapePrograms(const T64& t64);
std::vector<TapeProgram> tapePrograms(const CbmDisk& disk);   // its PRG and SEQ files
std::vector<TapeProgram> tapePrograms(const TapeContents& tape);   // files of type PRG / SEQ
T64 tapeToT64(const TapeContents& tape, const std::string& tapeName);

}  // namespace c64
