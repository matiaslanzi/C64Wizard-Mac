#pragma once
// Editor for maps (*.mapproject): tiles built from characters, and maps built from
// tiles. "Edit map" paints the selected tile into the map; "Edit tile" paints characters into
// the selected tile. See CellEditor for the tools and the layout.

#include "CellEditor.hpp"

class QButtonGroup;
class QComboBox;
class QLineEdit;
class QSpinBox;

class MapEditor : public CellEditor {
  Q_OBJECT
public:
  enum class Target { Map, Tile };

  explicit MapEditor(QWidget* parent = nullptr);

  bool loadFile(const QString& path, QString* error = nullptr) override;
  const c64::MapProject& project() const { return m_project; }

  Target target() const { return m_target; }
  void setTarget(Target t);
  int currentTile() const { return m_tile; }
  void setCurrentTile(int index);
  void setCurrentMap(int index);

  void addTile();
  void duplicateTile();
  void renameTile(int index, const QString& name);   // one undo step; nothing if unchanged
  void deleteTile();
  void resizeTile(int width, int height);   // the current tile; one undo step
  void addMap();
  void deleteMap();
  void resizeMap(int width, int height);

  int gridWidth() const override;
  int gridHeight() const override;
  std::vector<std::uint32_t> gridCells() const override;
  QSize cellPixels() const override;

  bool exportKickAsm(const QString& path, QString* error = nullptr);
  bool exportMapRaw(const QString& path, QString* error = nullptr);     // one byte per tile, row by row
  bool exportTilesRaw(const QString& path, QString* error = nullptr);   // tile by tile, the chars then the colors
  bool exportCharset(const QString& path, QString* error = nullptr);
  bool exportPng(const QString& path, QString* error = nullptr);        // the whole map

  gfx::ItemGrid* tileGrid() const { return m_tileGrid; }
  QComboBox* mapCombo() const { return m_maps; }
  QSpinBox* mapWidthSpin() const { return m_mapWidth; }
  QSpinBox* mapHeightSpin() const { return m_mapHeight; }
  QSpinBox* tileWidthSpin() const { return m_tileWidth; }

protected:
  std::shared_ptr<Snapshot> snapshot() const override;
  void restore(const Snapshot& s) override;
  c64::Bytes serializeProject() const override;
  void writeExportTarget(const QString& path, QString* error) override;
  void setGridCells(const std::vector<std::uint32_t>& cells) override;
  std::uint32_t penValue() const override;
  std::uint32_t emptyValue() const override;
  void pick(std::uint32_t value) override;
  bool cellsAreCharacters() const override { return m_target == Target::Tile; }
  QImage renderGrid() const override;
  QString cellDescription(QPoint cell) const override;
  QString penDescription() const override;
  QString mimeType() const override;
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
  QImage tileImage(int index) const;
  void showExportMenu();
  void showImportMenu();
  void showCharsetMenu();
  c64::TileMap* map();
  const c64::TileMap* map() const;
  c64::MapTile* tile();
  const c64::MapTile* tile() const;

  c64::MapProject m_project;
  Target m_target = Target::Map;
  int m_tile = 0;
  int m_map = 0;
  gfx::ItemGrid* m_tileGrid = nullptr;
  QLineEdit* m_tileName = nullptr;
  QButtonGroup* m_targetGroup = nullptr;
  QComboBox* m_maps = nullptr;
  QSpinBox* m_mapWidth = nullptr;
  QSpinBox* m_mapHeight = nullptr;
  QSpinBox* m_tileWidth = nullptr;
  QSpinBox* m_tileHeight = nullptr;
};
