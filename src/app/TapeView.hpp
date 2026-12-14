#pragma once
// The tape panel of the media manager for TAP images: a timeline of the tape (every block in
// proportion to its playing time, colored by kind: header, data, unknown/turbo, pause,
// damaged) and a histogram of the pulse lengths with the KERNAL's short / medium / long
// pulses marked. Clicking a block in the timeline emits blockClicked. Nothing moves on hover.

#include "c64core/Tape.hpp"

#include <QWidget>

#include <array>
#include <vector>

class TapeMap : public QWidget {
  Q_OBJECT
public:
  static constexpr int kBins = 128;   // pulse lengths in TAP units (cycles / 8); longer ones in the last bin

  explicit TapeMap(QWidget* parent = nullptr);
  void setTape(const c64::Tap& tap, const c64::TapeContents& contents);
  void setHighlight(const QList<int>& blocks);
  const QList<int>& highlight() const { return m_highlight; }

  static QColor colorFor(const c64::TapeBlock& b);
  QRect timelineRect() const;
  QRect histogramRect() const;
  int blockAt(QPoint p) const;                  // -1 when none
  QPoint blockCenter(int block) const;          // in the timeline
  const std::array<quint64, kBins>& histogram() const { return m_hist; }
  QSize sizeHint() const override;
  QSize minimumSizeHint() const override { return sizeHint(); }

signals:
  void blockClicked(int block);

protected:
  void paintEvent(QPaintEvent*) override;
  void mousePressEvent(QMouseEvent* e) override;
  bool event(QEvent* e) override;

private:
  struct Segment {
    double start = 0, end = 0;   // 0..1 of the tape's length
    QColor color;
    QString text;
  };
  double xOf(double fraction) const;
  std::vector<Segment> m_segments;
  std::array<quint64, kBins> m_hist{};
  double m_seconds = 0;
  QList<int> m_highlight;
};
