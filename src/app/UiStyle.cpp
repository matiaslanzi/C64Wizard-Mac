// The fonts and colors the panels share (see UiStyle.hpp).

#include "UiStyle.hpp"

namespace uistyle {

namespace {
QString colored(bool ok, const QString& symbol) {
  return QString("<span style=\"color:%1\">%2</span>").arg((ok ? okColor() : failedColor()).name(), symbol);
}
}  // namespace

QFont monospace(int pointSize) {
  QFont f("Menlo", pointSize);
  f.setStyleHint(QFont::Monospace);
  return f;
}

QColor okColor() { return QColor(0x2e, 0x9d, 0x4b); }
QColor damagedColor() { return QColor(0xe0, 0x3a, 0x3a); }
QColor failedColor() { return QColor(0xd2, 0x3c, 0x3c); }

QString checkMark(bool ok) { return colored(ok, ok ? QStringLiteral("✔") : QStringLiteral("✘")); }
QString statusDot(bool ok) { return colored(ok, QStringLiteral("●")); }

}  // namespace uistyle
