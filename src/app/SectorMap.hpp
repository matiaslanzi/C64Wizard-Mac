#pragma once
// The media manager's picture of a disk: what every sector is used for.

#include "c64core/Gcr.hpp"

#include <QColor>
#include <QList>
#include <QStringList>
#include <QWidget>

#include <vector>

// The sector map: one row per track, one cell per sector, colored by use.
class SectorMap : public QWidget {
  Q_OBJECT
public:
  static constexpr int kLabelWidth = 22;   // the track numbers, left of the cells
  explicit SectorMap(QWidget* parent = nullptr);
  void setMap(const std::vector<std::vector<int>>& map, int maxSectors);
  void setHighlight(const QList<int>& entries);   // directory indices drawn brighter
  void setNames(const QStringList& entryNames) { m_names = entryNames; }
  // G64 images: what reading each sector's GCR found (empty = no G64); bad sectors get a cross
  void setStatus(const std::vector<std::vector<c64::GcrStatus>>& status);
  static QColor errorColor() { return QColor(0xb0, 0x10, 0x40); }
  QColor colorFor(int use) const;
  int cellSize() const { return m_cell; }
  QPoint cellCenter(int track, int sector) const;   // track 1-based
  QSize sizeHint() const override;
  QSize minimumSizeHint() const override;
  QString describe(int track, int sector) const;
protected:
  void paintEvent(QPaintEvent*) override;
  bool event(QEvent* e) override;
private:
  std::vector<std::vector<int>> m_map;
  int m_maxSectors = 21;
  int m_cell = 8;
  QList<int> m_highlight;
  QStringList m_names;
  std::vector<std::vector<c64::GcrStatus>> m_status;
};
