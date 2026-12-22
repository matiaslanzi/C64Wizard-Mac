#pragma once
// Base of the character screen and map editors: a grid of cells painted with tools (draw,
// rectangle, filled rectangle, fill, select, text), a character picker with a color, the
// screen colors and mode, the charset (Load ROM Charset, import), shift/clear and copy/paste
// of a selection. Left click paints, right click picks up what is under the mouse.
//
// Layout (EditorColumns, so nothing moves on hover or on a mode switch):
//   left:   characters + their color (subclasses add above, e.g. the tile list)
//   center: editor actions, tools, canvas, status
//   right:  mode, colors, palette (subclasses add below, e.g. size and screens)

#include "DocumentEditor.hpp"
#include "GraphicsWidgets.hpp"

#include "c64core/ScreenOps.hpp"

#include <QPoint>
#include <QRect>

#include <vector>

class QAction;
class QActionGroup;
class QComboBox;
class QLabel;
class QScrollArea;
class QToolButton;
class QVBoxLayout;

class CellEditor : public DocumentEditor {
  Q_OBJECT
public:
  bool readOnly() const override { return !modeSupported(); }
  enum class Tool { Draw, Rectangle, FilledRectangle, Fill, Select, Text };

  explicit CellEditor(QWidget* parent = nullptr);

  // ---- the grid being edited (a screen, a map in tiles, or one tile in characters)
  virtual int gridWidth() const = 0;
  virtual int gridHeight() const = 0;
  virtual std::vector<std::uint32_t> gridCells() const = 0;
  virtual QSize cellPixels() const { return gfx::charPixels(charMode()); }

  // ---- pen: what a left click paints
  int selectedChar() const { return m_char; }
  void setSelectedChar(int c);
  int selectedColor() const { return m_color; }
  void setSelectedColor(int color);
  Tool tool() const { return m_tool; }
  void setTool(Tool t);

  // ---- charset and colors (of the project being edited)
  bool isMulticolor() const;
  void setMulticolor(bool on);   // one undo step (C64 hires <-> multicolor)
  c64::TextMode textMode() const { return textModeRef(); }
  void setTextMode(c64::TextMode mode);   // one undo step; only editableModes()
  c64::TextCharMode charMode() const { return c64::charModeForTextMode(textModeRef()); }
  QVector<QColor> paletteColors() const;   // what the screen's colors index
  bool loadRomCharset(bool lowercase);
  // A charset with no pixels at all (or none in the file) gets the ROM's upper case set, as
  // the C64 itself would show it. Not an undo step: the file only changes if you save.
  bool fillEmptyCharsetFromRom();   // from the bundled C64 character ROM; false if unreadable
  bool importCharset(const QString& path, QString* error = nullptr);   // .charsetproject or raw

  // ---- selection, clipboard, operations (all through undo)
  QRect selection() const { return m_selection; }
  void setSelection(const QRect& r);
  void copyItem() override;    // the selection (or everything) as cells
  // At the selection's top left (or 0,0), floating: drag it or move it with the arrow keys,
  // then Enter or a click outside keeps it (one undo step), Esc takes it away.
  bool pasteItem() override;
  bool finishGesture() override;
  bool cancelGesture() override;
  bool isFloating() const { return m_floating; }
  QRect floatingRect() const { return m_floating ? QRect(m_floatAt, m_floatSize) : QRect(); }
  void shiftGrid(int dx, int dy);
  void clearGrid();

  gfx::CellCanvas* canvas() const { return m_canvas; }
  gfx::ItemGrid* charGrid() const { return m_charGrid; }
  gfx::PaletteBar* charPalette() const { return m_charPalette; }
  gfx::ColorSlots* colorSlots() const { return m_slots; }
  gfx::PaletteBar* paletteBar() const { return m_palette; }
  QComboBox* modeCombo() const { return m_mode; }
  gfx::EditorColumns* columns() const { return m_columns; }
  QAction* action(const QString& objectName) const;

protected:
  // ---- subclass hooks
  virtual void setGridCells(const std::vector<std::uint32_t>& cells) = 0;   // no undo, no refresh
  virtual std::uint32_t penValue() const;                       // default: makeCell(char, color)
  virtual std::uint32_t emptyValue() const;                     // default: a space in the pen color
  virtual void pick(std::uint32_t value);                       // right click; default: char + color
  virtual bool cellsAreCharacters() const { return true; }      // the text tool works
  virtual QImage renderGrid() const;                            // default: cells as characters
  virtual QString cellDescription(QPoint cell) const;           // for the status line
  virtual QString penDescription() const;                       // for the status line
  virtual QString mimeType() const = 0;
  virtual c64::CharsetProject& charsetRef() = 0;
  virtual const c64::CharsetProject& charsetRef() const = 0;
  // 0 background, 1 multicolor 1, 2 multicolor 2, 3 the fourth ECM background
  virtual int colorRef(int which) const = 0;
  virtual void setColorRef(int which, int color) = 0;
  virtual bool multicolorRef() const = 0;
  virtual void setMulticolorRef(bool on) = 0;
  virtual c64::TextMode textModeRef() const = 0;
  virtual void setTextModeRef(c64::TextMode mode) = 0;
  virtual QVector<c64::TextMode> editableModes() const;   // default: C64 hires and multicolor
  bool modeSupported() const { return editableModes().contains(textModeRef()); }   // others: shown, not edited
  virtual void onRefresh() {}                           // after refreshAll

  void refreshAll() override;
  void refreshCanvas();      // the grid image only (during a stroke)
  void refreshCharGrid();
  QImage renderCells(const std::vector<std::uint32_t>& cells, int width, int height) const;
  bool isEcm() const;   // C64 or TED extended color mode
  void drawCell(QImage& img, int px, int py, int ch, int color) const;

  QVBoxLayout* m_leftColumn = nullptr;    // subclasses insert above the characters
  QVBoxLayout* m_rightColumn = nullptr;   // subclasses add below the palette
  gfx::ToolRow* m_actions = nullptr;      // Export, Import, Charset ... (above the tools)
  gfx::ToolRow* m_tools = nullptr;
  QLabel* m_status = nullptr;

private:
  void createCanvas();
  void createTools();
  QWidget* createCharacterColumn();
  QWidget* createColorColumn();
  void onPressed(QPoint cell, Qt::MouseButton button);
  void onDragged(QPoint cell);
  void onReleased(QPoint cell, Qt::MouseButton button);
  void onKey(QKeyEvent* e);
  void paintCell(QPoint cell);
  void updateStatus(QPoint hover = {-1, -1});

  gfx::CellCanvas* m_canvas = nullptr;
  QScrollArea* m_canvasScroll = nullptr;
  gfx::ItemGrid* m_charGrid = nullptr;
  gfx::PaletteBar* m_charPalette = nullptr;
  QLabel* m_penPreview = nullptr;
  gfx::ColorSlots* m_slots = nullptr;
  gfx::PaletteBar* m_palette = nullptr;
  QComboBox* m_mode = nullptr;
  QLabel* m_modeNote = nullptr;
  gfx::EditorColumns* m_columns = nullptr;
  QActionGroup* m_toolGroup = nullptr;

  int m_char = 0;
  int m_color = 1;
  Tool m_tool = Tool::Draw;
  QRect m_selection;
  QPoint m_textCursor{-1, -1};
  // the gesture in progress
  bool m_stroking = false;
  QPoint m_anchor;
  QPoint m_lastStroke;   // joins fast mouse moves into a line
  std::shared_ptr<Snapshot> m_strokeBefore;
  std::vector<std::uint32_t> m_strokeCells;
  // a floating paste
  void placeFloating(QPoint at);
  bool m_floating = false;
  bool m_floatDragging = false;
  bool m_committing = false;
  QPoint m_floatAt, m_floatGrab;
  QSize m_floatSize;
  std::vector<std::uint32_t> m_floatBlock, m_floatBase;
  std::shared_ptr<Snapshot> m_floatBefore;
};
