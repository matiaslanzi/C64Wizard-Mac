// The sector map of the media manager (see SectorMap.hpp).

#include "SectorMap.hpp"

#include "c64core/Media.hpp"

#include <QHelpEvent>
#include <QPainter>
#include <QToolTip>

#include <algorithm>

SectorMap::SectorMap(QWidget* parent) : QWidget(parent) {
  setMouseTracking(true);
  setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
}

void SectorMap::setMap(const std::vector<std::vector<int>>& map, int maxSectors) {
  const bool resized = map.size() != m_map.size() || maxSectors != m_maxSectors;
  m_map = map;
  m_maxSectors = std::max(1, maxSectors);
  m_cell = m_maxSectors > 21 ? 6 : 8;
  if (resized) {
    updateGeometry();
    resize(sizeHint());   // it sits in a scroll area that does not resize it
  }
  update();
}

void SectorMap::setStatus(const std::vector<std::vector<c64::GcrStatus>>& status) {
  m_status = status;
  update();
}

void SectorMap::setHighlight(const QList<int>& entries) {
  m_highlight = entries;
  update();
}

QSize SectorMap::sizeHint() const {
  return {kLabelWidth + m_maxSectors * m_cell + 1, static_cast<int>(std::max<std::size_t>(1, m_map.size())) * m_cell + 1};
}

QSize SectorMap::minimumSizeHint() const { return sizeHint(); }

QPoint SectorMap::cellCenter(int track, int sector) const {
  return {kLabelWidth + sector * m_cell + m_cell / 2, (track - 1) * m_cell + m_cell / 2};
}

QColor SectorMap::colorFor(int use) const {
  switch (use) {
    case c64::sectoruse::Free:
      return QColor(0x40, 0x40, 0x40);
    case c64::sectoruse::System:
      return QColor(0xEE, 0xDD, 0x55);
    case c64::sectoruse::Orphan:
      return QColor(0xDD, 0x88, 0x33);
    case c64::sectoruse::Unallocated:
      return QColor(0xFF, 0x30, 0x30);
    case c64::sectoruse::CrossLinked:
      return QColor(0xFF, 0x00, 0xFF);
    default:
      break;
  }
  static const QColor files[] = {QColor(0x55, 0xA0, 0xFF), QColor(0x66, 0xCC, 0x66), QColor(0x30, 0xC0, 0xC0),
                                 QColor(0xA0, 0x80, 0xFF), QColor(0x80, 0xB0, 0x40), QColor(0x50, 0x80, 0xC0)};
  QColor c = files[use % 6];
  return m_highlight.isEmpty() || m_highlight.contains(use) ? c : c.darker(220);
}

QString SectorMap::describe(int track, int sector) const {
  if (track < 1 || track > static_cast<int>(m_map.size())) return {};
  const auto& row = m_map[static_cast<std::size_t>(track - 1)];
  if (sector < 0 || sector >= static_cast<int>(row.size())) return {};
  const int use = row[static_cast<std::size_t>(sector)];
  QString what;
  switch (use) {
    case c64::sectoruse::Free:
      what = tr("free");
      break;
    case c64::sectoruse::System:
      what = tr("header, BAM or directory");
      break;
    case c64::sectoruse::Orphan:
      what = tr("allocated, but used by no file");
      break;
    case c64::sectoruse::Unallocated:
      what = tr("used, but free in the BAM");
      break;
    case c64::sectoruse::CrossLinked:
      what = tr("used by more than one file");
      break;
    default:
      what = use < m_names.size() ? QString("\"%1\"").arg(m_names[use]) : tr("file %1").arg(use);
      break;
  }
  QString text = tr("Track %1, sector %2: %3").arg(track).arg(sector).arg(what);
  if (track <= static_cast<int>(m_status.size()) &&
      sector < static_cast<int>(m_status[static_cast<std::size_t>(track - 1)].size())) {
    const auto st = m_status[static_cast<std::size_t>(track - 1)][static_cast<std::size_t>(sector)];
    text += st == c64::GcrStatus::Ok ? tr(" (GCR ok)") : tr(" - GCR: %1").arg(QString::fromLatin1(c64::toString(st)));
  }
  return text;
}

void SectorMap::paintEvent(QPaintEvent*) {
  QPainter p(this);
  p.fillRect(rect(), palette().window());
  QFont f = font();
  f.setPixelSize(std::max(6, m_cell));
  p.setFont(f);
  for (std::size_t t = 0; t < m_map.size(); ++t) {
    const int y = static_cast<int>(t) * m_cell;
    if ((t + 1) % 5 == 0 || t == 0) {
      p.setPen(palette().color(QPalette::WindowText));
      p.drawText(QRect(0, y - 2, kLabelWidth - 2, m_cell + 4), Qt::AlignRight | Qt::AlignVCenter, QString::number(t + 1));
    }
    for (std::size_t s = 0; s < m_map[t].size(); ++s) {
      const QRect cell(kLabelWidth + static_cast<int>(s) * m_cell, y, m_cell - 1, m_cell - 1);
      p.fillRect(cell, colorFor(m_map[t][s]));
      if (t < m_status.size() && s < m_status[t].size() && m_status[t][s] != c64::GcrStatus::Ok) {
        p.fillRect(cell, errorColor());   // the sector could not be read from the GCR
        p.setPen(Qt::white);
        p.drawLine(cell.topLeft(), cell.bottomRight());
        p.drawLine(cell.topRight(), cell.bottomLeft());
      }
    }
  }
}

bool SectorMap::event(QEvent* e) {
  if (e->type() == QEvent::ToolTip) {
    auto* he = static_cast<QHelpEvent*>(e);
    const int s = (he->pos().x() - kLabelWidth) / m_cell, t = he->pos().y() / m_cell + 1;
    const QString text = he->pos().x() >= kLabelWidth ? describe(t, s) : QString();
    if (text.isEmpty()) QToolTip::hideText();
    else QToolTip::showText(he->globalPos(), text, this);
    return true;
  }
  return QWidget::event(e);
}
