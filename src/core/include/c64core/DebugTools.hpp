#pragma once
// Debugger helpers without a UI: address expressions ("counter+1"), watch value formatting,
// breakpoint conditions in VICE's syntax and finding an instruction boundary for disassembly.

#include "c64core/BinaryIO.hpp"
#include "c64core/Project.hpp"

#include <cstdint>
#include <optional>
#include <string>

namespace c64 {

class DebugInfo;

// ------------------------------------------------------------------ address expressions

// "$d020", "0xd020", "53280", "%1010", "counter", "counter+1", "screen + $28", "table-2".
// Labels need debug info. Results wrap into 0..$ffff only if they are in range; else nullopt.
std::optional<std::uint16_t> evaluateAddress(const std::string& text, const DebugInfo* info, std::string* error = nullptr);

// ------------------------------------------------------------------ watches

// WatchEntry::displayType values. 0..3 are the ones .c64 projects use (HEX, PETSCII, DEZ, BINARY).
enum class WatchFormat : std::uint32_t { Hex = 0, Petscii = 1, Decimal = 2, Binary = 3, Signed = 4, ScreenCode = 5 };
const char* toString(WatchFormat f);   // "Hex", "PETSCII", ...

// Bytes to read for a watch (at least 1).
int watchByteCount(const WatchEntry& w);

// The text shown for a watch: one value for 1- and 2-byte watches (2 bytes are a word, little
// endian unless bigEndian), a dump for longer ones (or text for PETSCII / screen codes).
//   1 byte:  Hex "$0a", Decimal "10", Signed "-3", Binary "%00001010", PETSCII "A", Screen code "A"
//   2 bytes: Hex "$d020", Decimal "53280", Signed "-12256", Binary "%11010000 00100000"
std::string formatWatchValue(const WatchEntry& w, const Bytes& memory);

// Printable ASCII for a byte (unshifted character set); '.' for anything without one.
char petsciiToAscii(std::uint8_t c);
char screenCodeToAscii(std::uint8_t c);

// ------------------------------------------------------------------ breakpoint conditions

enum class CompareOp { Equal, NotEqual, Less, Greater, LessEqual, GreaterEqual };
const char* toString(CompareOp op);   // "==", "!=", ...

// A condition from the helper: left is a register (A, X, Y, SP, PC, FL, RL, CY) or an address
// expression ("counter", "$d020"); value is a number. Labels stay labels (resolved when debugging),
// numbers are written as $hex: ("counter", Equal, 5) -> "counter == $05".
std::string buildCondition(const std::string& left, CompareOp op, int value);

// Turns a condition as the user writes it into VICE's syntax:
//  - labels become memory reads in the CPU's view:  counter      -> @cpu:$00fb
//  - "@label" and "@io:label" too:                 @io:border   -> @io:$d020
//  - numbers are decimal unless written $hex, 0xhex or %binary (VICE's monitor reads bare
//    numbers as hex, Kick Assembler as decimal; this follows Kick Assembler):  5 -> $05
//  - registers are A X Y PC SP FL RL CY (any case)
// Returns nullopt with an error for an unknown label or a character VICE does not accept.
std::optional<std::string> toViceCondition(const std::string& condition, const DebugInfo* info, std::string* error = nullptr);

// ------------------------------------------------------------------ disassembly

// memory holds bytes from memStart. Returns the address to start disassembling from so that
// the instruction at target is on an instruction boundary, starting up to maxBack bytes
// earlier when possible (debug info code ranges are preferred when given).
std::uint16_t disassemblyStart(const Bytes& memory, std::uint16_t memStart, std::uint16_t target, int maxBack,
                               const DebugInfo* info = nullptr);

}  // namespace c64
