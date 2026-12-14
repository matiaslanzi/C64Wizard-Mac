#pragma once
// The byte editor's view: offset (or C64 address) | hex bytes | PETSCII or ASCII text,
// custom painted so only the visible rows cost anything (fast on multi-MB files). Click into
// either column and type: hex digits in the hex column, characters in the text column (PETSCII
// in the C64 font, or ASCII). Overwrite by default, Insert toggles insert mode, Delete and
// Backspace remove bytes in insert mode. Shift+arrows or the mouse select. Every change is
// one undo step on the given stack (typing within one row is one step). Bytes changed since
// the last save are drawn in orange; the PRG load address bytes are marked.
// Nothing moves on hover: the layout depends only on the font, the row width and the data.

#include "ByteOps.hpp"

#include <QAbstractScrollArea>
#include <QHash>
#include <QImage>
#include <QVector>

class QUndoStack;

class HexView : public QAbstractScrollArea {
  Q_OBJECT
public:
  enum class Column { Hex, Text };
  enum class TextMode { PetsciiUpper, PetsciiLower, Ascii };

  explicit HexView(QWidget* parent = nullptr);

  void setUndoStack(QUndoStack* stack) { m_undo = stack; }
  bytes::Buffer& buffer() { return m_buffer; }
  const bytes::Buffer& buffer() const { return m_buffer; }
  void setData(const QByteArray& data);   // resets cursor, selection and marks
  QByteArray data() const { return m_buffer.data(); }

  // layout
  void setBytesPerRow(int n);   // 8, 16 or 32
  int bytesPerRow() const { return m_bpr; }
  void setTextMode(TextMode m);
  TextMode textMode() const { return m_textMode; }
  // C64 addresses from the PRG load address (bytes 0-1) instead of file offsets
  void setPrgAddresses(bool on);
  bool prgAddresses() const { return m_prg; }
  bool hasPrgHeader() const { return m_prg && m_buffer.size() >= 2; }
  quint16 loadAddress() const;
  // Addresses from a fixed start (the debugger's memory view); -1 for file offsets.
  void setBaseAddress(qint64 address);
  // Bytes are overwritten only: no inserting, deleting or growing (memory has a fixed size).
  void setFixedSize(bool on);
  bool fixedSize() const { return m_fixedSize; }
  qint64 addressOf(int offset) const;   // what the address column shows for this offset
  int offsetOfAddress(qint64 address) const;
  QString addressText(int offset) const;

  // cursor and selection
  int cursor() const { return m_cursor; }
  int nibble() const { return m_nibble; }
  Column column() const { return m_column; }
  void setColumn(Column c);
  void setCursor(int offset, bool extendSelection = false);
  void select(int start, int length);   // cursor at the end
  void selectAll();
  bool hasSelection() const { return m_anchor >= 0 && m_anchor != m_cursor; }
  int selectionStart() const;
  int selectionLength() const;
  QByteArray selectedBytes() const;
  void ensureVisible(int offset);
  int firstVisibleRow() const;
  int visibleRows() const;

  // editing (each one undo step)
  void setInsertMode(bool on);
  bool insertMode() const { return m_insert; }
  void deleteSelection();
  void fillSelection(quint8 value);
  void pasteBytes(const QByteArray& b);   // overwrite or insert at the cursor / selection
  void setLoadAddress(quint16 address);
  // typing: a hex digit in the hex column, a character in the text column
  bool typeText(const QString& text);

  // clipboard
  void copyHex() const;
  void copyKickBytes() const;
  void copyRaw() const;
  bool paste();   // raw bytes, hex text, or text typed as characters in the text column

  // find (selects the match and returns its offset, -1 if none)
  int findNext(const bytes::Pattern& p, bool forward = true);

  // geometry, for tests and the editor
  QRect byteRect(int offset, Column c) const;   // in viewport coordinates
  int offsetAt(const QPoint& viewportPos, Column* column = nullptr, int* nibble = nullptr) const;
  int contentWidth() const;
  void afterChange();   // the buffer changed (undo/redo): rescroll and repaint

signals:
  void cursorMoved();
  void dataChanged();
  void insertModeChanged(bool on);
  void contextMenuWanted(const QPoint& globalPos);

protected:
  void paintEvent(QPaintEvent*) override;
  void resizeEvent(QResizeEvent*) override;
  void keyPressEvent(QKeyEvent*) override;
  void mousePressEvent(QMouseEvent*) override;
  void mouseMoveEvent(QMouseEvent*) override;
  void mouseReleaseEvent(QMouseEvent*) override;
  void contextMenuEvent(QContextMenuEvent*) override;
  void focusInEvent(QFocusEvent*) override;
  void focusOutEvent(QFocusEvent*) override;
  bool focusNextPrevChild(bool) override { return false; }   // Tab switches columns

private:
  void replaceRangeAt(int pos, int removeLength, const QByteArray& insert, const QString& text, bool typing, int cursorAfter,
                      int nibbleAfter);
  void updateMetrics();
  void updateScrollBars();
  int rowCount() const;
  int hexX(int col) const;    // x of byte `col` in the hex column (content coordinates)
  int textX(int col) const;
  int hexStart() const { return m_addrWidth + m_charWidth; }
  int textStart() const;
  int textCellWidth() const;
  const QImage& glyph(quint8 petscii, QRgb color);
  void typeHexDigit(int digit);
  void typeByte(quint8 value);
  void moveCursor(int offset, bool extend);

  bytes::Buffer m_buffer;
  QUndoStack* m_undo = nullptr;
  int m_bpr = 16;
  TextMode m_textMode = TextMode::PetsciiUpper;
  qint64 m_base = -1;
  bool m_fixedSize = false;
  bool m_prg = false;
  bool m_insert = false;
  int m_cursor = 0;
  int m_nibble = 0;
  int m_anchor = -1;
  Column m_column = Column::Hex;
  bool m_dragging = false;

  // metrics (from the font)
  int m_charWidth = 8;
  int m_lineHeight = 16;
  int m_ascent = 12;
  int m_addrWidth = 60;
  int m_addrDigits = 4;

  QByteArray m_rom;   // the C64 character ROM (4096 bytes) or empty
  QHash<quint64, QImage> m_glyphs;   // (set, petscii, color, size) -> glyph
};
