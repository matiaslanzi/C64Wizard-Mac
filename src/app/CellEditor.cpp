// The shared base of the character screen and map editors (see CellEditor.hpp).

#include "CellEditor.hpp"

#include <QUndoStack>
#include "c64core/Machine.hpp"

#include "CharsetEditor.hpp"

#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QClipboard>
#include <QComboBox>
#include <QDataStream>
#include <QFile>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QMenu>
#include <QMimeData>
#include <QScrollArea>
#include <QToolButton>
#include <QVBoxLayout>

namespace {

QAction* addTool(gfx::ToolRow* row, const char* name, const QString& text, const QString& tip) {
  QAction* a = row->addAction(text);
  a->setObjectName(name);
  a->setToolTip(tip);
  return a;
}

bool readBytes(const QString& path, c64::Bytes& out) {
  QFile f(path);
  if (!f.open(QIODevice::ReadOnly)) return false;
  const QByteArray b = f.readAll();
  out.assign(b.begin(), b.end());
  return true;
}

}  // namespace

CellEditor::CellEditor(QWidget* parent) : DocumentEditor(parent) {
  // an undo or redo from anywhere replaces the cells: a floating paste is gone with them
  connect(undoStack(), &QUndoStack::indexChanged, this, [this] {
    if (!m_floating || m_committing) return;
    m_floating = false;
    m_floatDragging = false;
    m_floatBefore.reset();
    m_floatBase.clear();
    m_floatBlock.clear();
  });
  // ---- left: characters and their color
  auto* left = new QWidget;
  m_leftColumn = new QVBoxLayout(left);
  m_leftColumn->setContentsMargins(0, 0, 0, 0);
  m_leftColumn->addWidget(new QLabel(tr("Characters (right click on the screen picks one up):")));
  m_leftColumn->itemAt(0)->widget()->setProperty("wordWrap", true);
  m_charGrid = new gfx::ItemGrid;
  m_charGrid->setObjectName("CharacterPicker");
  auto* charScroll = new gfx::GridScrollArea(m_charGrid, left);
  m_leftColumn->addWidget(charScroll, 1);
  connect(m_charGrid, &gfx::ItemGrid::currentChanged, this, [this](int i) { setSelectedChar(i); });
  auto* colorRow = new QHBoxLayout;
  colorRow->addWidget(new QLabel(tr("Color:")));
  m_penPreview = new QLabel;
  m_penPreview->setObjectName("PenPreview");
  m_penPreview->setFixedSize(34, 34);
  colorRow->addWidget(m_penPreview);
  colorRow->addStretch(1);
  m_leftColumn->addLayout(colorRow);
  m_charPalette = new gfx::PaletteBar(left);
  m_charPalette->setObjectName("CharacterColor");
  m_charPalette->setToolTip(
      tr("The color a left click paints with. In multicolor mode, 8-15 make "
         "multicolor characters (in color 0-7)."));
  m_leftColumn->addWidget(m_charPalette);
  connect(m_charPalette, &gfx::PaletteBar::colorClicked, this, [this](int color) {
    // X16: the foreground on the screen's background
    setSelectedColor(charMode() == c64::TextCharMode::X16Hires ? ((colorRef(0) & 15) << 4) | (color & 15) : color);
  });

  // ---- centre: actions, tools, canvas, status
  auto* centre = new QWidget;
  auto* cl = new QVBoxLayout(centre);
  cl->setContentsMargins(0, 0, 0, 0);
  m_actions = new gfx::ToolRow(centre);
  m_actions->setObjectName("EditorToolRow");
  cl->addWidget(m_actions);
  m_tools = new gfx::ToolRow(centre);
  m_tools->setObjectName("CellToolRow");
  cl->addWidget(m_tools);
  m_toolGroup = new QActionGroup(this);
  const struct {
    const char* name;
    QString text;
    QString tip;
    Tool tool;
  } tools[] = {
      {"toolDraw", tr("✎ Draw"), tr("Draw with the selected character and color"), Tool::Draw},
      {"toolRectangle", tr("▭ Rect"), tr("Draw a rectangle outline (drag)"), Tool::Rectangle},
      {"toolFilledRectangle", tr("■ Box"), tr("Draw a filled rectangle (drag)"), Tool::FilledRectangle},
      {"toolFill", tr("▨ Fill"), tr("Fill an area of equal cells"), Tool::Fill},
      {"toolSelect", tr("⬚ Select"), tr("Select an area for Copy and Paste (drag)"), Tool::Select},
      {"toolText", tr("T Text"), tr("Click, then type: letters become screen codes"), Tool::Text},
  };
  for (const auto& t : tools) {
    QAction* a = addTool(m_tools, t.name, t.text, t.tip);
    a->setCheckable(true);
    m_toolGroup->addAction(a);
    if (t.tool == Tool::Draw) a->setChecked(true);   // before the connection: no canvas yet
    const Tool tool = t.tool;
    // toggled, not triggered: the accessibility "press" (VoiceOver, automation) only toggles
    connect(a, &QAction::toggled, this, [this, tool](bool on) {
      if (on) setTool(tool);
    });
  }
  m_tools->addSeparator();
  const struct {
    const char* name;
    const char* text;
    QString tip;
    int dx, dy;
  } shifts[] = {
      {"actionShiftLeft", "←", tr("Shift everything left (wraps around)"), -1, 0},
      {"actionShiftRight", "→", tr("Shift everything right (wraps around)"), 1, 0},
      {"actionShiftUp", "↑", tr("Shift everything up (wraps around)"), 0, -1},
      {"actionShiftDown", "↓", tr("Shift everything down (wraps around)"), 0, 1},
  };
  for (const auto& s : shifts) {
    QAction* a = addTool(m_tools, s.name, s.text, s.tip);
    const int dx = s.dx, dy = s.dy;
    connect(a, &QAction::triggered, this, [this, dx, dy] { shiftGrid(dx, dy); });
  }
  m_tools->addSeparator();
  connect(addTool(m_tools, "actionCopyItem", tr("Copy"), tr("Copy the selection (Edit > Copy, Cmd+C)")), &QAction::triggered,
          this, &CellEditor::copyItem);
  connect(addTool(m_tools, "actionPasteItem", tr("Paste"), tr("Paste at the selection (Edit > Paste, Cmd+V)")),
          &QAction::triggered, this, &CellEditor::pasteItem);
  connect(addTool(m_tools, "actionClear", tr("Clear"), tr("Clear everything (or the selection)")), &QAction::triggered, this,
          &CellEditor::clearGrid);
  QAction* grid = addTool(m_tools, "actionShowGrid", tr("Grid"), tr("Show the cell grid"));
  grid->setCheckable(true);
  grid->setChecked(true);

  m_canvas = new gfx::CellCanvas;
  m_canvas->setShowGrid(true);
  connect(grid, &QAction::toggled, m_canvas, &gfx::CellCanvas::setShowGrid);
  m_canvasScroll = new QScrollArea(centre);
  m_canvasScroll->setObjectName("CanvasScroll");
  m_canvasScroll->setWidget(m_canvas);
  m_canvasScroll->setWidgetResizable(true);   // zoomed to fit, scrolls when bigger than 1:1
  m_canvasScroll->setFrameShape(QFrame::NoFrame);
  cl->addWidget(m_canvasScroll, 1);
  m_status = new QLabel(centre);
  m_status->setObjectName("EditorStatus");
  m_status->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);   // never resizes the columns
  cl->addWidget(m_status);
  connect(m_canvas, &gfx::CellCanvas::pressed, this, &CellEditor::onPressed);
  connect(m_canvas, &gfx::CellCanvas::dragged, this, [this](QPoint c, Qt::MouseButtons) { onDragged(c); });
  connect(m_canvas, &gfx::CellCanvas::released, this, &CellEditor::onReleased);
  connect(m_canvas, &gfx::CellCanvas::hovered, this, [this](QPoint c) { updateStatus(c); });
  connect(m_canvas, &gfx::CellCanvas::keyTyped, this, &CellEditor::onKey);

  // ---- right: mode and colors
  auto* right = new QWidget;
  m_rightColumn = new QVBoxLayout(right);
  m_rightColumn->setContentsMargins(0, 0, 0, 0);
  auto* modeRow = new QHBoxLayout;
  modeRow->addWidget(new QLabel(tr("Mode:")));
  m_mode = new QComboBox(right);
  m_mode->setObjectName("comboMode");
  modeRow->addWidget(m_mode, 1);
  m_rightColumn->addLayout(modeRow);
  connect(m_mode, &QComboBox::currentIndexChanged, this,
          [this](int i) { setTextMode(static_cast<c64::TextMode>(m_mode->itemData(i).toInt())); });
  m_modeNote = new QLabel(right);
  m_modeNote->setWordWrap(true);
  m_modeNote->setObjectName("ModeNote");
  // room for two lines whether or not it says something: a mode switch moves nothing
  m_modeNote->setFixedHeight(2 * m_modeNote->fontMetrics().lineSpacing() + 2);
  m_modeNote->setAlignment(Qt::AlignLeft | Qt::AlignTop);
  m_rightColumn->addWidget(m_modeNote);
  m_rightColumn->addWidget(new QLabel(tr("Screen colors (pick one, then a color):")));
  m_rightColumn->itemAt(m_rightColumn->count() - 1)->widget()->setProperty("wordWrap", true);
  m_slots = new gfx::ColorSlots(right);
  m_rightColumn->addWidget(m_slots);
  m_palette = new gfx::PaletteBar(right);
  m_rightColumn->addWidget(m_palette);
  connect(m_slots, &gfx::ColorSlots::penChanged, this, [this](int pen) {
    const bool vic20 = charMode() == c64::TextCharMode::VIC20 || charMode() == c64::TextCharMode::VIC20_8x16;
    m_palette->setMaxColor(vic20 && pen == 1 ? 7 : static_cast<int>(m_palette->colors().size()) - 1);  // the border has 3 bits
    m_palette->setMarked(m_slots->colorOfPen());
  });
  connect(m_palette, &gfx::PaletteBar::colorClicked, this, [this](int color) {
    const int which = m_slots->pen();
    modify(tr("Change color"), [this, which, color] { setColorRef(which, color); });
  });

  auto* root = new QHBoxLayout(this);
  root->setContentsMargins(4, 4, 4, 4);
  m_columns = new gfx::EditorColumns(left, centre, right, this);
  m_columns->setObjectName("EditorColumns");
  // fixed column widths: a tile resize or a mode switch never moves the columns
  m_columns->setWidths(0, 310, 170);
  m_columns->setWidths(1, 420, 220);
  m_columns->setWidths(2, 300, 200);
  root->addWidget(m_columns);
}

QAction* CellEditor::action(const QString& objectName) const { return findChild<QAction*>(objectName); }

// ---------------------------------------------------------------------- pen

void CellEditor::setSelectedChar(int c) {
  c = std::clamp(c, 0, std::max(0, static_cast<int>(charsetRef().chars.size()) - 1));
  m_char = c;
  m_charGrid->setCurrent(c);
  updateStatus();
  refreshCharGrid();
}

void CellEditor::setSelectedColor(int color) {
  m_color = std::clamp(color, 0, gfx::cellColorCount(charMode()) - 1);
  refreshCharGrid();
  updateStatus();
}

void CellEditor::setTool(Tool t) {
  finishGesture();
  m_tool = t;
  const auto acts = m_toolGroup->actions();
  acts[static_cast<int>(t)]->setChecked(true);
  if (t != Tool::Text) {
    m_textCursor = {-1, -1};
    m_canvas->setTextCursor(m_textCursor);
  }
  if (t != Tool::Select) {
    m_selection = {};
    m_canvas->setSelection({});
  }
}

std::uint32_t CellEditor::penValue() const { return c64::makeCell(m_char, m_color); }
std::uint32_t CellEditor::emptyValue() const { return c64::makeCell(32, m_color); }

void CellEditor::pick(std::uint32_t value) {
  setSelectedColor(c64::cellColor(value));
  setSelectedChar(c64::cellChar(value));
}

// ---------------------------------------------------------------------- charset and colors

bool CellEditor::isMulticolor() const { return multicolorRef(); }

void CellEditor::setMulticolor(bool on) {
  if (on == multicolorRef() || !modeSupported()) {
    refreshAll();  // puts the combo back
    return;
  }
  modify(on ? tr("Multicolor mode") : tr("Hires mode"), [this, on] { setMulticolorRef(on); });
}

QVector<c64::TextMode> CellEditor::editableModes() const { return {c64::TextMode::C64Hires, c64::TextMode::C64Multicolor}; }

void CellEditor::setTextMode(c64::TextMode mode) {
  if (mode == textModeRef() || !modeSupported() || !editableModes().contains(mode)) {
    refreshAll();  // puts the combo back
    return;
  }
  if (mode == c64::TextMode::C64Hires || mode == c64::TextMode::C64Multicolor)
    if (textModeRef() == c64::TextMode::C64Hires || textModeRef() == c64::TextMode::C64Multicolor) {
      setMulticolor(mode == c64::TextMode::C64Multicolor);
      return;
    }
  modify(tr("%1 mode").arg(tr(c64::textModeName(mode))), [this, mode] { setTextModeRef(mode); });
  setSelectedColor(m_color);
}

QVector<QColor> CellEditor::paletteColors() const { return gfx::charPalette(charsetRef(), charMode()); }

bool CellEditor::loadRomCharset(bool lowercase) {
  QString source;
  const int charBytes = c64::charBytesForMode(charsetRef().mode);
  const c64::Bytes half = CharsetEditor::machineCharacters(machine(), machineModel(), lowercase, &source, charBytes);
  if (half.size() != static_cast<std::size_t>(256 * charBytes)) return false;
  modify(tr("Load ROM charset"), [this, &half] { c64::importRawCharset(charsetRef(), half, 0); });
  emit message(tr("Loaded the %1 characters of the %2 from %3")
                   .arg(lowercase ? tr("lowercase") : tr("uppercase/graphics"),
                        QString::fromStdString(c64::machines::displayName(machine())), source));
  return true;
}

bool CellEditor::fillEmptyCharsetFromRom() {
  auto& cs = charsetRef();
  for (const auto& c : cs.chars)
    for (auto b : c.data)
      if (b) return false;
  const c64::Bytes rom = CharsetEditor::characterRom();
  if (rom.size() != 4096) return false;
  c64::importRawCharset(
      cs, CharsetEditor::resizeCharacters(c64::Bytes(rom.begin(), rom.begin() + 2048), 8, c64::charBytesForMode(cs.mode)), 0);
  emit message(tr("%1 has no characters of its own: showing the C64's upper case set").arg(QFileInfo(filePath()).fileName()));
  return true;
}

bool CellEditor::importCharset(const QString& path, QString* error) {
  c64::Bytes data;
  if (!readBytes(path, data)) {
    if (error) *error = tr("Could not read %1").arg(path);
    return false;
  }
  if (path.endsWith(".charsetproject", Qt::CaseInsensitive)) {
    std::string err;
    auto cs = c64::CharsetProject::parse(data, &err);
    if (!cs) {
      if (error) *error = tr("%1 is not a charset project: %2").arg(path, QString::fromStdString(err));
      return false;
    }
    modify(tr("Import charset"), [this, &cs] {
      auto& dst = charsetRef();
      for (std::size_t i = 0; i < std::min(dst.chars.size(), cs->chars.size()); ++i) dst.chars[i].data = cs->chars[i].data;
    });
  } else {
    modify(tr("Import charset"), [this, &data] { c64::importRawCharset(charsetRef(), data, 0); });
  }
  emit message(tr("Imported the charset from %1").arg(path));
  return true;
}

// ---------------------------------------------------------------------- operations

void CellEditor::setSelection(const QRect& r) {
  m_selection = r.intersected(QRect(0, 0, gridWidth(), gridHeight()));
  m_canvas->setSelection(m_selection);
}

void CellEditor::shiftGrid(int dx, int dy) {
  modify(tr("Shift"), [this, dx, dy] {
    auto c = gridCells();
    c64::cells::shift(c, gridWidth(), gridHeight(), dx, dy);
    setGridCells(c);
  });
}

void CellEditor::clearGrid() {
  const QRect r = m_selection.isNull() ? QRect(0, 0, gridWidth(), gridHeight()) : m_selection;
  modify(tr("Clear"), [this, r] {
    auto c = gridCells();
    c64::cells::rectangle(c, gridWidth(), gridHeight(), r.left(), r.top(), r.right(), r.bottom(), emptyValue(), true);
    setGridCells(c);
  });
}

void CellEditor::copyItem() {
  const QRect r = m_selection.isNull() ? QRect(0, 0, gridWidth(), gridHeight()) : m_selection;
  const auto block = c64::cells::copyRect(gridCells(), gridWidth(), gridHeight(), r.left(), r.top(), r.width(), r.height());
  QByteArray bytes;
  QDataStream out(&bytes, QIODevice::WriteOnly);
  out << qint32(r.width()) << qint32(r.height());
  for (auto v : block) out << quint32(v);
  auto* mime = new QMimeData;
  mime->setData(mimeType(), bytes);
  // also as text: the characters as Kick Assembler lines
  QString text;
  for (int y = 0; y < r.height(); ++y) {
    QStringList row;
    for (int x = 0; x < r.width(); ++x)
      row << QString("$%1").arg(c64::cellChar(block[static_cast<std::size_t>(y * r.width() + x)]) & 0xFF, 2, 16, QChar('0'));
    text += "  .byte " + row.join(',') + "\n";
  }
  mime->setText(text);
  QApplication::clipboard()->setMimeData(mime);
  emit message(tr("Copied %1x%2 cells").arg(r.width()).arg(r.height()));
}

bool CellEditor::pasteItem() {
  const QMimeData* mime = QApplication::clipboard()->mimeData();
  if (!mime || !mime->hasFormat(mimeType())) {
    emit message(tr("The clipboard holds no cells from this kind of editor"));
    return false;
  }
  QDataStream in(mime->data(mimeType()));
  qint32 w = 0, h = 0;
  in >> w >> h;
  if (w <= 0 || h <= 0 || w > 4096 || h > 4096) return false;
  std::vector<std::uint32_t> block(static_cast<std::size_t>(w * h));
  for (auto& v : block) {
    quint32 x = 0;
    in >> x;
    v = x;
  }
  if (in.status() != QDataStream::Ok) return false;
  if (readOnly()) {
    emit message(tr("This file is read-only here: its mode can't be edited in C64Wizard."));
    return false;
  }
  finishGesture();
  const QPoint at = m_selection.isNull() ? QPoint(0, 0) : m_selection.topLeft();
  if (m_tool != Tool::Select) action("toolSelect")->setChecked(true);
  m_floatBefore = snapshot();
  m_floatBase = gridCells();
  m_floatBlock = std::move(block);
  m_floatSize = QSize(w, h);
  m_floating = true;
  placeFloating(at);
  emit message(tr("Pasted %1x%2 cells: drag them or use the arrow keys, then Return keeps them and Esc takes them "
                  "away")
                   .arg(w)
                   .arg(h));
  return true;
}

void CellEditor::placeFloating(QPoint at) {
  at.setX(std::clamp(at.x(), 1 - m_floatSize.width(), gridWidth() - 1));
  at.setY(std::clamp(at.y(), 1 - m_floatSize.height(), gridHeight() - 1));
  auto c = m_floatBase;
  c64::cells::pasteRect(c, gridWidth(), gridHeight(), at.x(), at.y(), m_floatBlock, m_floatSize.width(), m_floatSize.height());
  setGridCells(c);
  m_floatAt = at;
  m_selection = QRect(at, m_floatSize).intersected(QRect(0, 0, gridWidth(), gridHeight()));
  m_canvas->setSelection(m_selection);
  refreshCanvas();
}

bool CellEditor::finishGesture() {
  if (!m_floating) return false;
  m_floating = false;
  m_floatDragging = false;
  m_committing = true;
  if (gridCells() != m_floatBase) pushApplied(tr("Paste"), m_floatBefore);
  m_committing = false;
  m_floatBefore.reset();
  m_floatBase.clear();
  m_floatBlock.clear();
  refreshAll();
  return true;
}

bool CellEditor::cancelGesture() {
  if (!m_floating) return false;
  m_floating = false;
  m_floatDragging = false;
  setGridCells(m_floatBase);
  m_floatBefore.reset();
  m_floatBase.clear();
  m_floatBlock.clear();
  setSelection({});
  refreshAll();
  emit message(tr("Paste taken away"));
  return true;
}

// ---------------------------------------------------------------------- mouse and keys

void CellEditor::paintCell(QPoint cell) {
  auto c = gridCells();
  const std::size_t i = static_cast<std::size_t>(cell.y() * gridWidth() + cell.x());
  if (cell.x() < 0 || cell.x() >= gridWidth() || i >= c.size() || c[i] == penValue()) return;
  c[i] = penValue();
  setGridCells(c);
  refreshCanvas();
}

void CellEditor::onPressed(QPoint cell, Qt::MouseButton button) {
  if (button == Qt::RightButton) {
    const auto c = gridCells();
    const std::size_t i = static_cast<std::size_t>(cell.y() * gridWidth() + cell.x());
    if (i < c.size()) pick(c[i]);
    return;
  }
  if (button != Qt::LeftButton) return;
  if (m_floating) {
    if (QRect(m_floatAt, m_floatSize).contains(cell)) {  // pick it up
      m_floatDragging = true;
      m_floatGrab = cell - m_floatAt;
      return;
    }
    finishGesture();  // a click outside keeps it
  }
  m_anchor = cell;
  switch (m_tool) {
    case Tool::Draw:
      m_stroking = true;
      m_strokeBefore = snapshot();
      m_strokeCells = gridCells();
      m_lastStroke = cell;
      paintCell(cell);
      break;
    case Tool::Rectangle:
    case Tool::FilledRectangle:
      m_stroking = true;
      m_canvas->setPreviewRect(QRect(cell, QSize(1, 1)));
      break;
    case Tool::Fill:
      modify(tr("Fill"), [this, cell] {
        auto c = gridCells();
        c64::cells::floodFill(c, gridWidth(), gridHeight(), cell.x(), cell.y(), penValue());
        setGridCells(c);
      });
      break;
    case Tool::Select:
      m_stroking = true;
      setSelection(QRect(cell, QSize(1, 1)));
      break;
    case Tool::Text:
      m_textCursor = cell;
      m_canvas->setTextCursor(cell);
      break;
  }
}

void CellEditor::onDragged(QPoint cell) {
  if (m_floatDragging) {
    placeFloating(cell - m_floatGrab);
    return;
  }
  if (!m_stroking) return;
  switch (m_tool) {
    case Tool::Draw:
      gfx::forEachOnLine(m_lastStroke, cell, [this](QPoint p) { paintCell(p); });
      m_lastStroke = cell;
      break;
    case Tool::Rectangle:
    case Tool::FilledRectangle:
      m_canvas->setPreviewRect(QRect(m_anchor, cell).normalized());
      break;
    case Tool::Select:
      setSelection(QRect(m_anchor, cell).normalized());
      break;
    default:
      break;
  }
}

void CellEditor::onReleased(QPoint cell, Qt::MouseButton button) {
  if (button == Qt::LeftButton && m_floatDragging) {
    m_floatDragging = false;
    return;
  }
  if (button != Qt::LeftButton || !m_stroking) return;
  m_stroking = false;
  switch (m_tool) {
    case Tool::Draw:
      if (m_strokeBefore && gridCells() != m_strokeCells) {  // a click that changed nothing is no step
        pushApplied(tr("Draw"), m_strokeBefore);
        refreshAll();
      }
      m_strokeBefore.reset();
      m_strokeCells.clear();
      break;
    case Tool::Rectangle:
    case Tool::FilledRectangle: {
      m_canvas->setPreviewRect({});
      const bool filled = m_tool == Tool::FilledRectangle;
      const QPoint a = m_anchor;
      modify(filled ? tr("Filled rectangle") : tr("Rectangle"), [this, a, cell, filled] {
        auto c = gridCells();
        c64::cells::rectangle(c, gridWidth(), gridHeight(), a.x(), a.y(), cell.x(), cell.y(), penValue(), filled);
        setGridCells(c);
      });
      break;
    }
    default:
      break;
  }
}

void CellEditor::onKey(QKeyEvent* e) {
  if (m_floating) {
    switch (e->key()) {
      case Qt::Key_Left:
        placeFloating(m_floatAt + QPoint(-1, 0));
        break;
      case Qt::Key_Right:
        placeFloating(m_floatAt + QPoint(1, 0));
        break;
      case Qt::Key_Up:
        placeFloating(m_floatAt + QPoint(0, -1));
        break;
      case Qt::Key_Down:
        placeFloating(m_floatAt + QPoint(0, 1));
        break;
      case Qt::Key_Return:
      case Qt::Key_Enter:
        finishGesture();
        break;
      case Qt::Key_Escape:
        cancelGesture();
        break;
      default:
        return;
    }
    e->accept();
    return;
  }
  if (m_tool != Tool::Text || m_textCursor.x() < 0 || !cellsAreCharacters()) return;
  const int w = gridWidth(), h = gridHeight();
  auto advance = [&](int step) {
    int i = m_textCursor.y() * w + m_textCursor.x() + step;
    i = std::clamp(i, 0, w * h - 1);
    m_textCursor = {i % w, i / w};
    m_canvas->setTextCursor(m_textCursor);
  };
  switch (e->key()) {
    case Qt::Key_Left:
      advance(-1);
      e->accept();
      return;
    case Qt::Key_Right:
      advance(1);
      e->accept();
      return;
    case Qt::Key_Up:
      advance(-w);
      e->accept();
      return;
    case Qt::Key_Down:
      advance(w);
      e->accept();
      return;
    case Qt::Key_Return:
    case Qt::Key_Enter:
      m_textCursor = {0, std::min(h - 1, m_textCursor.y() + 1)};
      m_canvas->setTextCursor(m_textCursor);
      e->accept();
      return;
    case Qt::Key_Backspace: {
      advance(-1);
      const QPoint at = m_textCursor;
      modify(tr("Type"), [this, at] {
        auto c = gridCells();
        c[static_cast<std::size_t>(at.y() * gridWidth() + at.x())] = c64::makeCell(32, m_color);
        setGridCells(c);
      });
      e->accept();
      return;
    }
    default:
      break;
  }
  const QString text = e->text();
  if (text.isEmpty() || (e->modifiers() & (Qt::ControlModifier | Qt::MetaModifier))) return;
  const int code = c64::screenCodeForChar(text.at(0).unicode());
  if (code < 0) return;
  const QPoint at = m_textCursor;
  modify(tr("Type"), [this, at, code] {
    auto c = gridCells();
    c[static_cast<std::size_t>(at.y() * gridWidth() + at.x())] = c64::makeCell(code, m_color);
    setGridCells(c);
  });
  advance(1);
  e->accept();
}

// ---------------------------------------------------------------------- drawing

bool CellEditor::isEcm() const {
  const c64::TextCharMode m = charMode();
  return m == c64::TextCharMode::ECM || m == c64::TextCharMode::TEDECM;
}

// ECM: characters 0-63 have pixels; the top two bits of the code pick one of four backgrounds.
void CellEditor::drawCell(QImage& img, int px, int py, int ch, int color) const {
  const auto& cs = charsetRef();
  const bool ecm = isEcm();
  const int bitmap = ecm ? (ch & 63) : ch;
  if (bitmap < 0 || bitmap >= static_cast<int>(cs.chars.size())) return;
  const int bg = colorRef(ecm ? ((ch >> 6) & 3) : 0);
  gfx::drawModeChar(img, px, py, cs.chars[static_cast<std::size_t>(bitmap)].data, charMode(), color, paletteColors(), bg,
                    colorRef(1), colorRef(2));
}

QImage CellEditor::renderCells(const std::vector<std::uint32_t>& cells, int width, int height) const {
  const c64::TextCharMode mode = charMode();
  const QSize cp = gfx::charPixels(mode);
  const QVector<QColor> pal = paletteColors();
  QImage img(std::max(1, width) * cp.width(), std::max(1, height) * cp.height(), QImage::Format_RGB32);
  img.fill(pal.value(colorRef(0), Qt::black));
  for (int y = 0; y < height; ++y)
    for (int x = 0; x < width; ++x) {
      const std::size_t i = static_cast<std::size_t>(y * width + x);
      if (i >= cells.size()) continue;
      drawCell(img, x * cp.width(), y * cp.height(), c64::cellChar(cells[i]), c64::cellColor(cells[i]));
    }
  return img;
}

QImage CellEditor::renderGrid() const { return renderCells(gridCells(), gridWidth(), gridHeight()); }

void CellEditor::refreshCanvas() { m_canvas->setImage(renderGrid(), cellPixels()); }

void CellEditor::refreshCharGrid() {
  const auto& cs = charsetRef();
  const c64::TextCharMode mode = charMode();
  const QSize cp = gfx::charPixels(mode);
  const QVector<QColor> pal = paletteColors();
  QVector<QImage> images;
  for (std::size_t i = 0; i < cs.chars.size(); ++i) {
    QImage img(cp, QImage::Format_RGB32);
    img.fill(Qt::black);
    drawCell(img, 0, 0, static_cast<int>(i), m_color);
    images.push_back(img);
  }
  m_charGrid->setItems(images, cp.width() > 8 ? 8 : 16, 2);
  m_charGrid->setCurrent(m_char);
  // the char color: a palette index, the low nibble on the X16 (the high one is the background)
  const bool x16 = mode == c64::TextCharMode::X16Hires;
  m_charPalette->setColors(x16 ? pal.mid(0, 16) : pal);
  m_charPalette->setMaxColor(static_cast<int>(pal.size()) - 1);
  m_charPalette->setMarked(x16 ? (m_color & 15) : m_color);
  QImage pen(cp, QImage::Format_RGB32);
  pen.fill(Qt::black);
  drawCell(pen, 0, 0, m_char, m_color);
  m_penPreview->setPixmap(QPixmap::fromImage(pen.scaled(cp * 4)));
}

void CellEditor::refreshAll() {
  const c64::TextCharMode cm = charMode();
  {
    const QSignalBlocker block(m_mode);
    m_mode->clear();
    QVector<c64::TextMode> modes = editableModes();
    if (!modes.contains(textModeRef())) modes.prepend(textModeRef());
    for (c64::TextMode m : modes) m_mode->addItem(tr(c64::textModeName(m)), int(m));
    m_mode->setCurrentIndex(m_mode->findData(int(textModeRef())));
  }
  m_mode->setEnabled(modeSupported());
  m_canvas->setEnabled(!readOnly());
  const bool vic20 = cm == c64::TextCharMode::VIC20 || cm == c64::TextCharMode::VIC20_8x16;
  const bool mcModes = cm == c64::TextCharMode::Multicolor || cm == c64::TextCharMode::TEDMulticolor || vic20;
  const bool ecm = isEcm();
  const bool ted = cm == c64::TextCharMode::TEDECM;
  QString note;
  if (!modeSupported()) note = tr("Read-only: this mode is shown, but can't be edited in C64Wizard.");
  else if (vic20) note = tr("VIC-20: colors 8-15 make multicolor characters.");
  else if (cm == c64::TextCharMode::Multicolor) note = tr("Colors 8-15 make multicolor characters.");
  else if (cm == c64::TextCharMode::TEDMulticolor)
    note = tr("TED: 128 colors (luminance x 16 + color); colors 8-15 of each row make multicolor characters.");
  else if (ecm)
    note = ted ? tr("TED ECM: characters 0-63; codes 64-127, 128-191 and 192-255 show them on backgrounds 2-4 "
                    "($ff16-$ff18).")
               : tr("ECM: characters 0-63; codes 64-127, 128-191 and 192-255 show them on backgrounds 2-4 "
                    "($d022-$d024).");
  else if (cm == c64::TextCharMode::TEDHires) note = tr("TED: 128 colors, a row of 16 per luminance.");
  else if (cm == c64::TextCharMode::C128VDCHires) note = tr("C128 VDC: 80 columns, 16 RGBI colors.");
  else if (cm == c64::TextCharMode::X16Hires)
    note = tr("X16: the char color is the foreground; the background nibble comes from the screen background.");
  else if (gfx::charModeIsDirect(cm)) note = tr("The characters carry their own colors; pixel 0 shows the background.");
  m_modeNote->setText(note);
  const QVector<QColor> pal = paletteColors();
  m_palette->setColors(pal);
  m_slots->setPaletteColors(pal);
  const int pen = m_slots->pen();
  m_slots->setSlots({{ecm ? tr("Background 1") : tr("Background"), 0, colorRef(0)},
                     {vic20 ? tr("Border")
                      : ecm ? tr("Background 2")
                            : tr("Multicolor 1"),
                      1, colorRef(1)},
                     {vic20 ? tr("Auxiliary")
                      : ecm ? tr("Background 3")
                            : tr("Multicolor 2"),
                      2, colorRef(2)},
                     {tr("Background 4"), 3, colorRef(3)}});
  m_slots->setPen(std::clamp(pen, 0, 3));
  for (int v : {1, 2}) m_slots->button(v)->setEnabled(mcModes || ecm);  // same size either way
  m_slots->button(3)->setEnabled(ecm);
  if (!mcModes && !ecm && m_slots->pen() != 0) m_slots->setPen(0);
  if (!ecm && m_slots->pen() == 3) m_slots->setPen(0);
  m_palette->setMaxColor(vic20 && m_slots->pen() == 1 ? 7 : static_cast<int>(pal.size()) - 1);
  m_palette->setMarked(m_slots->colorOfPen());
  if (!m_selection.isNull()) setSelection(m_selection);
  refreshCanvas();
  refreshCharGrid();
  updateStatus();
  onRefresh();
}

QString CellEditor::cellDescription(QPoint cell) const {
  const auto c = gridCells();
  const std::size_t i = static_cast<std::size_t>(cell.y() * gridWidth() + cell.x());
  if (i >= c.size()) return {};
  return tr("char %1 ($%2), color %3")
      .arg(c64::cellChar(c[i]))
      .arg(c64::cellChar(c[i]), 2, 16, QChar('0'))
      .arg(c64::cellColor(c[i]));
}

QString CellEditor::penDescription() const { return tr("char %1, color %2").arg(m_char).arg(m_color); }

void CellEditor::updateStatus(QPoint hover) {
  QString s = tr("%1x%2  ·  pen: %3").arg(gridWidth()).arg(gridHeight()).arg(penDescription());
  if (hover.x() >= 0) s += tr("  ·  x %1, y %2: %3").arg(hover.x()).arg(hover.y()).arg(cellDescription(hover));
  m_status->setText(s);
}
