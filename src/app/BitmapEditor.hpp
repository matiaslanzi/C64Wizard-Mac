#pragma once
// Editor for bitmap screens (*.graphicscreen): a 320x200 picture in hires
// (2 colors per 8x8 cell) or multicolor (double-wide pixels, the background plus 3 colors
// per cell). Cells with too many colors are outlined in red while you draw; Fix Clashes
// reduces them. Import Image turns a PNG/JPG/GIF into C64 colors; Convert to Charset makes a
// character screen of the picture. Left click paints with the pen color, right click picks
// up the color under the mouse.
//
// Layout (gfx::EditorColumns, nothing moves on hover or on a mode switch):
//   left:   pen color, the clash list, the picture as the C64 shows it
//   center: actions, tools, canvas, status
//   right:  mode, screen colors, size

#include "DocumentEditor.hpp"
#include "GraphicsWidgets.hpp"

#include "c64core/Bitmap.hpp"

#include <QImage>
#include <QPoint>
#include <QRect>

class QAction;
class QActionGroup;
class BitmapCanvas;
class QComboBox;
class QKeyEvent;
class QLabel;
class QListWidget;
class QScrollArea;

class BitmapEditor : public DocumentEditor {
  Q_OBJECT
public:
  enum class Tool { Pencil, Line, Rectangle, FilledRectangle, Fill, Select };
  enum class Scaling { Fit, Crop, Stretch };   // how an imported image meets 320x200
  enum class RawPart { Bitmap, Screen, ColorRam, All };

  explicit BitmapEditor(QWidget* parent = nullptr);

  bool loadFile(const QString& path, QString* error = nullptr) override;
  const c64::GraphicScreenProject& project() const { return m_project; }

  // ---- pen and tools
  int penColor() const { return m_pen; }
  void setPenColor(int color);
  Tool tool() const { return m_tool; }
  void setTool(Tool t);
  bool isMulticolor() const { return m_project.multicolor(); }
  void setMulticolor(bool on);                    // one undo step
  void setScreenColor(int which, int color);      // 0 background, 1/2 multicolor 1/2; one undo step

  // ---- operations (each one undo step)
  int fixClashes();                               // returns the cells changed
  void clearPicture();
  QRect selection() const { return m_selection; }   // logical pixels
  void setSelection(const QRect& r);
  void copyItem() override;                       // the selection (or everything)
  // At the selection's top left (or 0,0), floating: drag it or move it with the arrow keys,
  // then Return or a click outside keeps it (one undo step), Esc takes it away.
  bool pasteItem() override;
  bool finishGesture() override;
  bool cancelGesture() override;
  bool isFloating() const { return m_floating; }
  QRect floatingRect() const { return m_floating ? QRect(m_floatAt, m_floatSize) : QRect(); }
  std::vector<c64::CellProblem> clashes() const { return m_clashes; }

  // ---- image import: scaled to 320x200, converted to C64 colors with the best colors per cell
  static QImage scaleForImport(const QImage& source, Scaling scaling, QSize size = {320, 200});
  void importImage(const QImage& source, Scaling scaling, bool multicolor, bool dither, int background = -1);
  bool importImageFile(const QString& path, QString* error = nullptr);   // opens the dialog

  // ---- exports and imports
  bool exportKickAsm(const QString& path, QString* error = nullptr);
  bool exportRaw(const QString& path, RawPart part, QString* error = nullptr);
  bool exportKoala(const QString& path, QString* error = nullptr);       // multicolor
  bool exportArtStudio(const QString& path, QString* error = nullptr);   // hires
  bool exportPng(const QString& path, QString* error = nullptr);         // the picture as shown
  bool importC64File(const QString& path, QString* error = nullptr);     // Koala or Art Studio
  // Writes <base>.charscreen and <base>.charsetproject (the screen embeds the charset too).
  bool convertToCharScreen(const QString& charscreenPath, QString* error = nullptr);

  BitmapCanvas* canvas() const { return m_canvas; }
  gfx::PaletteBar* penPalette() const { return m_penPalette; }
  gfx::ColorSlots* colorSlots() const { return m_slots; }
  gfx::PaletteBar* screenPalette() const { return m_palette; }
  QComboBox* modeCombo() const { return m_mode; }
  QComboBox* zoomCombo() const { return m_zoom; }
  QListWidget* clashList() const { return m_clashList; }
  QLabel* statusLabel() const { return m_status; }
  gfx::EditorColumns* columns() const { return m_columns; }
  QAction* action(const QString& objectName) const;
  QImage displayImage() const;   // the picture as the canvas shows it (image pixels)

signals:
  void openRequested(const QString& path);   // after Convert to Charset

protected:
  std::shared_ptr<Snapshot> snapshot() const override;
  void restore(const Snapshot& s) override;
  c64::Bytes serializeProject() const override;
  void writeExportTarget(const QString& path, QString* error) override;
  void refreshAll() override;

private:
  // the parts of the window, made once by the constructor
  void createCanvas();
  QWidget* createActionRow();
  QWidget* createToolRow();
  QWidget* createPenColumn();
  QWidget* createScreenColumn();

  void onPressed(QPoint p, Qt::MouseButton button);
  void onDragged(QPoint p);
  void onReleased(QPoint p, Qt::MouseButton button);
  void drawShape(QPoint to);
  void refreshCanvas();
  void updateStatus(QPoint hover = {-1, -1});
  bool convertedData(c64::C64Bitmap& out, QString* error) const;
  void showExportMenu();
  void showImportMenu();
  void runConvertToCharset();

  c64::GraphicScreenProject m_project;
  std::vector<c64::CellProblem> m_clashes;
  int m_pen = 1;
  Tool m_tool = Tool::Pencil;
  QRect m_selection;
  // the gesture in progress
  bool m_stroking = false;
  QPoint m_anchor;
  QPoint m_last;
  c64::Bytes m_strokeBase;
  std::shared_ptr<Snapshot> m_strokeBefore;
  // a floating paste
  void placeFloating(QPoint at);
  void onKey(QKeyEvent* e);
  bool m_floating = false;
  bool m_floatDragging = false;
  bool m_committing = false;
  QPoint m_floatAt, m_floatGrab;
  QSize m_floatSize;
  std::vector<int> m_floatBlock;
  c64::Bytes m_floatBase;
  std::shared_ptr<Snapshot> m_floatBefore;

  BitmapCanvas* m_canvas = nullptr;
  QScrollArea* m_scroll = nullptr;
  gfx::PaletteBar* m_penPalette = nullptr;
  QLabel* m_penPreview = nullptr;
  QLabel* m_clashCount = nullptr;
  QListWidget* m_clashList = nullptr;
  QLabel* m_c64View = nullptr;
  gfx::ColorSlots* m_slots = nullptr;
  gfx::PaletteBar* m_palette = nullptr;
  QComboBox* m_mode = nullptr;
  QLabel* m_modeNote = nullptr;
  QLabel* m_sizeLabel = nullptr;
  QComboBox* m_zoom = nullptr;
  QLabel* m_status = nullptr;
  gfx::EditorColumns* m_columns = nullptr;
  QActionGroup* m_toolGroup = nullptr;
};
