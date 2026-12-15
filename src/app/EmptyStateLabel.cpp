// A hint over an empty area of the main window (see EmptyStateLabel.hpp).

#include "EmptyStateLabel.hpp"

#include <QEvent>

EmptyStateLabel::EmptyStateLabel(const QString& html, QWidget* over) : QLabel(over) {
  setText(html);
  setTextFormat(Qt::RichText);
  setAlignment(Qt::AlignCenter);
  setWordWrap(true);
  setTextInteractionFlags(Qt::LinksAccessibleByMouse | Qt::LinksAccessibleByKeyboard);
  setForegroundRole(QPalette::PlaceholderText);   // quiet, in light and dark
  QFont f = font();
  f.setPointSizeF(f.pointSizeF() * 1.3);
  setFont(f);
  over->installEventFilter(this);
  follow();
}

void EmptyStateLabel::setTop(int top) {
  m_top = top;
  follow();
}

void EmptyStateLabel::follow() { setGeometry(parentWidget()->rect().adjusted(0, m_top, 0, 0)); }

bool EmptyStateLabel::eventFilter(QObject* watched, QEvent* event) {
  if (watched == parent() && event->type() == QEvent::Resize) follow();
  return QLabel::eventFilter(watched, event);
}
