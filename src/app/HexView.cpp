// The byte editor's hex view (see HexView.hpp).

#include "HexView.hpp"

#include "CharsetEditor.hpp"
#include "MediaEditor.hpp"

#include <QApplication>
#include <QClipboard>
#include <QContextMenuEvent>
#include <QFontDatabase>
#include <QKeyEvent>
#include <QMimeData>
#include <QPainter>
#include <QScrollBar>
#include <QUndoStack>

#include <algorithm>

namespace {
const char* kRawMime = "application/octet-stream";

class ByteCommand : public QUndoCommand {
public:
  ByteCommand(HexView* view, const bytes::Change& c, const QString& text, int cursorBefore, int cursorAfter, int nibbleAfter,
              bool typing)
      : QUndoCommand(text),
        m_view(view),
        m_change(c),
        m_before(cursorBefore),
        m_after(cursorAfter),
        m_nibble(nibbleAfter),
        m_typing(typing),
        m_row(c.pos / std::max(1, view->bytesPerRow())) {}
  void redo() override {
    if (m_first) {   // already applied when pushed
      m_first = false;
      return;
    }
    m_view->buffer().redo(m_change);
    restore(m_after, m_nibble);
  }
  void undo() override {
    m_view->buffer().undo(m_change);
    restore(m_before, 0);
  }
  int id() const override { return m_typing ? 0x6865 : -1; }
  bool mergeWith(const QUndoCommand* other) override {
    const auto* o = static_cast<const ByteCommand*>(other);
    if (!o->m_typing || o->m_row != m_row) return false;   // typing in one row is one step
    if (!bytes::Buffer::merge(m_change, o->m_change)) return false;
    m_after = o->m_after;
    m_nibble = o->m_nibble;
    return true;
  }

private:
  void restore(int cursor, int nibble) {
    m_view->select(cursor, 0);
    Q_UNUSED(nibble);
    m_view->afterChange();
  }
  HexView* m_view;
  bytes::Change m_change;
  int m_before, m_after, m_nibble;
  bool m_typing;
  int m_row;
  bool m_first = true;
};
}  // namespace

HexView::HexView(QWidget* parent) : QAbstractScrollArea(parent) {
  setObjectName("HexView");
  QFont f = QFontDatabase::systemFont(QFontDatabase::FixedFont);
  f.setFamily("Menlo");
  f.setPointSize(12);
  setFont(f);
  setFocusPolicy(Qt::StrongFocus);
  viewport()->setCursor(Qt::IBeamCursor);
  const c64::Bytes rom = CharsetEditor::characterRom();
  if (rom.size() == 4096) m_rom = QByteArray(reinterpret_cast<const char*>(rom.data()), 4096);
  updateMetrics();
  connect(verticalScrollBar(), &QScrollBar::valueChanged, viewport(), qOverload<>(&QWidget::update));
  connect(horizontalScrollBar(), &QScrollBar::valueChanged, viewport(), qOverload<>(&QWidget::update));
}

void HexView::setData(const QByteArray& data) {
  m_buffer.setData(data);
  m_cursor = 0;
  m_nibble = 0;
  m_anchor = -1;
  updateMetrics();
  verticalScrollBar()->setValue(0);
  viewport()->update();
  emit cursorMoved();
}

void HexView::setBytesPerRow(int n) {
  n = n <= 8 ? 8 : n <= 16 ? 16 : 32;
  if (n == m_bpr) return;
  m_bpr = n;
  updateMetrics();
  ensureVisible(m_cursor);
  viewport()->update();
}

void HexView::setTextMode(TextMode m) {
  m_textMode = m;
  updateMetrics();
  viewport()->update();
}

void HexView::setPrgAddresses(bool on) {
  m_prg = on;
  updateMetrics();
  viewport()->update();
  emit cursorMoved();
}

quint16 HexView::loadAddress() const {
  if (m_buffer.size() < 2) return 0;
  return static_cast<quint16>(m_buffer.at(0) | m_buffer.at(1) << 8);
}

void HexView::setBaseAddress(qint64 address) {
  m_base = address;
  updateMetrics();
  viewport()->update();
}

void HexView::setFixedSize(bool on) {
  m_fixedSize = on;
  if (on) setInsertMode(false);
}

qint64 HexView::addressOf(int offset) const {
  if (m_base >= 0) return m_base + offset;
  return hasPrgHeader() ? qint64(loadAddress()) + offset - 2 : offset;
}

int HexView::offsetOfAddress(qint64 address) const {
  if (m_base >= 0) return static_cast<int>(address - m_base);
  return static_cast<int>(hasPrgHeader() ? address - loadAddress() + 2 : address);
}

QString HexView::addressText(int offset) const {
  if (m_base >= 0 || hasPrgHeader()) return "$" + QString("%1").arg(addressOf(offset) & 0xffff, 4, 16, QChar('0')).toUpper();
  return QString("%1").arg(offset, m_addrDigits, 16, QChar('0')).toUpper();
}

void HexView::updateMetrics() {
  const QFontMetrics fm(font());
  m_charWidth = fm.horizontalAdvance('0');
  if (m_lineHeight != fm.height() + 3) m_glyphs.clear();   // glyphs are cached per size anyway
  m_lineHeight = fm.height() + 3;
  m_ascent = fm.ascent() + 1;
  const int size = m_buffer.size();
  m_addrDigits = size <= 0xffff ? 4 : size <= 0xffffff ? 6 : 8;
  m_addrWidth = (hasPrgHeader() ? 6 : m_addrDigits + 1) * m_charWidth;
  updateScrollBars();
}

int HexView::rowCount() const { return m_buffer.size() / m_bpr + 1; }   // +1: the cursor after the last byte

int HexView::hexX(int col) const { return hexStart() + col * 3 * m_charWidth + (col / 8) * m_charWidth; }

int HexView::textStart() const { return hexX(m_bpr) + m_charWidth; }

int HexView::textCellWidth() const { return m_textMode == TextMode::Ascii ? m_charWidth : m_lineHeight - 2; }

int HexView::textX(int col) const { return textStart() + col * textCellWidth(); }

int HexView::contentWidth() const { return textX(m_bpr) + m_charWidth; }

int HexView::visibleRows() const { return std::max(1, viewport()->height() / m_lineHeight); }

int HexView::firstVisibleRow() const { return verticalScrollBar()->value(); }

void HexView::updateScrollBars() {
  const int rows = rowCount(), visible = visibleRows();
  verticalScrollBar()->setRange(0, std::max(0, rows - visible));
  verticalScrollBar()->setPageStep(visible);
  verticalScrollBar()->setSingleStep(1);
  horizontalScrollBar()->setRange(0, std::max(0, contentWidth() - viewport()->width()));
  horizontalScrollBar()->setPageStep(viewport()->width());
  horizontalScrollBar()->setSingleStep(m_charWidth);
}

void HexView::resizeEvent(QResizeEvent* e) {
  QAbstractScrollArea::resizeEvent(e);
  updateScrollBars();
}

QRect HexView::byteRect(int offset, Column c) const {
  const int row = offset / m_bpr, col = offset % m_bpr;
  const int y = (row - firstVisibleRow()) * m_lineHeight;
  const int dx = -horizontalScrollBar()->value();
  if (c == Column::Hex) return QRect(hexX(col) + dx, y, 2 * m_charWidth, m_lineHeight);
  return QRect(textX(col) + dx, y, textCellWidth(), m_lineHeight);
}

int HexView::offsetAt(const QPoint& pos, Column* column, int* nibble) const {
  const int row = std::max(0, firstVisibleRow() + pos.y() / m_lineHeight);
  const int x = pos.x() + horizontalScrollBar()->value();
  int col = 0, nib = 0;
  Column c = Column::Hex;
  if (x >= textStart() - m_charWidth / 2) {
    c = Column::Text;
    col = std::clamp((x - textStart()) / std::max(1, textCellWidth()), 0, m_bpr - 1);
  } else {
    col = m_bpr - 1;
    for (int i = 0; i < m_bpr; ++i)
      if (x < hexX(i) + 2 * m_charWidth + m_charWidth / 2) {
        col = i;
        break;
      }
    nib = x >= hexX(col) + m_charWidth ? 1 : 0;
  }
  if (column) *column = c;
  if (nibble) *nibble = nib;
  return std::clamp(row * m_bpr + col, 0, m_buffer.size());
}

const QImage& HexView::glyph(quint8 petscii, QRgb color) {
  const int size = m_lineHeight - 4;
  const qreal dpr = devicePixelRatioF();
  const bool lower = m_textMode == TextMode::PetsciiLower;
  const quint64 key = (quint64(lower) << 56) | (quint64(petscii) << 48) | (quint64(size) << 32) | color;
  auto it = m_glyphs.find(key);
  if (it != m_glyphs.end()) return *it;
  const int px = qRound(size * dpr);
  QImage img(px, px, QImage::Format_ARGB32_Premultiplied);
  img.fill(Qt::transparent);
  if (m_rom.size() == 4096) {
    // PETSCII -> screen code; control codes ($00-$1f, $80-$9f) as reversed @A-Z[£]^<-
    quint8 code;
    if (petscii < 0x20) code = petscii | 0x80;
    else if (petscii >= 0x80 && petscii < 0xa0) code = (petscii - 0x80) | 0x80;
    else code = PetsciiFont::screenCode(petscii);
    const int base = (lower ? 2048 : 0) + (code & 0x7f) * 8;
    const bool reverse = code & 0x80;
    for (int y = 0; y < px; ++y) {
      const quint8 bits = static_cast<quint8>(m_rom.at(base + y * 8 / px));
      auto* line = reinterpret_cast<QRgb*>(img.scanLine(y));
      for (int x = 0; x < px; ++x) {
        const bool on = (bits >> (7 - x * 8 / px)) & 1;
        if (on != reverse) line[x] = color | 0xff000000;
      }
    }
  }
  img.setDevicePixelRatio(dpr);
  return *m_glyphs.insert(key, img);
}

void HexView::paintEvent(QPaintEvent*) {
  QPainter p(viewport());
  const QPalette pal = palette();
  p.fillRect(viewport()->rect(), pal.color(QPalette::Base));
  p.setFont(font());
  const int dx = -horizontalScrollBar()->value();
  const int first = firstVisibleRow();
  const int rows = viewport()->height() / m_lineHeight + 2;
  const int size = m_buffer.size();
  const bool focused = hasFocus();
  const QColor text = pal.color(QPalette::Text);
  const QColor dim = QColor::fromRgbF(text.redF(), text.greenF(), text.blueF(), 0.45);
  const QColor modified(255, 150, 40);
  const QColor header(120, 120, 255, 60);
  QColor sel = pal.color(QPalette::Highlight);
  const QColor selOther = QColor(sel.red(), sel.green(), sel.blue(), 90);
  sel.setAlpha(focused ? 200 : 120);
  const int selStart = selectionStart(), selEnd = selStart + selectionLength();
  const int headerBytes = hasPrgHeader() ? 2 : 0;

  // column lines
  p.setPen(QColor::fromRgbF(text.redF(), text.greenF(), text.blueF(), 0.15));
  p.drawLine(hexStart() - m_charWidth / 2 + dx, 0, hexStart() - m_charWidth / 2 + dx, viewport()->height());
  p.drawLine(textStart() - m_charWidth / 2 + dx, 0, textStart() - m_charWidth / 2 + dx, viewport()->height());

  for (int r = 0; r < rows; ++r) {
    const int row = first + r;
    const int rowStart = row * m_bpr;
    if (rowStart > size) break;
    const int y = r * m_lineHeight;
    p.setPen(dim);
    p.drawText(QPoint(dx + m_charWidth / 2, y + m_ascent), addressText(rowStart));
    for (int col = 0; col < m_bpr; ++col) {
      const int i = rowStart + col;
      if (i >= size) break;
      const QRect hr(hexX(col) + dx - m_charWidth / 2, y, 3 * m_charWidth, m_lineHeight);
      const QRect tr(textX(col) + dx, y, textCellWidth(), m_lineHeight);
      if (i < headerBytes) {
        p.fillRect(hr.adjusted(0, 1, 0, -1), header);
        p.fillRect(tr.adjusted(0, 1, 0, -1), header);
      }
      if (i >= selStart && i < selEnd) {
        // a selection run joins neighbouring bytes (but not across the 8-byte gap)
        QRect h = hr;
        if (col % 8 == 7 || i + 1 >= selEnd) h.setRight(hexX(col) + dx + 2 * m_charWidth + 1);
        if (col % 8 == 0 || i == selStart) h.setLeft(hexX(col) + dx - 1);
        p.fillRect(h, m_column == Column::Hex ? sel : selOther);
        p.fillRect(tr, m_column == Column::Text ? sel : selOther);
      }
      const quint8 b = m_buffer.at(i);
      const bool mod = m_buffer.isModified(i);
      const QColor fg = (i >= selStart && i < selEnd) ? pal.color(QPalette::HighlightedText) : mod ? modified : text;
      p.setPen(fg);
      static const char* digits = "0123456789ABCDEF";
      const char hex[3] = {digits[b >> 4], digits[b & 15], 0};
      p.drawText(QPoint(hexX(col) + dx, y + m_ascent), QString::fromLatin1(hex));
      if (m_textMode == TextMode::Ascii) {
        p.setPen(b >= 0x20 && b < 0x7f ? fg : QColor(fg.red(), fg.green(), fg.blue(), 110));
        p.drawText(QPoint(textX(col) + dx, y + m_ascent), QString(bytes::asciiDisplay(b)));
      } else {
        const QImage& g = glyph(b, fg.rgb() & 0xffffff);
        p.drawImage(QPoint(textX(col) + dx + 1, y + 2), g);
      }
    }
  }

  // the cursor: a box (or a bar in insert mode) in the active column, an outline in the other
  const QRect hexCell = byteRect(m_cursor, Column::Hex), textCell = byteRect(m_cursor, Column::Text);
  QColor cur = pal.color(QPalette::Highlight).lighter(130);
  if (!focused) cur.setAlpha(140);
  p.setBrush(Qt::NoBrush);
  QRect activeRect = m_column == Column::Hex
                         ? QRect(hexCell.left() + m_nibble * m_charWidth, hexCell.top() + 1, m_charWidth, m_lineHeight - 2)
                         : textCell.adjusted(0, 1, 0, -1);
  const QRect otherRect = m_column == Column::Hex ? textCell.adjusted(0, 1, -1, -2) : hexCell.adjusted(-1, 1, 0, -2);
  if (m_insert) {
    p.fillRect(QRect(activeRect.left() - 1, activeRect.top(), 2, activeRect.height()), cur);
  } else {
    p.setPen(QPen(cur, 2));
    p.drawRect(activeRect.adjusted(0, 0, -1, -1));
  }
  p.setPen(QPen(cur, 1, Qt::DotLine));
  p.drawRect(otherRect);
}

void HexView::setColumn(Column c) {
  m_column = c;
  m_nibble = 0;
  viewport()->update();
  emit cursorMoved();
}

int HexView::selectionStart() const { return hasSelection() ? std::min(m_anchor, m_cursor) : m_cursor; }
int HexView::selectionLength() const { return hasSelection() ? std::abs(m_cursor - m_anchor) : 0; }
QByteArray HexView::selectedBytes() const { return m_buffer.data().mid(selectionStart(), selectionLength()); }

void HexView::setCursor(int offset, bool extend) { moveCursor(offset, extend); }

void HexView::moveCursor(int offset, bool extend) {
  offset = std::clamp(offset, 0, m_buffer.size());
  if (extend) {
    if (m_anchor < 0) m_anchor = m_cursor;
  } else {
    m_anchor = -1;
  }
  m_cursor = offset;
  m_nibble = 0;
  ensureVisible(m_cursor);
  viewport()->update();
  emit cursorMoved();
}

void HexView::select(int start, int length) {
  start = std::clamp(start, 0, m_buffer.size());
  length = std::clamp(length, 0, m_buffer.size() - start);
  m_anchor = length > 0 ? start : -1;
  m_cursor = start + length;
  m_nibble = 0;
  ensureVisible(length > 0 ? start : m_cursor);
  viewport()->update();
  emit cursorMoved();
}

void HexView::selectAll() { select(0, m_buffer.size()); }

void HexView::ensureVisible(int offset) {
  const int row = offset / m_bpr, first = firstVisibleRow(), visible = visibleRows();
  if (row < first) verticalScrollBar()->setValue(row);
  else if (row >= first + visible) verticalScrollBar()->setValue(row - visible + 1);
  const int x = (m_column == Column::Hex ? hexX(offset % m_bpr) : textX(offset % m_bpr));
  QScrollBar* h = horizontalScrollBar();
  if (x - m_charWidth < h->value()) h->setValue(std::max(0, x - m_charWidth * 2));
  else if (x + 3 * m_charWidth > h->value() + viewport()->width()) h->setValue(x + 3 * m_charWidth - viewport()->width());
}

void HexView::afterChange() {
  m_cursor = std::clamp(m_cursor, 0, m_buffer.size());
  if (m_anchor > m_buffer.size()) m_anchor = -1;
  updateMetrics();
  ensureVisible(m_cursor);
  viewport()->update();
  emit dataChanged();
  emit cursorMoved();
}

// ------------------------------------------------------------------ editing

void HexView::setInsertMode(bool on) {
  if (on && m_fixedSize) return;
  if (m_insert == on) return;
  m_insert = on;
  viewport()->update();
  emit insertModeChanged(on);
}

void HexView::replaceRangeAt(int pos, int removeLength, const QByteArray& insert, const QString& text, bool typing,
                             int cursorAfter, int nibbleAfter) {
  if (m_fixedSize && (removeLength != insert.size() || pos < 0 || pos + insert.size() > m_buffer.size())) return;
  const int before = m_cursor;
  const bytes::Change c = m_buffer.replace(pos, removeLength, insert);
  if (cursorAfter < 0) cursorAfter = c.pos + static_cast<int>(insert.size());
  m_anchor = -1;
  m_cursor = std::clamp(cursorAfter, 0, m_buffer.size());
  m_nibble = nibbleAfter;
  if (m_undo) m_undo->push(new ByteCommand(this, c, text, before, m_cursor, nibbleAfter, typing));
  // the command's first redo() does nothing: the change is in place
  m_nibble = nibbleAfter;
  afterChange();
}

void HexView::deleteSelection() {
  if (!hasSelection()) return;
  const int n = selectionLength();
  replaceRangeAt(selectionStart(), n, {}, n == 1 ? tr("Delete 1 byte") : tr("Delete %1 bytes").arg(n), false, selectionStart(),
                 0);
}

void HexView::fillSelection(quint8 value) {
  if (!hasSelection()) return;
  const int start = selectionStart(), n = selectionLength();
  replaceRangeAt(start, n, QByteArray(n, char(value)), tr("Fill %1 bytes with $%2").arg(n).arg(value, 2, 16, QChar('0')), false,
                 start + n, 0);
  select(start, n);
}

void HexView::pasteBytes(const QByteArray& b) {
  if (b.isEmpty()) return;
  const int pos = selectionStart();
  int remove = selectionLength();
  if (!m_insert) remove = std::max(remove, std::min<int>(static_cast<int>(b.size()), m_buffer.size() - pos));
  replaceRangeAt(pos, remove, b, tr("Paste %1 bytes").arg(b.size()), false, pos + static_cast<int>(b.size()), 0);
}

void HexView::setLoadAddress(quint16 address) {
  if (m_buffer.size() < 2 || address == loadAddress()) return;
  const int keep = m_cursor;
  QByteArray lohi;
  lohi.append(char(address & 0xff));
  lohi.append(char(address >> 8));
  replaceRangeAt(0, 2, lohi, tr("Load address $%1").arg(address, 4, 16, QChar('0')), false, keep, 0);
}

void HexView::typeHexDigit(int digit) {
  const int pos = selectionStart();
  const int sel = selectionLength();
  if (m_insert) {
    if (m_nibble == 0 || sel > 0 || pos >= m_buffer.size()) {
      replaceRangeAt(pos, sel, QByteArray(1, char(digit << 4)), tr("Typing"), true, pos, 1);
    } else {
      const quint8 old = m_buffer.at(pos);
      replaceRangeAt(pos, 1, QByteArray(1, char((old & 0xf0) | digit)), tr("Typing"), true, pos + 1, 0);
    }
    return;
  }
  if (sel > 0) m_nibble = 0;
  if (pos >= m_buffer.size()) {   // past the end: the file grows
    replaceRangeAt(pos, 0, QByteArray(1, char(digit << 4)), tr("Typing"), true, pos, 1);
    return;
  }
  const quint8 old = m_buffer.at(pos);
  if (m_nibble == 0) replaceRangeAt(pos, 1, QByteArray(1, char((digit << 4) | (old & 0x0f))), tr("Typing"), true, pos, 1);
  else replaceRangeAt(pos, 1, QByteArray(1, char((old & 0xf0) | digit)), tr("Typing"), true, pos + 1, 0);
}

void HexView::typeByte(quint8 value) {
  const int pos = selectionStart();
  const int sel = selectionLength();
  const int remove = m_insert ? sel : std::max(sel, pos < m_buffer.size() ? 1 : 0);
  replaceRangeAt(pos, remove, QByteArray(1, char(value)), tr("Typing"), true, pos + 1, 0);
}

bool HexView::typeText(const QString& t) {
  bool any = false;
  for (QChar c : t) {
    if (m_column == Column::Hex) {
      const int d = QString("0123456789abcdef").indexOf(c.toLower());
      if (d < 0) continue;
      typeHexDigit(d);
      any = true;
    } else {
      int v = -1;
      if (m_textMode == TextMode::Ascii) v = (c.unicode() >= 0x20 && c.unicode() < 0x7f) ? c.unicode() : -1;
      else v = bytes::asciiToPetscii(c);
      if (v < 0) continue;
      typeByte(static_cast<quint8>(v));
      any = true;
    }
  }
  return any;
}

// ------------------------------------------------------------------ clipboard

void HexView::copyHex() const {
  const QByteArray b = selectedBytes();
  if (b.isEmpty()) return;
  auto* mime = new QMimeData;
  mime->setText(bytes::toHex(b));
  mime->setData(kRawMime, b);
  QApplication::clipboard()->setMimeData(mime);
}

void HexView::copyKickBytes() const {
  const QByteArray b = selectedBytes();
  if (!b.isEmpty()) QApplication::clipboard()->setText(bytes::toKickBytes(b));
}

void HexView::copyRaw() const {
  const QByteArray b = selectedBytes();
  if (b.isEmpty()) return;
  auto* mime = new QMimeData;
  mime->setData(kRawMime, b);
  mime->setText(QString::fromLatin1(b));
  QApplication::clipboard()->setMimeData(mime);
}

bool HexView::paste() {
  const QMimeData* mime = QApplication::clipboard()->mimeData();
  if (!mime) return false;
  QByteArray b;
  if (mime->hasFormat(kRawMime)) {
    b = mime->data(kRawMime);
  } else if (mime->hasText()) {
    bool ok = false;
    b = bytes::parseHex(mime->text(), &ok);
    if (!ok || m_column == Column::Text) {
      // text in the text column is typed as characters
      if (m_column == Column::Text)
        b = m_textMode == TextMode::Ascii ? mime->text().toLatin1() : bytes::asciiToPetscii(mime->text());
      else if (!ok) return false;
    }
  }
  if (b.isEmpty()) return false;
  pasteBytes(b);
  return true;
}

int HexView::findNext(const bytes::Pattern& pattern, bool forward) {
  const QByteArray& d = m_buffer.data();
  int from = forward ? (hasSelection() ? selectionStart() + 1 : m_cursor) : selectionStart();
  int i = bytes::find(d, pattern, from, forward);
  if (i < 0) i = bytes::find(d, pattern, forward ? 0 : m_buffer.size(), forward);   // wrap
  if (i >= 0) select(i, static_cast<int>(pattern.bytes.size()));
  return i;
}

// ------------------------------------------------------------------ input

void HexView::keyPressEvent(QKeyEvent* e) {
  const bool shift = e->modifiers() & Qt::ShiftModifier;
  const bool cmd = e->modifiers() & Qt::ControlModifier;   // Command on macOS
  const int page = visibleRows() * m_bpr;
  // with a selection, plain left/right collapse to its start / end
  auto base = [&](bool toStart) {
    if (!shift && hasSelection()) return toStart ? selectionStart() : selectionStart() + selectionLength();
    return m_cursor;
  };
  if (e->matches(QKeySequence::SelectAll)) {
    selectAll();
    return;
  }
  if (e->matches(QKeySequence::Copy)) {
    copyHex();
    return;
  }
  if (e->matches(QKeySequence::Paste)) {
    paste();
    return;
  }
  switch (e->key()) {
    case Qt::Key_Left:
      if (!shift && hasSelection()) moveCursor(base(true), false);
      else if (m_column == Column::Hex && m_nibble == 1 && !shift) moveCursor(m_cursor, false);
      else moveCursor(m_cursor - 1, shift);
      return;
    case Qt::Key_Right:
      if (!shift && hasSelection()) moveCursor(base(false), false);
      else moveCursor(m_cursor + 1, shift);
      return;
    case Qt::Key_Up:
      moveCursor(cmd ? 0 : m_cursor - m_bpr, shift);
      return;
    case Qt::Key_Down:
      moveCursor(cmd ? m_buffer.size() : std::min(m_cursor + m_bpr, m_buffer.size()), shift);
      return;
    case Qt::Key_PageUp:
      verticalScrollBar()->setValue(firstVisibleRow() - visibleRows());
      moveCursor(m_cursor - page, shift);
      return;
    case Qt::Key_PageDown:
      verticalScrollBar()->setValue(firstVisibleRow() + visibleRows());
      moveCursor(std::min(m_cursor + page, m_buffer.size()), shift);
      return;
    case Qt::Key_Home:
      moveCursor(cmd ? 0 : m_cursor - m_cursor % m_bpr, shift);
      return;
    case Qt::Key_End:
      moveCursor(cmd ? m_buffer.size() : std::min(m_cursor - m_cursor % m_bpr + m_bpr - 1, m_buffer.size()), shift);
      return;
    case Qt::Key_Tab:
    case Qt::Key_Backtab:
      setColumn(m_column == Column::Hex ? Column::Text : Column::Hex);
      return;
    case Qt::Key_Insert:
      setInsertMode(!m_insert);
      return;
    case Qt::Key_Escape:
      if (hasSelection()) moveCursor(m_cursor, false);
      else e->ignore();
      return;
    case Qt::Key_Backspace:
      if (hasSelection() && m_insert) deleteSelection();
      else if (m_insert && m_cursor > 0) replaceRangeAt(m_cursor - 1, 1, {}, tr("Delete 1 byte"), false, m_cursor - 1, 0);
      else moveCursor(m_cursor - 1, false);
      return;
    case Qt::Key_Delete:
      if (hasSelection() && m_insert) deleteSelection();
      else if (m_insert && m_cursor < m_buffer.size()) replaceRangeAt(m_cursor, 1, {}, tr("Delete 1 byte"), false, m_cursor, 0);
      return;
    default:
      break;
  }
  if (!cmd && !e->text().isEmpty() && typeText(e->text())) return;
  QAbstractScrollArea::keyPressEvent(e);
}

void HexView::mousePressEvent(QMouseEvent* e) {
  setFocus(Qt::MouseFocusReason);
  if (e->button() != Qt::LeftButton) {
    // a right click inside the selection keeps it (for the context menu)
    const int at = offsetAt(e->position().toPoint());
    if (!(hasSelection() && at >= selectionStart() && at < selectionStart() + selectionLength())) moveCursor(at, false);
    return;
  }
  Column c;
  int nib = 0;
  const int at = offsetAt(e->position().toPoint(), &c, &nib);
  m_column = c;
  moveCursor(at, e->modifiers() & Qt::ShiftModifier);
  if (c == Column::Hex && !(e->modifiers() & Qt::ShiftModifier) && at < m_buffer.size()) m_nibble = nib;
  m_dragging = true;
  viewport()->update();
}

void HexView::mouseMoveEvent(QMouseEvent* e) {
  if (!m_dragging) return;
  const int at = offsetAt(e->position().toPoint());
  // dragging selects whole bytes: past the start byte includes the byte under the mouse
  if (m_anchor < 0) m_anchor = m_cursor;
  const int target = at >= m_anchor ? std::min(at + 1, m_buffer.size()) : at;
  if (target != m_cursor) {
    m_cursor = target;
    m_nibble = 0;
    ensureVisible(m_cursor);
    viewport()->update();
    emit cursorMoved();
  }
}

void HexView::mouseReleaseEvent(QMouseEvent*) { m_dragging = false; }

void HexView::contextMenuEvent(QContextMenuEvent* e) { emit contextMenuWanted(e->globalPos()); }

void HexView::focusInEvent(QFocusEvent* e) {
  QAbstractScrollArea::focusInEvent(e);
  viewport()->update();
}

void HexView::focusOutEvent(QFocusEvent* e) {
  QAbstractScrollArea::focusOutEvent(e);
  viewport()->update();
}
