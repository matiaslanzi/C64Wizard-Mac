// The search engine: match case, whole word, regular expressions, replacement with groups,
// matches across lines, line hits and the text-file checks.
#include "FileTypes.hpp"
#include "TextSearch.hpp"

#include <QTest>

using search::Options;

class SearchTests : public QObject {
  Q_OBJECT
private slots:
  void plainIgnoresCaseByDefault() {
    const auto m = search::findAll("LDA lda Lda", "lda", Options{});
    QCOMPARE(m.size(), 3);
    QCOMPARE(m[1].start, 4);
    QCOMPARE(m[1].length, 3);
  }
  void matchCase() { QCOMPARE(search::findAll("LDA lda Lda", "lda", Options{true, false, false}).size(), 1); }
  void plainIsLiteral() {
    // regex characters in a plain query are literal
    QCOMPARE(search::findAll("lda #$10\nlda ($fb),y", "($fb),y", Options{}).size(), 1);
    QCOMPARE(search::findAll("a.b axb", "a.b", Options{}).size(), 1);
  }
  void wholeWord() {
    const QString t = "counter counter2 mycounter counter.lo counter";
    const auto m = search::findAll(t, "counter", Options{false, true, false});
    QCOMPARE(m.size(), 3);   // counter, counter(.lo), counter
    QCOMPARE(m[0].start, 0);
    QCOMPARE(m[1].start, static_cast<int>(t.indexOf("counter.lo")));
  }
  void regex() {
    const auto m = search::findAll("lda #$10\nsta $d020\nlda #$ff", R"(\$[0-9a-f]{2}\b)", Options{false, false, true});
    QCOMPARE(m.size(), 2);
    QCOMPARE(m[0].captures.value(0), QString("$10"));
    QCOMPARE(m[1].captures.value(0), QString("$ff"));
  }
  void regexAnchorsAreLines() {
    QCOMPARE(search::findAll("lda\n  lda\nlda", "^lda", Options{false, false, true}).size(), 2);
    QCOMPARE(search::findAll("a;\nb;\n", ";$", Options{false, false, true}).size(), 2);
  }
  void badPattern() {
    QString error;
    const auto re = search::compile("(lda", Options{false, false, true}, &error);
    QVERIFY(!re.isValid());
    QVERIFY(!error.isEmpty());
    QVERIFY(search::findAll("lda", re).isEmpty());
    search::compile("(lda", Options{}, &error);   // plain: fine
    QVERIFY(error.isEmpty());
  }
  void emptyQueryFindsNothing() { QVERIFY(search::findAll("abc", "", Options{}).isEmpty()); }
  void emptyRegexMatchesAreSkipped() { QVERIFY(search::findAll("abc", "x*", Options{false, false, true}).isEmpty()); }
  void limit() { QCOMPARE(search::findAll("aaaaaaaaaa", "a", Options{}, 4).size(), 4); }

  void replacePlain() {
    int n = 0;
    QCOMPARE(search::replaceAll("lda lda LDA", "lda", "ldx", Options{}, &n), QString("ldx ldx ldx"));
    QCOMPARE(n, 3);
    // a plain replacement is literal ($1 stays)
    QCOMPARE(search::replaceAll("a", "a", "$1\\n", Options{}), QString("$1\\n"));
  }
  void replaceWithGroups() {
    const Options re{false, false, true};
    QCOMPARE(search::replaceAll("lda #$10", R"(lda #\$(\w+))", R"(ldx #$\1)", re), QString("ldx #$10"));
    QCOMPARE(search::replaceAll("lda #$10", R"(lda #\$(\w+))", "ldx #$$$1", re), QString("ldx #$10"));
    QCOMPARE(search::replaceAll("ab", "(a)(b)", "$2$1\\0", re), QString("baab"));
    QCOMPARE(search::replaceAll("x", "x", "a\\nb\\tc\\\\", re), QString("a\nb\tc\\"));
    QCOMPARE(search::replaceAll("abcdefghijk", "(a)(b)(c)(d)(e)(f)(g)(h)(i)(j)(k)", "\\11-\\1", re), QString("k-a"));
  }
  void multiLine() {
    const Options re{false, false, true};
    const QString t = "  lda #0\n  sta $d020\n  rts\n";
    const auto m = search::findAll(t, R"(lda #0\n\s*sta)", re);
    QCOMPARE(m.size(), 1);
    QCOMPARE(search::replaceAll(t, R"(lda #0\n(\s*)sta)", "lda #1\\n\\1stx", re), QString("  lda #1\n  stx $d020\n  rts\n"));
    const auto hits = search::lineHits(t, m);
    QCOMPARE(hits.size(), 1);
    QCOMPARE(hits[0].line, 1);
    QCOMPARE(hits[0].length, 6);        // cut at the line end
    QCOMPARE(hits[0].matchLength, m[0].length);
  }
  void lineHits() {
    const QString t = "one\n  two two\nthree";
    const auto hits = search::lineHits(t, search::findAll(t, "two", Options{}));
    QCOMPARE(hits.size(), 2);
    QCOMPARE(hits[0].line, 2);
    QCOMPARE(hits[0].column, 2);
    QCOMPARE(hits[1].column, 6);
    QCOMPARE(hits[1].lineText, QString("  two two"));
    QCOMPARE(search::lineHits("x\ny", search::findAll("x\ny", "y", Options{}))[0].line, 2);
  }
  void textFilesOnly() {
    QVERIFY(filetypes::isSearchable("/p/main.asm"));
    QVERIFY(filetypes::isSearchable("/p/PROG.BAS"));
    QVERIFY(filetypes::isSearchable("/p/macros.inc"));
    QVERIFY(!filetypes::isSearchable("/p/disk.d64"));
    QVERIFY(!filetypes::isSearchable("/p/sprites.spriteproject"));
    QVERIFY(!filetypes::isSearchable("/p/game.prg"));
    QVERIFY(!filetypes::isSearchable("/p/Demo.c64proj"));
    QVERIFY(search::looksBinary(QByteArray("ab\0cd", 5)));
    QVERIFY(!search::looksBinary("lda #0\n"));
  }
};

QTEST_MAIN(SearchTests)
#include "test_search.moc"
