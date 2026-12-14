// Hardware test files: parsing, bytes with ??, the screen as text, JUnit XML.
#include "c64core/HardwareTest.hpp"

#include <gtest/gtest.h>

#include <filesystem>

using namespace c64::hwtest;

TEST(HardwareTest, ParsesEveryStep) {
  const std::string json = R"({
    "name": "S", "symbols": "build/main.vs", "screen": "$0800",
    "tests": [ { "name": "one", "steps": [
      { "run": "build/main.prg" }, { "mount": "d.d64" }, { "reset": true }, { "wait": 250 },
      { "waitScreen": "HELLO", "row": 2, "timeout": 900 }, { "expectScreen": "WORLD" },
      { "expectMemory": "$d020", "bytes": "0e ?? ff" }, { "waitMemory": "marker+1", "bytes": "42" },
      { "write": 53280, "bytes": "00" }, { "type": "LIST\n" } ] },
      { "steps": [ { "reset": true } ] } ] })";
  std::string error;
  const auto s = parseSuite(json, "/p", &error);
  ASSERT_TRUE(s) << error;
  EXPECT_EQ(s->name, "S");
  EXPECT_EQ(s->symbols, "/p/build/main.vs");
  EXPECT_EQ(s->screen, 0x0800);
  ASSERT_EQ(s->tests.size(), 2u);
  EXPECT_EQ(s->tests[1].name, "test 2");
  const auto& st = s->tests[0].steps;
  ASSERT_EQ(st.size(), 10u);
  EXPECT_EQ(st[0].action, Action::Run);
  EXPECT_EQ(st[0].file, "/p/build/main.prg");
  EXPECT_EQ(st[1].action, Action::Mount);
  EXPECT_EQ(st[3].ms, 250);
  EXPECT_EQ(st[4].row, 2);
  EXPECT_EQ(st[4].timeoutMs, 900);
  EXPECT_EQ(st[5].row, -1);
  EXPECT_EQ(st[6].bytes, (c64::Bytes{0x0e, 0x00, 0xff}));
  EXPECT_EQ(st[6].any, (std::vector<bool>{false, true, false}));
  EXPECT_EQ(st[6].describe(), "expectMemory $d020 0e ?? ff");
  EXPECT_EQ(st[7].address, "marker+1");
  EXPECT_EQ(st[8].address, "53280");
  EXPECT_EQ(st[9].text, "LIST\n");
}

TEST(HardwareTest, Errors) {
  std::string e;
  EXPECT_FALSE(parseSuite("nope", "/", &e));
  EXPECT_NE(e.find("not JSON"), std::string::npos);
  EXPECT_FALSE(parseSuite(R"({"tests": []})", "/", &e));
  EXPECT_FALSE(parseSuite(R"({"tests": [{"name":"x","steps":[{"wait": 1, "reset": true}]}]})", "/", &e));
  EXPECT_NE(e.find("x, step 1"), std::string::npos);
  EXPECT_FALSE(parseSuite(R"({"tests": [{"steps":[{"expectMemory": "$0400", "bytes": "zz"}]}]})", "/", &e));
  EXPECT_FALSE(parseSuite(R"({"tests": [{"steps":[{"write": "$0400", "bytes": "??"}]}]})", "/", &e));
  EXPECT_FALSE(parseSuite(R"({"tests": [{"steps":[{"wait": "soon"}]}]})", "/", &e));
  EXPECT_NE(e.find("wrong type"), std::string::npos);
  EXPECT_FALSE(parseSuite(R"({"tests": [{"steps":[{"expectScreen": "A", "row": 30}]}]})", "/", &e));
}

TEST(HardwareTest, BytesAndScreen) {
  EXPECT_TRUE(bytesMatch({1, 2, 3}, {1, 0, 3}, {false, true, false}));
  EXPECT_FALSE(bytesMatch({1, 2, 3}, {1, 0, 3}, {false, false, false}));
  EXPECT_FALSE(bytesMatch({1}, {1, 2}, {}));
  EXPECT_EQ(hex({0x0e, 0xff}), "0e ff");
  c64::Bytes screen(1000, 0x20);
  const std::string hello = "HELLO, WORLD 64!";
  for (std::size_t i = 0; i < hello.size(); ++i) {
    char c = hello[i];
    screen[40 + i] = static_cast<std::uint8_t>(c >= 'A' && c <= 'Z' ? c - 'A' + 1 : c);
  }
  screen[40] |= 0x80;   // reversed H still reads H
  EXPECT_TRUE(screenShows(screen, "hello, world 64!"));
  EXPECT_TRUE(screenShows(screen, "WORLD", 1));
  EXPECT_FALSE(screenShows(screen, "WORLD", 0));
  EXPECT_FALSE(screenShows(screen, "GOODBYE"));
  EXPECT_EQ(screenLines(screen).size(), 25u);
  EXPECT_EQ(screenLines(screen)[1].substr(0, 5), "HELLO");
}

TEST(HardwareTest, JUnitXml) {
  Suite s;
  s.name = "Suite <1>";
  CaseResult ok{"passes", true, false, "", 0.25, {"ok  run main.prg (12 ms)"}};
  CaseResult bad{"fails & says why", false, false, "expectMemory $02 42: found 41", 1.5, {}};
  CaseResult skip{"skipped", false, true, "stopped", 0, {}};
  const std::string x = junitXml(s, {ok, bad, skip}, "Ultimate at http://u64", "2026-12-13T07:00:00");
  EXPECT_NE(x.find("<testsuite name=\"Suite &lt;1&gt;\" tests=\"3\" failures=\"1\" errors=\"0\" skipped=\"1\" time=\"1.750\""),
            std::string::npos)
      << x;
  EXPECT_NE(x.find("<testcase classname=\"Suite &lt;1&gt;\" name=\"fails &amp; says why\" time=\"1.500\">"), std::string::npos);
  EXPECT_NE(x.find("<failure message=\"expectMemory $02 42: found 41\">"), std::string::npos);
  EXPECT_NE(x.find("<skipped message=\"stopped\"/>"), std::string::npos);
  EXPECT_NE(x.find("<system-out>ok  run main.prg (12 ms)\n</system-out>"), std::string::npos);
}

TEST(HardwareTest, TheSampleParses) {
  std::string e;
  const auto s = loadSuite(std::string(C64W_SAMPLES_DIR) + "/HardwareTests/HardwareTests.hwtest.json", &e);
  ASSERT_TRUE(s) << e;
  EXPECT_EQ(s->tests.size(), 3u);
  EXPECT_EQ(std::filesystem::path(s->symbols).filename(), "main.vs");
}
