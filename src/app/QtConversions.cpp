// Whole-file reads and writes, and labels from file names (see QtConversions.hpp).

#include "QtConversions.hpp"

#include <QFile>
#include <QFileInfo>
#include <QObject>
#include <QSaveFile>

bool readFileBytes(const QString& path, c64::Bytes& out) {
  QFile f(path);
  if (!f.open(QIODevice::ReadOnly)) return false;
  out = toBytes(f.readAll());
  return true;
}

bool writeFileBytes(const QString& path, const QByteArray& bytes, QString* error) {
  QSaveFile f(path);
  if (!f.open(QIODevice::WriteOnly) || f.write(bytes) != bytes.size() || !f.commit()) {
    if (error) *error = QObject::tr("Could not write %1").arg(path);
    return false;
  }
  return true;
}

QString labelForFile(const QString& path, const QString& prefix) {
  QString base = QFileInfo(path).completeBaseName();
  for (QChar& c : base)
    if (!c.isLetterOrNumber()) c = '_';
  if (base.isEmpty() || base.at(0).isDigit()) base.prepend(prefix);
  return base;
}
