// The byte editor's data side: buffer edits with undo and merging, patterns with wildcards,
// find, hex / .byte text and PETSCII typing.
#include "ByteOps.hpp"

#include <QTest>

using bytes::Buffer;

class ByteOpsTests : public QObject {
  Q_OBJECT
private slots:
  void replaceInsertRemoveFill() {
    Buffer b(QByteArray::fromHex("00010203"));
    auto c1 = b.insert(2, QByteArray::fromHex("aabb"));
    QCOMPARE(b.data(), QByteArray::fromHex("0001aabb0203"));
    QVERIFY(b.isModified(2) && b.isModified(3) && !b.isModified(1) && !b.isModified(4));
    auto c2 = b.remove(0, 1);
    QCOMPARE(b.data(), QByteArray::fromHex("01aabb0203"));
    auto c3 = b.fill(1, 3, 0xff);
    QCOMPARE(b.data(), QByteArray::fromHex("01ffffff03"));
    auto c4 = b.overwrite(4, QByteArray::fromHex("eeee"));   // grows past the end
    QCOMPARE(b.data(), QByteArray::fromHex("01ffffffeeee"));
    b.undo(c4);
    b.undo(c3);
    b.undo(c2);
    b.undo(c1);
    QCOMPARE(b.data(), QByteArray::fromHex("00010203"));
    QCOMPARE(b.modifiedCount(), 0);
    b.redo(c1);
    QCOMPARE(b.data(), QByteArray::fromHex("0001aabb0203"));
  }
  void clamps() {
    Buffer b(QByteArray::fromHex("0001"));
    b.replace(10, 5, QByteArray::fromHex("ff"));
    QCOMPARE(b.data(), QByteArray::fromHex("0001ff"));
    b.remove(1, 100);
    QCOMPARE(b.data(), QByteArray::fromHex("00"));
  }
  void markSaved() {
    Buffer b(QByteArray(4, 0));
    b.overwrite(1, "x");
    QCOMPARE(b.modifiedCount(), 1);
    b.markSaved();
    QCOMPARE(b.modifiedCount(), 0);
  }
  void mergeTyping() {
    // typing "a9" then "00" over 4 bytes: one change, undone at once
    Buffer b(QByteArray::fromHex("11223344"));
    auto a = b.overwrite(0, QByteArray::fromHex("a2"));   // first nibble
    auto n = b.overwrite(0, QByteArray::fromHex("a9"));   // second nibble, same byte
    QVERIFY(Buffer::merge(a, n));
    auto m = b.overwrite(1, QByteArray::fromHex("00"));
    QVERIFY(Buffer::merge(a, m));
    auto ins = b.insert(2, QByteArray::fromHex("ee"));   // inserting right after
    QVERIFY(Buffer::merge(a, ins));
    QCOMPARE(b.data(), QByteArray::fromHex("a900ee3344"));
    b.undo(a);
    QCOMPARE(b.data(), QByteArray::fromHex("11223344"));
    QCOMPARE(b.modifiedCount(), 0);
    b.redo(a);
    QCOMPARE(b.data(), QByteArray::fromHex("a900ee3344"));
    // not adjacent: no merge
    auto far = b.overwrite(4, QByteArray::fromHex("00"));
    auto first = b.overwrite(0, QByteArray::fromHex("01"));
    QVERIFY(!Buffer::merge(far, first));
  }
  void mergePastEnd() {
    Buffer b(QByteArray::fromHex("1122"));
    auto a = b.overwrite(1, QByteArray::fromHex("ff"));
    auto c = b.overwrite(2, QByteArray::fromHex("ee"));   // grows the file
    QVERIFY(Buffer::merge(a, c));
    QCOMPARE(b.data(), QByteArray::fromHex("11ffee"));
    b.undo(a);
    QCOMPARE(b.data(), QByteArray::fromHex("1122"));
  }
  void patterns() {
    bool ok = false;
    auto p = bytes::parsePattern("A9 ?? 8D", &ok);
    QVERIFY(ok);
    QCOMPARE(p.bytes.size(), 3);
    QCOMPARE(p.mask, QByteArray::fromHex("ff00ff"));
    QCOMPARE(bytes::parseHex("a9008d", &ok), QByteArray::fromHex("a9008d"));
    QCOMPARE(bytes::parseHex("$a9,$00, $8d", &ok), QByteArray::fromHex("a9008d"));
    QCOMPARE(bytes::parseHex("0xA9 0x0", &ok), QByteArray::fromHex("a900"));
    QCOMPARE(bytes::parseHex("    .byte $a9, $00 // comment\n    .byte $8d\n", &ok), QByteArray::fromHex("a9008d"));
    QVERIFY(ok);
    bytes::parseHex("A9 ??", &ok);
    QVERIFY(!ok);   // no wildcards in data
    bytes::parsePattern("hello", &ok);
    QVERIFY(!ok);
    bytes::parsePattern("a9 0", &ok);
    QVERIFY(ok);
    bytes::parsePattern("abc", &ok);
    QVERIFY(!ok);
    bytes::parsePattern("", &ok);
    QVERIFY(!ok);
  }
  void findWithWildcards() {
    const QByteArray d = QByteArray::fromHex("a9008d20d0a9018d21d0a90260");
    auto p = bytes::parsePattern("a9 ?? 8d");
    QCOMPARE(bytes::find(d, p, 0), 0);
    QCOMPARE(bytes::find(d, p, 1), 5);
    QCOMPARE(bytes::find(d, p, 6), -1);
    QCOMPARE(bytes::find(d, p, d.size(), false), 5);
    QCOMPARE(bytes::find(d, p, 5, false), 0);
    QCOMPARE(bytes::findAll(d, p), (QList<int>{0, 5}));
    QCOMPARE(bytes::findAll(d, bytes::textPattern(QByteArray::fromHex("a9"))), (QList<int>{0, 5, 10}));
    QCOMPARE(bytes::findAll(QByteArray(10, 'a'), bytes::textPattern("aa")).size(), 5);   // non-overlapping
    QCOMPARE(bytes::findAll(QByteArray(10, 'a'), bytes::textPattern("a"), 3).size(), 3);
  }
  void hexAndKickText() {
    const QByteArray b = QByteArray::fromHex("a9008d20d0");
    QCOMPARE(bytes::toHex(b), QString("A9 00 8D 20 D0"));
    QCOMPARE(bytes::toHex(b, 2), QString("A9 00\n8D 20\nD0"));
    QCOMPARE(bytes::toKickBytes(b, 4), QString("    .byte $a9, $00, $8d, $20\n    .byte $d0\n"));
    bool ok = false;
    QCOMPARE(bytes::parseHex(bytes::toKickBytes(b), &ok), b);   // round trip
    QCOMPARE(bytes::makePrg(0x0801, "ab"), QByteArray::fromHex("01086162"));
  }
  void petsciiTyping() {
    QCOMPARE(bytes::asciiToPetscii(QChar('a')), 0x41);
    QCOMPARE(bytes::asciiToPetscii(QChar('A')), 0xc1);
    QCOMPARE(bytes::asciiToPetscii(QChar('1')), 0x31);
    QCOMPARE(bytes::asciiToPetscii(QChar('@')), 0x40);
    QCOMPARE(bytes::asciiToPetscii(QChar('~')), -1);
    QCOMPARE(bytes::asciiToPetscii(QString("Hi!")), QByteArray::fromHex("c84921"));
    QCOMPARE(bytes::asciiDisplay(0x41), QChar('A'));
    QCOMPARE(bytes::asciiDisplay(0x00), QChar('.'));
  }
  void numbers() {
    bool ok = false;
    QCOMPARE(bytes::parseNumber("$c000", &ok), 0xc000);
    QVERIFY(ok);
    QCOMPARE(bytes::parseNumber("0x10", &ok), 16);
    QCOMPARE(bytes::parseNumber("%101", &ok), 5);
    QCOMPARE(bytes::parseNumber(" 2049 ", &ok), 2049);
    bytes::parseNumber("zz", &ok);
    QVERIFY(!ok);
    bytes::parseNumber("", &ok);
    QVERIFY(!ok);
  }
};

QTEST_MAIN(ByteOpsTests)
#include "test_byteops.moc"
