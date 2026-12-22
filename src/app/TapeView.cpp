// The media manager's tape panel for TAP images (see TapeView.hpp).

#include "TapeView.hpp"

#include "UiStyle.hpp"

#include <QHelpEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QToolTip>

#include <cmath>

namespace {
constexpr int kMargin = 4;
constexpr int kTimelineHeight = 24;
constexpr int kHistTop = 62;
constexpr int kHistHeight = 104;

QString timeText(double seconds) {
  const int s = static_cast<int>(std::lround(seconds));
  return QString("%1:%2").arg(s / 60).arg(s % 60, 2, 10, QChar('0'));
}
}  // namespace

TapeMap::TapeMap(QWidget* parent) : QWidget(parent) {
  setMouseTracking(false);
  setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
}

QSize TapeMap::sizeHint() const { return {300, kHistTop + kHistHeight + 18}; }

QColor TapeMap::colorFor(const c64::TapeBlock& b) {
  using K = c64::TapeBlock::Kind;
  if (!b.ok()) return uistyle::damagedColor();
  switch (b.kind) {
    case K::Header:
      return QColor(0xe0, 0xc3, 0x41);
    case K::Data:
      return QColor(0x4f, 0x8f, 0xe0);
    case K::Unknown:
      return QColor(0xe0, 0x7b, 0x39);
    case K::Pause:
      return QColor(0x50, 0x50, 0x50);
  }
  return Qt::gray;
}

void TapeMap::setTape(const c64::Tap& tap, const c64::TapeContents& contents) {
  m_segments.clear();
  m_hist.fill(0);
  std::uint64_t total = 0;
  for (const auto& b : contents.blocks) total += b.cycles;
  m_seconds = double(total) / c64::tapetiming::kPalClock;
  std::uint64_t at = 0;
  for (const auto& b : contents.blocks) {
    Segment s;
    s.start = total ? double(at) / double(total) : 0;
    at += b.cycles;
    s.end = total ? double(at) / double(total) : 0;
    s.color = colorFor(b);
    s.text = timeText(s.start * m_seconds) + "  " + QString::fromStdString(b.describe());
    m_segments.push_back(s);
  }
  for (auto c : tap.pulses) {
    if (c >= c64::tapetiming::kPause) continue;
    const auto unit = c / 8;
    ++m_hist[std::min<std::size_t>(unit, kBins - 1)];
  }
  m_highlight.clear();
  update();
}

void TapeMap::setHighlight(const QList<int>& blocks) {
  if (blocks == m_highlight) return;
  m_highlight = blocks;
  update();
}

QRect TapeMap::timelineRect() const { return {kMargin, kMargin, width() - 2 * kMargin, kTimelineHeight}; }
QRect TapeMap::histogramRect() const { return {kMargin, kHistTop, width() - 2 * kMargin, kHistHeight}; }

double TapeMap::xOf(double fraction) const {
  const QRect r = timelineRect();
  return r.left() + fraction * r.width();
}

int TapeMap::blockAt(QPoint p) const {
  if (!timelineRect().adjusted(0, -2, 0, 2).contains(p)) return -1;
  // the segment under the point, or the nearest one when it is thinner than a pixel
  int best = -1;
  double bestDistance = 1e9;
  for (int i = 0; i < static_cast<int>(m_segments.size()); ++i) {
    const auto& s = m_segments[static_cast<std::size_t>(i)];
    const double a = xOf(s.start), b = std::max(xOf(s.end), a + 1);
    if (p.x() >= a && p.x() < b) return i;
    const double d = std::min(std::abs(p.x() - a), std::abs(p.x() - b));
    if (d < bestDistance) bestDistance = d, best = i;
  }
  return bestDistance <= 2 ? best : -1;
}

QPoint TapeMap::blockCenter(int block) const {
  if (block < 0 || block >= static_cast<int>(m_segments.size())) return {};
  const auto& s = m_segments[static_cast<std::size_t>(block)];
  return {static_cast<int>((xOf(s.start) + std::max(xOf(s.end), xOf(s.start) + 1)) / 2), timelineRect().center().y()};
}

void TapeMap::paintEvent(QPaintEvent*) {
  QPainter p(this);
  const QColor text = palette().color(QPalette::WindowText);
  QColor dim = text;
  dim.setAlpha(150);
  QFont small = font();
  small.setPointSizeF(small.pointSizeF() * 0.85);
  p.setFont(small);

  // timeline
  const QRect tl = timelineRect();
  p.fillRect(tl, QColor(0x20, 0x20, 0x20));
  for (const auto& s : m_segments) {
    const double a = xOf(s.start), b = std::max(xOf(s.end), a + 1);
    p.fillRect(QRectF(a, tl.top(), b - a, tl.height()), s.color);
  }
  p.setPen(QPen(Qt::white, 2));
  p.setBrush(Qt::NoBrush);
  for (int i : m_highlight) {
    if (i < 0 || i >= static_cast<int>(m_segments.size())) continue;
    const auto& s = m_segments[static_cast<std::size_t>(i)];
    const double a = xOf(s.start), b = std::max(xOf(s.end), a + 2);
    p.drawRect(QRectF(a, tl.top() + 1, b - a, tl.height() - 2));
  }
  p.setPen(dim);
  const int labelY = tl.bottom() + 14;
  p.drawText(tl.left(), labelY, "0:00");
  const QString end = timeText(m_seconds);
  p.drawText(tl.right() - p.fontMetrics().horizontalAdvance(end), labelY, end);
  p.drawText(QRect(tl.left(), tl.bottom() + 2, tl.width(), 14), Qt::AlignHCenter, tr("time"));

  // histogram of pulse lengths (log scale)
  const QRect h = histogramRect();
  p.fillRect(h, QColor(0x20, 0x20, 0x20));
  quint64 most = 0;
  for (auto v : m_hist) most = std::max(most, v);
  const double binWidth = double(h.width()) / kBins;
  const double top = std::log10(double(most) + 1);
  for (int i = 0; i < kBins; ++i) {
    if (!m_hist[static_cast<std::size_t>(i)]) continue;
    const double height = top > 0 ? std::log10(double(m_hist[static_cast<std::size_t>(i)]) + 1) / top * (h.height() - 4) : 0;
    const auto kind = c64::classifyPulse(static_cast<std::uint32_t>(i) * 8);
    const QColor c = kind == c64::Pulse::Other ? QColor(0xe0, 0x7b, 0x39) : QColor(0x9a, 0xc8, 0x6a);
    p.fillRect(QRectF(h.left() + i * binWidth, h.bottom() - height, std::max(binWidth - 0.5, 1.0), height), c);
  }
  // the KERNAL's pulses
  const struct {
    int unit;
    const char* name;
  } marks[] = {{0x30, "S"}, {0x42, "M"}, {0x56, "L"}};
  for (const auto& m : marks) {
    const double x = h.left() + (m.unit + 0.5) * binWidth;
    p.setPen(QPen(dim, 1, Qt::DotLine));
    p.drawLine(QPointF(x, h.top()), QPointF(x, h.bottom()));
    p.setPen(text);
    p.drawText(QPointF(x - p.fontMetrics().horizontalAdvance(m.name) / 2.0, h.top() - 3), m.name);
  }
  p.setPen(dim);
  p.drawText(QRect(h.left(), h.bottom() + 2, h.width(), 14), Qt::AlignHCenter, tr("pulse length"));
  p.drawText(h.left(), h.bottom() + 13, "0");
  const QString longest = "$7f+";
  p.drawText(h.right() - p.fontMetrics().horizontalAdvance(longest), h.bottom() + 13, longest);
}

void TapeMap::mousePressEvent(QMouseEvent* e) {
  const int b = blockAt(e->position().toPoint());
  if (b >= 0) emit blockClicked(b);
}

bool TapeMap::event(QEvent* e) {
  if (e->type() == QEvent::ToolTip) {
    auto* he = static_cast<QHelpEvent*>(e);
    const int b = blockAt(he->pos());
    if (b >= 0) {
      QToolTip::showText(he->globalPos(), m_segments[static_cast<std::size_t>(b)].text, this);
    } else if (histogramRect().contains(he->pos())) {
      const int bin =
          std::clamp(static_cast<int>((he->pos().x() - histogramRect().left()) * kBins / histogramRect().width()), 0, kBins - 1);
      QToolTip::showText(he->globalPos(),
                         tr("$%1: %2 pulses").arg(bin, 2, 16, QChar('0')).arg(m_hist[static_cast<std::size_t>(bin)]), this);
    } else {
      QToolTip::hideText();
    }
    return true;
  }
  return QWidget::event(e);
}
