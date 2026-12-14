#pragma once
// Editing tools for source text: BASIC V2 listings in petcat's text format, and Kick
// Assembler sources. Pure text in, text out; the editor applies the result as one undo step.
//
// Line-based tools take and return whole lines joined by '\n'. Unless a tool says
// otherwise, the result has exactly as many lines as the input, so an editor can replace a
// selection of lines with the result.

#include <optional>
#include <string>
#include <vector>

namespace c64 {

// A remark about a line of the text (0-based line index into the text).
struct SourceProblem {
  int line = 0;
  std::string message;
  bool operator==(const SourceProblem&) const = default;
};

std::vector<std::string> splitLines(const std::string& text);
std::string joinLines(const std::vector<std::string>& lines);

namespace basic {

// One BASIC V2 keyword as petcat writes it in text mode (lowercase).
const std::vector<std::string>& keywords();

// The pieces of a line after the line number, as the C64 (and petcat) tokenizes them:
// keywords are matched in the ROM's table order wherever they appear outside strings,
// REM text and DATA items, also inside what looks like a variable name ("good" is GO OD).
struct Token {
  enum class Kind { Keyword, Char, Space, String, Rem, Data, ControlCode };
  Kind kind = Kind::Char;
  int pos = 0;       // offset into the scanned text
  int length = 0;
  int keyword = -1;  // index into keywords() for Kind::Keyword
};
// Keywords are matched without regard to case (petcat itself only tokenizes lowercase).
std::vector<Token> scan(const std::string& body);

// "  20 print" -> number 20, numberPos 2, numberLength 2, body " print"
struct LineInfo {
  bool numbered = false;
  int number = 0;
  int numberPos = 0;
  int numberLength = 0;
  int bodyPos = 0;  // first character after the number (or of the line, unnumbered)
};
LineInfo lineInfo(const std::string& line);

// A reference to a line number inside a line: GOTO, GO TO, GOSUB, THEN, ON..GOTO/GOSUB
// lists, RUN, LIST ranges and RESTORE (BASIC 7 style; V2 ignores it).
struct LineRef {
  int pos = 0;  // offset into the whole line
  int length = 0;
  int target = 0;
  std::string keyword;  // "goto", "gosub", "then", "run", "list", "restore"
};
std::vector<LineRef> lineReferences(const std::string& line);

struct RenumberOptions {
  int start = 10;
  int step = 10;
  int from = 0;      // only lines numbered from..to are renumbered
  int to = 63999;
};

struct RenumberResult {
  enum class Status { Ok, NothingToDo, OutOfOrder, Duplicate, Overflow, Overlap, BadValues };
  Status status = Status::Ok;
  std::string error;          // for every status but Ok
  std::string text;           // the renumbered text (Ok only)
  int renumbered = 0;         // lines that got a new number
  int referencesChanged = 0;  // GOTO/GOSUB/... targets rewritten
  std::vector<SourceProblem> problems;  // references to lines that don't exist (kept as they are)
  bool ok() const { return status == Status::Ok; }
};
RenumberResult renumber(const std::string& text, const RenumberOptions& options);

// True if the line numbers go up from line to line (unnumbered lines are ignored).
// *firstBad gets the 0-based index of the first line that breaks the order.
bool inOrder(const std::string& text, int* firstBad = nullptr);
// Sorts the numbered lines by number (stable). An unnumbered line moves with the numbered
// line above it; unnumbered lines before the first numbered one stay at the top.
std::string sortByNumber(const std::string& text);

// The 0-based index of the text line with this BASIC line number, or of the next higher one;
// -1 if there is none.
int findLine(const std::string& text, int number);

// Comments the lines out with REM after the line number, or takes the REM away again when
// every non-blank line already starts with one.
std::string toggleRem(const std::string& lines);

// Removes the spaces outside strings, REM and DATA (including the one after the line
// number). A space stays where taking it away would make a different keyword appear.
std::string crunch(const std::string& lines);
// Puts a space after the line number and around words (keywords next to names, numbers
// and other keywords): "10 ifa=1then20" -> "10 if a=1 then 20".
std::string addSpaces(const std::string& lines);

// petcat only turns lowercase words into keywords. lowercaseCode() lowercases everything but
// strings, REM text, DATA and {control codes}; with strings too, it is for a listing typed in
// capitals (as the C64 shows it), where the text in quotes is meant as unshifted letters.
std::string lowercase(const std::string& lines, bool stringsToo);

struct NumberingResult {
  bool ok = true;
  std::string error;
  std::string text;
};
// Gives every non-blank line a number (start, start+step, ...). Fails if a line already
// has a number, or the numbers would go past 63999.
NumberingResult insertLineNumbers(const std::string& lines, int start, int step);

}  // namespace basic

namespace kickass {

enum class MnemonicCase { Keep, Lower, Upper };

struct FormatOptions {
  bool useTabs = false;     // fill with tabs (tabWidth wide) where possible
  int tabWidth = 4;
  int codeColumn = 8;       // instructions and data (0-based column)
  int blockIndent = 2;      // per { } level, from the column of the line that opens it
  int mnemonicWidth = 4;    // operands start this far after the mnemonic ("lda #0")
  int commentColumn = 40;   // end-of-line comments; 0 = leave them where they are
  MnemonicCase mnemonicCase = MnemonicCase::Keep;
};

bool isMnemonic(const std::string& word);  // "lda", "LDA", "lda.abs", "slo", ...

// Re-indents the whole text: labels at column 0, instructions and data at the code column
// (deeper inside { } blocks), declarations (.label, .const, .macro, ...) at their block's
// column, operands after the mnemonic, end-of-line comments at the comment column.
// Text inside strings and /* */ comments is not touched, blank lines stay (emptied).
// Lines that could go either way (macro calls, "* =", .if, .for, comments) stay at the
// block's column if they were left of the code column, else go to the code column.
// The result always has as many lines as the text.
std::string format(const std::string& text, const FormatOptions& options);

// Changes the case of the instructions only (not labels, directives, operands or comments).
std::string setMnemonicCase(const std::string& text, MnemonicCase c);

// Comments the lines out with "// " at their smallest indentation, or takes it away when
// every non-blank line is already a // comment.
std::string toggleLineComment(const std::string& lines);

enum class NumberBase { Hex, Decimal, Binary };
// "$ff" -> "255" -> "%11111111"; nullopt if this isn't a number literal.
std::optional<std::string> convertNumber(const std::string& literal, NumberBase to);
// Converts every number literal outside strings, comments and names. *count gets how many.
std::string convertNumbers(const std::string& text, NumberBase to, int* count = nullptr);
// The number literal around a column of a line: start and length, or nullopt.
std::optional<std::pair<int, int>> numberAt(const std::string& line, int column);

}  // namespace kickass

namespace lines {
// Adds one indentation unit at the start of every non-blank line.
std::string indent(const std::string& lines, const std::string& unit);
// Takes up to one unit (a tab, or unit's width in spaces) from the start of every line.
std::string outdent(const std::string& lines, int width);
std::string sort(const std::string& lines);
}  // namespace lines

}  // namespace c64
