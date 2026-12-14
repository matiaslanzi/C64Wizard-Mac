// The search engine of the find bar and Find in Project (see TextSearch.hpp).

#include "TextSearch.hpp"

#include <QFileInfo>

namespace search {

QRegularExpression compile(const QString& query, const Options& o, QString* error) {
  if (error) error->clear();
  if (query.isEmpty()) return QRegularExpression("(?!)");   // matches nothing
  QString pattern = o.regex ? query : QRegularExpression::escape(query);
  if (o.wholeWord) pattern = "(?<![\\w])(?:" + pattern + ")(?![\\w])";
  QRegularExpression::PatternOptions po = QRegularExpression::MultilineOption | QRegularExpression::UseUnicodePropertiesOption;
  if (!o.matchCase) po |= QRegularExpression::CaseInsensitiveOption;
  QRegularExpression re(pattern, po);
  if (!re.isValid()) {
    if (error) *error = re.errorString();
    return re;
  }
  return re;
}

QList<Match> findAll(const QString& text, const QRegularExpression& re, int limit) {
  QList<Match> out;
  if (!re.isValid() || re.pattern() == "(?!)") return out;
  auto it = re.globalMatch(text);
  while (it.hasNext()) {
    const QRegularExpressionMatch m = it.next();
    if (m.capturedLength(0) == 0) continue;
    Match x;
    x.start = static_cast<int>(m.capturedStart(0));
    x.length = static_cast<int>(m.capturedLength(0));
    x.captures = m.capturedTexts();
    out.append(x);
    if (limit > 0 && out.size() >= limit) break;
  }
  return out;
}

QList<Match> findAll(const QString& text, const QString& query, const Options& options, int limit) {
  return findAll(text, compile(query, options), limit);
}

QString expandReplacement(const QString& replacement, const Match& match, const Options& o) {
  if (!o.regex) return replacement;
  QString out;
  out.reserve(replacement.size());
  auto group = [&](int n) { return n >= 0 && n < match.captures.size() ? match.captures.at(n) : QString(); };
  for (int i = 0; i < replacement.size(); ++i) {
    const QChar c = replacement.at(i);
    const QChar next = i + 1 < replacement.size() ? replacement.at(i + 1) : QChar();
    if ((c == '\\' || c == '$') && next.isDigit()) {
      int n = next.digitValue();
      int j = i + 2;
      if (j < replacement.size() && replacement.at(j).isDigit() &&
          n * 10 + replacement.at(j).digitValue() < match.captures.size()) {
        n = n * 10 + replacement.at(j).digitValue();
        ++j;
      }
      out += group(n);
      i = j - 1;
    } else if (c == '\\' && next == 'n') {
      out += '\n';
      ++i;
    } else if (c == '\\' && next == 't') {
      out += '\t';
      ++i;
    } else if (c == '\\' && next == '\\') {
      out += '\\';
      ++i;
    } else if (c == '$' && next == '$') {
      out += '$';
      ++i;
    } else {
      out += c;
    }
  }
  return out;
}

QString replaceAll(const QString& text, const QString& query, const QString& replacement, const Options& o, int* count) {
  const QList<Match> matches = findAll(text, query, o);
  if (count) *count = static_cast<int>(matches.size());
  if (matches.isEmpty()) return text;
  QString out;
  out.reserve(text.size());
  int pos = 0;
  for (const Match& m : matches) {
    out += QStringView(text).mid(pos, m.start - pos);
    out += expandReplacement(replacement, m, o);
    pos = m.start + m.length;
  }
  out += QStringView(text).mid(pos);
  return out;
}

QList<LineHit> lineHits(const QString& text, const QList<Match>& matches) {
  QList<LineHit> out;
  out.reserve(matches.size());
  int line = 1, lineStart = 0, scanned = 0;
  for (const Match& m : matches) {
    for (; scanned < m.start; ++scanned)
      if (text.at(scanned) == '\n') {
        ++line;
        lineStart = scanned + 1;
      }
    int lineEnd = static_cast<int>(text.indexOf('\n', lineStart));
    if (lineEnd < 0) lineEnd = static_cast<int>(text.size());
    LineHit h;
    h.line = line;
    h.column = m.start - lineStart;
    h.length = std::min(m.length, lineEnd - m.start);
    h.start = m.start;
    h.matchLength = m.length;
    h.lineText = text.mid(lineStart, lineEnd - lineStart);
    out.append(h);
  }
  return out;
}

bool isSearchableSuffix(const QString& path) {
  // (not .c64proj: a replace there could break the project file)
  static const QStringList text{"asm", "s",   "inc", "a", "bas", "txt", "src", "sym", "lib",
                                "md",  "cfg", "ini", "h", "c",   "dbg", "lst", "def"};
  return text.contains(QFileInfo(path).suffix().toLower());
}

bool looksBinary(const QByteArray& head) { return head.left(8192).contains('\0'); }

}  // namespace search
