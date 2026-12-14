#pragma once
// Automated tests that run a program on a C64 (the Ultimate, or VICE) and check its memory and
// screen. A test file (*.hwtest.json):
//
//   {
//     "name": "HelloTest",
//     "symbols": "build/main.vs",          optional: labels for addresses (Kick Assembler's .vs)
//     "screen": "$0400",                   optional: where the text screen is
//     "tests": [
//       { "name": "prints its greeting",
//         "steps": [
//           { "run": "build/main.prg" },                     PRG, disk image (mounted, first program), CRT
//           { "waitScreen": "HELLO", "timeout": 5000 },      until the screen shows the text
//           { "expectScreen": "HELLO", "row": 0 },           now (row: one line, else anywhere)
//           { "expectMemory": "$d020", "bytes": "0e" },      the bytes at the address (?? = any)
//           { "waitMemory": "marker", "bytes": "42", "timeout": 3000 },
//           { "write": "$d020", "bytes": "00" },
//           { "type": "LIST\n" },                            into the keyboard buffer
//           { "wait": 500 },                                 milliseconds
//           { "reset": true },
//           { "mount": "build/data.d64" }                    mount only (Ultimate: drive A)
//         ] } ] }
//
// Paths are relative to the test file. Addresses are "$hex", "0x..", decimal or a label (with
// +/- offsets). Text on the screen is compared case-insensitively, screen codes read as the
// upper case / graphics set shows them.

#include "c64core/BinaryIO.hpp"

#include <optional>
#include <string>
#include <vector>

namespace c64::hwtest {

enum class Action { Run, Mount, Reset, Wait, WaitScreen, WaitMemory, ExpectScreen, ExpectMemory, Write, Type };
const char* toString(Action a);

struct Step {
  Action action = Action::Wait;
  std::string file;       // Run, Mount: absolute path
  std::string address;    // memory steps: as written (resolved when it runs)
  Bytes bytes;            // memory steps: the bytes (expect: with mask)
  std::vector<bool> any;  // expect/wait memory: true where the byte is "??"
  std::string text;       // screen steps, Type
  int row = -1;           // ExpectScreen / WaitScreen: one row (0-24), -1 anywhere
  int ms = 0;             // Wait
  int timeoutMs = 5000;   // WaitScreen / WaitMemory
  std::string describe() const;   // "waitScreen HELLO", for the log
};

struct TestCase {
  std::string name;
  std::vector<Step> steps;
};

struct Suite {
  std::string name;
  std::string path;       // the test file
  std::string symbols;    // absolute path, empty for none
  std::uint16_t screen = 0x0400;
  std::vector<TestCase> tests;
};

// Parses a test file's text. baseDir: the folder paths are relative to.
std::optional<Suite> parseSuite(const std::string& json, const std::string& baseDir, std::string* error = nullptr);
std::optional<Suite> loadSuite(const std::string& path, std::string* error = nullptr);

// "0e ff ??" / "0eff??" -> bytes (and which are "any"); nullopt if it isn't hex.
std::optional<std::pair<Bytes, std::vector<bool>>> parseBytes(const std::string& text);
bool bytesMatch(const Bytes& actual, const Bytes& expected, const std::vector<bool>& any);
std::string hex(const Bytes& b);   // "0e ff"

// The screen (40 x 25 screen codes) as 25 lines of text, trailing spaces kept.
std::vector<std::string> screenLines(const Bytes& screen, int columns = 40);
// Whether the text is on the screen: on line row, or anywhere when row < 0 (case-insensitive).
bool screenShows(const Bytes& screen, const std::string& text, int row = -1);

struct CaseResult {
  std::string name;
  bool passed = false;
  bool skipped = false;
  std::string failure;            // what failed (the step and why)
  double seconds = 0;
  std::vector<std::string> log;   // what each step did
};

// JUnit XML (one <testsuite>), as CI servers read it.
std::string junitXml(const Suite& suite, const std::vector<CaseResult>& results, const std::string& target,
                     const std::string& timestamp);

}  // namespace c64::hwtest
