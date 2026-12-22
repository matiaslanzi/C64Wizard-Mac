#pragma once
// Base of the sprite and charset editors: file, undo (whole-project snapshots), the pixel
// canvas with its tools and item operations, color slots and palette, item clipboard.

#include "DocumentEditor.hpp"
#include "GraphicsWidgets.hpp"

#include <memory>

class QLabel;
class QAction;
class QScrollArea;
class QVBoxLayout;
class QHBoxLayout;

class GraphicsEditor : public DocumentEditor {
  Q_OBJECT
public:
  explicit GraphicsEditor(QWidget* parent = nullptr);

  virtual int itemCount() const = 0;
  int currentItem() const { return m_current; }
  void setCurrentItem(int index);
  virtual c64::Bytes itemData(int index) const = 0;
  virtual c64::BitmapLayout itemLayout(int index) const = 0;

  // copy/paste one item (pixels and color) through the system clipboard
  void copyItem() override;
  bool pasteItem() override;

  gfx::PixelCanvas* canvas() const { return m_canvas; }
  gfx::ItemGrid* itemGrid() const { return m_grid; }
  gfx::ColorSlots* colorSlots() const { return m_slots; }
  gfx::PaletteBar* paletteBar() const { return m_palette; }
  QAction* action(const QString& objectName) const;
  gfx::EditorColumns* columns() const { return m_columns; }

  // column widths of all graphics editors: the canvas keeps its space, the sides give first
  static constexpr int kCenterPreferred = 420;
  static constexpr int kCenterMinimum = 220;
  static constexpr int kRightPreferred = 330;
  static constexpr int kRightMinimum = 210;

protected:
  // ---- subclass hooks
  virtual void setItemDataRaw(int index, const c64::Bytes& data) = 0;   // no undo, no refresh
  virtual QVector<QColor> itemColors(int index) const = 0;              // color of each pixel value
  virtual QVector<gfx::ColorSlots::Slot> slotsFor(int index) const = 0;
  virtual void setSlotColor(int pixelValue, int color) = 0;             // in the project, no undo
  virtual int maxSlotColor(int pixelValue) const;                       // default: the palette's last
  virtual QVector<QColor> paletteColors() const;                        // default: the 16 C64 colors
  // Direct-color items (MEGA65 FCM/NCM, X16 4/8bpp): a pixel's value is its palette index.
  // Their slots are value 0 (background/transparent) and the pen, a palette color chosen by
  // clicking the palette, which changes nothing in the project.
  virtual bool directColor(int index) const;
public:
  int directPen() const { return m_directPen; }
  void setDirectPen(int color);
protected:
  virtual QString itemName(int index) const = 0;
  virtual QString mimeType() const = 0;
  virtual QByteArray encodeItem(int index) const = 0;
  virtual bool decodeItem(int index, const QByteArray& bytes) = 0;      // no undo
  virtual QString extraStatus(int index) const;
  virtual void onCurrentItemChanged() {}

  void setCurrentIndexRaw(int index) { m_current = index; }

  // Rebuilds thumbnails, canvas, slots after a structural change.
  virtual QVector<QImage> thumbnails() const;
  virtual int gridColumns() const = 0;
  virtual int gridScale() const = 0;
  void refreshAll() override;
  void refreshItem(int index);   // thumbnail + canvas + slots for one item
  void refreshColors();

  QImage itemImage(int index) const;

  // layout pieces for subclasses
  gfx::ToolRow* m_toolbar = nullptr;   // editor-specific actions go here (above the tools)
  QVBoxLayout* m_leftColumn = nullptr;
  QVBoxLayout* m_rightColumn = nullptr;
  QLabel* m_status = nullptr;

private:
  void createCanvas();
  QWidget* createPixelTools();
  QWidget* createItemColumn();
  QWidget* createColorColumn();
  void applyOp(const QString& text, void (*op)(c64::Bytes&, const c64::BitmapLayout&));
  void updateStatus(int x = -1, int y = -1);

  gfx::PixelCanvas* m_canvas = nullptr;
  gfx::ItemGrid* m_grid = nullptr;
  gfx::ColorSlots* m_slots = nullptr;
  gfx::PaletteBar* m_palette = nullptr;
  gfx::GridScrollArea* m_gridScroll = nullptr;
  gfx::EditorColumns* m_columns = nullptr;
  int m_current = 0;
  int m_directPen = 1;
};
