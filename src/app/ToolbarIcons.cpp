// Colored icons for the Debug menu and toolbar (see ToolbarIcons.hpp). Each is painted once
// on a 64x64 canvas; QIcon scales it to the toolbar size and makes the grayed disabled look.
#include "ToolbarIcons.hpp"

#include <QPainter>
#include <QPainterPath>
#include <QPixmap>

#include <functional>

namespace toolbaricons {
namespace {

// the same green as the Ultimate's run button, so both run buttons match
const QColor kGreen(46, 157, 75);
const QColor kAmber(230, 160, 20);
const QColor kRed(210, 55, 45);
const QColor kBlue(40, 110, 210);
const QColor kOrange(240, 120, 30);

QIcon paint(const std::function<void(QPainter&)>& draw) {
  QPixmap pm(64, 64);
  pm.fill(Qt::transparent);
  QPainter p(&pm);
  p.setRenderHint(QPainter::Antialiasing);
  draw(p);
  p.end();
  return QIcon(pm);
}

// an arrow head pointing along (dx, dy), its tip at (x, y)
void arrowHead(QPainter& p, QPointF tip, QPointF dir) {
  const QPointF side(-dir.y(), dir.x());
  QPainterPath head;
  head.moveTo(tip);
  head.lineTo(tip - dir * 16 + side * 11);
  head.lineTo(tip - dir * 16 - side * 11);
  head.closeSubpath();
  p.fillPath(head, kBlue);
}

void dot(QPainter& p, QPointF center) {
  p.setPen(Qt::NoPen);
  p.setBrush(kOrange);
  p.drawEllipse(center, 8, 8);
}

QPen arrowPen() { return QPen(kBlue, 7, Qt::SolidLine, Qt::FlatCap, Qt::RoundJoin); }

}  // namespace

QIcon run() {
  return paint([](QPainter& p) {
    QPainterPath tri;
    tri.moveTo(14, 8);
    tri.lineTo(14, 56);
    tri.lineTo(54, 32);
    tri.closeSubpath();
    p.fillPath(tri, kGreen);
  });
}

QIcon pause() {
  return paint([](QPainter& p) {
    p.setPen(Qt::NoPen);
    p.setBrush(kAmber);
    p.drawRoundedRect(QRectF(14, 10, 13, 44), 3, 3);
    p.drawRoundedRect(QRectF(37, 10, 13, 44), 3, 3);
  });
}

QIcon stop() {
  return paint([](QPainter& p) {
    p.setPen(Qt::NoPen);
    p.setBrush(kRed);
    p.drawRoundedRect(QRectF(12, 12, 40, 40), 4, 4);
  });
}

QIcon stepOver() {
  return paint([](QPainter& p) {
    // an arc from the left over the top to the right, ending above the dot's line
    p.setPen(arrowPen());
    p.setBrush(Qt::NoBrush);
    QPainterPath arc;
    arc.moveTo(12, 40);
    arc.cubicTo(12, 8, 50, 8, 50, 30);
    p.drawPath(arc);
    arrowHead(p, QPointF(50, 44), QPointF(0, 1));
    dot(p, QPointF(32, 52));
  });
}

QIcon stepInto() {
  return paint([](QPainter& p) {
    p.setPen(arrowPen());
    p.drawLine(QPointF(32, 4), QPointF(32, 28));
    arrowHead(p, QPointF(32, 42), QPointF(0, 1));
    dot(p, QPointF(32, 52));
  });
}

QIcon stepOut() {
  return paint([](QPainter& p) {
    p.setPen(arrowPen());
    p.drawLine(QPointF(32, 40), QPointF(32, 18));
    arrowHead(p, QPointF(32, 4), QPointF(0, -1));
    dot(p, QPointF(32, 52));
  });
}

}  // namespace toolbaricons
