#pragma once
// The search engine behind the find bar and Find in Project: plain or regular-expression
// search with match case / whole word, and replacement with \1 or $1 capture groups.
// Thread-safe (pure functions), so project searches can run on a worker thread.

#include <QList>
#include <QRegularExpression>
#include <QString>
#include <QStringList>

namespace search {

struct Options {
  bool matchCase = false;
  bool wholeWord = false;
  bool regex = false;
  bool operator==(const Options&) const = default;
};

struct Match {
  int start = 0;
  int length = 0;
  QStringList captures;   // [0] the whole match, then the groups (regex only)
};

// The expression for a query; invalid (with *error set) for a bad regular expression. A plain
// query is matched literally. In regex mode ^ and $ match at line ends, and a query can span
// lines (\n). An empty query gives an invalid expression with no error.
QRegularExpression compile(const QString& query, const Options& options, QString* error = nullptr);

// All matches, in order, at most `limit` (0 = no limit). Empty matches (e.g. ^) are skipped.
QList<Match> findAll(const QString& text, const QRegularExpression& re, int limit = 0);
QList<Match> findAll(const QString& text, const QString& query, const Options& options, int limit = 0);

// The replacement text for one match: in regex mode \1..\99 and $1..$99 (and \0, $0, ${name})
// insert groups, \n and \t a newline and a tab, \\ and $$ a literal \ or $. Plain mode inserts
// the replacement as it is.
QString expandReplacement(const QString& replacement, const Match& match, const Options& options);

// Replaces every match; *count gets the number replaced.
QString replaceAll(const QString& text, const QString& query, const QString& replacement, const Options& options,
                   int* count = nullptr);

// A match described by line, for result lists.
struct LineHit {
  int line = 0;        // 1-based
  int column = 0;      // 0-based, in the line
  int length = 0;      // in the line (a match spanning lines is cut at the line end)
  int start = 0;       // offset in the text
  int matchLength = 0; // the whole match
  QString lineText;
};
QList<LineHit> lineHits(const QString& text, const QList<Match>& matches);

// True for files Find in Project may read and write: text sources by suffix, not graphics,
// disk images or binaries (a NUL byte in the first 8 KB also counts as binary).
bool isSearchableSuffix(const QString& path);
bool looksBinary(const QByteArray& head);

}  // namespace search
