#pragma once
// Editor for character screens (*.charscreen): screens painted with the characters
// of the charset inside the file. See CellEditor for the tools and the layout.

#include "CellEditor.hpp"

class QSpinBox;
class QComboBox;

class CharScreenEditor : public CellEditor {
  Q_OBJECT
public:
  explicit CharScreenEditor(QWidget* parent = nullptr);

  bool loadFile(const QString& path, QString* error = nullptr) override;
  const c64::CharScreenProject& project() const { return m_project; }

  int currentScreen() const { return m_screen; }
  void setCurrentScreen(int index);
  void addScreen();
  void deleteScreen();
  void resizeScreen(int width, int height);   // one undo step

  // grid
  int gridWidth() const override;
  int gridHeight() const override;
  std::vector<std::uint32_t> gridCells() const override;

  // exports / imports (current screen)
  bool exportKickAsm(const QString& path, bool withCharset, QString* error = nullptr);
  bool exportRaw(const QString& path, QString* error = nullptr);       // screen RAM, then color RAM
  bool exportCharset(const QString& path, QString* error = nullptr);   // 2048 bytes
  bool exportPng(const QString& path, QString* error = nullptr);
  // The current screen as a GIF, or every screen as a frame of a looping one.
  bool exportGif(const QString& path, bool allScreens, int delayMs = 500, QString* error = nullptr);
  bool importScreenRaw(const QString& path, QString* error = nullptr); // screen RAM (+ color RAM)

  QSpinBox* widthSpin() const { return m_width; }
  QSpinBox* heightSpin() const { return m_height; }
  QComboBox* screenCombo() const { return m_screens; }

protected:
  std::shared_ptr<Snapshot> snapshot() const override;
  void restore(const Snapshot& s) override;
  c64::Bytes serializeProject() const override;
  void writeExportTarget(const QString& path, QString* error) override;
  void setGridCells(const std::vector<std::uint32_t>& cells) override;
  QString mimeType() const override { return "application/x-c64wizard-screen-cells"; }
  c64::CharsetProject& charsetRef() override { return m_project.charset; }
  const c64::CharsetProject& charsetRef() const override { return m_project.charset; }
  int colorRef(int which) const override;
  void setColorRef(int which, int color) override;
  bool multicolorRef() const override;
  void setMulticolorRef(bool on) override;
  c64::TextMode textModeRef() const override;
  void setTextModeRef(c64::TextMode mode) override;
  QVector<c64::TextMode> editableModes() const override;
  void onRefresh() override;

private:
  void showExportMenu();
  void showImportMenu();
  void showCharsetMenu();
  c64::CharScreen& screen() { return m_project.screens[static_cast<std::size_t>(m_screen)]; }
  const c64::CharScreen& screen() const { return m_project.screens[static_cast<std::size_t>(m_screen)]; }

  c64::CharScreenProject m_project;
  int m_screen = 0;
  QComboBox* m_screens = nullptr;
  QSpinBox* m_width = nullptr;
  QSpinBox* m_height = nullptr;
};
