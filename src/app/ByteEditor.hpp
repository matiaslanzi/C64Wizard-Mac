#pragma once
// The byte (hex) editor tab for any file: binaries, programs, data, or any file opened with
// Open With > Byte Editor, and files inside disk and tape images (Edit Bytes… in the media
// manager: saving writes the file back into the image as an undoable change there).
//
// Layout (nothing moves on hover):
//   top:    toolbar: bytes per row, text (PETSCII upper / lower, ASCII), insert, C64 addresses
//           (PRG) and the load address, Go to, Fill, Export
//           find bar (Cmd+F; hex bytes with ?? wildcards, text or PETSCII)
//   middle: the hex view
//   bottom: status: offset / address, selection, the byte as dec / hex / binary / signed, the
//           16-bit little-endian word

#include "DocumentEditor.hpp"
#include "HexView.hpp"

#include <functional>

class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QToolButton;

class ByteEditor : public DocumentEditor {
  Q_OBJECT
public:
  explicit ByteEditor(QWidget* parent = nullptr);

  bool loadFile(const QString& path, QString* error = nullptr) override;
  // Bytes from somewhere else (a file in a disk image): `title` names it, `writer` stores the
  // bytes on save (returns false with an error).
  void loadBytes(const QString& title, const QByteArray& data, bool prg, std::function<bool(const QByteArray&, QString*)> writer);
  bool isEmbedded() const { return static_cast<bool>(m_writer); }

  HexView* view() const { return m_view; }
  QByteArray data() const { return m_view->data(); }

  // find bar (Cmd+F, Cmd+G, Shift+Cmd+G, Return / Shift+Return, Esc)
  enum class FindMode { Hex, Text, Petscii };
  void openFind();
  void closeFind();
  bool findVisible() const;
  void setFindText(const QString& text, FindMode mode);
  bool findNext();
  bool findPrevious();
  void useSelectionForFind();
  QString findStatus() const;
  int findMatchCount() const { return m_findCount; }
  QLineEdit* findEdit() const { return m_findEdit; }

  // Go to "$c000", "49152", "0x10" (an address in PRG mode, else an offset; "+n" is always
  // an offset)
  bool goTo(const QString& where);
  void goToInteractive();   // Edit > Find > Go to… (Cmd+L)
  void fill(quint8 value) { m_view->fillSelection(value); }
  enum class ExportFormat { KickSource, Raw, Prg };
  // The selection (or the whole file without one); Prg uses loadAddress.
  bool exportBytes(const QString& path, ExportFormat format, quint16 loadAddress, QString* error = nullptr) const;
  QString statusText() const;

  // Edit menu
  void copyItem() override { m_view->copyHex(); }
  bool pasteItem() override { return m_view->paste(); }

  // dialogs, replaceable for tests
  std::function<QString(const QString& label, const QString& value)> askText;   // empty = cancel
  std::function<ExportChoice(const QString& suggested, const QString& filter)> chooseSavePath;

protected:
  std::shared_ptr<Snapshot> snapshot() const override;
  void restore(const Snapshot& s) override;
  c64::Bytes serializeProject() const override;
  void refreshAll() override;
  bool writeDocument(const QByteArray& bytes, QString* error) override;

private:
  void buildUi();
  QWidget* createToolbar();
  QWidget* createFindBar();
  void updateStatus();
  void updateToolbar();
  void runFind(bool forward);
  bytes::Pattern findPattern(bool* ok) const;
  void showContextMenu(const QPoint& globalPos);
  void exportInteractive(ExportFormat format);
  void fillInteractive();

  HexView* m_view = nullptr;
  QComboBox* m_rowWidth = nullptr;
  QComboBox* m_textMode = nullptr;
  QToolButton* m_insert = nullptr;
  QCheckBox* m_prg = nullptr;
  QLineEdit* m_load = nullptr;
  QWidget* m_findBar = nullptr;
  QLineEdit* m_findEdit = nullptr;
  QComboBox* m_findMode = nullptr;
  QLabel* m_findLabel = nullptr;
  QLabel* m_status = nullptr;
  int m_findCount = 0;
  std::function<bool(const QByteArray&, QString*)> m_writer;
};
