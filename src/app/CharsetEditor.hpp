#pragma once
// Editor for character sets (*.charsetproject). Modes:
// - C64 hires / multicolor: in multicolor mode a char with color 8-15 is multicolor (in color
//   0-7), a char with color 0-7 stays hires, as on the VIC-II;
// - VIC-20 8x8 and 8x16: the same rule, with background, border (multicolor 1), char color
//   (0-7) and auxiliary (multicolor 2) and the VIC-20 palette;
// - MEGA65 hires (256 colors), full color (FCM: 8x8, a palette index per byte) and nibble
//   color (NCM: 16x8, 4 bits per pixel, even pixels in the low nibble);
// - Commander X16 hires: a color byte per char, background in the high nibble.
// Other modes (ECM, TED, VDC, NES) are shown as hires and kept.

#include "GraphicsEditor.hpp"

#include "c64core/Graphics.hpp"

class QCheckBox;
class QComboBox;

class CharsetEditor : public GraphicsEditor {
  Q_OBJECT
public:
  bool readOnly() const override { return !modeSupported(); }
  explicit CharsetEditor(QWidget* parent = nullptr);

  bool loadFile(const QString& path, QString* error = nullptr) override;
  const c64::CharsetProject& project() const { return m_project; }

  int itemCount() const override { return static_cast<int>(m_project.chars.size()); }
  c64::Bytes itemData(int index) const override;
  c64::BitmapLayout itemLayout(int index) const override;
  bool isMulticolorChar(int index) const;

  void setMode(c64::TextCharMode mode);      // one undo step; converts pixels between formats
  void setCharMulticolor(bool on);           // current char: C64 multicolor and VIC-20 modes
  static bool modeEditable(c64::TextCharMode mode);

  // The C64 character ROM (4096 bytes: upper case/graphics, then lower case). No ROM ships with
  // C64Wizard: it is C64W_CHARGEN, else the file set in Preferences > General, else the installed
  // VICE's. Empty if none is found.
  static QString characterRomPath();
  static c64::Bytes characterRom();
  // A machine's 256 characters (256 * charBytes bytes: the ROM's rows, cut or padded with empty
  // ones): from the installed VICE's ROM for machines other than the C64, else (or when VICE
  // has none) the C64's. `source` says where they came from.
  static c64::Bytes machineCharacters(c64::MachineType machine, const std::string& model, bool lowercase,
                                      QString* source = nullptr, int charBytes = 8);   // empty if it cannot be read
  static QString characterRomName();      // for messages
  static QString viceCharacterRomPath();  // the installed VICE's C64 character ROM, or empty
  // 256 characters of `from` bytes each as 256 of `to` bytes (rows cut, or empty rows added)
  static c64::Bytes resizeCharacters(const c64::Bytes& chars, int from, int to);
  bool loadRomCharset(bool lowercase, QString* error = nullptr);

  bool exportKickAsm(const QString& path, QString* error = nullptr);
  bool exportRaw(const QString& path, QString* error = nullptr);
  bool exportPng(const QString& path, QString* error = nullptr);
  int importRaw(const QString& path, QString* error = nullptr);   // at the current char

  QString exportTarget() const override;
  QComboBox* modeCombo() const { return m_mode; }
  QCheckBox* charMulticolorCheck() const { return m_charMulticolor; }

protected:
  std::shared_ptr<Snapshot> snapshot() const override;
  void restore(const Snapshot& s) override;
  void setItemDataRaw(int index, const c64::Bytes& data) override;
  QVector<QColor> itemColors(int index) const override;
  QVector<QColor> paletteColors() const override;
  bool directColor(int index) const override;
  QVector<gfx::ColorSlots::Slot> slotsFor(int index) const override;
  void setSlotColor(int pixelValue, int color) override;
  int maxSlotColor(int pixelValue) const override;
  QString itemName(int index) const override;
  QString mimeType() const override { return "application/x-c64wizard-char"; }
  QByteArray encodeItem(int index) const override;
  bool decodeItem(int index, const QByteArray& bytes) override;
  c64::Bytes serializeProject() const override { return m_project.serialize(); }
  QString extraStatus(int index) const override;
  void onCurrentItemChanged() override;
  void writeExportTarget(const QString& path, QString* error) override;
  int gridColumns() const override { return 16; }
  int gridScale() const override { return 2; }

private:
  bool modeSupported() const;
  int charColorSlotValue(int index) const;   // pixel value painted in the char color
  void showExportMenu();
  void showImport();
  void showRomMenu();

  c64::CharsetProject m_project;
  QComboBox* m_mode = nullptr;
  QCheckBox* m_charMulticolor = nullptr;
};
