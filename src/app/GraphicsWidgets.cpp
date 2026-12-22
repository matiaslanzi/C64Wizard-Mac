// Widgets shared by the graphics editors (see GraphicsWidgets.hpp).

#include "GraphicsWidgets.hpp"

#include "c64core/Gif.hpp"

#include <QAction>
#include <QButtonGroup>
#include <QCursor>
#include <QFrame>
#include <QGridLayout>
#include <QHash>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLayout>
#include <QMouseEvent>
#include <QPainter>
#include <QSaveFile>
#include <QScrollBar>
#include <QToolButton>

#include <algorithm>
#include <cmath>

namespace gfx {

bool writeGif(const QString& path, const QList<QImage>& frames, const QList<int>& delaysMs, int scale, QString* error) {
  auto fail = [&](const QString& why) {
    if (error) *error = why;
    return false;
  };
  if (frames.isEmpty()) return fail(QObject::tr("Nothing to export"));
  scale = std::max(1, scale);
  const QSize size = frames.first().size();
  std::vector<std::uint32_t> palette;
  QHash<QRgb, std::uint8_t> index;
  std::vector<c64::gif::Frame> out;
  for (qsizetype n = 0; n < frames.size(); ++n) {
    const QImage img = frames[n].convertToFormat(QImage::Format_RGB32);
    if (img.size() != size) return fail(QObject::tr("The frames differ in size"));
    c64::gif::Frame f;
    f.delayCs = (delaysMs.value(n, delaysMs.isEmpty() ? 100 : delaysMs.last()) + 5) / 10;
    f.pixels.resize(static_cast<size_t>(size.width() * scale) * static_cast<size_t>(size.height() * scale));
    for (int y = 0; y < size.height(); ++y) {
      const auto* line = reinterpret_cast<const QRgb*>(img.constScanLine(y));
      for (int x = 0; x < size.width(); ++x) {
        const QRgb c = line[x] & 0xffffff;
        auto it = index.find(c);
        if (it == index.end()) {
          if (palette.size() == 256) return fail(QObject::tr("A GIF holds at most 256 colors"));
          it = index.insert(c, static_cast<std::uint8_t>(palette.size()));
          palette.push_back(c);
        }
        for (int dy = 0; dy < scale; ++dy)
          for (int dx = 0; dx < scale; ++dx)
            f.pixels[static_cast<size_t>((y * scale + dy) * size.width() * scale + x * scale + dx)] = it.value();
      }
    }
    out.push_back(std::move(f));
  }
  std::string why;
  const auto bytes = c64::gif::encode(size.width() * scale, size.height() * scale, palette, out, true, &why);
  if (bytes.empty()) return fail(QString::fromStdString(why));
  QSaveFile file(path);
  if (!file.open(QIODevice::WriteOnly) ||
      file.write(reinterpret_cast<const char*>(bytes.data()), static_cast<qint64>(bytes.size())) !=
          static_cast<qint64>(bytes.size()) ||
      !file.commit())
    return fail(QObject::tr("Could not write %1").arg(path));
  return true;
}

const QVector<QColor>& c64Colors() {
  static const QVector<QColor> colors = [] {
    QVector<QColor> v;
    for (std::uint32_t argb : c64::Palette::c64().colors) v.push_back(QColor::fromRgb(argb | 0xFF000000u));
    while (v.size() < 16) v.push_back(Qt::black);
    return v;
  }();
  return colors;
}

QColor c64Color(int index) { return c64Colors()[index & 15]; }

QString c64ColorName(int index) {
  static const QStringList names{QObject::tr("black"),     QObject::tr("white"),       QObject::tr("red"),
                                 QObject::tr("cyan"),      QObject::tr("purple"),      QObject::tr("green"),
                                 QObject::tr("blue"),      QObject::tr("yellow"),      QObject::tr("orange"),
                                 QObject::tr("brown"),     QObject::tr("light red"),   QObject::tr("dark gray"),
                                 QObject::tr("gray"),      QObject::tr("light green"), QObject::tr("light blue"),
                                 QObject::tr("light gray")};
  return names[index & 15];
}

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

QVector<QColor> toColors(const c64::Palette& palette) {
  QVector<QColor> v;
  v.reserve(static_cast<qsizetype>(palette.colors.size()));
  for (std::uint32_t argb : palette.colors) v.push_back(QColor::fromRgb(argb | 0xFF000000u));
  return v;
}

QPoint menuPosition(QObject* sender) {
  if (auto* w = qobject_cast<QWidget*>(sender); w && w->isVisible()) return w->mapToGlobal(QPoint(0, w->height()));
  return QCursor::pos();
}

QImage renderBitmap(const c64::Bytes& data, const c64::BitmapLayout& l, const QVector<QColor>& colors, bool transparentZero) {
  QImage img(l.widthBits, l.height, QImage::Format_ARGB32);
  img.fill(Qt::transparent);
  const int pw = l.pixelWidth();
  const QRgb black = qRgb(0, 0, 0);
  for (int y = 0; y < l.height; ++y)
    for (int x = 0; x < l.width(); ++x) {
      const int v = c64::pixels::get(data, l, x, y);
      if (v == 0 && transparentZero) continue;
      const QRgb c = v < colors.size() ? colors[v].rgba() : black;
      for (int i = 0; i < pw; ++i) img.setPixel(x * pw + i, y, c);
    }
  return img;
}

// ======================================================================= PaletteBar

PaletteBar::PaletteBar(QWidget* parent) : QWidget(parent), m_colors(c64Colors()) {
  setObjectName("PaletteBar");
  setToolTip(tr("Click a color to give it to the selected color slot"));
  setCursor(Qt::PointingHandCursor);
  setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
}

void PaletteBar::setColors(const QVector<QColor>& colors) {
  if (colors == m_colors) return;
  m_colors = colors.isEmpty() ? c64Colors() : colors;
  updateGeometry();
  update();
}

void PaletteBar::setMarked(int color) {
  m_marked = color;
  update();
}

void PaletteBar::setMaxColor(int maxColor) {
  m_maxColor = maxColor;
  update();
}

QSize PaletteBar::sizeHint() const {
  if (rows() <= 2) return {8 * 26, 2 * 26};
  return {16 * 16, rows() * 14};
}
QSize PaletteBar::minimumSizeHint() const {
  if (rows() <= 2) return {8 * 16, 2 * 22};
  return {16 * 10, rows() * 12};
}

QRect PaletteBar::swatchRect(int color) const {
  const int w = width() / columns();
  const int h = height() / std::max(1, rows());
  const int inset = rows() <= 2 ? 1 : 0;
  return QRect((color % columns()) * w, (color / columns()) * h, w, h).adjusted(inset, inset, -inset, -inset);
}

void PaletteBar::paintEvent(QPaintEvent*) {
  QPainter p(this);
  const bool small = rows() > 2;
  for (int i = 0; i < m_colors.size(); ++i) {
    const QRect r = swatchRect(i);
    p.fillRect(r, m_colors[i]);
    if (i > m_maxColor) {
      p.fillRect(r, QColor(0, 0, 0, 160));
      p.setPen(QColor(120, 120, 120));
      p.drawLine(r.topLeft(), r.bottomRight());
    }
    if (i == m_marked) {
      p.setPen(QPen(Qt::white, small ? 1 : 2));
      p.drawRect(r.adjusted(small ? 0 : 1, small ? 0 : 1, -1, -1));
      p.setPen(QPen(Qt::black, 1));
      p.drawRect(r.adjusted(small ? 1 : 3, small ? 1 : 3, small ? -2 : -3, small ? -2 : -3));
    }
  }
}

void PaletteBar::mousePressEvent(QMouseEvent* e) {
  for (int i = 0; i <= std::min(m_maxColor, static_cast<int>(m_colors.size()) - 1); ++i)
    if (swatchRect(i).contains(e->position().toPoint())) {
      emit colorClicked(i);
      return;
    }
}

// ======================================================================= ColorSlots

namespace {
constexpr int kSlotHeight = 44;
}

ColorSlots::ColorSlots(QWidget* parent) : QWidget(parent), m_colors(c64Colors()) {
  setObjectName("ColorSlots");
  m_group = new QButtonGroup(this);
  m_group->setExclusive(true);
  // two slots per row, and always room for two rows: switching between hires (2 slots) and
  // multicolor (4 slots) never changes this widget's size, so the editor never shifts
  auto* layout = new QGridLayout(this);
  layout->setContentsMargins(0, 0, 0, 0);
  layout->setSpacing(4);
  layout->setColumnStretch(0, 1);
  layout->setColumnStretch(1, 1);
  setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
  setFixedHeight(2 * kSlotHeight + layout->spacing());
}

QAbstractButton* ColorSlots::button(int pixelValue) const {
  for (int i = 0; i < m_slots.size(); ++i)
    if (m_slots[i].pixelValue == pixelValue) return m_buttons[i];
  return nullptr;
}

void ColorSlots::setSlots(const QVector<Slot>& slotList) {
  m_slots = slotList;
  rebuild();
  bool penExists = false;
  for (const auto& s : m_slots) penExists |= s.pixelValue == m_pen;
  setPen(penExists ? m_pen : (m_slots.size() > 1 ? m_slots[1].pixelValue : 0));
}

QColor ColorSlots::colorFor(int index) const { return index >= 0 && index < m_colors.size() ? m_colors[index] : Qt::black; }

void ColorSlots::setPaletteColors(const QVector<QColor>& colors) {
  if (colors == m_colors) return;
  m_colors = colors.isEmpty() ? c64Colors() : colors;
  rebuild();
  setPen(m_pen);
}

void ColorSlots::setPen(int pixelValue) {
  for (int i = 0; i < m_slots.size(); ++i)
    if (m_slots[i].pixelValue == pixelValue) m_buttons[i]->setChecked(true);
  if (m_pen != pixelValue) {
    m_pen = pixelValue;
    emit penChanged(pixelValue);
  }
}

int ColorSlots::colorOfPen() const {
  for (const auto& s : m_slots)
    if (s.pixelValue == m_pen) return s.color;
  return 0;
}

void ColorSlots::rebuild() {
  for (auto* b : m_buttons) {
    m_group->removeButton(b);
    delete b;   // never called from a slot button's own signal
  }
  m_buttons.clear();
  for (const auto& s : m_slots) {
    auto* b = new QToolButton(this);
    b->setObjectName("slot" + QString(s.name).remove(' '));
    b->setText(s.name);
    b->setCheckable(true);
    b->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
    b->setIconSize(QSize(28, 18));
    b->setFixedHeight(kSlotHeight);
    b->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    b->setToolTip(tr("%1: left click paints with it; pick its color in the palette").arg(s.name));
    QPixmap swatch(28, 18);
    swatch.fill(colorFor(s.color));
    b->setIcon(swatch);
    const int value = s.pixelValue;
    connect(b, &QToolButton::toggled, this, [this, value](bool on) {
      if (on) setPen(value);
    });
    m_group->addButton(b);
    const int n = static_cast<int>(m_buttons.size());
    static_cast<QGridLayout*>(layout())->addWidget(b, n / 2, n % 2, Qt::AlignTop);
    m_buttons.push_back(b);
  }
}

// ======================================================================= PixelCanvas

PixelCanvas::PixelCanvas(QWidget* parent) : QWidget(parent) {
  setObjectName("PixelCanvas");
  setMouseTracking(true);
  setCursor(Qt::CrossCursor);
  setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
  setToolTip(tr("Left click paints the selected color slot, right click paints the background"));
}

void PixelCanvas::setBitmap(const c64::Bytes& data, const c64::BitmapLayout& layout) {
  m_data = data;
  if (m_data.size() < layout.byteCount()) m_data.resize(layout.byteCount(), 0);
  m_layout = layout;
  update();
}

void PixelCanvas::setColors(const QVector<QColor>& colors) {
  m_colors = colors;
  update();
}

void PixelCanvas::setShowGrid(bool on) {
  m_grid = on;
  update();
}

QSize PixelCanvas::sizeHint() const { return {m_layout.widthBits * 16, m_layout.height * 16}; }
QSize PixelCanvas::minimumSizeHint() const { return {m_layout.widthBits * 6, m_layout.height * 6}; }

QRect PixelCanvas::gridRect() const {
  // square hires pixels, as large as fits
  const int unit = std::max(1, std::min(width() / m_layout.widthBits, height() / m_layout.height));
  const int w = unit * m_layout.widthBits;
  const int h = unit * m_layout.height;
  return QRect((width() - w) / 2, (height() - h) / 2, w, h);
}

QPoint PixelCanvas::pixelCenter(int x, int y) const {
  const QRect g = gridRect();
  const double pw = double(g.width()) / m_layout.width();
  const double ph = double(g.height()) / m_layout.height;
  return QPoint(g.left() + int((x + 0.5) * pw), g.top() + int((y + 0.5) * ph));
}

QPoint PixelCanvas::pixelAt(const QPoint& pos) const {
  const QRect g = gridRect();
  if (!g.contains(pos)) return {-1, -1};
  const int x = (pos.x() - g.left()) * m_layout.width() / g.width();
  const int y = (pos.y() - g.top()) * m_layout.height / g.height();
  return {std::clamp(x, 0, m_layout.width() - 1), std::clamp(y, 0, m_layout.height - 1)};
}

void PixelCanvas::paintEvent(QPaintEvent*) {
  QPainter p(this);
  const QRect g = gridRect();
  p.fillRect(rect(), palette().window());
  const QImage img = renderBitmap(m_data, m_layout, m_colors);
  p.drawImage(g, img);
  if (m_grid) {
    p.setPen(QColor(128, 128, 128, 110));
    const int cols = m_layout.width();
    for (int x = 1; x < cols; ++x) {
      const int px = g.left() + x * g.width() / cols;
      p.drawLine(px, g.top(), px, g.bottom());
    }
    for (int y = 1; y < m_layout.height; ++y) {
      const int py = g.top() + y * g.height() / m_layout.height;
      p.drawLine(g.left(), py, g.right(), py);
    }
    // byte boundaries (every 8 hires pixels) a bit stronger
    p.setPen(QColor(160, 160, 160, 170));
    for (int b = 8; b < m_layout.widthBits; b += 8) {
      const int px = g.left() + b * g.width() / m_layout.widthBits;
      p.drawLine(px, g.top(), px, g.bottom());
    }
  }
  p.setPen(QColor(110, 110, 110));
  p.drawRect(g.adjusted(0, 0, -1, -1));
}

void PixelCanvas::paintAt(const QPoint& pos) {
  const QPoint px = pixelAt(pos);
  if (px.x() < 0) return;
  if (m_tool == Tool::Fill) {
    if (c64::pixels::fill(m_data, m_layout, px.x(), px.y(), m_strokeValue)) {
      update();
      emit changing(m_data);
    }
    return;
  }
  bool changed = false;
  forEachOnLine(m_lastPixel.x() < 0 ? px : m_lastPixel, px, [&](QPoint p) {
    if (c64::pixels::get(m_data, m_layout, p.x(), p.y()) == m_strokeValue) return;
    c64::pixels::set(m_data, m_layout, p.x(), p.y(), m_strokeValue);
    changed = true;
  });
  m_lastPixel = px;
  if (!changed) return;
  update();
  emit changing(m_data);
}

void PixelCanvas::mousePressEvent(QMouseEvent* e) {
  if (e->button() != Qt::LeftButton && e->button() != Qt::RightButton) return;
  m_stroking = true;
  m_before = m_data;
  m_strokeValue = e->button() == Qt::RightButton ? 0 : m_pen;
  m_lastPixel = {-1, -1};
  paintAt(e->position().toPoint());
}

void PixelCanvas::mouseMoveEvent(QMouseEvent* e) {
  const QPoint px = pixelAt(e->position().toPoint());
  emit hovered(px.x(), px.y());
  if (m_stroking && m_tool == Tool::Pencil) paintAt(e->position().toPoint());
}

void PixelCanvas::mouseReleaseEvent(QMouseEvent*) {
  if (!m_stroking) return;
  m_stroking = false;
  if (m_before != m_data) emit strokeFinished(m_before, m_data);
}

void PixelCanvas::leaveEvent(QEvent*) { emit hovered(-1, -1); }

// ======================================================================= ItemGrid

ItemGrid::ItemGrid(QWidget* parent) : QWidget(parent) {
  setObjectName("ItemGrid");
  setCursor(Qt::PointingHandCursor);
  setFocusPolicy(Qt::StrongFocus);
}

void ItemGrid::setItems(const QVector<QImage>& images, int columns, int scale) {
  m_images = images;
  m_columns = std::max(1, columns);
  m_scale = std::max(1, scale);
  m_image = m_images.isEmpty() ? QSize(8, 8) : m_images.first().size();
  m_current = std::clamp(m_current, 0, std::max(0, count() - 1));
  QSizePolicy policy(QSizePolicy::Preferred, QSizePolicy::Preferred);
  policy.setHeightForWidth(true);
  setSizePolicy(policy);
  updateGeometry();
  update();
}

QSize ItemGrid::cellFor(int width) const {
  // the largest whole zoom that fits: square, sharp pixels
  int s = m_scale;
  while (s > 1 && m_columns * (m_image.width() * s + 2) > width) --s;
  return m_image * s + QSize(2, 2);
}

int ItemGrid::heightForWidth(int width) const {
  const int rows = std::max(1, (count() + m_columns - 1) / m_columns);
  return rows * cellFor(width).height();
}

QSize ItemGrid::minimumSizeHint() const {
  const int w = m_columns * (m_image.width() + 2);
  return {w, heightForWidth(w)};
}

void ItemGrid::updateItem(int index, const QImage& image) {
  if (index < 0 || index >= count()) return;
  m_images[index] = image;
  update(itemRect(index).adjusted(-2, -2, 2, 2));
}

void ItemGrid::setCurrent(int index) {
  if (index < 0 || index >= count() || index == m_current) return;
  const int old = m_current;
  m_current = index;
  update(itemRect(old).adjusted(-2, -2, 2, 2));
  update(itemRect(index).adjusted(-2, -2, 2, 2));
  emit currentChanged(index);
}

QRect ItemGrid::itemRect(int index) const {
  const QSize cell = cellFor(width());
  return QRect((index % m_columns) * cell.width(), (index / m_columns) * cell.height(), cell.width(), cell.height());
}

QSize ItemGrid::sizeHint() const {
  const int w = m_columns * (m_image.width() * m_scale + 2);
  return {w, heightForWidth(w)};
}

int ItemGrid::indexAt(const QPoint& pos) const {
  if (pos.x() < 0 || pos.y() < 0) return -1;
  const QSize cell = cellFor(width());
  const int col = pos.x() / cell.width();
  const int row = pos.y() / cell.height();
  if (col >= m_columns) return -1;
  const int index = row * m_columns + col;
  return index < count() ? index : -1;
}

void ItemGrid::paintEvent(QPaintEvent* e) {
  QPainter p(this);
  p.fillRect(e->rect(), QColor(40, 40, 40));
  for (int i = 0; i < count(); ++i) {
    const QRect r = itemRect(i);
    if (!r.intersects(e->rect())) continue;
    p.drawImage(r.adjusted(1, 1, -1, -1), m_images[i]);
  }
  if (m_dropIndex >= 0) {
    p.setPen(QPen(QColor(80, 160, 255), 3));
    const QRect r = itemRect(m_dropIndex);
    p.drawLine(r.topLeft(), r.bottomLeft());
  }
  if (count() > 0) {
    const QRect r = itemRect(m_current);
    p.setPen(QPen(QColor(255, 200, 0), 2));
    p.drawRect(r.adjusted(1, 1, -1, -1));
  }
}

void ItemGrid::mousePressEvent(QMouseEvent* e) {
  const int i = indexAt(e->position().toPoint());
  if (i >= 0) setCurrent(i);
  m_pressIndex = e->button() == Qt::LeftButton ? i : -1;
  m_pressPos = e->position().toPoint();
  m_dropIndex = -1;
}

void ItemGrid::mouseMoveEvent(QMouseEvent* e) {
  if (!m_reorderable || m_pressIndex < 0 || !(e->buttons() & Qt::LeftButton)) return;
  if ((e->position().toPoint() - m_pressPos).manhattanLength() < 6) return;
  const int i = indexAt(e->position().toPoint());
  if (i != m_dropIndex) {
    m_dropIndex = i;
    setCursor(Qt::ClosedHandCursor);
    update();
  }
}

void ItemGrid::mouseReleaseEvent(QMouseEvent*) {
  const int from = m_pressIndex;
  const int to = m_dropIndex;
  m_pressIndex = -1;
  m_dropIndex = -1;
  setCursor(Qt::PointingHandCursor);
  update();
  if (m_reorderable && from >= 0 && to >= 0 && from != to) emit itemMoved(from, to);
}

void ItemGrid::mouseDoubleClickEvent(QMouseEvent* e) {
  const int i = indexAt(e->position().toPoint());
  if (i >= 0) emit itemActivated(i);
}

// ======================================================================= drawChar / CellCanvas

bool charModeIsDirect(c64::TextCharMode m) {
  return m == c64::TextCharMode::Mega65FCM || m == c64::TextCharMode::Mega65FCM16Bit || m == c64::TextCharMode::Mega65NCM;
}

bool charIsMulticolor(c64::TextCharMode m, int color) {
  return (m == c64::TextCharMode::Multicolor || m == c64::TextCharMode::VIC20 || m == c64::TextCharMode::VIC20_8x16 ||
          m == c64::TextCharMode::TEDMulticolor) &&
         (color & 15) >= 8;
}

c64::BitmapLayout charLayout(c64::TextCharMode m, bool multicolor) {
  switch (m) {
    case c64::TextCharMode::Mega65FCM:
    case c64::TextCharMode::Mega65FCM16Bit:
      return c64::BitmapLayout::packedBitmap(8, 8, c64::PixelFormat::Byte);
    case c64::TextCharMode::Mega65NCM:
      return c64::BitmapLayout::packedBitmap(16, 8, c64::PixelFormat::NibbleLowFirst);
    case c64::TextCharMode::VIC20_8x16:
    case c64::TextCharMode::NES:
      return {8, 16, multicolor};
    case c64::TextCharMode::CBM7x0:
      return {8, 14, false};   // 16 bytes per character, 14 rows shown
    default:
      return c64::BitmapLayout::character(multicolor);
  }
}

QSize charPixels(c64::TextCharMode m) {
  const c64::BitmapLayout l = charLayout(m, false);
  return {l.widthBits, l.height};
}

int cellColorCount(c64::TextCharMode m) { return m == c64::TextCharMode::X16Hires ? 256 : c64::colorsForMode(m); }

QVector<QColor> charPalette(const c64::CharsetProject& cs, c64::TextCharMode m) {
  const int n = c64::colorsForMode(m);
  if (n > 16)
    for (const auto& p : cs.palettes)
      if (static_cast<int>(p.colors.size()) >= n) return toColors(p).mid(0, n);
  QVector<QColor> v = toColors(c64::defaultPaletteForMode(m)).mid(0, n);
  while (v.size() < n) v.push_back(Qt::black);
  return v;
}

QVector<QColor> charColors(c64::TextCharMode m, int color, const QVector<QColor>& pal, int bg, int mc1, int mc2) {
  auto at = [&pal](int i) { return i >= 0 && i < pal.size() ? pal[i] : QColor(Qt::black); };
  if (charModeIsDirect(m)) {
    QVector<QColor> v = pal;
    if (!v.isEmpty()) v[0] = at(bg);
    return v;
  }
  if (m == c64::TextCharMode::X16Hires) return {at((color >> 4) & 15), at(color & 15)};
  const bool vic20 = m == c64::TextCharMode::VIC20 || m == c64::TextCharMode::VIC20_8x16;
  if (charIsMulticolor(m, color)) {
    // VIC-20: 00 background, 01 border, 10 char color, 11 auxiliary; C64: 01 mc1, 10 mc2, 11 char
    if (vic20) return {at(bg), at(mc1), at(color & 7), at(mc2)};
    // TED: the luminance stays, bit 3 is the multicolor flag
    if (m == c64::TextCharMode::TEDMulticolor) return {at(bg), at(mc1), at(mc2), at(color & 0x77)};
    return {at(bg), at(mc1), at(mc2), at(color & 7)};
  }
  if (m == c64::TextCharMode::TEDMulticolor) return {at(bg), at(color & 0x77)};
  if (m == c64::TextCharMode::TEDHires || m == c64::TextCharMode::TEDECM) return {at(bg), at(color & 0x7f)};
  const bool threeBits = vic20 || m == c64::TextCharMode::Multicolor;
  return {at(bg), at(threeBits ? color & 7 : color)};
}

void drawModeChar(QImage& image, int px, int py, const c64::Bytes& bitmap, c64::TextCharMode m, int color,
                  const QVector<QColor>& pal, int bg, int mc1, int mc2) {
  const c64::BitmapLayout l = charLayout(m, charIsMulticolor(m, color));
  const QVector<QColor> cols = charColors(m, color, pal, bg, mc1, mc2);
  const int pw = l.pixelWidth();
  for (int y = 0; y < l.height; ++y) {
    if (py + y < 0 || py + y >= image.height()) continue;
    auto* line = reinterpret_cast<QRgb*>(image.scanLine(py + y));
    for (int x = 0; x < l.width(); ++x) {
      const int v = c64::pixels::get(bitmap, l, x, y);
      const QRgb c = v < cols.size() ? cols[v].rgb() : qRgb(0, 0, 0);
      for (int i = 0; i < pw; ++i) {
        const int ix = px + x * pw + i;
        if (ix >= 0 && ix < image.width()) line[ix] = c;
      }
    }
  }
}

CellCanvas::CellCanvas(QWidget* parent) : QWidget(parent) {
  setObjectName("CellCanvas");
  setMouseTracking(true);
  setFocusPolicy(Qt::StrongFocus);
  setCursor(Qt::CrossCursor);
  setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
}

void CellCanvas::setImage(const QImage& image, QSize cellSize) {
  const bool resized = image.size() != m_image.size();
  m_image = image;
  m_cell = cellSize.expandedTo(QSize(1, 1));
  if (resized) updateGeometry();   // only when the grid itself changes size
  update();
}

QSize CellCanvas::gridSize() const { return {m_image.width() / m_cell.width(), m_image.height() / m_cell.height()}; }

void CellCanvas::setShowGrid(bool on) {
  m_showGrid = on;
  update();
}
void CellCanvas::setPreviewRect(const QRect& cells) {
  m_preview = cells;
  update();
}
void CellCanvas::setSelection(const QRect& cells) {
  m_selection = cells;
  update();
}
void CellCanvas::setTextCursor(const QPoint& cell) {
  m_textCursor = cell;
  update();
}

QSize CellCanvas::sizeHint() const { return m_image.size().isEmpty() ? QSize(320, 200) : m_image.size() * 2; }
QSize CellCanvas::minimumSizeHint() const { return m_image.size().isEmpty() ? QSize(8, 8) : m_image.size(); }

QRectF CellCanvas::imageRect() const {
  if (m_image.isNull()) return {};
  const double scale = std::max(1.0, std::min(double(width()) / m_image.width(), double(height()) / m_image.height()));
  const QSizeF s(m_image.width() * scale, m_image.height() * scale);
  return QRectF(QPointF((width() - s.width()) / 2, (height() - s.height()) / 2), s);
}

QPoint CellCanvas::cellAt(const QPointF& pos, bool clamp) const {
  const QRectF r = imageRect();
  if (r.isEmpty()) return {-1, -1};
  const QSize g = gridSize();
  int x = static_cast<int>(std::floor((pos.x() - r.left()) / r.width() * g.width()));
  int y = static_cast<int>(std::floor((pos.y() - r.top()) / r.height() * g.height()));
  if (clamp) return {std::clamp(x, 0, g.width() - 1), std::clamp(y, 0, g.height() - 1)};
  if (x < 0 || y < 0 || x >= g.width() || y >= g.height()) return {-1, -1};
  return {x, y};
}

QRectF CellCanvas::cellsRect(const QRect& cells) const {
  const QRectF r = imageRect();
  const QSize g = gridSize();
  if (g.isEmpty()) return {};
  const double cw = r.width() / g.width(), ch = r.height() / g.height();
  return QRectF(r.left() + cells.left() * cw, r.top() + cells.top() * ch, cells.width() * cw, cells.height() * ch);
}

QPoint CellCanvas::cellCenter(int x, int y) const { return cellsRect(QRect(x, y, 1, 1)).center().toPoint(); }

void CellCanvas::paintEvent(QPaintEvent*) {
  QPainter p(this);
  p.fillRect(rect(), QColor(30, 30, 30));
  if (m_image.isNull()) return;
  const QRectF r = imageRect();
  p.drawImage(r, m_image);
  const QSize g = gridSize();
  if (m_showGrid && !g.isEmpty()) {
    const double cw = r.width() / g.width(), ch = r.height() / g.height();
    if (cw >= 6 && ch >= 6) {
      p.setPen(QColor(255, 255, 255, 40));
      for (int x = 1; x < g.width(); ++x) p.drawLine(QPointF(r.left() + x * cw, r.top()), QPointF(r.left() + x * cw, r.bottom()));
      for (int y = 1; y < g.height(); ++y) p.drawLine(QPointF(r.left(), r.top() + y * ch), QPointF(r.right(), r.top() + y * ch));
    }
  }
  p.setBrush(Qt::NoBrush);
  if (!m_selection.isNull()) {
    p.setPen(QPen(QColor(255, 255, 255), 1, Qt::DashLine));
    p.drawRect(cellsRect(m_selection));
  }
  if (!m_preview.isNull()) {
    p.setPen(QPen(QColor(255, 200, 0), 2));
    p.drawRect(cellsRect(m_preview));
  }
  if (m_textCursor.x() >= 0) {
    p.setPen(QPen(QColor(80, 200, 255), 2));
    p.drawRect(cellsRect(QRect(m_textCursor, QSize(1, 1))));
  }
  if (m_hover.x() >= 0) {
    p.setPen(QPen(QColor(255, 255, 255, 140), 1));
    p.drawRect(cellsRect(QRect(m_hover, QSize(1, 1))));
  }
}

void CellCanvas::mousePressEvent(QMouseEvent* e) {
  const QPoint c = cellAt(e->position(), false);
  if (c.x() < 0) return;
  setFocus(Qt::MouseFocusReason);
  m_button = e->button();
  emit pressed(c, e->button());
}

void CellCanvas::mouseMoveEvent(QMouseEvent* e) {
  const QPoint hover = cellAt(e->position(), false);
  if (hover != m_hover) {
    m_hover = hover;
    update();
    emit hovered(hover);
  }
  if (m_button != Qt::NoButton && (e->buttons() & m_button)) emit dragged(cellAt(e->position(), true), e->buttons());
}

void CellCanvas::mouseReleaseEvent(QMouseEvent* e) {
  if (e->button() != m_button) return;
  m_button = Qt::NoButton;
  emit released(cellAt(e->position(), true), e->button());
}

void CellCanvas::leaveEvent(QEvent*) {
  if (m_hover.x() < 0) return;
  m_hover = {-1, -1};
  update();
  emit hovered(m_hover);
}

void CellCanvas::keyPressEvent(QKeyEvent* e) {
  e->ignore();   // the editor accepts what it uses
  emit keyTyped(e);
  if (!e->isAccepted()) QWidget::keyPressEvent(e);
}

// ======================================================================= GridScrollArea

GridScrollArea::GridScrollArea(ItemGrid* grid, QWidget* parent) : QScrollArea(parent), m_grid(grid) {
  setWidget(grid);
  setWidgetResizable(true);   // the grid follows the width; its height follows from that
  setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
  setAlignment(Qt::AlignHCenter | Qt::AlignTop);
}

int GridScrollArea::extraWidth() const { return verticalScrollBar()->sizeHint().width() + 2 * frameWidth() + 2; }

QSize GridScrollArea::sizeHint() const {
  const QSize g = m_grid->sizeHint();
  return {g.width() + extraWidth(), std::min(g.height() + 2 * frameWidth(), 600)};
}

QSize GridScrollArea::minimumSizeHint() const { return {m_grid->minimumSizeHint().width() + extraWidth(), 80}; }

// ======================================================================= EditorColumns

EditorColumns::EditorColumns(QWidget* left, QWidget* center, QWidget* right, QWidget* parent)
    : QWidget(parent), m_columns{left, center, right} {
  for (QWidget* w : m_columns) w->setParent(this);
}

void EditorColumns::setWidths(int column, int preferred, int minimum) {
  m_pref[static_cast<std::size_t>(column)] = preferred;
  m_min[static_cast<std::size_t>(column)] = minimum;
  updateGeometry();
  arrange();
}

int EditorColumns::preferred(int i) const {
  const int p = m_pref[static_cast<std::size_t>(i)];
  return std::max(p > 0 ? p : m_columns[static_cast<std::size_t>(i)]->sizeHint().width(), minimum(i));
}

int EditorColumns::minimum(int i) const {
  const int m = m_min[static_cast<std::size_t>(i)];
  if (m > 0) return m;
  QWidget* w = m_columns[static_cast<std::size_t>(i)];
  return std::max(w->minimumWidth(), w->minimumSizeHint().width());
}

QSize EditorColumns::sizeHint() const {
  int h = 0;
  for (QWidget* w : m_columns) h = std::max(h, w->sizeHint().height());
  return {preferred(0) + preferred(1) + preferred(2) + 2 * kSpacing, h};
}

QSize EditorColumns::minimumSizeHint() const {
  int h = 0;
  for (QWidget* w : m_columns) h = std::max(h, w->minimumSizeHint().height());
  return {minimum(0) + minimum(1) + minimum(2) + 2 * kSpacing, h};
}

void EditorColumns::resizeEvent(QResizeEvent*) { arrange(); }

bool EditorColumns::event(QEvent* e) {
  if (e->type() == QEvent::LayoutRequest) arrange();
  return QWidget::event(e);
}

void EditorColumns::arrange() {
  const int avail = std::max(0, width() - 2 * kSpacing);
  int w[3] = {preferred(0), preferred(1), preferred(2)};
  const int mn[3] = {minimum(0), minimum(1), minimum(2)};
  if (w[0] + w[1] + w[2] <= avail) {
    w[1] = avail - w[0] - w[2];   // extra space goes to the canvas
  } else {
    // first the side columns give up width, in proportion to what they can give
    int over = w[0] + w[1] + w[2] - avail;
    const int give0 = w[0] - mn[0], give2 = w[2] - mn[2];
    const int sides = give0 + give2;
    if (sides > 0) {
      const int take = std::min(over, sides);
      const int t0 = static_cast<int>(static_cast<long long>(take) * give0 / sides);
      w[0] -= t0;
      w[2] -= take - t0;
      over -= take;
    }
    // then the center, down to its minimum
    if (over > 0) w[1] = std::max(mn[1], w[1] - over);
  }
  int x = 0;
  for (int i = 0; i < 3; ++i) {
    m_columns[static_cast<std::size_t>(i)]->setGeometry(x, 0, w[i], height());
    x += w[i] + kSpacing;
  }
}

// ======================================================================= ToolRow

namespace {

// Left-to-right layout that wraps (after Qt's Flow Layout example). Its height depends only
// on its width.
class FlowLayout : public QLayout {
public:
  explicit FlowLayout(QWidget* parent) : QLayout(parent) {
    setContentsMargins(0, 0, 0, 0);
    setSpacing(2);
  }
  ~FlowLayout() override {
    while (QLayoutItem* item = takeAt(0)) delete item;
  }
  void addItem(QLayoutItem* item) override { m_items.append(item); }
  int count() const override { return static_cast<int>(m_items.size()); }
  QLayoutItem* itemAt(int i) const override { return m_items.value(i); }
  QLayoutItem* takeAt(int i) override { return i >= 0 && i < m_items.size() ? m_items.takeAt(i) : nullptr; }
  Qt::Orientations expandingDirections() const override { return {}; }
  bool hasHeightForWidth() const override { return true; }
  int heightForWidth(int width) const override { return arrange(QRect(0, 0, width, 0), true); }
  void setGeometry(const QRect& r) override {
    QLayout::setGeometry(r);
    arrange(r, false);
  }
  QSize sizeHint() const override { return minimumSize(); }
  QSize minimumSize() const override {
    QSize s;
    for (QLayoutItem* item : m_items) s = s.expandedTo(item->minimumSize());
    return s;
  }

private:
  int arrange(const QRect& r, bool testOnly) const {
    int x = r.x(), y = r.y(), lineHeight = 0;
    for (QLayoutItem* item : m_items) {
      const QSize hint = item->sizeHint();
      if (x + hint.width() > r.right() + 1 && lineHeight > 0) {
        x = r.x();
        y += lineHeight + spacing();
        lineHeight = 0;
      }
      if (!testOnly) item->setGeometry(QRect(QPoint(x, y), hint));
      x += hint.width() + spacing();
      lineHeight = std::max(lineHeight, hint.height());
    }
    return y + lineHeight - r.y();
  }
  QList<QLayoutItem*> m_items;
};

}  // namespace

ToolRow::ToolRow(QWidget* parent) : QWidget(parent) {
  new FlowLayout(this);
  QSizePolicy p(QSizePolicy::Preferred, QSizePolicy::Preferred);
  p.setHeightForWidth(true);
  setSizePolicy(p);
}

QAction* ToolRow::addAction(const QString& text) {
  auto* a = new QAction(text, this);
  addAction(a);
  return a;
}

void ToolRow::addAction(QAction* action) {
  auto* b = new QToolButton(this);
  b->setDefaultAction(action);
  b->setAutoRaise(true);
  b->setToolButtonStyle(Qt::ToolButtonTextOnly);
  layout()->addWidget(b);
}

void ToolRow::addWidget(QWidget* widget) {
  widget->setParent(this);
  layout()->addWidget(widget);
}

void ToolRow::addSeparator() {
  auto* line = new QFrame(this);
  line->setFrameShape(QFrame::VLine);
  line->setFrameShadow(QFrame::Sunken);
  line->setFixedSize(8, 20);
  layout()->addWidget(line);
}

QToolButton* menuButton(const QString& name, const QString& text, const QString& tip) {
  auto* b = new QToolButton;
  b->setObjectName(name);
  b->setText(text);
  b->setToolTip(tip);
  b->setAutoRaise(true);
  return b;
}

QAction* addTool(ToolRow* row, const QString& name, const QString& text, const QString& tip) {
  QAction* a = row->addAction(text);
  a->setObjectName(name);
  a->setToolTip(tip);
  return a;
}

}  // namespace gfx
