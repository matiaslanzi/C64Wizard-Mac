// Source tools: BASIC renumbering and clean-up, Kick Assembler re-indenting.
// The cross-checks run petcat (VICE) and Kick Assembler on every sample and tutorial when
// they are installed: the tools must not change what the C64 gets.

#include "c64core/SourceTools.hpp"
#include "c64core/Toolchain.hpp"

#include <gtest/gtest.h>

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <unistd.h>

using namespace c64;
namespace fs = std::filesystem;

namespace {

std::string readText(const fs::path& p) {
  std::ifstream f(p, std::ios::binary);
  std::stringstream s;
  s << f.rdbuf();
  return s.str();
}
void writeText(const fs::path& p, const std::string& s) {
  std::ofstream f(p, std::ios::binary);
  f << s;
}
std::vector<unsigned char> readBin(const fs::path& p) {
  std::ifstream f(p, std::ios::binary);
  return {std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>()};
}

std::string petcatPath() {
  const char* custom = std::getenv("C64W_X64SC");
  return PetcatBuild::petcatNextTo(custom ? custom : "/Applications/vice-arm64-gtk3-3.10/bin/x64sc");
}

std::string kickAssJar() {
  if (const char* j = std::getenv("C64W_KICKASS_JAR")) return j;
  return C64W_KICKASS_JAR;
}

std::string quote(const std::string& s) { return "'" + s + "'"; }

// tokenizes a listing with petcat; empty if petcat failed
std::vector<unsigned char> petcat(const fs::path& dir, const std::string& name, const std::string& text) {
  const fs::path src = dir / (name + ".bas"), prg = dir / (name + ".prg");
  writeText(src, text);
  fs::remove(prg);
  PetcatBuild b;
  b.petcat = petcatPath();
  b.source = src.string();
  b.output = prg.string();
  std::string cmd;
  for (const auto& a : b.commandLine()) cmd += quote(a) + " ";
  if (std::system((cmd + ">/dev/null 2>&1").c_str()) != 0) return {};
  return readBin(prg);
}

struct TokenLine {
  int number;
  std::vector<unsigned char> bytes;
};
std::vector<TokenLine> tokenLines(const std::vector<unsigned char>& prg) {
  std::vector<TokenLine> out;
  std::size_t i = 2;
  while (i + 4 <= prg.size()) {
    if (prg[i] == 0 && prg[i + 1] == 0) break;
    TokenLine l;
    l.number = prg[i + 2] | (prg[i + 3] << 8);
    i += 4;
    while (i < prg.size() && prg[i] != 0) l.bytes.push_back(prg[i++]);
    ++i;
    out.push_back(l);
  }
  return out;
}
std::vector<unsigned char> withoutDigits(std::vector<unsigned char> b) {
  std::vector<unsigned char> o;
  for (unsigned char c : b)
    if (!(c >= '0' && c <= '9')) o.push_back(c);
    else if (o.empty() || o.back() != '#') o.push_back('#');
  return o;
}
std::vector<unsigned char> withoutSpaces(std::vector<unsigned char> b) {
  b.erase(std::remove(b.begin(), b.end(), ' '), b.end());
  return b;
}

std::vector<fs::path> files(const fs::path& root, const std::string& ext) {
  std::vector<fs::path> out;
  if (!fs::exists(root)) return out;
  for (const auto& e : fs::recursive_directory_iterator(root))
    if (e.is_regular_file() && e.path().extension() == ext && e.path().string().find("/build/") == std::string::npos)
      out.push_back(e.path());
  std::sort(out.begin(), out.end());
  return out;
}

std::vector<fs::path> basicCorpus() {
  auto a = files(C64W_SAMPLES_DIR, ".bas");
  auto b = files(C64W_TUTORIALS_DIR, ".bas");
  a.insert(a.end(), b.begin(), b.end());
  return a;
}

}  // namespace

// ---- BASIC ------------------------------------------------------------------------------

TEST(BasicScan, KeywordsAsTheC64FindsThem) {
  // "good" holds GO, "fort" FOR; strings, REM and DATA are not tokenized
  auto kinds = [](const std::string& s) {
    std::string out;
    for (const auto& t : basic::scan(s)) {
      switch (t.kind) {
        case basic::Token::Kind::Keyword:
          out += "[" + basic::keywords()[static_cast<std::size_t>(t.keyword)] + "]";
          break;
        case basic::Token::Kind::String:
          out += "S";
          break;
        case basic::Token::Kind::Rem:
          out += "R";
          break;
        case basic::Token::Kind::Data:
          out += "D";
          break;
        case basic::Token::Kind::ControlCode:
          out += "C";
          break;
        case basic::Token::Kind::Space:
          out += "_";
          break;
        default:
          out += s[static_cast<std::size_t>(t.pos)];
      }
    }
    return out;
  };
  EXPECT_EQ(kinds("good=1"), "[go]od[=]1");
  EXPECT_EQ(kinds("fort=1"), "[for]t[=]1");
  EXPECT_EQ(kinds("print \"goto 10\":rem goto 20"), "[print]_S:[rem]R");
  EXPECT_EQ(kinds("data 10,\"a:b\",goto:goto 5"), "[data]D:[goto]_5");
  EXPECT_EQ(kinds("PRINT#1,A$"), "[print#]1,A$");
  EXPECT_EQ(kinds("{clr}"), "C");
}

TEST(BasicRenumber, EveryKindOfReference) {
  const std::string src =
      "5 rem start\n"
      "10 on x goto 100, 200,300:on y gosub 300\n"
      "20 if a=1 then 100\n"
      "30 if a=2 then goto 200\n"
      "40 go to 300:gosub 100\n"
      "50 run 100:list 100-200:list -300:list 200-\n"
      "60 restore 300\n"
      "100 print \"goto 200\":rem gosub 300\n"
      "200 data 100,200,300\n"
      "300 print {clr}:goto100";
  basic::RenumberOptions o;
  o.start = 1000;
  o.step = 5;
  const auto r = basic::renumber(src, o);
  ASSERT_TRUE(r.ok()) << r.error;
  EXPECT_EQ(r.text,
            "1000 rem start\n"
            "1005 on x goto 1035, 1040,1045:on y gosub 1045\n"
            "1010 if a=1 then 1035\n"
            "1015 if a=2 then goto 1040\n"
            "1020 go to 1045:gosub 1035\n"
            "1025 run 1035:list 1035-1040:list -1045:list 1040-\n"
            "1030 restore 1045\n"
            "1035 print \"goto 200\":rem gosub 300\n"
            "1040 data 100,200,300\n"
            "1045 print {clr}:goto1035");
  EXPECT_EQ(r.renumbered, 10);
  EXPECT_EQ(r.referencesChanged, 15);
  EXPECT_TRUE(r.problems.empty());
}

TEST(BasicRenumber, KnownCases) {
  // the classic renumber cases
  basic::RenumberOptions o;
  o.start = 10;
  o.step = 3;
  EXPECT_EQ(basic::renumber("20 IFA=1THEN 20", o).text, "10 IFA=1THEN 10");
  EXPECT_EQ(basic::renumber("10 GOTO 300\n300 GOTO 10", o).text, "10 GOTO 13\n13 GOTO 10");
  EXPECT_EQ(basic::renumber("10 ONXGOSUB100,400,700\n100PRINTA\n400 PRINTB\n700 PRINTC", o).text,
            "10 ONXGOSUB13,16,19\n13PRINTA\n16 PRINTB\n19 PRINTC");
}

TEST(BasicRenumber, MissingTargetsAreKeptAndReported) {
  const auto r = basic::renumber("10 goto 20\n20 gosub 999:goto 10", {});
  ASSERT_TRUE(r.ok());
  EXPECT_EQ(r.text, "10 goto 20\n20 gosub 999:goto 10");
  ASSERT_EQ(r.problems.size(), 1u);
  EXPECT_EQ(r.problems[0].line, 1);
  EXPECT_EQ(r.problems[0].message, "Line 20: GOSUB 999 goes to a line that isn't there (kept as it is)");
}

TEST(BasicRenumber, OnlyARange) {
  const std::string src = "10 goto 30\n20 a=1\n30 b=2\n40 goto 20\n100 goto 40";
  basic::RenumberOptions o;
  o.from = 20;
  o.to = 40;
  o.start = 50;
  o.step = 10;
  const auto r = basic::renumber(src, o);
  // 10 comes before, so the range can't start at or below 10; 100 comes after, so it must end below it
  EXPECT_EQ(r.status, basic::RenumberResult::Status::Ok) << r.error;
  EXPECT_EQ(r.text, "10 goto 60\n50 a=1\n60 b=2\n70 goto 50\n100 goto 70");
  o.start = 5;
  EXPECT_EQ(basic::renumber(src, o).status, basic::RenumberResult::Status::Overlap);
  o.start = 80;
  EXPECT_EQ(basic::renumber(src, o).status, basic::RenumberResult::Status::Overlap);
  o.from = 500;
  o.to = 600;
  EXPECT_EQ(basic::renumber(src, o).status, basic::RenumberResult::Status::NothingToDo);
}

TEST(BasicRenumber, RefusesWhatCantWork) {
  basic::RenumberOptions o;
  o.start = 63990;
  o.step = 10;
  auto r = basic::renumber("10 a=1\n20 b=2", o);
  EXPECT_EQ(r.status, basic::RenumberResult::Status::Overflow);
  EXPECT_NE(r.error.find("64000"), std::string::npos) << r.error;
  EXPECT_EQ(basic::renumber("20 a=1\n10 b=2", {}).status, basic::RenumberResult::Status::OutOfOrder);
  EXPECT_EQ(basic::renumber("10 a=1\n10 b=2", {}).status, basic::RenumberResult::Status::Duplicate);
  o.step = 0;
  EXPECT_EQ(basic::renumber("10 a=1", o).status, basic::RenumberResult::Status::BadValues);
}

TEST(BasicRenumber, UnnumberedAndBlankLinesStay) {
  const auto r = basic::renumber("\n  5 goto 7\n\n7 end\r\n", {});
  ASSERT_TRUE(r.ok());
  EXPECT_EQ(r.text, "\n  10 goto 20\n\n20 end\r\n");
}

TEST(BasicOrder, SortAndFind) {
  int bad = -1;
  EXPECT_TRUE(basic::inOrder("10 a\n20 b"));
  EXPECT_FALSE(basic::inOrder("10 a\n30 b\n20 c", &bad));
  EXPECT_EQ(bad, 2);
  EXPECT_EQ(basic::sortByNumber("rem\n30 c\n\n10 a\n20 b"), "rem\n10 a\n20 b\n30 c\n");
  EXPECT_EQ(basic::findLine("10 a\n30 b\n40 c", 30), 1);
  EXPECT_EQ(basic::findLine("10 a\n30 b\n40 c", 31), 2);
  EXPECT_EQ(basic::findLine("10 a\n30 b", 99), -1);
}

TEST(BasicTools, ToggleRem) {
  EXPECT_EQ(basic::toggleRem("10 print\n\n20 goto 10"), "10 rem print\n\n20 rem goto 10");
  EXPECT_EQ(basic::toggleRem("10 rem print\n20 rem goto 10"), "10 print\n20 goto 10");
  EXPECT_EQ(basic::toggleRem("10 rem a\n20 b"), "10 rem rem a\n20 rem b");
  EXPECT_EQ(basic::toggleRem("10print"), "10 rem print");
}

TEST(BasicTools, CrunchKeepsTheProgram) {
  EXPECT_EQ(basic::crunch("10 for i = 1 to 10 : print \"a  b\" ; i : next i"), "10fori=1to10:print\"a  b\";i:nexti");
  // "f or" crunched would read FOR: that space stays
  EXPECT_EQ(basic::crunch("10 x = f or y"), "10x=f ory");
  EXPECT_EQ(basic::crunch("10 rem  keep  this\n20 data  1, 2"), "10rem  keep  this\n20data  1, 2");
}

TEST(BasicTools, AddSpaces) {
  EXPECT_EQ(basic::addSpaces("10ifa=1then20"), "10 if a=1 then 20");
  EXPECT_EQ(basic::addSpaces("10 fori=1to10step-1:printchr$(65);:nexti"), "10 for i=1 to 10 step -1:print chr$(65);:next i");
  EXPECT_EQ(basic::addSpaces("10 print \"ifa\""), "10 print \"ifa\"");
  EXPECT_EQ(basic::addSpaces("10 if a then 20"), "10 if a then 20");  // nothing to add
}

TEST(BasicTools, Lowercase) {
  EXPECT_EQ(basic::lowercase("10 PRINT \"HELLO\":REM HI {CLR}", false), "10 print \"HELLO\":rem HI {CLR}");
  EXPECT_EQ(basic::lowercase("10 PRINT \"HELLO{CLR}\":REM HI", true), "10 print \"hello{CLR}\":rem hi");
}

TEST(BasicTools, InsertLineNumbers) {
  auto r = basic::insertLineNumbers("print \"hi\"\n\n  goto 10", 10, 10);
  ASSERT_TRUE(r.ok) << r.error;
  EXPECT_EQ(r.text, "10 print \"hi\"\n\n20 goto 10");
  EXPECT_FALSE(basic::insertLineNumbers("print\n20 end", 10, 10).ok);
  EXPECT_FALSE(basic::insertLineNumbers("a\nb", 63995, 10).ok);
}

// petcat still tokenizes every sample and tutorial after the tools: renumbered lines have
// the new numbers and otherwise the same tokens; crunched and spaced lines the same tokens
// apart from spaces.
TEST(BasicPetcat, ToolsKeepWhatPetcatMakes) {
  if (!fs::exists(petcatPath())) GTEST_SKIP() << "petcat not found at " << petcatPath();
  const fs::path dir = fs::temp_directory_path() / ("c64w-basictools-" + std::to_string(::getpid()));
  fs::create_directories(dir);
  int checked = 0;
  for (const auto& file : basicCorpus()) {
    SCOPED_TRACE(file.string());
    const std::string src = readText(file);
    const auto before = tokenLines(petcat(dir, "a", src));
    ASSERT_FALSE(before.empty());
    basic::RenumberOptions o;
    o.start = 1000;
    o.step = 7;
    const auto r = basic::renumber(src, o);
    ASSERT_TRUE(r.ok()) << r.error;
    EXPECT_TRUE(r.problems.empty()) << r.problems[0].message;
    const auto after = tokenLines(petcat(dir, "b", r.text));
    ASSERT_EQ(after.size(), before.size());
    for (std::size_t i = 0; i < after.size(); ++i) {
      EXPECT_EQ(after[i].number, 1000 + 7 * static_cast<int>(i));
      EXPECT_EQ(withoutDigits(after[i].bytes), withoutDigits(before[i].bytes)) << "line " << before[i].number;
    }
    for (const std::string& tool : {std::string("crunch"), std::string("spaces")}) {
      const std::string t = tool == "crunch" ? basic::crunch(src) : basic::addSpaces(src);
      const auto other = tokenLines(petcat(dir, "c", t));
      ASSERT_EQ(other.size(), before.size()) << tool;
      for (std::size_t i = 0; i < other.size(); ++i)
        EXPECT_EQ(withoutSpaces(other[i].bytes), withoutSpaces(before[i].bytes)) << tool << " line " << before[i].number;
    }
    ++checked;
  }
  EXPECT_GE(checked, 30);
  fs::remove_all(dir);
}

// ---- Kick Assembler -----------------------------------------------------------------------

TEST(AsmFormat, LayoutRules) {
  kickass::FormatOptions o;
  o.commentColumn = 32;
  const std::string src =
      "#import \"lib.asm\"\n"
      "   .const SCREEN=$0400\n"
      "BasicUpstart2(start)\n"
      "  * = $0810 \"Main\"\n"
      "start:   sei   // no interrupts\n"
      "lda   #0\n"
      "!loop:  sta SCREEN,x\n"
      "  !:\n"
      " inx\n"
      "   bne !loop-\n"
      "\n"
      "   :SetBorder(1)\n"
      "        .for (var i=0; i<2; i++) {\n"
      "    lda #i\n"
      ".if (i==1) {\n"
      "nop\n"
      "}\n"
      "     }\n"
      "  // a comment\n"
      "// at the left\n"
      "data: .byte 1,2,3\n"
      ".macro M(a) {\n"
      "lda #a\n"
      "}\n"
      "scope: {\n"
      "  .label x = 2\n"
      "rts\n"
      "}";
  EXPECT_EQ(kickass::format(src, o),
            "#import \"lib.asm\"\n"
            ".const SCREEN=$0400\n"
            "BasicUpstart2(start)\n"
            "* = $0810 \"Main\"\n"
            "start:  sei                     // no interrupts\n"
            "        lda #0\n"
            "!loop:  sta SCREEN,x\n"
            "!:\n"
            "        inx\n"
            "        bne !loop-\n"
            "\n"
            "        :SetBorder(1)\n"
            "        .for (var i=0; i<2; i++) {\n"
            "          lda #i\n"
            "          .if (i==1) {\n"
            "            nop\n"
            "          }\n"
            "        }\n"
            "// a comment\n"
            "// at the left\n"
            "data:   .byte 1,2,3\n"
            ".macro M(a) {\n"
            "        lda #a\n"
            "}\n"
            "scope: {\n"
            "  .label x = 2\n"
            "        rts\n"
            "}");
}

TEST(AsmFormat, CommentsStringsAndTabs) {
  kickass::FormatOptions o;
  const std::string src =
      "/* a block\n"
      "      comment { with braces\n"
      "*/\n"
      "  lda #'{'   /* inline */\n"
      "  .text \"a  {  b\"  // keep  spacing  inside\n"
      "label:lda  ( ptr ),y";
  EXPECT_EQ(kickass::format(src, o),
            "/* a block\n"
            "      comment { with braces\n"
            "*/\n"
            "        lda #'{'   /* inline */\n"
            "        .text \"a  {  b\"                 // keep  spacing  inside\n"
            "label:  lda ( ptr ),y");
  o.useTabs = true;
  o.mnemonicCase = kickass::MnemonicCase::Upper;
  EXPECT_EQ(kickass::format("x: lda #1 // c\n  rts", o), "x:\t\tLDA\t#1\t\t\t\t\t\t\t// c\n\t\tRTS");
}

TEST(AsmFormat, CaseAndComments) {
  EXPECT_EQ(kickass::setMnemonicCase("start: lda #$ff // lda\n  .byte 1\n  JMP start", kickass::MnemonicCase::Upper),
            "start: LDA #$ff // lda\n  .byte 1\n  JMP start");
  EXPECT_EQ(kickass::setMnemonicCase("  LDA.ABS $10\nlda: nop", kickass::MnemonicCase::Lower), "  lda.abs $10\nlda: nop");
  EXPECT_EQ(kickass::toggleLineComment("    lda #0\n\n  sta $d020"), "  //   lda #0\n\n  // sta $d020");
  EXPECT_EQ(kickass::toggleLineComment("  //   lda #0\n\n  // sta $d020"), "    lda #0\n\n  sta $d020");
}

TEST(AsmNumbers, Convert) {
  EXPECT_EQ(kickass::convertNumber("$ff", kickass::NumberBase::Decimal), "255");
  EXPECT_EQ(kickass::convertNumber("255", kickass::NumberBase::Binary), "%11111111");
  EXPECT_EQ(kickass::convertNumber("%101", kickass::NumberBase::Hex), "$05");
  EXPECT_EQ(kickass::convertNumber("53280", kickass::NumberBase::Hex), "$d020");
  EXPECT_EQ(kickass::convertNumber("$D020", kickass::NumberBase::Hex), "$D020");
  EXPECT_EQ(kickass::convertNumber("1024", kickass::NumberBase::Binary), "%0000010000000000");
  EXPECT_FALSE(kickass::convertNumber("label", kickass::NumberBase::Hex));
  int n = 0;
  EXPECT_EQ(kickass::convertNumbers("  lda #255  // 255\n  sta label1+1\n  .text \"10\"\n  .var f=1.5", kickass::NumberBase::Hex,
                                    &n),
            "  lda #$ff  // 255\n  sta label1+$01\n  .text \"10\"\n  .var f=1.5");
  EXPECT_EQ(n, 2);
  const auto at = kickass::numberAt("  lda #$d020,x", 8);
  ASSERT_TRUE(at);
  EXPECT_EQ(at->first, 7);
  EXPECT_EQ(at->second, 5);
  EXPECT_FALSE(kickass::numberAt("  lda label", 8));
}

TEST(LineTools, IndentOutdentSort) {
  EXPECT_EQ(lines::indent("a\n\n b", "  "), "  a\n\n   b");
  EXPECT_EQ(lines::outdent("    a\n\tb\n  c\nd", 4), "a\nb\nc\nd");
  EXPECT_EQ(lines::sort("b\nA\nc"), "A\nb\nc");
}

namespace {
std::vector<fs::path> asmProjects() {
  // folders with a main source: the samples, the tutorials and Kick Assembler's examples
  std::vector<fs::path> out;
  for (const auto& root : {fs::path(C64W_SAMPLES_DIR), fs::path(C64W_TUTORIALS_DIR), fs::path(C64W_KICKASS_EXAMPLES)})
    for (const auto& f : files(root, ".asm")) {
      const auto dir = f.parent_path();
      if (std::find(out.begin(), out.end(), dir) == out.end()) out.push_back(dir);
    }
  return out;
}

std::vector<kickass::FormatOptions> optionSets() {
  kickass::FormatOptions a;
  kickass::FormatOptions b;
  b.useTabs = true;
  b.codeColumn = 4;
  b.commentColumn = 0;
  b.blockIndent = 4;
  b.mnemonicCase = kickass::MnemonicCase::Lower;  // Kick Assembler only knows lowercase mnemonics
  kickass::FormatOptions c;
  c.codeColumn = 16;
  c.commentColumn = 48;
  return {a, b, c};
}

// assembles every .asm of a folder copy that has a .c64proj main file or is alone; returns
// file name -> output bytes of all .prg/.bin files Kick Assembler wrote
std::map<std::string, std::vector<unsigned char>> assemble(const fs::path& dir, std::string* log) {
  std::map<std::string, std::vector<unsigned char>> out;
  for (const auto& src : files(dir, ".asm")) {
    const std::string text = readText(src);
    // libraries are #imported by a main file; a main file makes a program
    if (text.find("BasicUpstart") == std::string::npos && text.find("* =") == std::string::npos &&
        text.find("*=") == std::string::npos && text.find(".pc") == std::string::npos)
      continue;
    const fs::path odir = dir / ("out-" + src.stem().string());
    fs::create_directories(odir);
    const std::string cmd = "cd " + quote(dir.string()) + " && java -jar " + quote(kickAssJar()) + " " +
                            quote(src.filename().string()) + " -odir " + quote(odir.string()) + " > " +
                            quote((odir / "log.txt").string()) + " 2>&1";
    const int rc = std::system(cmd.c_str());
    if (log) *log += src.filename().string() + ": " + (rc == 0 ? "ok" : "failed") + "\n";
    if (rc != 0) continue;
    for (const auto& e : fs::directory_iterator(odir)) {
      const auto ext = e.path().extension();
      if (ext == ".prg" || ext == ".bin" || ext == ".sid")
        out[src.filename().string() + "/" + e.path().filename().string()] = readBin(e.path());
    }
  }
  return out;
}
}  // namespace

// Formatting twice gives the same as formatting once, keeps the line count, and only changes
// whitespace and (when asked) the case of mnemonics.
TEST(AsmFormat, IdempotentOnEverySource) {
  int checked = 0;
  for (const auto& dir : asmProjects())
    for (const auto& f : files(dir, ".asm")) {
      SCOPED_TRACE(f.string());
      const std::string src = readText(f);
      for (const auto& o : optionSets()) {
        const std::string once = kickass::format(src, o);
        EXPECT_EQ(kickass::format(once, o), once);
        EXPECT_EQ(splitLines(once).size(), splitLines(src).size());
        auto squash = [&](const std::string& s) {
          std::string t;
          for (char c : s)
            if (c != ' ' && c != '\t')
              t += o.mnemonicCase == kickass::MnemonicCase::Keep ? c : static_cast<char>(std::tolower(c));
          return t;
        };
        EXPECT_EQ(squash(once), squash(src));
      }
      ++checked;
    }
  EXPECT_GE(checked, 60);
}

// Kick Assembler makes the same bytes from every sample, tutorial and example before and
// after re-indenting (with each set of options).
TEST(AsmFormat, KickAssemblerBuildsTheSameBytes) {
  if (kickAssJar().empty() || !fs::exists(kickAssJar())) GTEST_SKIP() << "KickAss.jar not found (set C64W_KICKASS_JAR)";
  if (std::system("java -version >/dev/null 2>&1") != 0) GTEST_SKIP() << "java not found";
  const fs::path tmp = fs::temp_directory_path() / ("c64w-asmformat-" + std::to_string(::getpid()));
  int programs = 0;
  int project = 0;
  for (const auto& dir : asmProjects()) {
    SCOPED_TRACE(dir.string());
    const fs::path a = tmp / std::to_string(project) / "a";
    fs::create_directories(a.parent_path());
    fs::copy(dir, a, fs::copy_options::recursive);
    std::string logA;
    const auto want = assemble(a, &logA);
    if (want.empty()) {
      std::cout << "[ asm ] skipped (does not build as it is): " << dir.filename() << "\n";
      ++project;
      continue;
    }
    // a program that uses random() comes out different every time: check that first
    bool stable = true;
    auto sameAsWant = [&](const std::map<std::string, std::vector<unsigned char>>& m) { return m == want; };
    int set = 0;
    for (const auto& o : optionSets()) {
      const fs::path b = tmp / std::to_string(project) / ("b" + std::to_string(set++));
      fs::copy(dir, b, fs::copy_options::recursive);
      for (const auto& f : files(b, ".asm")) writeText(f, kickass::format(readText(f), o));
      std::string logB;
      const auto got = assemble(b, &logB);
      if (!sameAsWant(got) && stable) {
        const fs::path a2 = tmp / std::to_string(project) / "a2";
        fs::copy(dir, a2, fs::copy_options::recursive);
        if (!sameAsWant(assemble(a2, nullptr))) {
          stable = false;
          std::cout << "[ asm ] skipped (builds differently every time): " << dir.filename() << "\n";
          break;
        }
      }
      EXPECT_EQ(logB, logA);
      ASSERT_EQ(got.size(), want.size());
      for (const auto& [name, bytes] : want) {
        ASSERT_TRUE(got.count(name)) << name;
        EXPECT_TRUE(got.at(name) == bytes) << name << " differs after formatting with option set " << set;
      }
    }
    if (stable) programs += static_cast<int>(want.size());
    ++project;
  }
  std::cout << "[ asm ] " << programs << " program files built the same before and after formatting\n";
  EXPECT_GE(programs, 50);
  fs::remove_all(tmp);
}
