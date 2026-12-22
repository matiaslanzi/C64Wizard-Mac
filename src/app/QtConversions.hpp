#pragma once
// Conversions between the Qt-free core's types and Qt's, and whole-file reads and writes, shared
// by the windows and editors.

#include "c64core/BinaryIO.hpp"

#include <QByteArray>
#include <QString>

#include <string>

inline QString qs(const std::string& s) { return QString::fromStdString(s); }

inline c64::Bytes toBytes(const QByteArray& b) { return c64::Bytes(b.begin(), b.end()); }

inline QByteArray toQByteArray(const c64::Bytes& b) {
  return QByteArray(reinterpret_cast<const char*>(b.data()), static_cast<qsizetype>(b.size()));
}

// "$0801"
inline QString hexAddress(quint16 address) { return QString("$%1").arg(address, 4, 16, QLatin1Char('0')); }

// The whole file; false when it can't be read.
bool readFileBytes(const QString& path, c64::Bytes& out);
// Writes bytes to a file safely (QSaveFile); the error names the file.
bool writeFileBytes(const QString& path, const QByteArray& bytes, QString* error = nullptr);

// A file's name as an assembler label: "My screen.charscreen" -> "My_screen". The prefix goes in
// front of names a label can't start with (a digit, or nothing at all).
QString labelForFile(const QString& path, const QString& prefix);
