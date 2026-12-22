#pragma once
// The user's copies of bundled samples and tutorial lessons. A copy carries a stamp, the version
// (a hash) of the bundled files it was made from, which tells whether the original has changed
// since and whether the user has changed the copy.

#include <QString>

class QDate;

namespace bundledcopy {

enum class State {
  Missing,               // no copy yet
  Current,               // made from the bundled version, or the same files
  Outdated,              // the original changed; the copy is as it was made, nothing of the user's in it
  OutdatedWithChanges,   // the original changed, and so did the copy
};
// How the copy in target stands to the bundled folder source.
State stateOf(const QString& source, const QString& target);

// Copies source to target (without build output) and stamps it.
bool make(const QString& source, const QString& target);
// Marks the copy as up to date with source as it is now.
void stamp(const QString& source, const QString& target);

// The version of a sample or lesson folder: a hash of its files (build output left out).
QString treeVersion(const QString& dir);
// The name an old copy is moved to: <target>-old-<date>, with -2, -3 ... when that is taken.
QString freeOldName(const QString& target, const QDate& date);

}  // namespace bundledcopy
