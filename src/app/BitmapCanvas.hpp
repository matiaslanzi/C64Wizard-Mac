#pragma once
// The drawing area of the bitmap editor.

#include <QImage>
#include <QPoint>
#include <QRect>
#include <QVector>
#include <QWidget>

class QKeyEvent;

// The picture, zoomed (Fit or a fixed factor), with the 8x8 grid, clash cells and the
// selection drawn on top. Reports the mouse in logical pixels (160 wide in multicolor).
class BitmapCanvas : public QWidget {
  Q_OBJECT
public:
  explicit BitmapCanvas(QWidget* parent = nullptr);
  void setImage(const QImage& image, int pixelWidth);   // pixelWidth: image pixels per logical pixel
  void setZoom(int zoom);                                // 0 = fit
  int zoom() const { return m_zoom; }
  double scale() const;                                  // screen pixels per image pixel
  void setShowGrid(bool on);
  bool showGrid() const { return m_grid; }
  void setClashCells(const QVector<QPoint>& cells);
  void setShowClashes(bool on);
  void setSelection(const QRect& logical);               // null for none
  QRect selection() const { return m_selection; }
  QPoint pixelCenter(int x, int y) const;                // widget coordinates of a logical pixel
  QSize sizeHint() const override;
  QSize minimumSizeHint() const override;
signals:
  void pressed(QPoint pixel, Qt::MouseButton button);
  void dragged(QPoint pixel);
  void released(QPoint pixel, Qt::MouseButton button);
  void hovered(QPoint pixel);   // (-1,-1) when leaving
  void keyTyped(QKeyEvent* event);   // the editor accepts what it uses
protected:
  void keyPressEvent(QKeyEvent*) override;
  void paintEvent(QPaintEvent*) override;
  void mousePressEvent(QMouseEvent*) override;
  void mouseMoveEvent(QMouseEvent*) override;
  void mouseReleaseEvent(QMouseEvent*) override;
  void leaveEvent(QEvent*) override;
private:
  QPoint pixelAt(const QPointF& pos, bool clamp) const;
  void updateMinimum();
  QImage m_image;
  int m_pixelWidth = 1;
  int m_zoom = 0;
  bool m_grid = true;
  bool m_showClashes = true;
  QVector<QPoint> m_clashes;
  QRect m_selection;
  Qt::MouseButton m_button = Qt::NoButton;
};
