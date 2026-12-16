#pragma once
// Links in source text, for the editor's Option-click: web addresses (opened in the browser),
// memory addresses (opened in Commodore Navigator's C64 memory map) and 6502/6510 opcodes
// (opened in its opcode table). Pure text, no Qt.

#include <optional>
#include <string>

namespace c64::links {

inline constexpr const char* kMemoryMapUrl = "https://commodorenavigator.com/memory-map.html";

// The web address around a column (0-based) of a line: http://, https:// or www. up to the
// next space or quote, without trailing punctuation (".", ",", ")" ...). A "www." address gets
// "https://" in front. nullopt when the column is not on one.
std::optional<std::string> urlAt(const std::string& line, int column);

// The memory address around a column: a number literal from 0 to $FFFF written as $d020,
// 0xd020 or 53280. Not an address: an immediate value (#$10, #53280), a binary literal, a
// digit inside a name (loop2) and, with basic, the line number at the start of the line.
// In BASIC a number may follow a keyword directly (POKE53280,0).
std::optional<int> addressAt(const std::string& line, int column, bool basic);

// The memory map's page for an address: ".../memory-map.html#/addr/D020".
std::string memoryMapUrl(int address);

// The opcode around a column, upper case ("LDA"): the instruction's mnemonic, after any label
// ("loop: dex", "!: inx") at the start of a statement. Legal mnemonics and the usual names of
// the illegal ones (LAX, SAX, DCP, ISC, SLO, ...). A Kick Assembler size suffix ("lda.z") is
// not part of it. Not an opcode: the word in a comment, a label or symbol named like one
// ("inc:", "lda = 2") and a directive (".byte").
std::optional<std::string> opcodeAt(const std::string& line, int column);

// Whether a mnemonic (upper case) is one of the 6510's undocumented opcodes.
bool isIllegalOpcode(const std::string& mnemonic);

// Commodore Navigator has no page per opcode: its opcode table, legal or illegal to match the
// mnemonic (".../memory-map.html#/opcodes/legal"), where the Find box narrows it down.
std::string opcodeUrl(const std::string& mnemonic);

}  // namespace c64::links
