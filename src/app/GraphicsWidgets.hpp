#pragma once
// Shared widgets of the sprite and charset editors: the C64 palette, color slots
// (background, multicolor 1/2, item color), a zoomable pixel canvas and an item grid.

#include "c64core/PixelOps.hpp"

#include <QColor>
#include <QImage>
#include <QUndoCommand>
#include <QVector>
#include <QScrollArea>
#include <QWidget>

#include <array>
#include <cstdlib>
#include <functional>

class QLabel;
class QKeyEvent;
class QAction;
class QToolButton;
class QAbstractButton;
class QButtonGroup;

namespace gfx {

// Where a button's drop-down menu opens: under the button that sent the click (sender), or
// at the mouse pointer when there is none.
QPoint menuPosition(QObject* sender);

// Writes frames (all the same size, at most 256 colors in all) as a GIF, each scaled up by
// scale and shown for its delay; it loops when there is more than one frame.
bool writeGif(const QString& path, const QList<QImage>& frames, const QList<int>& delaysMs, int scale, QString* error);

const QVector<QColor>& c64Colors();   // the 16 colors, from c64::Palette::c64()
QColor c64Color(int index);           // index & 15
QString c64ColorName(int index);      // "light red"; index & 15
QImage indexedImage(const c64::Bytes& pixels, int width, int height);   // color indices (0-15) as an RGB image
std::vector<std::uint32_t> rgbPixels(const QImage& image);               // 0xRRGGBB, row by row
QVector<QColor> toColors(const c64::Palette& palette);   // ARGB entries as opaque colors

// Renders a bitmap (one image pixel per hires pixel; multicolor pixels are 2 wide).
// colors[v] is the color of pixel value v (black past its end); transparentZero leaves value 0
// transparent.
QImage renderBitmap(const c64::Bytes& data, const c64::BitmapLayout& layout, const QVector<QColor>& colors,
                    bool transparentZero = false);

// ---- characters in every text mode the editors know (one place for the charset, screen
// and map editors)
bool charIsMulticolor(c64::TextCharMode mode, int color);   // C64 multicolor / VIC-20 with color 8-15
bool charModeIsDirect(c64::TextCharMode mode);              // MEGA65 FCM/NCM: pixels are palette indexes
c64::BitmapLayout charLayout(c64::TextCharMode mode, bool multicolor);
QSize charPixels(c64::TextCharMode mode);                   // 8x8, 8x16 (VIC-20), 16x8 (NCM)
int cellColorCount(c64::TextCharMode mode);                 // values a cell's color can take
// The palette the mode is drawn with: the charset's own when it is large enough, else the
// machine's default.
QVector<QColor> charPalette(const c64::CharsetProject& cs, c64::TextCharMode mode);
// Color of each pixel value of a char in this mode with cell color `color`.
QVector<QColor> charColors(c64::TextCharMode mode, int color, const QVector<QColor>& palette, int background, int multicolor1,
                           int multicolor2);
// Draws a char at (px, py) as the mode shows it.
void drawModeChar(QImage& image, int px, int py, const c64::Bytes& bitmap, c64::TextCharMode mode, int color,
                  const QVector<QColor>& palette, int background, int multicolor1, int multicolor2);

// A grid of cells (characters of a screen, or tiles of a map) drawn from an image the
// editor renders, zoomed to fit (never below 1:1; it scrolls then). It reports mouse actions
// in cell coordinates and draws overlays: the cell under the mouse, a rectangle being drawn,
// the selection and the text cursor. Overlays never change any size.
class CellCanvas : public QWidget {
  Q_OBJECT
public:
  explicit CellCanvas(QWidget* parent = nullptr);
  // image: the whole grid; cellSize: pixels of one cell in that image
  void setImage(const QImage& image, QSize cellSize);
  QSize gridSize() const;   // in cells
  const QImage& image() const { return m_image; }
  void setShowGrid(bool on);
  bool showGrid() const { return m_showGrid; }
  void setPreviewRect(const QRect& cells);   // a rectangle being drawn (null for none)
  void setSelection(const QRect& cells);     // null for none
  QRect selection() const { return m_selection; }
  void setTextCursor(const QPoint& cell);    // (-1,-1) for none
  QPoint cellCenter(int x, int y) const;     // widget coordinates, for tests
  QSize sizeHint() const override;
  QSize minimumSizeHint() const override;
signals:
  void pressed(QPoint cell, Qt::MouseButton button);
  void dragged(QPoint cell, Qt::MouseButtons buttons);
  void released(QPoint cell, Qt::MouseButton button);
  void hovered(QPoint cell);   // (-1,-1) when leaving
  void keyTyped(QKeyEvent* event);
protected:
  void paintEvent(QPaintEvent*) override;
  void mousePressEvent(QMouseEvent*) override;
  void mouseMoveEvent(QMouseEvent*) override;
  void mouseReleaseEvent(QMouseEvent*) override;
  void leaveEvent(QEvent*) override;
  void keyPressEvent(QKeyEvent*) override;
private:
  QRectF imageRect() const;
  QPoint cellAt(const QPointF& pos, bool clamp) const;
  QRectF cellsRect(const QRect& cells) const;
  QImage m_image;
  QSize m_cell{8, 8};
  bool m_showGrid = false;
  QRect m_preview;
  QRect m_selection;
  QPoint m_textCursor{-1, -1};
  QPoint m_hover{-1, -1};
  Qt::MouseButton m_button = Qt::NoButton;
};

// A palette as clickable swatches: the 16 C64 colors by default (8 per row), or another
// machine's palette (16 per row, up to 256 colors).
class PaletteBar : public QWidget {
  Q_OBJECT
public:
  explicit PaletteBar(QWidget* parent = nullptr);
  void setColors(const QVector<QColor>& colors);
  const QVector<QColor>& colors() const { return m_colors; }
  int columns() const { return m_colors.size() <= 16 ? 8 : 16; }
  int rows() const { return (static_cast<int>(m_colors.size()) + columns() - 1) / columns(); }
  void setMarked(int color);   // outlines the current slot's color, -1 for none
  void setMaxColor(int maxColor);   // multicolor chars can only use colors 0-7
  QSize sizeHint() const override;
  QSize minimumSizeHint() const override;
  QRect swatchRect(int color) const;
signals:
  void colorClicked(int color);
protected:
  void paintEvent(QPaintEvent*) override;
  void mousePressEvent(QMouseEvent*) override;
private:
  QVector<QColor> m_colors;
  int m_marked = -1;
  int m_maxColor = 15;
};

// Color slots: each paints one pixel value; the selected slot is the pen for left clicks.
class ColorSlots : public QWidget {
  Q_OBJECT
public:
  struct Slot {
    QString name;
    int pixelValue = 0;
    int color = 0;
  };
  explicit ColorSlots(QWidget* parent = nullptr);
  void setSlots(const QVector<Slot>& slotList);     // keeps the pen if its value still exists
  void setPaletteColors(const QVector<QColor>& colors);   // what slot colors index (C64 by default)
  int pen() const { return m_pen; }              // pixel value of the selected slot
  void setPen(int pixelValue);
  int colorOfPen() const;
  QAbstractButton* button(int pixelValue) const;
signals:
  void penChanged(int pixelValue);
private:
  void rebuild();
  QColor colorFor(int index) const;
  QVector<QColor> m_colors;
  QVector<Slot> m_slots;
  QVector<QToolButton*> m_buttons;
  QButtonGroup* m_group = nullptr;
  int m_pen = 1;
};

// Big pixel grid. Left button paints the pen, right button paints 0 (background).
class PixelCanvas : public QWidget {
  Q_OBJECT
public:
  enum class Tool { Pencil, Fill };
  explicit PixelCanvas(QWidget* parent = nullptr);
  void setBitmap(const c64::Bytes& data, const c64::BitmapLayout& layout);
  const c64::Bytes& bitmap() const { return m_data; }
  const c64::BitmapLayout& layout() const { return m_layout; }
  void setColors(const QVector<QColor>& colors);
  void setPen(int value) { m_pen = value; }
  void setTool(Tool t) { m_tool = t; }
  Tool tool() const { return m_tool; }
  void setShowGrid(bool on);
  bool showGrid() const { return m_grid; }
  // widget-space center of a logical pixel, for tests and the hover readout
  QPoint pixelCenter(int x, int y) const;
  QSize sizeHint() const override;
  QSize minimumSizeHint() const override;
signals:
  void changing(const c64::Bytes& data);   // during a stroke
  void strokeFinished(const c64::Bytes& before, const c64::Bytes& after);
  void hovered(int x, int y);              // -1, -1 when leaving
protected:
  void paintEvent(QPaintEvent*) override;
  void mousePressEvent(QMouseEvent*) override;
  void mouseMoveEvent(QMouseEvent*) override;
  void mouseReleaseEvent(QMouseEvent*) override;
  void leaveEvent(QEvent*) override;
private:
  QRect gridRect() const;
  QPoint pixelAt(const QPoint& pos) const;   // -1,-1 outside
  void paintAt(const QPoint& pos);
  c64::Bytes m_data;
  c64::Bytes m_before;
  c64::BitmapLayout m_layout;
  QVector<QColor> m_colors;
  int m_pen = 1;
  int m_strokeValue = 1;
  bool m_stroking = false;
  QPoint m_lastPixel{-1, -1};   // of the stroke, to join fast moves
  bool m_grid = true;
  Tool m_tool = Tool::Pencil;
};

// A grid of item images (characters or sprites); click selects, the selection is outlined.
class ItemGrid : public QWidget {
  Q_OBJECT
public:
  explicit ItemGrid(QWidget* parent = nullptr);
  // images: one per item, all the same size; columns: per row; scale: the largest zoom. In a
  // narrower column the items are drawn smaller (down to 1:1): the height follows the width.
  void setItems(const QVector<QImage>& images, int columns, int scale);
  void updateItem(int index, const QImage& image);
  int count() const { return static_cast<int>(m_images.size()); }
  int current() const { return m_current; }
  void setCurrent(int index);
  QRect itemRect(int index) const;
  QSize sizeHint() const override;
  QSize minimumSizeHint() const override;
  bool hasHeightForWidth() const override { return true; }
  int heightForWidth(int width) const override;
  void setReorderable(bool on) { m_reorderable = on; }   // drag an item onto another to move it
signals:
  void currentChanged(int index);
  void itemActivated(int index);      // double click
  void itemMoved(int from, int to);   // after a drag; the grid itself does not reorder
protected:
  void paintEvent(QPaintEvent*) override;
  void mousePressEvent(QMouseEvent*) override;
  void mouseMoveEvent(QMouseEvent*) override;
  void mouseReleaseEvent(QMouseEvent*) override;
  void mouseDoubleClickEvent(QMouseEvent*) override;
private:
  int indexAt(const QPoint& pos) const;
  QSize cellFor(int width) const;
  bool m_reorderable = false;
  int m_pressIndex = -1;
  QPoint m_pressPos;
  int m_dropIndex = -1;
  QVector<QImage> m_images;
  int m_columns = 16;
  int m_scale = 2;
  int m_current = 0;
  QSize m_image{8, 8};
};

// Scroll area for an ItemGrid: as wide as the grid wants (never scrolls sideways); in a
// narrower column the grid draws its items smaller.
class GridScrollArea : public QScrollArea {
  Q_OBJECT
public:
  explicit GridScrollArea(ItemGrid* grid, QWidget* parent = nullptr);
  QSize sizeHint() const override;
  QSize minimumSizeHint() const override;
private:
  int extraWidth() const;
  ItemGrid* m_grid;
};

// Three columns side by side (items | canvas | colors). Their widths depend only on the
// window width, never on what they show: a hover readout or a mode switch cannot move them.
// When narrow, the side columns shrink first (to their minimum), then the center.
class EditorColumns : public QWidget {
  Q_OBJECT
public:
  EditorColumns(QWidget* left, QWidget* center, QWidget* right, QWidget* parent = nullptr);
  // preferred and minimum width of each column (0 = take the column's own size hint)
  void setWidths(int column, int preferred, int minimum);
  QSize sizeHint() const override;
  QSize minimumSizeHint() const override;
  QWidget* column(int i) const { return m_columns[static_cast<std::size_t>(i)]; }
protected:
  void resizeEvent(QResizeEvent*) override;
  bool event(QEvent* e) override;
private:
  int preferred(int i) const;
  int minimum(int i) const;
  void arrange();
  std::array<QWidget*, 3> m_columns{};
  std::array<int, 3> m_pref{};
  std::array<int, 3> m_min{};
  static constexpr int kSpacing = 6;
};

// A row of tool buttons that wraps onto more lines when narrow. Unlike QToolBar it never
// hides buttons behind an overflow » menu and never reflows on mouse movement.
// Calls f(point) for every grid point on the line from a to b (both included), so that a
// fast mouse stroke, whose move events skip cells, still paints a continuous line.
template <typename F>
void forEachOnLine(QPoint a, QPoint b, F f) {
  const int dx = std::abs(b.x() - a.x()), dy = -std::abs(b.y() - a.y());
  const int sx = a.x() < b.x() ? 1 : -1, sy = a.y() < b.y() ? 1 : -1;
  int err = dx + dy;
  for (;;) {
    f(a);
    if (a == b) return;
    const int e2 = 2 * err;
    if (e2 >= dy) {
      err += dy;
      a.rx() += sx;
    }
    if (e2 <= dx) {
      err += dx;
      a.ry() += sy;
    }
  }
}

class ToolRow : public QWidget {
  Q_OBJECT
public:
  explicit ToolRow(QWidget* parent = nullptr);
  QAction* addAction(const QString& text);   // a button for a new action (a child of this row)
  void addAction(QAction* action);
  void addWidget(QWidget* widget);
  void addSeparator();
};

// A flat text button for a row of actions, and an action with a button in a tool row. The names are
// object names, which the tests find them by.
QToolButton* menuButton(const QString& name, const QString& text, const QString& tip);
QAction* addTool(ToolRow* row, const QString& name, const QString& text, const QString& tip);

}  // namespace gfx
