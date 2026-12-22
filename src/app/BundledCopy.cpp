// The user's copies of bundled samples and lessons (see BundledCopy.hpp).

#include "BundledCopy.hpp"

#include <QCryptographicHash>
#include <QDate>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMap>

namespace bundledcopy {

namespace {
constexpr const char* kStampFile = ".c64wizard-sample";   // the bundled version a copy was made from
constexpr const char* kBuildFolder = "build";             // build output is made again, never copied

bool copyTree(const QString& from, const QString& to) {
  if (!QDir().mkpath(to)) return false;
  for (const QFileInfo& fi : QDir(from).entryInfoList(QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot)) {
    if (fi.fileName() == kBuildFolder) continue;   // build output is recreated
    const QString target = QDir(to).filePath(fi.fileName());
    if (fi.isDir()) {
      if (!copyTree(fi.filePath(), target)) return false;
    } else if (!QFile::copy(fi.filePath(), target)) {
      return false;
    }
  }
  return true;
}

// relative path -> contents of every file of a sample (build output left out)
void collectTree(const QString& root, const QString& dir, QMap<QString, QByteArray>& out) {
  for (const QFileInfo& fi : QDir(dir).entryInfoList(QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot | QDir::Hidden)) {
    if (fi.fileName() == kBuildFolder || fi.fileName() == kStampFile || fi.fileName() == ".DS_Store") continue;
    if (fi.isDir()) {
      collectTree(root, fi.filePath(), out);
    } else {
      QFile f(fi.filePath());
      if (f.open(QIODevice::ReadOnly)) out.insert(QDir(root).relativeFilePath(fi.filePath()), f.readAll());
    }
  }
}

void writeStamp(const QString& dir, const QString& version) {
  QFile f(QDir(dir).filePath(kStampFile));
  if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) f.write(version.toLatin1() + "\n");
}

QString readStamp(const QString& dir) {
  QFile f(QDir(dir).filePath(kStampFile));
  return f.open(QIODevice::ReadOnly) ? QString::fromLatin1(f.readAll()).trimmed() : QString();
}

// every bundled file is in the copy with the same contents (the copy may have more)
bool copyMatches(const QString& source, const QString& copy) {
  QMap<QString, QByteArray> a, b;
  collectTree(source, source, a);
  collectTree(copy, copy, b);
  for (auto it = a.cbegin(); it != a.cend(); ++it)
    if (!b.contains(it.key()) || b.value(it.key()) != it.value()) return false;
  return true;
}
}  // namespace

QString treeVersion(const QString& dir) {
  QMap<QString, QByteArray> files;
  collectTree(dir, dir, files);
  QCryptographicHash h(QCryptographicHash::Sha1);
  for (auto it = files.cbegin(); it != files.cend(); ++it) {
    h.addData(it.key().toUtf8());
    h.addData(QByteArray(1, '\0'));
    h.addData(it.value());
  }
  return QString::fromLatin1(h.result().toHex());
}

QString freeOldName(const QString& target, const QDate& date) {
  const QString base = target + "-old-" + date.toString("yyyy-MM-dd");
  QString name = base;
  for (int n = 2; QFileInfo::exists(name); ++n) name = base + "-" + QString::number(n);
  return name;
}

State stateOf(const QString& source, const QString& target) {
  if (!QFileInfo(target).isDir()) return State::Missing;
  const QString bundled = QFileInfo(source).isDir() ? treeVersion(source) : QString();
  const QString made = readStamp(target);
  if (bundled.isEmpty() || made == bundled) return State::Current;
  // the bundled sample changed since this copy was made (or the copy is from before stamps)
  if (copyMatches(source, target)) {
    writeStamp(target, bundled);
    return State::Current;
  }
  // exactly what was bundled when it was made: nothing of the user's to keep
  if (!made.isEmpty() && treeVersion(target) == made) return State::Outdated;
  return State::OutdatedWithChanges;
}

void stamp(const QString& source, const QString& target) { writeStamp(target, treeVersion(source)); }

bool make(const QString& source, const QString& target) {
  if (!QFileInfo(source).isDir() || !copyTree(source, target)) return false;
  stamp(source, target);
  return true;
}

}  // namespace bundledcopy
