// The byte editor's data side (see ByteOps.hpp): the buffer, changes, patterns and the .byte exports.

#include "ByteOps.hpp"

#include <QList>
#include <QRegularExpression>

#include <algorithm>

namespace bytes {

void Buffer::setData(const QByteArray& data) {
  m_data = data;
  m_mask = QByteArray(data.size(), '\0');
}

Change Buffer::replace(int pos, int removeLength, const QByteArray& insert) {
  pos = std::clamp(pos, 0, size());
  removeLength = std::clamp(removeLength, 0, size() - pos);
  Change c;
  c.pos = pos;
  c.before = m_data.mid(pos, removeLength);
  c.beforeMask = m_mask.mid(pos, removeLength);
  c.after = insert;
  redo(c);
  return c;
}

Change Buffer::overwrite(int pos, const QByteArray& b) {
  pos = std::clamp(pos, 0, size());
  return replace(pos, std::min<int>(static_cast<int>(b.size()), size() - pos), b);
}

void Buffer::redo(const Change& c) {
  m_data.replace(c.pos, c.before.size(), c.after);
  m_mask.replace(c.pos, c.before.size(), QByteArray(c.after.size(), '\1'));
}

void Buffer::undo(const Change& c) {
  m_data.replace(c.pos, c.after.size(), c.before);
  m_mask.replace(c.pos, c.after.size(), c.beforeMask);
}

bool Buffer::merge(Change& a, const Change& b) {
  const int end = a.pos + static_cast<int>(a.after.size());
  if (b.pos < a.pos || b.pos > end) return false;
  const int rel = b.pos - a.pos;
  const int bEnd = rel + static_cast<int>(b.before.size());
  const int extra = std::max(0, bEnd - static_cast<int>(a.after.size()));   // b reaches past a: a grows
  if (extra > 0) {
    a.before += b.before.right(extra);
    a.beforeMask += b.beforeMask.right(extra);
  }
  a.after = a.after.left(rel) + b.after + (bEnd < a.after.size() ? a.after.mid(bEnd) : QByteArray());
  return true;
}

namespace {
int hexDigit(QChar c) {
  if (c >= '0' && c <= '9') return c.unicode() - '0';
  if (c >= 'a' && c <= 'f') return c.unicode() - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c.unicode() - 'A' + 10;
  return -1;
}
}  // namespace

Pattern parsePattern(const QString& text, bool* ok) {
  Pattern p;
  if (ok) *ok = false;
  QString t = text;
  t.replace(QRegularExpression("\\.byte\\b", QRegularExpression::CaseInsensitiveOption), " ");
  t.remove(QRegularExpression("//[^\\n]*"));   // comments of pasted source
  const QStringList tokens = t.split(QRegularExpression("[\\s,;]+"), Qt::SkipEmptyParts);
  for (QString tok : tokens) {
    if (tok.startsWith('$')) tok = tok.mid(1);
    else if (tok.startsWith("0x", Qt::CaseInsensitive)) tok = tok.mid(2);
    if (tok.isEmpty()) return {};
    if (tok == "??" || tok == "**" || tok == "?") {
      p.bytes.append('\0');
      p.mask.append('\0');
      continue;
    }
    if (tok.size() == 1) tok.prepend('0');   // "$a" -> 0a
    if (tok.size() % 2) return {};
    for (int i = 0; i < tok.size(); i += 2) {
      if (tok.mid(i, 2) == "??") {
        p.bytes.append('\0');
        p.mask.append('\0');
        continue;
      }
      const int hi = hexDigit(tok[i]), lo = hexDigit(tok[i + 1]);
      if (hi < 0 || lo < 0) return {};
      p.bytes.append(char(hi << 4 | lo));
      p.mask.append(char(0xff));
    }
  }
  if (ok) *ok = !p.bytes.isEmpty();
  return p;
}

QByteArray parseHex(const QString& text, bool* ok) {
  bool good = false;
  const Pattern p = parsePattern(text, &good);
  if (good && p.mask.contains('\0')) good = false;
  if (ok) *ok = good;
  return good ? p.bytes : QByteArray();
}

Pattern textPattern(const QByteArray& b) { return {b, QByteArray(b.size(), char(0xff))}; }

namespace {
bool matchesAt(const QByteArray& d, const Pattern& p, int i) {
  for (int k = 0; k < p.bytes.size(); ++k)
    if (p.mask.at(k) && d.at(i + k) != p.bytes.at(k)) return false;
  return true;
}
bool exact(const Pattern& p) { return !p.mask.contains('\0'); }
}  // namespace

int find(const QByteArray& d, const Pattern& p, int from, bool forward) {
  const int n = static_cast<int>(p.bytes.size()), size = static_cast<int>(d.size());
  if (n == 0 || n > size) return -1;
  if (forward) {
    from = std::max(0, from);
    if (exact(p)) return static_cast<int>(d.indexOf(p.bytes, from));
    for (int i = from; i + n <= size; ++i)
      if (matchesAt(d, p, i)) return i;
    return -1;
  }
  from = std::min(from - 1, size - n);
  if (from < 0) return -1;
  if (exact(p)) return static_cast<int>(d.lastIndexOf(p.bytes, from));
  for (int i = from; i >= 0; --i)
    if (matchesAt(d, p, i)) return i;
  return -1;
}

QList<int> findAll(const QByteArray& d, const Pattern& p, int limit) {
  QList<int> out;
  for (int i = find(d, p, 0); i >= 0 && out.size() < limit; i = find(d, p, i + static_cast<int>(p.bytes.size()))) out.append(i);
  return out;
}

QString toHex(const QByteArray& b, int perLine) {
  QString s;
  s.reserve(b.size() * 3);
  for (int i = 0; i < b.size(); ++i) {
    if (i) s += (perLine > 0 && i % perLine == 0) ? '\n' : ' ';
    s += QString("%1").arg(quint8(b.at(i)), 2, 16, QChar('0')).toUpper();
  }
  return s;
}

QString toKickBytes(const QByteArray& b, int perLine) {
  QString s;
  if (perLine <= 0) perLine = 16;
  for (int i = 0; i < b.size(); i += perLine) {
    s += "    .byte ";
    for (int k = i; k < std::min<int>(i + perLine, static_cast<int>(b.size())); ++k) {
      if (k > i) s += ", ";
      s += QString("$%1").arg(quint8(b.at(k)), 2, 16, QChar('0'));
    }
    s += '\n';
  }
  return s;
}

QByteArray makePrg(quint16 load, const QByteArray& data) {
  QByteArray out;
  out.append(char(load & 0xff));
  out.append(char(load >> 8));
  out += data;
  return out;
}

int asciiToPetscii(QChar c) {
  const ushort u = c.unicode();
  if (u >= 'a' && u <= 'z') return u - 'a' + 0x41;
  if (u >= 'A' && u <= 'Z') return u - 'A' + 0xc1;
  if (u == 0xA3) return 0x5c;   // pound
  if (u >= 0x20 && u <= 0x40) return u;
  if (u == '[' || u == ']') return u;
  if (u == '^') return 0x5e;    // up arrow
  if (u == '_') return 0x5f;    // left arrow (the key next to 1)
  return -1;
}

QByteArray asciiToPetscii(const QString& s) {
  QByteArray out;
  for (QChar c : s)
    if (const int v = asciiToPetscii(c); v >= 0) out.append(char(v));
  return out;
}

QChar asciiDisplay(quint8 b) { return b >= 0x20 && b < 0x7f ? QChar(b) : QChar('.'); }

qint64 parseNumber(const QString& text, bool* ok) {
  QString t = text.trimmed();
  bool good = false;
  qint64 v = 0;
  if (t.startsWith('$')) v = t.mid(1).toLongLong(&good, 16);
  else if (t.startsWith("0x", Qt::CaseInsensitive)) v = t.mid(2).toLongLong(&good, 16);
  else if (t.startsWith('%')) v = t.mid(1).toLongLong(&good, 2);
  else v = t.toLongLong(&good, 10);
  if (ok) *ok = good && !t.isEmpty();
  return good ? v : 0;
}

}  // namespace bytes
