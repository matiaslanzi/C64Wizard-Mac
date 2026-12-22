// The bitmap editor's canvas (see BitmapCanvas.hpp).

#include "BitmapCanvas.hpp"

#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>

#include <algorithm>
#include <cmath>

BitmapCanvas::BitmapCanvas(QWidget* parent) : QWidget(parent) {
  setMouseTracking(true);
  setFocusPolicy(Qt::ClickFocus);
  setObjectName("BitmapCanvas");
}

void BitmapCanvas::keyPressEvent(QKeyEvent* e) {
  e->ignore();
  emit keyTyped(e);
  if (!e->isAccepted()) QWidget::keyPressEvent(e);
}

void BitmapCanvas::setImage(const QImage& image, int pixelWidth) {
  const bool resized = image.size() != m_image.size();
  m_image = image;
  m_pixelWidth = std::max(1, pixelWidth);
  if (resized) updateMinimum();
  update();
}

void BitmapCanvas::setZoom(int zoom) {
  m_zoom = std::clamp(zoom, 0, 16);
  updateMinimum();
  update();
}

void BitmapCanvas::updateMinimum() {
  // a fixed zoom makes the canvas that big (the scroll area scrolls); Fit never goes below 1:1
  const int z = std::max(1, m_zoom);
  setMinimumSize(m_image.width() * z, m_image.height() * z);
  updateGeometry();
}

double BitmapCanvas::scale() const {
  if (m_image.isNull()) return 1;
  if (m_zoom > 0) return m_zoom;
  const double s = std::min(double(width()) / m_image.width(), double(height()) / m_image.height());
  return std::max(1.0, std::floor(s));
}

void BitmapCanvas::setShowGrid(bool on) {
  m_grid = on;
  update();
}

void BitmapCanvas::setClashCells(const QVector<QPoint>& cells) {
  m_clashes = cells;
  update();
}

void BitmapCanvas::setShowClashes(bool on) {
  m_showClashes = on;
  update();
}

void BitmapCanvas::setSelection(const QRect& logical) {
  m_selection = logical;
  update();
}

QPoint BitmapCanvas::pixelCenter(int x, int y) const {
  const double s = scale();
  return QPoint(int((x * m_pixelWidth + m_pixelWidth / 2.0) * s), int((y + 0.5) * s));
}

QSize BitmapCanvas::sizeHint() const { return m_image.size() * std::max(2, m_zoom); }
QSize BitmapCanvas::minimumSizeHint() const { return m_image.size() * std::max(1, m_zoom); }

QPoint BitmapCanvas::pixelAt(const QPointF& pos, bool clamp) const {
  const double s = scale();
  int x = int(std::floor(pos.x() / s / m_pixelWidth));
  int y = int(std::floor(pos.y() / s));
  const int w = m_image.width() / m_pixelWidth, h = m_image.height();
  if (clamp) return {std::clamp(x, 0, w - 1), std::clamp(y, 0, h - 1)};
  if (x < 0 || y < 0 || x >= w || y >= h) return {-1, -1};
  return {x, y};
}

void BitmapCanvas::paintEvent(QPaintEvent*) {
  QPainter p(this);
  p.fillRect(rect(), palette().window());
  if (m_image.isNull()) return;
  const double s = scale();
  const QRectF target(0, 0, m_image.width() * s, m_image.height() * s);
  p.drawImage(target, m_image);
  if (m_grid && s >= 2) {
    p.setPen(QColor(128, 128, 128, 110));
    for (int x = 8; x < m_image.width(); x += 8) p.drawLine(QPointF(x * s, 0), QPointF(x * s, target.height()));
    for (int y = 8; y < m_image.height(); y += 8) p.drawLine(QPointF(0, y * s), QPointF(target.width(), y * s));
  }
  if (m_showClashes && !m_clashes.isEmpty()) {
    p.setPen(QPen(QColor(255, 40, 40), std::max(1.0, s / 2)));
    p.setBrush(QColor(255, 0, 0, 60));
    for (const QPoint& c : m_clashes) p.drawRect(QRectF(c.x() * 8 * s, c.y() * 8 * s, 8 * s, 8 * s));
    p.setBrush(Qt::NoBrush);
  }
  if (!m_selection.isNull()) {
    const QRectF r(m_selection.x() * m_pixelWidth * s, m_selection.y() * s, m_selection.width() * m_pixelWidth * s,
                   m_selection.height() * s);
    p.setPen(QPen(Qt::white, 1, Qt::SolidLine));
    p.drawRect(r);
    p.setPen(QPen(Qt::black, 1, Qt::DashLine));
    p.drawRect(r);
  }
}

void BitmapCanvas::mousePressEvent(QMouseEvent* e) {
  if (m_button != Qt::NoButton) return;
  const QPoint px = pixelAt(e->position(), false);
  if (px.x() < 0) return;
  m_button = e->button();
  emit pressed(px, e->button());
}

void BitmapCanvas::mouseMoveEvent(QMouseEvent* e) {
  if (m_button != Qt::NoButton) emit dragged(pixelAt(e->position(), true));
  emit hovered(pixelAt(e->position(), false));
}

void BitmapCanvas::mouseReleaseEvent(QMouseEvent* e) {
  if (e->button() != m_button) return;
  m_button = Qt::NoButton;
  emit released(pixelAt(e->position(), true), e->button());
}

void BitmapCanvas::leaveEvent(QEvent*) { emit hovered({-1, -1}); }
