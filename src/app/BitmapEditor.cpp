// The bitmap editor (see BitmapEditor.hpp): drawing tools, color clashes, Import Image and the exports.

#include "BitmapEditor.hpp"

#include "c64core/ScreenOps.hpp"

#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QComboBox>
#include <QDataStream>
#include <QDialogButtonBox>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QImageReader>
#include <QLabel>
#include <QListWidget>
#include <QMenu>
#include <QMessageBox>
#include <QMimeData>
#include <QMouseEvent>
#include <QPainter>
#include <QScrollArea>
#include <QToolButton>
#include <QUndoStack>
#include <QKeyEvent>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>

namespace {

constexpr const char* kMime = "application/x-c64wizard-bitmap-pixels";

const char* const kColorNames[16] = {"black", "white",       "red",        "cyan",      "purple",    "green",
                                     "blue",  "yellow",      "orange",     "brown",     "light red", "dark grey",
                                     "grey",  "light green", "light blue", "light grey"};

struct BitmapSnapshot : DocumentEditor::Snapshot {
  c64::GraphicScreenProject project;
};

QByteArray toQByteArray(const c64::Bytes& b) {
  return QByteArray(reinterpret_cast<const char*>(b.data()), static_cast<qsizetype>(b.size()));
}

bool readBytes(const QString& path, c64::Bytes& out) {
  QFile f(path);
  if (!f.open(QIODevice::ReadOnly)) return false;
  const QByteArray b = f.readAll();
  out.assign(b.begin(), b.end());
  return true;
}

QString labelPrefix(const QString& path) {
  QString base = QFileInfo(path).completeBaseName();
  for (QChar& c : base)
    if (!c.isLetterOrNumber()) c = '_';
  if (base.isEmpty() || base.at(0).isDigit()) base.prepend("picture_");
  return base;
}

QToolButton* menuButton(const QString& name, const QString& text, const QString& tip) {
  auto* b = new QToolButton;
  b->setObjectName(name);
  b->setText(text);
  b->setToolTip(tip);
  b->setAutoRaise(true);
  return b;
}

QAction* addTool(gfx::ToolRow* row, const char* name, const QString& text, const QString& tip) {
  QAction* a = row->addAction(text);
  a->setObjectName(name);
  a->setToolTip(tip);
  return a;
}

// color indices (0-15) -> RGB image
QImage indexedImage(const c64::Bytes& px, int w, int h) {
  QImage img(w, h, QImage::Format_RGB32);
  for (int y = 0; y < h; ++y) {
    auto* line = reinterpret_cast<QRgb*>(img.scanLine(y));
    for (int x = 0; x < w; ++x) line[x] = gfx::c64Color(px[static_cast<std::size_t>(y * w + x)]).rgb();
  }
  return img;
}

std::vector<std::uint32_t> rgbPixels(const QImage& image) {
  const QImage img = image.convertToFormat(QImage::Format_RGB32);
  std::vector<std::uint32_t> out(static_cast<std::size_t>(img.width() * img.height()));
  for (int y = 0; y < img.height(); ++y) {
    const auto* line = reinterpret_cast<const QRgb*>(img.constScanLine(y));
    for (int x = 0; x < img.width(); ++x) out[static_cast<std::size_t>(y * img.width() + x)] = line[x] & 0xFFFFFFu;
  }
  return out;
}

}  // namespace

// ======================================================================= canvas

BitmapCanvas::BitmapCanvas(QWidget* parent) : QWidget(parent) {
  setMouseTracking(true);
  setFocusPolicy(Qt::ClickFocus);
  setObjectName("BitmapCanvas");
}

void BitmapCanvas::keyPressEvent(QKeyEvent* e) {
  e->ignore();
  emit keyTyped(e);
  if (!e->isAccepted()) QWidget::keyPressEvent(e);
}

void BitmapCanvas::setImage(const QImage& image, int pixelWidth) {
  const bool resized = image.size() != m_image.size();
  m_image = image;
  m_pixelWidth = std::max(1, pixelWidth);
  if (resized) updateMinimum();
  update();
}

void BitmapCanvas::setZoom(int zoom) {
  m_zoom = std::clamp(zoom, 0, 16);
  updateMinimum();
  update();
}

void BitmapCanvas::updateMinimum() {
  // a fixed zoom makes the canvas that big (the scroll area scrolls); Fit never goes below 1:1
  const int z = std::max(1, m_zoom);
  setMinimumSize(m_image.width() * z, m_image.height() * z);
  updateGeometry();
}

double BitmapCanvas::scale() const {
  if (m_image.isNull()) return 1;
  if (m_zoom > 0) return m_zoom;
  const double s = std::min(double(width()) / m_image.width(), double(height()) / m_image.height());
  return std::max(1.0, std::floor(s));
}

void BitmapCanvas::setShowGrid(bool on) {
  m_grid = on;
  update();
}

void BitmapCanvas::setClashCells(const QVector<QPoint>& cells) {
  m_clashes = cells;
  update();
}

void BitmapCanvas::setShowClashes(bool on) {
  m_showClashes = on;
  update();
}

void BitmapCanvas::setSelection(const QRect& logical) {
  m_selection = logical;
  update();
}

QPoint BitmapCanvas::pixelCenter(int x, int y) const {
  const double s = scale();
  return QPoint(int((x * m_pixelWidth + m_pixelWidth / 2.0) * s), int((y + 0.5) * s));
}

QSize BitmapCanvas::sizeHint() const { return m_image.size() * std::max(2, m_zoom); }
QSize BitmapCanvas::minimumSizeHint() const { return m_image.size() * std::max(1, m_zoom); }

QPoint BitmapCanvas::pixelAt(const QPointF& pos, bool clamp) const {
  const double s = scale();
  int x = int(std::floor(pos.x() / s / m_pixelWidth));
  int y = int(std::floor(pos.y() / s));
  const int w = m_image.width() / m_pixelWidth, h = m_image.height();
  if (clamp) return {std::clamp(x, 0, w - 1), std::clamp(y, 0, h - 1)};
  if (x < 0 || y < 0 || x >= w || y >= h) return {-1, -1};
  return {x, y};
}

void BitmapCanvas::paintEvent(QPaintEvent*) {
  QPainter p(this);
  p.fillRect(rect(), palette().window());
  if (m_image.isNull()) return;
  const double s = scale();
  const QRectF target(0, 0, m_image.width() * s, m_image.height() * s);
  p.drawImage(target, m_image);
  if (m_grid && s >= 2) {
    p.setPen(QColor(128, 128, 128, 110));
    for (int x = 8; x < m_image.width(); x += 8) p.drawLine(QPointF(x * s, 0), QPointF(x * s, target.height()));
    for (int y = 8; y < m_image.height(); y += 8) p.drawLine(QPointF(0, y * s), QPointF(target.width(), y * s));
  }
  if (m_showClashes && !m_clashes.isEmpty()) {
    p.setPen(QPen(QColor(255, 40, 40), std::max(1.0, s / 2)));
    p.setBrush(QColor(255, 0, 0, 60));
    for (const QPoint& c : m_clashes) p.drawRect(QRectF(c.x() * 8 * s, c.y() * 8 * s, 8 * s, 8 * s));
    p.setBrush(Qt::NoBrush);
  }
  if (!m_selection.isNull()) {
    const QRectF r(m_selection.x() * m_pixelWidth * s, m_selection.y() * s, m_selection.width() * m_pixelWidth * s,
                   m_selection.height() * s);
    p.setPen(QPen(Qt::white, 1, Qt::SolidLine));
    p.drawRect(r);
    p.setPen(QPen(Qt::black, 1, Qt::DashLine));
    p.drawRect(r);
  }
}

void BitmapCanvas::mousePressEvent(QMouseEvent* e) {
  if (m_button != Qt::NoButton) return;
  const QPoint px = pixelAt(e->position(), false);
  if (px.x() < 0) return;
  m_button = e->button();
  emit pressed(px, e->button());
}

void BitmapCanvas::mouseMoveEvent(QMouseEvent* e) {
  if (m_button != Qt::NoButton) emit dragged(pixelAt(e->position(), true));
  emit hovered(pixelAt(e->position(), false));
}

void BitmapCanvas::mouseReleaseEvent(QMouseEvent* e) {
  if (e->button() != m_button) return;
  m_button = Qt::NoButton;
  emit released(pixelAt(e->position(), true), e->button());
}

void BitmapCanvas::leaveEvent(QEvent*) { emit hovered({-1, -1}); }

// ======================================================================= editor

BitmapEditor::BitmapEditor(QWidget* parent) : DocumentEditor(parent) {
  setObjectName("BitmapEditor");
  m_project = c64::GraphicScreenProject::createDefault();

  // ---- left: pen color, clashes, the C64 view
  auto* left = new QWidget;
  auto* ll = new QVBoxLayout(left);
  ll->setContentsMargins(0, 0, 0, 0);
  auto* penRow = new QHBoxLayout;
  penRow->addWidget(new QLabel(tr("Pen color:")));
  m_penPreview = new QLabel;
  m_penPreview->setObjectName("PenPreview");
  m_penPreview->setFixedSize(34, 34);
  penRow->addWidget(m_penPreview);
  penRow->addStretch(1);
  ll->addLayout(penRow);
  m_penPalette = new gfx::PaletteBar(left);
  m_penPalette->setObjectName("PenColor");
  m_penPalette->setToolTip(tr("The color a left click paints with (right click on the picture picks one up)"));
  ll->addWidget(m_penPalette);
  connect(m_penPalette, &gfx::PaletteBar::colorClicked, this, &BitmapEditor::setPenColor);
  m_clashCount = new QLabel(left);
  m_clashCount->setObjectName("ClashCount");
  m_clashCount->setWordWrap(true);
  m_clashCount->setFixedHeight(2 * m_clashCount->fontMetrics().lineSpacing() + 2);
  m_clashCount->setAlignment(Qt::AlignLeft | Qt::AlignTop);
  ll->addSpacing(6);
  ll->addWidget(m_clashCount);
  m_clashList = new QListWidget(left);
  m_clashList->setObjectName("ClashList");
  m_clashList->setToolTip(tr("Cells with too many colors. Click one to select it."));
  // scroll bars never come and go with the entries: nothing moves when clashes appear
  m_clashList->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOn);
  m_clashList->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  m_clashList->setTextElideMode(Qt::ElideRight);
  ll->addWidget(m_clashList, 1);
  connect(m_clashList, &QListWidget::currentRowChanged, this, [this](int row) {
    if (row < 0 || row >= static_cast<int>(m_clashes.size())) return;
    const auto& c = m_clashes[static_cast<std::size_t>(row)];
    const int w = isMulticolor() ? 4 : 8;
    setSelection(QRect(c.x * w, c.y * 8, w, 8));
  });
  auto* fix = new QToolButton(left);
  fix->setObjectName("buttonFixClashes");
  fix->setText(tr("Fix Clashes"));
  fix->setToolTip(tr("Keep the most used colors of each problem cell and repaint the rest with the nearest of them"));
  connect(fix, &QToolButton::clicked, this, [this] { fixClashes(); });
  ll->addWidget(fix);
  ll->addWidget(new QLabel(tr("As the C64 shows it:")));
  m_c64View = new QLabel(left);
  m_c64View->setObjectName("C64View");
  m_c64View->setFixedSize(160, 100);
  m_c64View->setScaledContents(true);
  ll->addWidget(m_c64View);

  // ---- centre: actions, tools, canvas, status
  auto* centre = new QWidget;
  auto* cl = new QVBoxLayout(centre);
  cl->setContentsMargins(0, 0, 0, 0);
  auto* actions = new gfx::ToolRow(centre);
  actions->setObjectName("EditorToolRow");
  auto* exportButton = menuButton("buttonExport", tr("Export…"), tr("Export the bitmap"));
  connect(exportButton, &QToolButton::clicked, this, &BitmapEditor::showExportMenu);
  actions->addWidget(exportButton);
  auto* importButton = menuButton("buttonImport", tr("Import…"), tr("Import an image, a Koala or an Art Studio file"));
  connect(importButton, &QToolButton::clicked, this, &BitmapEditor::showImportMenu);
  actions->addWidget(importButton);
  auto* convertButton = menuButton("buttonConvertCharset", tr("Convert to Charset…"),
                                   tr("Make a character screen and charset of this picture (identical cells share a character)"));
  connect(convertButton, &QToolButton::clicked, this, &BitmapEditor::runConvertToCharset);
  actions->addWidget(convertButton);
  cl->addWidget(actions);

  auto* tools = new gfx::ToolRow(centre);
  tools->setObjectName("BitmapToolRow");
  m_toolGroup = new QActionGroup(this);
  const struct {
    const char* name;
    QString text;
    QString tip;
    Tool tool;
  } toolList[] = {
      {"toolPencil", tr("✎ Pencil"), tr("Draw pixels with the pen color"), Tool::Pencil},
      {"toolLine", tr("╱ Line"), tr("Draw a line (drag)"), Tool::Line},
      {"toolRectangle", tr("▭ Rect"), tr("Draw a rectangle outline (drag)"), Tool::Rectangle},
      {"toolFilledRectangle", tr("■ Box"), tr("Draw a filled rectangle (drag)"), Tool::FilledRectangle},
      {"toolFill", tr("▨ Fill"), tr("Fill an area of one color"), Tool::Fill},
      {"toolSelect", tr("⬚ Select"), tr("Select an area for Copy and Paste (drag)"), Tool::Select},
  };
  for (const auto& t : toolList) {
    QAction* a = addTool(tools, t.name, t.text, t.tip);
    a->setCheckable(true);
    m_toolGroup->addAction(a);
    if (t.tool == Tool::Pencil) a->setChecked(true);
    const Tool tool = t.tool;
    connect(a, &QAction::toggled, this, [this, tool](bool on) {
      if (on) setTool(tool);
    });
  }
  tools->addSeparator();
  connect(addTool(tools, "actionCopyItem", tr("Copy"), tr("Copy the selection (Edit > Copy, Cmd+C)")), &QAction::triggered, this,
          &BitmapEditor::copyItem);
  connect(addTool(tools, "actionPasteItem", tr("Paste"), tr("Paste at the selection (Edit > Paste, Cmd+V)")), &QAction::triggered,
          this, &BitmapEditor::pasteItem);
  connect(addTool(tools, "actionClear", tr("Clear"), tr("Fill everything (or the selection) with the background color")),
          &QAction::triggered, this, &BitmapEditor::clearPicture);
  tools->addSeparator();
  QAction* grid = addTool(tools, "actionShowGrid", tr("Grid"), tr("Show the 8x8 cell grid"));
  grid->setCheckable(true);
  grid->setChecked(true);
  QAction* clash = addTool(tools, "actionShowClashes", tr("Clashes"), tr("Outline cells with too many colors"));
  clash->setCheckable(true);
  clash->setChecked(true);
  m_zoom = new QComboBox(centre);
  m_zoom->setObjectName("comboZoom");
  m_zoom->addItem(tr("Fit"), 0);
  for (int z : {1, 2, 3, 4, 6, 8}) m_zoom->addItem(tr("%1x").arg(z), z);
  m_zoom->setToolTip(tr("Zoom"));
  tools->addWidget(m_zoom);

  m_canvas = new BitmapCanvas;
  connect(grid, &QAction::toggled, m_canvas, &BitmapCanvas::setShowGrid);
  connect(clash, &QAction::toggled, m_canvas, &BitmapCanvas::setShowClashes);
  connect(m_zoom, &QComboBox::currentIndexChanged, this, [this](int i) { m_canvas->setZoom(m_zoom->itemData(i).toInt()); });
  m_scroll = new QScrollArea(centre);
  m_scroll->setObjectName("CanvasScroll");
  m_scroll->setWidget(m_canvas);
  m_scroll->setWidgetResizable(true);
  m_scroll->setFrameShape(QFrame::NoFrame);
  cl->addWidget(tools);
  cl->addWidget(m_scroll, 1);
  m_status = new QLabel(centre);
  m_status->setObjectName("EditorStatus");
  m_status->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
  cl->addWidget(m_status);
  connect(m_canvas, &BitmapCanvas::pressed, this, &BitmapEditor::onPressed);
  connect(m_canvas, &BitmapCanvas::dragged, this, &BitmapEditor::onDragged);
  connect(m_canvas, &BitmapCanvas::released, this, &BitmapEditor::onReleased);
  connect(m_canvas, &BitmapCanvas::hovered, this, [this](QPoint p) { updateStatus(p); });
  connect(m_canvas, &BitmapCanvas::keyTyped, this, &BitmapEditor::onKey);
  // an undo or redo from anywhere replaces the picture: a floating paste is gone with it
  connect(undoStack(), &QUndoStack::indexChanged, this, [this] {
    if (!m_floating || m_committing) return;
    m_floating = false;
    m_floatDragging = false;
    m_floatBefore.reset();
    m_floatBase.clear();
    m_floatBlock.clear();
  });

  // ---- right: mode, screen colors, size
  auto* right = new QWidget;
  auto* rl = new QVBoxLayout(right);
  rl->setContentsMargins(0, 0, 0, 0);
  auto* modeRow = new QHBoxLayout;
  modeRow->addWidget(new QLabel(tr("Mode:")));
  m_mode = new QComboBox(right);
  m_mode->setObjectName("comboMode");
  m_mode->addItems({tr("Hires"), tr("Multicolor")});
  modeRow->addWidget(m_mode, 1);
  rl->addLayout(modeRow);
  connect(m_mode, &QComboBox::currentIndexChanged, this, [this](int i) { setMulticolor(i == 1); });
  m_modeNote = new QLabel(right);
  m_modeNote->setObjectName("ModeNote");
  m_modeNote->setWordWrap(true);
  m_modeNote->setFixedHeight(3 * m_modeNote->fontMetrics().lineSpacing() + 2);
  m_modeNote->setAlignment(Qt::AlignLeft | Qt::AlignTop);
  rl->addWidget(m_modeNote);
  rl->addWidget(new QLabel(tr("Screen colors (pick one, then a color):")));
  rl->itemAt(rl->count() - 1)->widget()->setProperty("wordWrap", true);
  m_slots = new gfx::ColorSlots(right);
  rl->addWidget(m_slots);
  m_palette = new gfx::PaletteBar(right);
  m_palette->setObjectName("ScreenColor");
  rl->addWidget(m_palette);
  connect(m_slots, &gfx::ColorSlots::penChanged, this, [this](int) { m_palette->setMarked(m_slots->colorOfPen()); });
  connect(m_palette, &gfx::PaletteBar::colorClicked, this, [this](int color) { setScreenColor(m_slots->pen(), color); });
  m_sizeLabel = new QLabel(right);
  m_sizeLabel->setObjectName("SizeLabel");
  m_sizeLabel->setWordWrap(true);
  rl->addSpacing(8);
  rl->addWidget(m_sizeLabel);
  rl->addStretch(1);

  auto* outer = new QVBoxLayout(this);   // top bars (Live on Ultimate), then the editor
  outer->setContentsMargins(0, 0, 0, 0);
  outer->setSpacing(0);
  setTopBarLayout(outer);
  auto* root = new QHBoxLayout;
  outer->addLayout(root, 1);
  root->setContentsMargins(4, 4, 4, 4);
  m_columns = new gfx::EditorColumns(left, centre, right, this);
  m_columns->setObjectName("EditorColumns");
  m_columns->setWidths(0, 220, 170);
  m_columns->setWidths(1, 660, 330);
  m_columns->setWidths(2, 260, 190);
  root->addWidget(m_columns);
  refreshAll();
}

QAction* BitmapEditor::action(const QString& objectName) const { return findChild<QAction*>(objectName); }

bool BitmapEditor::loadFile(const QString& path, QString* error) {
  setFilePath(QFileInfo(path).absoluteFilePath());
  QFile f(path);
  if (f.exists()) {
    c64::Bytes raw;
    if (!readBytes(path, raw)) {
      if (error) *error = tr("Could not read %1").arg(path);
      return false;
    }
    std::string err;
    auto p = c64::GraphicScreenProject::parse(raw, &err);
    if (!p) {
      if (error) *error = tr("%1 is not a graphic screen file: %2").arg(path, QString::fromStdString(err));
      return false;
    }
    m_project = std::move(*p);
  } else {
    m_project = c64::GraphicScreenProject::createDefault();
  }
  m_selection = {};
  resetUndo();
  refreshAll();
  return true;
}

// ---------------------------------------------------------------------- state

std::shared_ptr<DocumentEditor::Snapshot> BitmapEditor::snapshot() const {
  auto s = std::make_shared<BitmapSnapshot>();
  s->project = m_project;
  return s;
}

void BitmapEditor::restore(const Snapshot& s) { m_project = static_cast<const BitmapSnapshot&>(s).project; }

c64::Bytes BitmapEditor::serializeProject() const { return m_project.serialize(); }

QImage BitmapEditor::displayImage() const {
  // what the conversion reads: in multicolor the left pixel of each pair, shown doubled
  const int w = m_project.imageWidth, h = m_project.imageHeight;
  c64::Bytes px(static_cast<std::size_t>(w * h));
  const bool mc = isMulticolor();
  for (int y = 0; y < h; ++y)
    for (int x = 0; x < w; ++x)
      px[static_cast<std::size_t>(y * w + x)] = static_cast<std::uint8_t>(m_project.pixel(mc ? x & ~1 : x, y));
  QImage img(w, h, QImage::Format_RGB32);
  for (int y = 0; y < h; ++y) {
    auto* line = reinterpret_cast<QRgb*>(img.scanLine(y));
    for (int x = 0; x < w; ++x) {
      const int c = px[static_cast<std::size_t>(y * w + x)];
      if (c < 16) line[x] = gfx::c64Color(c).rgb();
      else if (c < static_cast<int>(m_project.imagePalette.size()))
        line[x] = 0xFF000000u | m_project.imagePalette[static_cast<std::size_t>(c)];
      else line[x] = 0xFF000000u;
    }
  }
  return img;
}

void BitmapEditor::refreshCanvas() { m_canvas->setImage(displayImage(), isMulticolor() ? 2 : 1); }

void BitmapEditor::refreshAll() {
  {
    const QSignalBlocker block(m_mode);
    m_mode->setCurrentIndex(isMulticolor() ? 1 : 0);
  }
  const bool bitmapMode = m_project.mode == c64::GraphicMode::HiresBitmap || m_project.mode == c64::GraphicMode::MulticolorBitmap;
  m_modeNote->setText(!bitmapMode ? tr("This file was made for %1; it is edited as a C64 bitmap here.")
                                        .arg(QString::fromLatin1(c64::toString(m_project.mode)))
                      : isMulticolor() ? tr("Double-wide pixels: the background plus 3 colors per 8x8 cell.")
                                       : tr("2 colors per 8x8 cell."));
  const int pen = m_slots->pen();
  m_slots->setSlots({{tr("Background"), 0, m_project.background & 15},
                     {tr("Multicolor 1"), 1, m_project.multicolor1 & 15},
                     {tr("Multicolor 2"), 2, m_project.multicolor2 & 15}});
  m_slots->setPen(std::clamp(pen, 0, 2));
  m_slots->setToolTip(
      tr("The background is shared by every cell in multicolor. Multicolor 1 and 2 are only used "
         "by Convert to Charset."));
  m_palette->setMarked(m_slots->colorOfPen());
  m_sizeLabel->setText(tr("%1 x %2 pixels\n%3 x %4 cells")
                           .arg(m_project.imageWidth)
                           .arg(m_project.imageHeight)
                           .arg(m_project.cellsWide())
                           .arg(m_project.cellsHigh()));

  // clashes
  const auto conversion = c64::convertToBitmap(m_project);
  m_clashes = conversion.problems;
  QVector<QPoint> cells;
  {
    const QSignalBlocker block(m_clashList);
    m_clashList->clear();
    for (const auto& c : m_clashes) {
      cells.push_back({c.x, c.y});
      m_clashList->addItem(tr("Cell %1, %2: %3").arg(c.x).arg(c.y).arg(QString::fromStdString(c.message)));
      m_clashList->item(m_clashList->count() - 1)->setToolTip(m_clashList->item(m_clashList->count() - 1)->text());
    }
  }
  m_canvas->setClashCells(cells);
  m_clashCount->setText(
      m_clashes.empty() ? tr("No color clashes.")
                        : tr("%n cell(s) with too many colors (outlined in red).", nullptr, static_cast<int>(m_clashes.size())));
  if (auto* fix = findChild<QToolButton*>("buttonFixClashes")) fix->setEnabled(!m_clashes.empty());
  m_c64View->setPixmap(QPixmap::fromImage(
      indexedImage(c64::renderBitmap(conversion.data), conversion.data.cellsWide * 8, conversion.data.cellsHigh * 8)));
  setPenColor(m_pen);
  m_canvas->setSelection(m_selection);
  refreshCanvas();
  updateStatus();
}

void BitmapEditor::updateStatus(QPoint hover) {
  QString s = tr("pen: %1 (%2)").arg(m_pen).arg(tr(kColorNames[m_pen & 15]));
  if (hover.x() >= 0) {
    const int c = m_project.logicalPixel(hover.x(), hover.y());
    const int cw = isMulticolor() ? 4 : 8;
    s += tr("  ·  x %1, y %2: color %3  ·  cell %4, %5")
             .arg(hover.x())
             .arg(hover.y())
             .arg(c)
             .arg(hover.x() / cw)
             .arg(hover.y() / 8);
  }
  if (!m_selection.isNull()) s += tr("  ·  selection %1x%2").arg(m_selection.width()).arg(m_selection.height());
  m_status->setText(s);
}

// ---------------------------------------------------------------------- pen, tools, mode

void BitmapEditor::setPenColor(int color) {
  m_pen = std::clamp(color, 0, 15);
  m_penPalette->setMarked(m_pen);
  QPixmap pm(m_penPreview->size());
  pm.fill(gfx::c64Color(m_pen));
  m_penPreview->setPixmap(pm);
  updateStatus();
}

void BitmapEditor::setTool(Tool t) {
  if (t != Tool::Select) finishGesture();
  m_tool = t;
  static const char* names[] = {"toolPencil", "toolLine", "toolRectangle", "toolFilledRectangle", "toolFill", "toolSelect"};
  if (QAction* a = action(names[static_cast<int>(t)]); a && !a->isChecked()) a->setChecked(true);
  if (t != Tool::Select && !m_selection.isNull()) {
    // the selection stays for Copy/Paste; it is only cleared by clicking outside with Select
  }
}

void BitmapEditor::setMulticolor(bool on) {
  if (on == isMulticolor()) return;
  modify(on ? tr("Multicolor mode") : tr("Hires mode"), [this, on] {
    m_project.mode = on ? c64::GraphicMode::MulticolorBitmap : c64::GraphicMode::HiresBitmap;
    m_project.multicolorFlag = on;
    // the picture keeps its pixels: multicolor reads the left one of each pair, so switching
    // back to hires shows the original again
    m_selection = {};
  });
}

void BitmapEditor::setScreenColor(int which, int color) {
  color &= 15;
  modify(tr("Change color"), [this, which, color] {
    if (which == 0) m_project.background = static_cast<std::uint8_t>(color);
    else if (which == 1) m_project.multicolor1 = static_cast<std::uint8_t>(color);
    else m_project.multicolor2 = static_cast<std::uint8_t>(color);
  });
}

// ---------------------------------------------------------------------- drawing

void BitmapEditor::drawShape(QPoint to) {
  m_project.pixels = m_strokeBase;
  const int c = m_pen;
  auto put = [this, c](QPoint p) { m_project.setLogicalPixel(p.x(), p.y(), c); };
  switch (m_tool) {
    case Tool::Line:
      gfx::forEachOnLine(m_anchor, to, put);
      break;
    case Tool::Rectangle:
    case Tool::FilledRectangle: {
      const QRect r = QRect(m_anchor, to).normalized();
      for (int y = r.top(); y <= r.bottom(); ++y)
        for (int x = r.left(); x <= r.right(); ++x)
          if (m_tool == Tool::FilledRectangle || x == r.left() || x == r.right() || y == r.top() || y == r.bottom()) put({x, y});
      break;
    }
    default:
      break;
  }
}

void BitmapEditor::onPressed(QPoint p, Qt::MouseButton button) {
  if (button == Qt::RightButton) {   // pick up the color
    setPenColor(m_project.logicalPixel(p.x(), p.y()));
    return;
  }
  if (button != Qt::LeftButton) return;
  if (m_floating) {
    if (QRect(m_floatAt, m_floatSize).contains(p)) {   // pick it up
      m_floatDragging = true;
      m_floatGrab = p - m_floatAt;
      return;
    }
    finishGesture();   // a click outside keeps it
  }
  m_anchor = m_last = p;
  if (m_tool == Tool::Select) {
    m_stroking = true;
    setSelection(QRect(p, QSize(1, 1)));
    return;
  }
  if (m_tool == Tool::Fill) {
    const int lw = m_project.logicalWidth(), h = m_project.imageHeight;
    std::vector<int> logical(static_cast<std::size_t>(lw * h));
    for (int y = 0; y < h; ++y)
      for (int x = 0; x < lw; ++x) logical[static_cast<std::size_t>(y * lw + x)] = m_project.logicalPixel(x, y);
    if (logical[static_cast<std::size_t>(p.y() * lw + p.x())] == m_pen) return;
    modify(tr("Fill"), [&] {
      c64::cells::floodFill(logical, lw, h, p.x(), p.y(), m_pen);
      for (int y = 0; y < h; ++y)
        for (int x = 0; x < lw; ++x)
          if (logical[static_cast<std::size_t>(y * lw + x)] != m_project.logicalPixel(x, y))
            m_project.setLogicalPixel(x, y, logical[static_cast<std::size_t>(y * lw + x)]);
    });
    return;
  }
  m_stroking = true;
  m_strokeBefore = snapshot();
  m_strokeBase = m_project.pixels;
  if (m_tool == Tool::Pencil) m_project.setLogicalPixel(p.x(), p.y(), m_pen);
  else drawShape(p);
  refreshCanvas();
}

void BitmapEditor::onDragged(QPoint p) {
  if (m_floatDragging) {
    placeFloating(p - m_floatGrab);
    return;
  }
  if (!m_stroking) return;
  if (m_tool == Tool::Select) {
    setSelection(QRect(m_anchor, p).normalized());
    return;
  }
  if (m_tool == Tool::Pencil) gfx::forEachOnLine(m_last, p, [this](QPoint q) { m_project.setLogicalPixel(q.x(), q.y(), m_pen); });
  else drawShape(p);
  m_last = p;
  refreshCanvas();
}

void BitmapEditor::onReleased(QPoint p, Qt::MouseButton button) {
  if (button == Qt::LeftButton && m_floatDragging) {
    m_floatDragging = false;
    return;
  }
  if (button != Qt::LeftButton || !m_stroking) return;
  onDragged(p);
  m_stroking = false;
  if (m_tool == Tool::Select) return;
  if (m_project.pixels != m_strokeBase) {
    static const QString names[] = {tr("Draw"), tr("Line"), tr("Rectangle"), tr("Box"), tr("Fill"), tr("Select")};
    pushApplied(names[static_cast<int>(m_tool)], m_strokeBefore);
  }
  m_strokeBefore.reset();
  m_strokeBase.clear();
  refreshAll();   // clashes, C64 view
}

void BitmapEditor::setSelection(const QRect& r) {
  const QRect bounds(0, 0, m_project.logicalWidth(), m_project.imageHeight);
  m_selection = r.isNull() ? QRect() : r.normalized().intersected(bounds);
  m_canvas->setSelection(m_selection);
  updateStatus();
}

// ---------------------------------------------------------------------- operations

int BitmapEditor::fixClashes() {
  int changed = 0;
  if (m_clashes.empty()) return 0;
  modify(tr("Fix clashes"), [this, &changed] { changed = c64::fixClashes(m_project, isMulticolor()); });
  emit message(tr("Fixed %n cell(s).", nullptr, changed));
  return changed;
}

void BitmapEditor::clearPicture() {
  modify(tr("Clear"), [this] {
    const QRect r = m_selection.isNull() ? QRect(0, 0, m_project.logicalWidth(), m_project.imageHeight) : m_selection;
    for (int y = r.top(); y <= r.bottom(); ++y)
      for (int x = r.left(); x <= r.right(); ++x) m_project.setLogicalPixel(x, y, m_project.background);
  });
}

void BitmapEditor::copyItem() {
  const QRect r = m_selection.isNull() ? QRect(0, 0, m_project.logicalWidth(), m_project.imageHeight) : m_selection;
  QByteArray data;
  QDataStream out(&data, QIODevice::WriteOnly);
  out << qint32(r.width()) << qint32(r.height());
  for (int y = r.top(); y <= r.bottom(); ++y)
    for (int x = r.left(); x <= r.right(); ++x) out << quint8(m_project.logicalPixel(x, y));
  auto* mime = new QMimeData;
  mime->setData(kMime, data);
  // other programs get a picture
  const int pw = isMulticolor() ? 2 : 1;
  mime->setImageData(displayImage().copy(r.x() * pw, r.y(), r.width() * pw, r.height()));
  QApplication::clipboard()->setMimeData(mime);
  emit message(tr("Copied %1x%2 pixels").arg(r.width()).arg(r.height()));
}

bool BitmapEditor::pasteItem() {
  const QMimeData* mime = QApplication::clipboard()->mimeData();
  if (!mime || !mime->hasFormat(kMime)) return false;
  QDataStream in(mime->data(kMime));
  qint32 w = 0, h = 0;
  in >> w >> h;
  if (w <= 0 || h <= 0 || w > 4096 || h > 4096) return false;
  std::vector<int> block(static_cast<std::size_t>(w * h));
  for (auto& v : block) {
    quint8 c = 0;
    in >> c;
    v = c;
  }
  if (in.status() != QDataStream::Ok) return false;
  if (readOnly()) return false;
  finishGesture();
  const QPoint at = m_selection.isNull() ? QPoint(0, 0) : m_selection.topLeft();
  setTool(Tool::Select);
  m_floatBefore = snapshot();
  m_floatBase = m_project.pixels;
  m_floatBlock = std::move(block);
  m_floatSize = QSize(w, h);
  m_floating = true;
  placeFloating(at);
  emit message(tr("Pasted %1x%2 pixels: drag them or use the arrow keys, then Return keeps them and Esc takes them "
                  "away")
                   .arg(w)
                   .arg(h));
  return true;
}

void BitmapEditor::placeFloating(QPoint at) {
  const int lw = m_project.logicalWidth(), h = m_project.imageHeight;
  at.setX(std::clamp(at.x(), 1 - m_floatSize.width(), lw - 1));
  at.setY(std::clamp(at.y(), 1 - m_floatSize.height(), h - 1));
  m_project.pixels = m_floatBase;
  for (int y = 0; y < m_floatSize.height(); ++y)
    for (int x = 0; x < m_floatSize.width(); ++x) {
      const int tx = at.x() + x, ty = at.y() + y;
      if (tx >= 0 && ty >= 0 && tx < lw && ty < h)
        m_project.setLogicalPixel(tx, ty, m_floatBlock[static_cast<std::size_t>(y * m_floatSize.width() + x)]);
    }
  m_floatAt = at;
  setSelection(QRect(at, m_floatSize));
  refreshCanvas();
}

bool BitmapEditor::finishGesture() {
  if (!m_floating) return false;
  m_floating = false;
  m_floatDragging = false;
  m_committing = true;
  if (m_project.pixels != m_floatBase) pushApplied(tr("Paste"), m_floatBefore);
  m_committing = false;
  m_floatBefore.reset();
  m_floatBase.clear();
  m_floatBlock.clear();
  refreshAll();
  return true;
}

bool BitmapEditor::cancelGesture() {
  if (!m_floating) return false;
  m_floating = false;
  m_floatDragging = false;
  m_project.pixels = m_floatBase;
  m_floatBefore.reset();
  m_floatBase.clear();
  m_floatBlock.clear();
  setSelection({});
  refreshAll();
  emit message(tr("Paste taken away"));
  return true;
}

void BitmapEditor::onKey(QKeyEvent* e) {
  if (!m_floating) return;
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
}

// ---------------------------------------------------------------------- image import

QImage BitmapEditor::scaleForImport(const QImage& source, Scaling scaling, QSize size) {
  if (source.isNull()) return {};
  QImage src = source.convertToFormat(QImage::Format_RGB32);
  switch (scaling) {
    case Scaling::Stretch:
      return src.scaled(size, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    case Scaling::Crop: {
      const QImage s = src.scaled(size, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
      return s.copy((s.width() - size.width()) / 2, (s.height() - size.height()) / 2, size.width(), size.height());
    }
    case Scaling::Fit:
    default: {
      const QImage s = src.scaled(size, Qt::KeepAspectRatio, Qt::SmoothTransformation);
      QImage out(size, QImage::Format_RGB32);
      out.fill(Qt::black);
      QPainter p(&out);
      p.drawImage((size.width() - s.width()) / 2, (size.height() - s.height()) / 2, s);
      return out;
    }
  }
}

void BitmapEditor::importImage(const QImage& source, Scaling scaling, bool multicolor, bool dither, int background) {
  const QImage scaled = scaleForImport(source, scaling, {320, 200});
  if (scaled.isNull()) return;
  modify(tr("Import image"), [&] {
    std::uint8_t bg = 0;
    const c64::Palette pal = c64::Palette::c64();
    c64::Bytes px = c64::quantizeImage(rgbPixels(scaled), 320, 200, {multicolor, dither, background}, pal, &bg);
    m_project.mode = multicolor ? c64::GraphicMode::MulticolorBitmap : c64::GraphicMode::HiresBitmap;
    m_project.multicolorFlag = multicolor;
    m_project.offsetX = m_project.offsetY = 0;
    m_project.imageWidth = m_project.width = 320;
    m_project.imageHeight = m_project.height = 200;
    m_project.pixels = std::move(px);
    if (multicolor) m_project.background = bg;
    m_selection = {};
  });
}

bool BitmapEditor::importImageFile(const QString& path, QString* error) {
  QImageReader reader(path);
  reader.setAutoTransform(true);
  const QImage img = reader.read();
  if (img.isNull()) {
    if (error) *error = tr("Could not read %1 as an image: %2").arg(path, reader.errorString());
    return false;
  }
  ImportImageDialog dialog(img, isMulticolor(), this);
  if (dialog.exec() != QDialog::Accepted) return true;
  importImage(img, dialog.scaling(), dialog.multicolor(), dialog.dither(), dialog.background());
  emit message(tr("Imported %1").arg(path));
  return true;
}

// ---------------------------------------------------------------------- exports

bool BitmapEditor::convertedData(c64::C64Bitmap& out, QString* error) const {
  const auto c = c64::convertToBitmap(m_project);
  if (!c.ok()) {
    if (error)
      *error = tr("%n cell(s) have too many colors (the first is cell %1, %2: %3). Fix the clashes first.", nullptr,
                  static_cast<int>(c.problems.size()))
                   .arg(c.problems[0].x)
                   .arg(c.problems[0].y)
                   .arg(QString::fromStdString(c.problems[0].message));
    return false;
  }
  out = c.data;
  return true;
}

bool BitmapEditor::exportKickAsm(const QString& path, QString* error) {
  c64::C64Bitmap b;
  if (!convertedData(b, error)) return false;
  const std::string s =
      "// " + QFileInfo(filePath()).fileName().toStdString() + "\n" + c64::bitmapKickAsm(b, labelPrefix(path).toStdString());
  return writeFileBytes(path, QByteArray::fromStdString(s), error);
}

bool BitmapEditor::exportRaw(const QString& path, RawPart part, QString* error) {
  c64::C64Bitmap b;
  if (!convertedData(b, error)) return false;
  c64::Bytes out;
  switch (part) {
    case RawPart::Bitmap:
      out = b.bitmap;
      break;
    case RawPart::Screen:
      out = b.screen;
      break;
    case RawPart::ColorRam:
      out = b.color;
      break;
    case RawPart::All:
      out = b.bitmap;
      out.insert(out.end(), b.screen.begin(), b.screen.end());
      if (b.multicolor) {
        out.insert(out.end(), b.color.begin(), b.color.end());
        out.push_back(b.background);
      }
      break;
  }
  return writeFileBytes(path, toQByteArray(out), error);
}

bool BitmapEditor::exportKoala(const QString& path, QString* error) {
  if (!isMulticolor()) {
    if (error) *error = tr("Koala files are multicolor pictures; switch the mode to Multicolor first.");
    return false;
  }
  c64::C64Bitmap b;
  if (!convertedData(b, error)) return false;
  return writeFileBytes(path, toQByteArray(c64::koalaFile(b)), error);
}

bool BitmapEditor::exportArtStudio(const QString& path, QString* error) {
  if (isMulticolor()) {
    if (error) *error = tr("Art Studio files are hires pictures; switch the mode to Hires first.");
    return false;
  }
  c64::C64Bitmap b;
  if (!convertedData(b, error)) return false;
  return writeFileBytes(path, toQByteArray(c64::artStudioFile(b, m_project.background)), error);
}

bool BitmapEditor::exportPng(const QString& path, QString* error) {
  if (!displayImage().save(path, "PNG")) {
    if (error) *error = tr("Could not write %1").arg(path);
    return false;
  }
  return true;
}

bool BitmapEditor::importC64File(const QString& path, QString* error) {
  c64::Bytes raw;
  if (!readBytes(path, raw)) {
    if (error) *error = tr("Could not read %1").arg(path);
    return false;
  }
  const QString ext = QFileInfo(path).suffix().toLower();
  std::string err;
  std::optional<c64::C64Bitmap> b;
  if (ext == "art" || ext == "aas" || ext == "hpi") b = c64::parseArtStudio(raw, &err);
  else if (ext == "kla" || ext == "koa" || ext == "gg") b = c64::parseKoala(raw, &err);
  else b = raw.size() >= 10001 ? c64::parseKoala(raw, &err) : c64::parseArtStudio(raw, &err);
  if (!b) {
    if (error) *error = tr("%1: %2").arg(path, QString::fromStdString(err));
    return false;
  }
  modify(tr("Import %1").arg(QFileInfo(path).fileName()), [&] {
    c64::applyBitmap(m_project, *b);
    m_selection = {};
  });
  return true;
}

void BitmapEditor::writeExportTarget(const QString& path, QString* error) {
  const QString ext = QFileInfo(path).suffix().toLower();
  if (ext == "asm" || ext == "s" || ext == "inc") exportKickAsm(path, error);
  else if (ext == "kla" || ext == "koa") exportKoala(path, error);
  else if (ext == "art") exportArtStudio(path, error);
  else if (ext == "png") exportPng(path, error);
  else exportRaw(path, RawPart::All, error);
}

bool BitmapEditor::convertToCharScreen(const QString& charscreenPath, QString* error) {
  auto c = c64::convertToCharset(m_project, isMulticolor());
  if (!c.ok()) {
    if (error) {
      QStringList lines;
      for (std::size_t i = 0; i < std::min<std::size_t>(5, c.problems.size()); ++i)
        lines
            << tr("cell %1, %2: %3").arg(c.problems[i].x).arg(c.problems[i].y).arg(QString::fromStdString(c.problems[i].message));
      *error = tr("%n cell(s) cannot become characters:", nullptr, static_cast<int>(c.problems.size())) + "\n" + lines.join("\n");
    }
    return false;
  }
  const QString base = QFileInfo(charscreenPath).absolutePath() + "/" + QFileInfo(charscreenPath).completeBaseName();
  c.charset.name = QFileInfo(base).fileName().toStdString();
  if (!writeFileBytes(base + ".charsetproject", toQByteArray(c.charset.serialize()), error)) return false;
  if (!writeFileBytes(charscreenPath, toQByteArray(c.screen.serialize()), error)) return false;
  emit message(tr("Wrote %1 (%2 characters) and %3").arg(base + ".charsetproject").arg(c.uniqueChars).arg(charscreenPath));
  return true;
}

// ---------------------------------------------------------------------- menus

void BitmapEditor::showExportMenu() {
  QMenu menu(this);
  const QString base = QFileInfo(filePath()).absolutePath() + "/" + QFileInfo(filePath()).completeBaseName();
  auto run = [this](const QString& suggested, const QString& filter, auto fn) {
    const ExportChoice choice = askExportFile(tr("Export Bitmap"), suggested, filter);
    const QString path = choice.path;
    if (path.isEmpty()) return;
    QString e;
    if (!fn(path, &e)) {
      QMessageBox::warning(this, tr("Export Bitmap"), e);
      return;
    }
    emit message(tr("Exported %1").arg(path));
    includeExported(choice, {path});
  };
  menu.addAction(tr("Kick Assembler source…"), this, [=, this] {
    run(base + ".asm", tr("Assembler source (*.asm)"), [this](const QString& p, QString* e) { return exportKickAsm(p, e); });
  });
  QAction* koala = menu.addAction(tr("Koala Painter (.kla, multicolor)…"), this, [=, this] {
    run(base + ".kla", tr("Koala Painter (*.kla *.koa)"), [this](const QString& p, QString* e) { return exportKoala(p, e); });
  });
  koala->setEnabled(isMulticolor());
  QAction* art = menu.addAction(tr("Art Studio (.art, hires)…"), this, [=, this] {
    run(base + ".art", tr("Art Studio (*.art)"), [this](const QString& p, QString* e) { return exportArtStudio(p, e); });
  });
  art->setEnabled(!isMulticolor());
  menu.addSeparator();
  const struct {
    QString text;
    QString suffix;
    RawPart part;
  } raws[] = {{tr("Raw bitmap (8000 bytes)…"), "-bitmap.bin", RawPart::Bitmap},
              {tr("Raw screen RAM (1000 bytes)…"), "-screen.bin", RawPart::Screen},
              {tr("Raw color RAM (1000 bytes)…"), "-colorram.bin", RawPart::ColorRam},
              {tr("Raw bitmap, screen, color RAM and background…"), ".bin", RawPart::All}};
  for (const auto& r : raws) {
    const RawPart part = r.part;
    QAction* a = menu.addAction(r.text, this, [=, this] {
      run(base + r.suffix, tr("Binary (*.bin)"), [this, part](const QString& p, QString* e) { return exportRaw(p, part, e); });
    });
    if (part == RawPart::ColorRam) a->setEnabled(isMulticolor());
  }
  menu.addSeparator();
  menu.addAction(tr("PNG image…"), this, [=, this] {
    run(base + ".png", tr("PNG image (*.png)"), [this](const QString& p, QString* e) { return exportPng(p, e); });
  });
  menu.exec(gfx::menuPosition(sender()));
}

void BitmapEditor::showImportMenu() {
  QMenu menu(this);
  const QString dir = QFileInfo(filePath()).absolutePath();
  menu.addAction(tr("Image (PNG, JPG, GIF…)…"), this, [this, dir] {
    const QString path =
        QFileDialog::getOpenFileName(this, tr("Import Image"), dir, tr("Images (*.png *.jpg *.jpeg *.gif *.bmp);;All files (*)"));
    if (path.isEmpty()) return;
    QString e;
    if (!importImageFile(path, &e)) QMessageBox::warning(this, tr("Import Image"), e);
  });
  menu.addAction(tr("Koala Painter or Art Studio file…"), this, [this, dir] {
    const QString path =
        QFileDialog::getOpenFileName(this, tr("Import C64 Picture"), dir, tr("C64 pictures (*.kla *.koa *.art);;All files (*)"));
    if (path.isEmpty()) return;
    QString e;
    if (!importC64File(path, &e)) QMessageBox::warning(this, tr("Import C64 Picture"), e);
    else emit message(tr("Imported %1").arg(path));
  });
  menu.exec(gfx::menuPosition(sender()));
}

void BitmapEditor::runConvertToCharset() {
  const QString base = QFileInfo(filePath()).absolutePath() + "/" + QFileInfo(filePath()).completeBaseName();
  const QString path = QFileDialog::getSaveFileName(this, tr("Convert to Charset and Screen"), base + ".charscreen",
                                                    tr("Character screen (*.charscreen)"));
  if (path.isEmpty()) return;
  QString e;
  if (!convertToCharScreen(path, &e)) {
    QMessageBox::warning(this, tr("Convert to Charset"), e);
    return;
  }
  emit openRequested(path);
}

// ======================================================================= import dialog

ImportImageDialog::ImportImageDialog(const QImage& source, bool multicolor, QWidget* parent) : QDialog(parent), m_source(source) {
  setWindowTitle(tr("Import Image"));
  setObjectName("ImportImageDialog");
  auto* layout = new QHBoxLayout(this);
  auto* form = new QFormLayout;
  m_mode = new QComboBox;
  m_mode->setObjectName("comboImportMode");
  m_mode->addItems({tr("Hires (2 colors per cell)"), tr("Multicolor (4 colors per cell)")});
  m_mode->setCurrentIndex(multicolor ? 1 : 0);
  form->addRow(tr("Mode:"), m_mode);
  m_scaling = new QComboBox;
  m_scaling->setObjectName("comboScaling");
  m_scaling->addItems({tr("Fit (black borders)"), tr("Fill (crop the edges)"), tr("Stretch")});
  form->addRow(tr("Size:"), m_scaling);
  m_dither = new QCheckBox(tr("Dither (ordered)"));
  m_dither->setObjectName("checkDither");
  form->addRow(QString(), m_dither);
  m_background = new QComboBox;
  m_background->setObjectName("comboBackground");
  m_background->addItem(tr("Automatic (most used)"), -1);
  for (int i = 0; i < 16; ++i) m_background->addItem(QString("%1 %2").arg(i).arg(tr(kColorNames[i])), i);
  form->addRow(tr("Background:"), m_background);
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
  connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
  connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
  auto* leftBox = new QVBoxLayout;
  leftBox->addLayout(form);
  leftBox->addStretch(1);
  leftBox->addWidget(buttons);
  layout->addLayout(leftBox);
  m_preview = new QLabel;
  m_preview->setObjectName("ImportPreview");
  m_preview->setFixedSize(640, 400);
  m_preview->setScaledContents(true);
  layout->addWidget(m_preview);
  for (QComboBox* c : {m_mode, m_scaling, m_background})
    connect(c, &QComboBox::currentIndexChanged, this, &ImportImageDialog::updatePreview);
  connect(m_dither, &QCheckBox::toggled, this, &ImportImageDialog::updatePreview);
  updatePreview();
}

BitmapEditor::Scaling ImportImageDialog::scaling() const { return static_cast<BitmapEditor::Scaling>(m_scaling->currentIndex()); }
bool ImportImageDialog::multicolor() const { return m_mode->currentIndex() == 1; }
bool ImportImageDialog::dither() const { return m_dither->isChecked(); }
int ImportImageDialog::background() const { return m_background->currentData().toInt(); }

void ImportImageDialog::updatePreview() {
  const QImage scaled = BitmapEditor::scaleForImport(m_source, scaling(), {320, 200});
  const c64::Bytes px =
      c64::quantizeImage(rgbPixels(scaled), 320, 200, {multicolor(), dither(), background()}, c64::Palette::c64());
  m_preview->setPixmap(QPixmap::fromImage(indexedImage(px, 320, 200)));
}
