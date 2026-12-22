#pragma once
// The fonts and colors the panels share. (The source editors' colors and font are the user's
// choice: ThemeManager.)

#include <QColor>
#include <QFont>
#include <QString>

namespace uistyle {

constexpr int kMonospaceSize = 11;
// The fixed-width font of the output, registers, memory and byte views.
QFont monospace(int pointSize = kMonospaceSize);

QColor okColor();       // passed, connected
QColor failedColor();   // failed, not reachable
QColor damagedColor();  // a damaged block of a tape

// Rich text: a green check mark or a red cross, and a status dot in the same colors.
QString checkMark(bool ok);
QString statusDot(bool ok);

}  // namespace uistyle
