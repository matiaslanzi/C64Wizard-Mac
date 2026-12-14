// The shared base of the sprite and charset editors (see GraphicsEditor.hpp).

#include "GraphicsEditor.hpp"

#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QClipboard>
#include <QFile>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QMimeData>
#include <QSaveFile>
#include <QScrollArea>
#include <QScrollBar>
#include <QUndoStack>
#include <QVBoxLayout>

namespace {

QAction* addTool(gfx::ToolRow* bar, const QString& name, const QString& text, const QString& tip) {
  QAction* a = bar->addAction(text);
  a->setObjectName(name);
  a->setToolTip(tip);
  return a;
}

}  // namespace

GraphicsEditor::GraphicsEditor(QWidget* parent) : DocumentEditor(parent) {
  // left: all items
  auto* left = new QWidget;
  m_leftColumn = new QVBoxLayout(left);
  m_leftColumn->setContentsMargins(0, 0, 0, 0);
  m_grid = new gfx::ItemGrid;
  m_gridScroll = new gfx::GridScrollArea(m_grid, left);
  m_leftColumn->addWidget(m_gridScroll, 1);
  connect(m_grid, &gfx::ItemGrid::currentChanged, this, &GraphicsEditor::setCurrentItem);

  // centre: toolbars, canvas, status
  auto* centre = new QWidget;
  auto* cl = new QVBoxLayout(centre);
  cl->setContentsMargins(0, 0, 0, 0);
  m_toolbar = new gfx::ToolRow(centre);
  m_toolbar->setObjectName("EditorToolRow");
  cl->addWidget(m_toolbar);
  // every pixel tool in one row that wraps when narrow: nothing hides behind »
  auto* tools = new gfx::ToolRow(centre);
  tools->setObjectName("PixelToolRow");
  cl->addWidget(tools);
  auto* tools2 = tools;
  auto* toolGroup = new QActionGroup(this);
  QAction* pencil = addTool(tools, "toolPencil", tr("✎ Pencil"), tr("Draw single pixels"));
  QAction* fill = addTool(tools, "toolFill", tr("▨ Fill"), tr("Flood-fill an area"));
  for (QAction* a : {pencil, fill}) {
    a->setCheckable(true);
    toolGroup->addAction(a);
  }
  pencil->setChecked(true);
  // toggled, not triggered: the accessibility "press" (VoiceOver, automation) only toggles
  connect(pencil, &QAction::toggled, this, [this](bool on) {
    if (on) m_canvas->setTool(gfx::PixelCanvas::Tool::Pencil);
  });
  connect(fill, &QAction::toggled, this, [this](bool on) {
    if (on) m_canvas->setTool(gfx::PixelCanvas::Tool::Fill);
  });
  tools->addSeparator();
  using Op = void (*)(c64::Bytes&, const c64::BitmapLayout&);
  const struct {
    const char* name;
    QString text;
    QString tip;
    Op op;
  } ops[] = {
      {"actionShiftLeft", "←", tr("Shift left (wraps around)"), c64::pixels::shiftLeft},
      {"actionShiftRight", "→", tr("Shift right (wraps around)"), c64::pixels::shiftRight},
      {"actionShiftUp", "↑", tr("Shift up (wraps around)"), c64::pixels::shiftUp},
      {"actionShiftDown", "↓", tr("Shift down (wraps around)"), c64::pixels::shiftDown},
      {"actionMirrorX", "⇆", tr("Mirror left/right"), c64::pixels::mirrorX},
      {"actionMirrorY", "⇅", tr("Mirror top/bottom"), c64::pixels::mirrorY},
      {"actionRotateLeft", "↺", tr("Rotate left (the top-left square)"), c64::pixels::rotateLeft},
      {"actionRotateRight", "↻", tr("Rotate right (the top-left square)"), c64::pixels::rotateRight},
      {"actionInvert", tr("Invert"), tr("Invert all pixels"), c64::pixels::invert},
      {"actionClear", tr("Clear"), tr("Clear all pixels"), c64::pixels::clear},
  };
  for (const auto& o : ops) {
    const bool secondRow = QString(o.name) == "actionInvert" || QString(o.name) == "actionClear";
    QAction* a = addTool(secondRow ? tools2 : tools, o.name, o.text, o.tip);
    const QString undoText = o.tip;
    const Op op = o.op;
    connect(a, &QAction::triggered, this, [this, undoText, op] { applyOp(undoText, op); });
  }
  tools2->addSeparator();
  QAction* copy = addTool(tools2, "actionCopyItem", tr("Copy"), tr("Copy this item (Edit > Copy, Cmd+C)"));
  connect(copy, &QAction::triggered, this, &GraphicsEditor::copyItem);
  QAction* paste = addTool(tools2, "actionPasteItem", tr("Paste"), tr("Paste over this item (Edit > Paste, Cmd+V)"));
  connect(paste, &QAction::triggered, this, &GraphicsEditor::pasteItem);
  tools2->addSeparator();
  QAction* grid = addTool(tools2, "actionShowGrid", tr("Grid"), tr("Show the pixel grid"));
  grid->setCheckable(true);
  grid->setChecked(true);

  m_canvas = new gfx::PixelCanvas(centre);
  cl->addWidget(m_canvas, 1);
  connect(grid, &QAction::toggled, m_canvas, &gfx::PixelCanvas::setShowGrid);
  m_status = new QLabel(centre);
  m_status->setObjectName("EditorStatus");
  // the hover readout changes length all the time: it must never change the column widths
  m_status->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
  m_status->setMinimumWidth(0);
  cl->addWidget(m_status);
  connect(m_canvas, &gfx::PixelCanvas::hovered, this, [this](int x, int y) { updateStatus(x, y); });
  connect(m_canvas, &gfx::PixelCanvas::changing, this, [this](const c64::Bytes& data) {
    setItemDataRaw(m_current, data);
    m_grid->updateItem(m_current, itemImage(m_current));
    onCurrentItemChanged();
  });
  connect(m_canvas, &gfx::PixelCanvas::strokeFinished, this, [this](const c64::Bytes& before, const c64::Bytes& after) {
    setItemDataRaw(m_current, before);
    auto s0 = snapshot();
    setItemDataRaw(m_current, after);
    pushApplied(tr("Draw"), s0);
  });

  // right: colors and editor-specific panels
  auto* right = new QWidget;
  m_rightColumn = new QVBoxLayout(right);
  m_rightColumn->setContentsMargins(0, 0, 0, 0);
  m_rightColumn->addWidget(new QLabel(tr("Colors (left click paints the selected one, right click paints background):")));
  m_rightColumn->itemAt(0)->widget()->setProperty("wordWrap", true);
  m_slots = new gfx::ColorSlots(right);
  m_rightColumn->addWidget(m_slots);
  m_palette = new gfx::PaletteBar(right);
  m_rightColumn->addWidget(m_palette);
  connect(m_slots, &gfx::ColorSlots::penChanged, this, [this](int value) {
    m_canvas->setPen(value);
    m_palette->setMarked(m_slots->colorOfPen());
    m_palette->setMaxColor(maxSlotColor(value));
  });
  connect(m_palette, &gfx::PaletteBar::colorClicked, this, [this](int color) {
    const int value = m_slots->pen();
    if (directColor(m_current) && value != 0) {
      setDirectPen(color);
      return;
    }
    modify(tr("Change color"), [this, value, color] { setSlotColor(value, color); });
  });

  auto* outer = new QVBoxLayout(this);   // top bars (Live on Ultimate), then the editor
  outer->setContentsMargins(0, 0, 0, 0);
  outer->setSpacing(0);
  setTopBarLayout(outer);
  auto* root = new QHBoxLayout;
  outer->addLayout(root, 1);
  root->setContentsMargins(4, 4, 4, 4);
  m_columns = new gfx::EditorColumns(left, centre, right, this);
  m_columns->setObjectName("EditorColumns");
  m_columns->setWidths(1, kCentrePreferred, kCentreMinimum);
  m_columns->setWidths(2, kRightPreferred, kRightMinimum);
  root->addWidget(m_columns);
}

QAction* GraphicsEditor::action(const QString& objectName) const { return findChild<QAction*>(objectName); }

int GraphicsEditor::maxSlotColor(int) const { return static_cast<int>(paletteColors().size()) - 1; }
QVector<QColor> GraphicsEditor::paletteColors() const { return gfx::c64Colors(); }
bool GraphicsEditor::directColor(int) const { return false; }

void GraphicsEditor::setDirectPen(int color) {
  m_directPen = std::clamp(color, 1, std::max(1, itemLayout(m_current).maxValue()));
  refreshColors();
  m_slots->setPen(m_directPen);
  updateStatus();
}
QString GraphicsEditor::extraStatus(int) const { return {}; }

void GraphicsEditor::setCurrentItem(int index) {
  if (index < 0 || index >= itemCount()) return;
  m_current = index;
  m_grid->setCurrent(index);
  refreshItem(index);
  onCurrentItemChanged();
}

void GraphicsEditor::applyOp(const QString& text, void (*op)(c64::Bytes&, const c64::BitmapLayout&)) {
  const int i = m_current;
  modify(text, [this, i, op] {
    c64::Bytes d = itemData(i);
    op(d, itemLayout(i));
    setItemDataRaw(i, d);
  });
}

QImage GraphicsEditor::itemImage(int index) const {
  return gfx::renderBitmap(itemData(index), itemLayout(index), itemColors(index));
}

QVector<QImage> GraphicsEditor::thumbnails() const {
  QVector<QImage> v;
  for (int i = 0; i < itemCount(); ++i) v.push_back(itemImage(i));
  return v;
}

void GraphicsEditor::refreshAll() {
  m_current = std::clamp(m_current, 0, std::max(0, itemCount() - 1));
  m_grid->setItems(thumbnails(), gridColumns(), gridScale());
  m_gridScroll->updateGeometry();
  m_grid->setCurrent(m_current);
  m_canvas->setEnabled(!readOnly());
  refreshItem(m_current);
  onCurrentItemChanged();
}

void GraphicsEditor::refreshItem(int index) {
  if (index < 0 || index >= itemCount()) return;
  m_grid->updateItem(index, itemImage(index));
  if (index != m_current) return;
  m_canvas->setBitmap(itemData(index), itemLayout(index));
  refreshColors();
  updateStatus();
}

void GraphicsEditor::refreshColors() {
  const QVector<QColor> palette = paletteColors();
  m_palette->setColors(palette);
  m_slots->setPaletteColors(palette);
  m_canvas->setColors(itemColors(m_current));
  m_slots->setSlots(slotsFor(m_current));
  m_canvas->setPen(m_slots->pen());
  m_palette->setMarked(m_slots->colorOfPen());
  m_palette->setMaxColor(maxSlotColor(m_slots->pen()));
}

void GraphicsEditor::updateStatus(int x, int y) {
  QString s = itemName(m_current);
  if (x >= 0) s += tr("  ·  x %1, y %2").arg(x).arg(y);
  const QString extra = extraStatus(m_current);
  if (!extra.isEmpty()) s += "  ·  " + extra;
  m_status->setText(s);
}

void GraphicsEditor::copyItem() {
  auto* mime = new QMimeData;
  mime->setData(mimeType(), encodeItem(m_current));
  // also as text: the bytes as a Kick Assembler line, handy in a source file
  const c64::Bytes d = itemData(m_current);
  mime->setText(QString::fromStdString(c64::kickAsmBytes(d, static_cast<int>(d.size()), m_current, "item", {})));
  QApplication::clipboard()->setMimeData(mime);
  emit message(tr("Copied %1").arg(itemName(m_current)));
}

bool GraphicsEditor::pasteItem() {
  const QMimeData* mime = QApplication::clipboard()->mimeData();
  if (!mime || !mime->hasFormat(mimeType())) {
    emit message(tr("The clipboard holds no %1").arg(mimeType().section('-', -1)));
    return false;
  }
  const QByteArray bytes = mime->data(mimeType());
  const int i = m_current;
  bool ok = false;
  modify(tr("Paste"), [&] { ok = decodeItem(i, bytes); });
  return ok;
}
