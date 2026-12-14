#pragma once
// The byte editor's data side: a buffer with a "modified since saved" mark per byte, changes
// that can be undone and merged (typing in one row is one undo step), byte patterns with ??
// wildcards, hex / Kick Assembler .byte text both ways, and PETSCII typing. No widgets, so the
// unit tests run it directly.

#include <QByteArray>
#include <QString>

namespace bytes {

// One change: at `pos`, `before` was replaced by `after` (insert: before empty; delete: after
// empty; overwrite: same length). beforeMask is the modified mark of `before`.
struct Change {
  int pos = 0;
  QByteArray before;
  QByteArray after;
  QByteArray beforeMask;
};

class Buffer {
public:
  Buffer() = default;
  explicit Buffer(const QByteArray& data) { setData(data); }

  void setData(const QByteArray& data);   // all unmodified
  const QByteArray& data() const { return m_data; }
  int size() const { return static_cast<int>(m_data.size()); }
  quint8 at(int i) const { return static_cast<quint8>(m_data.at(i)); }
  bool isModified(int i) const { return i >= 0 && i < m_mask.size() && m_mask.at(i) != 0; }
  int modifiedCount() const { return static_cast<int>(m_mask.count('\1')); }
  void markSaved() { m_mask.fill('\0'); }

  // Replaces `removeLength` bytes at `pos` by `insert` (clamped to the buffer) and returns the
  // change for undo. The new bytes are marked modified.
  Change replace(int pos, int removeLength, const QByteArray& insert);
  Change insert(int pos, const QByteArray& b) { return replace(pos, 0, b); }
  Change remove(int pos, int length) { return replace(pos, length, {}); }
  Change overwrite(int pos, const QByteArray& b);   // grows the buffer past the end
  Change fill(int pos, int length, quint8 value) { return replace(pos, length, QByteArray(length, char(value))); }

  void undo(const Change& c);
  void redo(const Change& c);

  // Folds `next` (made right after `first`) into `first` when it lies within or right after
  // what `first` changed; false (nothing changed) otherwise.
  static bool merge(Change& first, const Change& next);

private:
  QByteArray m_data;
  QByteArray m_mask;
};

// "A9 ?? 8D", "a9008d", "$a9,$00", "0xA9 0x00", ".byte $a9, $00" -> bytes; ?? (or **) is a
// wildcard (mask 0). ok is false for anything else.
struct Pattern {
  QByteArray bytes;
  QByteArray mask;   // 0xff = must match, 0 = any byte
  bool isEmpty() const { return bytes.isEmpty(); }
};
Pattern parsePattern(const QString& text, bool* ok = nullptr);
QByteArray parseHex(const QString& text, bool* ok = nullptr);   // no wildcards
Pattern textPattern(const QByteArray& bytes);                   // an exact match

// The first match at or after `from` (forward) or before `from` (backward), -1 if none.
int find(const QByteArray& data, const Pattern& p, int from, bool forward = true);
// Offsets of all matches (non-overlapping), at most `limit`.
QList<int> findAll(const QByteArray& data, const Pattern& p, int limit = 100000);

// "A9 00 8D" (perLine 0 = one line)
QString toHex(const QByteArray& b, int perLine = 0);
// Kick Assembler source: "    .byte $a9, $00, ..." lines of `perLine` bytes.
QString toKickBytes(const QByteArray& b, int perLine = 16);
QByteArray makePrg(quint16 loadAddress, const QByteArray& data);

// Typing in the text column: ASCII -> PETSCII (a-z -> $41-$5a, A-Z -> $c1-$da, the rest as
// is); -1 for characters PETSCII has no code for.
int asciiToPetscii(QChar c);
QByteArray asciiToPetscii(const QString& s);
// The character to show for a byte in ASCII mode ('.' for anything not printable).
QChar asciiDisplay(quint8 b);

// "$0801", "0x801", "2049", "%1010" -> value; ok false otherwise.
qint64 parseNumber(const QString& text, bool* ok = nullptr);

}  // namespace bytes
