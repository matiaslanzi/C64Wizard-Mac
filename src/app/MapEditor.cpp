// The map editor (see MapEditor.hpp).

#include "MapEditor.hpp"

#include <QButtonGroup>
#include <QComboBox>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QPainter>
#include <QPushButton>
#include <QSpinBox>
#include <QToolButton>
#include <QVBoxLayout>

namespace {

struct MapSnapshot : DocumentEditor::Snapshot {
  c64::MapProject project;
  int tile = 0;
  int map = 0;
};

QByteArray toQByteArray(const c64::Bytes& b) {
  return QByteArray(reinterpret_cast<const char*>(b.data()), static_cast<qsizetype>(b.size()));
}

QString labelPrefix(const QString& path) {
  QString base = QFileInfo(path).completeBaseName();
  for (QChar& c : base)
    if (!c.isLetterOrNumber()) c = '_';
  if (base.isEmpty() || base.at(0).isDigit()) base.prepend("map_");
  return base;
}

QToolButton* toolButton(const QString& name, const QString& text, const QString& tip, bool checkable = false) {
  auto* b = new QToolButton;
  b->setObjectName(name);
  b->setText(text);
  b->setToolTip(tip);
  b->setAutoRaise(true);
  b->setCheckable(checkable);
  return b;
}

c64::MapTile blankTile(int w, int h, const std::string& name) {
  c64::MapTile t;
  t.name = name;
  t.width = w;
  t.height = h;
  t.chars.assign(static_cast<std::size_t>(w * h), c64::MapTileChar{32, 1});
  return t;
}

}  // namespace

MapEditor::MapEditor(QWidget* parent) : CellEditor(parent) {
  setObjectName("MapEditor");
  // what the canvas edits
  m_targetGroup = new QButtonGroup(this);
  auto* editMap = toolButton("buttonEditMap", tr("Edit map"), tr("Paint the selected tile into the map"), true);
  auto* editTile = toolButton("buttonEditTile", tr("Edit tile"), tr("Paint characters into the selected tile"), true);
  m_targetGroup->addButton(editMap, 0);
  m_targetGroup->addButton(editTile, 1);
  editMap->setChecked(true);
  connect(m_targetGroup, &QButtonGroup::idToggled, this, [this](int id, bool on) {
    if (on) setTarget(id == 0 ? Target::Map : Target::Tile);
  });
  m_actions->addWidget(editMap);
  m_actions->addWidget(editTile);
  m_actions->addSeparator();
  auto* exportButton = toolButton("buttonExport", tr("Export…"), tr("Export the map and its tiles"));
  connect(exportButton, &QToolButton::clicked, this, &MapEditor::showExportMenu);
  m_actions->addWidget(exportButton);
  auto* importButton = toolButton("buttonImport", tr("Import…"), tr("Import a charset"));
  connect(importButton, &QToolButton::clicked, this, &MapEditor::showImportMenu);
  m_actions->addWidget(importButton);
  auto* charsetButton = toolButton("buttonLoadRom", tr("Load ROM Charset…"),
                                   tr("Use the project machine's own characters (read from VICE, © Commodore)"));
  connect(charsetButton, &QToolButton::clicked, this, &MapEditor::showCharsetMenu);
  m_actions->addWidget(charsetButton);

  // left column: the tiles, above the characters
  auto* tiles = new QWidget;
  auto* tl = new QVBoxLayout(tiles);
  tl->setContentsMargins(0, 0, 0, 0);
  tl->addWidget(new QLabel(tr("Tiles (right click on the map picks one up):")));
  tl->itemAt(0)->widget()->setProperty("wordWrap", true);
  m_tileGrid = new gfx::ItemGrid;
  m_tileGrid->setObjectName("TilePicker");
  auto* tileScroll = new gfx::GridScrollArea(m_tileGrid, tiles);
  tl->addWidget(tileScroll, 1);
  connect(m_tileGrid, &gfx::ItemGrid::currentChanged, this, &MapEditor::setCurrentTile);
  auto* buttons = new QHBoxLayout;
  const struct {
    const char* name;
    QString text;
    void (MapEditor::*fn)();
  } tileButtons[] = {{"buttonAddTile", tr("Add"), &MapEditor::addTile},
                     {"buttonDuplicateTile", tr("Duplicate"), &MapEditor::duplicateTile},
                     {"buttonDeleteTile", tr("Delete"), &MapEditor::deleteTile}};
  for (const auto& b : tileButtons) {
    auto* pb = new QPushButton(b.text);
    pb->setObjectName(b.name);
    auto fn = b.fn;
    connect(pb, &QPushButton::clicked, this, [this, fn] { (this->*fn)(); });
    buttons->addWidget(pb);
  }
  tl->addLayout(buttons);
  m_tileName = new QLineEdit;
  m_tileName->setObjectName("tileName");
  m_tileName->setPlaceholderText(tr("Tile name"));
  m_tileName->setToolTip(tr("The selected tile's name (kept in the map project; the source export labels it)"));
  connect(m_tileName, &QLineEdit::editingFinished, this, [this] { renameTile(m_tile, m_tileName->text()); });
  tl->addWidget(m_tileName);
  m_leftColumn->insertWidget(0, tiles, 1);

  // right column: maps, map size, tile size
  auto* box = new QWidget;
  auto* grid = new QGridLayout(box);
  grid->setContentsMargins(0, 8, 0, 0);
  grid->addWidget(new QLabel(tr("Map:")), 0, 0);
  m_maps = new QComboBox;
  m_maps->setObjectName("comboMap");
  grid->addWidget(m_maps, 0, 1, 1, 2);
  connect(m_maps, &QComboBox::currentIndexChanged, this, [this](int i) {
    if (i >= 0 && i != m_map) setCurrentMap(i);
  });
  auto* add = new QPushButton(tr("Add"));
  add->setObjectName("buttonAddMap");
  connect(add, &QPushButton::clicked, this, &MapEditor::addMap);
  auto* del = new QPushButton(tr("Delete"));
  del->setObjectName("buttonDeleteMap");
  connect(del, &QPushButton::clicked, this, &MapEditor::deleteMap);
  grid->addWidget(add, 1, 1);
  grid->addWidget(del, 1, 2);
  auto spin = [](const char* name, const QString& suffix) {
    auto* s = new QSpinBox;
    s->setObjectName(name);
    s->setRange(1, 1024);
    s->setSuffix(suffix);
    return s;
  };
  grid->addWidget(new QLabel(tr("Map size:")), 2, 0);
  m_mapWidth = spin("spinMapWidth", tr(" wide"));
  m_mapHeight = spin("spinMapHeight", tr(" high"));
  grid->addWidget(m_mapWidth, 2, 1);
  grid->addWidget(m_mapHeight, 2, 2);
  auto* applyMap = new QPushButton(tr("Apply map size"));
  applyMap->setObjectName("buttonApplyMapSize");
  connect(applyMap, &QPushButton::clicked, this, [this] { resizeMap(m_mapWidth->value(), m_mapHeight->value()); });
  grid->addWidget(applyMap, 3, 1, 1, 2);
  grid->addWidget(new QLabel(tr("Tile size:")), 4, 0);
  m_tileWidth = spin("spinTileWidth", tr(" wide"));
  m_tileHeight = spin("spinTileHeight", tr(" high"));
  m_tileWidth->setMaximum(64);
  m_tileHeight->setMaximum(64);
  grid->addWidget(m_tileWidth, 4, 1);
  grid->addWidget(m_tileHeight, 4, 2);
  auto* applyTile = new QPushButton(tr("Apply tile size"));
  applyTile->setObjectName("buttonApplyTileSize");
  connect(applyTile, &QPushButton::clicked, this, [this] { resizeTile(m_tileWidth->value(), m_tileHeight->value()); });
  grid->addWidget(applyTile, 5, 1, 1, 2);
  m_rightColumn->addWidget(box);
  m_rightColumn->addStretch(1);
}

bool MapEditor::loadFile(const QString& path, QString* error) {
  setFilePath(QFileInfo(path).absoluteFilePath());
  QFile f(path);
  if (f.exists()) {
    if (!f.open(QIODevice::ReadOnly)) {
      if (error) *error = tr("Could not read %1").arg(path);
      return false;
    }
    const QByteArray raw = f.readAll();
    std::string err;
    auto p = c64::MapProject::parse(c64::Bytes(raw.begin(), raw.end()), &err);
    if (!p) {
      if (error) *error = tr("%1 is not a map project file: %2").arg(path, QString::fromStdString(err));
      return false;
    }
    m_project = std::move(*p);
  } else {
    m_project = c64::MapProject{};
    m_project.tiles.push_back(blankTile(2, 2, "Tile 0"));
    c64::TileMap m;
    m.name = "Map 0";
    m.width = 20;
    m.height = 12;
    m.tiles.assign(static_cast<std::size_t>(m.width * m.height), 0);
    m_project.maps.push_back(m);
  }
  if (m_project.charset.chars.size() < 256) m_project.charset.chars.resize(256, c64::CharsetChar{c64::Bytes(8, 0), 1, 0, {}});
  fillEmptyCharsetFromRom();
  m_tile = 0;
  m_map = 0;
  setSelectedColor(1);
  resetUndo();
  refreshAll();
  return true;
}

// ---------------------------------------------------------------------- tiles and maps

c64::TileMap* MapEditor::map() {
  return m_map < static_cast<int>(m_project.maps.size()) ? &m_project.maps[static_cast<std::size_t>(m_map)] : nullptr;
}
const c64::TileMap* MapEditor::map() const {
  return m_map < static_cast<int>(m_project.maps.size()) ? &m_project.maps[static_cast<std::size_t>(m_map)] : nullptr;
}
c64::MapTile* MapEditor::tile() {
  return m_tile < static_cast<int>(m_project.tiles.size()) ? &m_project.tiles[static_cast<std::size_t>(m_tile)] : nullptr;
}
const c64::MapTile* MapEditor::tile() const {
  return m_tile < static_cast<int>(m_project.tiles.size()) ? &m_project.tiles[static_cast<std::size_t>(m_tile)] : nullptr;
}

void MapEditor::setTarget(Target t) {
  m_target = t;
  m_targetGroup->button(t == Target::Map ? 0 : 1)->setChecked(true);
  setSelection({});
  if (t == Target::Map && tool() == Tool::Text) setTool(Tool::Draw);
  refreshAll();
}

void MapEditor::setCurrentTile(int index) {
  if (index < 0 || index >= static_cast<int>(m_project.tiles.size()) || index == m_tile) return;
  m_tile = index;
  m_tileGrid->setCurrent(index);
  if (m_target == Target::Tile) setSelection({});
  refreshAll();
}

void MapEditor::setCurrentMap(int index) {
  if (index < 0 || index >= static_cast<int>(m_project.maps.size())) return;
  m_map = index;
  setSelection({});
  refreshAll();
}

void MapEditor::addTile() {
  modify(tr("Add tile"), [this] {
    const int w = tile() ? tile()->width : 2, h = tile() ? tile()->height : 2;
    m_project.tiles.push_back(blankTile(w, h, tr("Tile %1").arg(m_project.tiles.size()).toStdString()));
    m_tile = static_cast<int>(m_project.tiles.size()) - 1;
  });
}

void MapEditor::renameTile(int index, const QString& name) {
  if (index < 0 || index >= static_cast<int>(m_project.tiles.size())) return;
  const std::string n = name.trimmed().toStdString();
  if (m_project.tiles[static_cast<std::size_t>(index)].name == n) return;
  modify(tr("Rename tile"), [this, index, n] { m_project.tiles[static_cast<std::size_t>(index)].name = n; });
}

void MapEditor::duplicateTile() {
  if (!tile()) return;
  modify(tr("Duplicate tile"), [this] {
    c64::MapTile copy = *tile();
    copy.name += " copy";
    m_project.tiles.insert(m_project.tiles.begin() + m_tile + 1, copy);
    // maps keep showing the same tiles
    for (auto& m : m_project.maps)
      for (auto& t : m.tiles)
        if (t > m_tile) ++t;
    ++m_tile;
  });
}

void MapEditor::deleteTile() {
  if (m_project.tiles.size() <= 1) {
    emit message(tr("A map project keeps at least one tile"));
    return;
  }
  modify(tr("Delete tile"), [this] {
    m_project.tiles.erase(m_project.tiles.begin() + m_tile);
    for (auto& m : m_project.maps)
      for (auto& t : m.tiles)
        if (t == m_tile) t = 0;
        else if (t > m_tile) --t;
    m_tile = std::min(m_tile, static_cast<int>(m_project.tiles.size()) - 1);
  });
}

void MapEditor::resizeTile(int width, int height) {
  if (!tile() || (width == tile()->width && height == tile()->height)) return;
  modify(tr("Resize tile"), [this, width, height] {
    c64::MapTile& t = *tile();
    t.chars = c64::cells::resized(t.chars, t.width, t.height, width, height, c64::MapTileChar{32, 1});
    t.width = width;
    t.height = height;
  });
}

void MapEditor::addMap() {
  modify(tr("Add map"), [this] {
    c64::TileMap m;
    m.name = tr("Map %1").arg(m_project.maps.size()).toStdString();
    m.width = map() ? map()->width : 20;
    m.height = map() ? map()->height : 12;
    m.tiles.assign(static_cast<std::size_t>(m.width * m.height), 0);
    m_project.maps.push_back(m);
    m_map = static_cast<int>(m_project.maps.size()) - 1;
  });
}

void MapEditor::deleteMap() {
  if (m_project.maps.size() <= 1) {
    emit message(tr("A map project keeps at least one map"));
    return;
  }
  modify(tr("Delete map"), [this] {
    m_project.maps.erase(m_project.maps.begin() + m_map);
    m_map = std::min(m_map, static_cast<int>(m_project.maps.size()) - 1);
  });
}

void MapEditor::resizeMap(int width, int height) {
  if (!map() || (width == map()->width && height == map()->height)) return;
  modify(tr("Resize map"), [this, width, height] {
    c64::TileMap& m = *map();
    m.tiles = c64::cells::resized(m.tiles, m.width, m.height, width, height, 0);
    m.width = width;
    m.height = height;
  });
  setSelection({});
}

// ---------------------------------------------------------------------- the grid

int MapEditor::gridWidth() const {
  if (m_target == Target::Map) return map() ? map()->width : 1;
  return tile() ? tile()->width : 1;
}

int MapEditor::gridHeight() const {
  if (m_target == Target::Map) return map() ? map()->height : 1;
  return tile() ? tile()->height : 1;
}

std::vector<std::uint32_t> MapEditor::gridCells() const {
  std::vector<std::uint32_t> out;
  if (m_target == Target::Map) {
    if (map())
      for (auto t : map()->tiles) out.push_back(static_cast<std::uint32_t>(std::max(0, t)));
  } else if (tile()) {
    for (const auto& c : tile()->chars) out.push_back(c64::makeCell(c.character, c.color));
  }
  return out;
}

void MapEditor::setGridCells(const std::vector<std::uint32_t>& cells) {
  if (m_target == Target::Map) {
    if (!map() || cells.size() != map()->tiles.size()) return;
    for (std::size_t i = 0; i < cells.size(); ++i) map()->tiles[i] = static_cast<std::int32_t>(cells[i]);
  } else {
    if (!tile() || cells.size() != tile()->chars.size()) return;
    for (std::size_t i = 0; i < cells.size(); ++i)
      tile()->chars[i] = c64::MapTileChar{static_cast<std::uint8_t>(c64::cellChar(cells[i])),
                                          static_cast<std::uint8_t>(c64::cellColor(cells[i]))};
  }
}

QSize MapEditor::cellPixels() const {
  if (m_target == Target::Tile) return {8, 8};
  int tw = 1, th = 1;
  c64::mapTileSize(m_project, tw, th);
  return {tw * 8, th * 8};
}

std::uint32_t MapEditor::penValue() const {
  return m_target == Target::Map ? static_cast<std::uint32_t>(m_tile) : CellEditor::penValue();
}

std::uint32_t MapEditor::emptyValue() const { return m_target == Target::Map ? 0u : CellEditor::emptyValue(); }

void MapEditor::pick(std::uint32_t value) {
  if (m_target == Target::Map) setCurrentTile(static_cast<int>(value));
  else CellEditor::pick(value);
}

QString MapEditor::mimeType() const {
  return m_target == Target::Map ? "application/x-c64wizard-map-tiles" : "application/x-c64wizard-tile-cells";
}

QString MapEditor::cellDescription(QPoint cell) const {
  if (m_target == Target::Tile) return CellEditor::cellDescription(cell);
  const auto c = gridCells();
  const std::size_t i = static_cast<std::size_t>(cell.y() * gridWidth() + cell.x());
  return i < c.size() ? tr("tile %1").arg(c[i]) : QString();
}

QString MapEditor::penDescription() const {
  if (m_target == Target::Tile || m_tile < 0 || m_tile >= static_cast<int>(m_project.tiles.size()))
    return CellEditor::penDescription();
  const QString name = QString::fromStdString(m_project.tiles[static_cast<std::size_t>(m_tile)].name);
  return name.isEmpty() ? tr("tile %1").arg(m_tile) : tr("tile %1 (%2)").arg(m_tile).arg(name);
}

QImage MapEditor::tileImage(int index) const {
  if (index < 0 || index >= static_cast<int>(m_project.tiles.size())) return {};
  const auto& t = m_project.tiles[static_cast<std::size_t>(index)];
  std::vector<std::uint32_t> cells;
  for (const auto& c : t.chars) cells.push_back(c64::makeCell(c.character, c.color));
  return renderCells(cells, t.width, t.height);
}

QImage MapEditor::renderGrid() const {
  if (m_target == Target::Tile) return CellEditor::renderGrid();
  int w = 0, h = 0;
  const auto cells = c64::mapCells(m_project, static_cast<std::size_t>(m_map), w, h);
  return renderCells(cells, w, h);
}

// ---------------------------------------------------------------------- colors and mode

int MapEditor::colorRef(int which) const {
  switch (which) {
    case 1:
      return m_project.multicolor1;
    case 2:
      return m_project.multicolor2;
    case 3:
      return m_project.bgColor4;
    default:
      return m_project.background;
  }
}

void MapEditor::setColorRef(int which, int color) {
  switch (which) {
    case 1:
      m_project.multicolor1 = m_project.charset.colors.multicolor1 = color;
      break;
    case 2:
      m_project.multicolor2 = m_project.charset.colors.multicolor2 = color;
      break;
    case 3:
      m_project.bgColor4 = m_project.charset.colors.bgColor4 = color;
      break;
    default:
      m_project.background = m_project.charset.colors.background = color;
      break;
  }
}

bool MapEditor::multicolorRef() const { return m_project.mode == c64::TextMode::C64Multicolor; }

void MapEditor::setMulticolorRef(bool on) {
  m_project.mode = on ? c64::TextMode::C64Multicolor : c64::TextMode::C64Hires;
  m_project.charset.mode = on ? c64::TextCharMode::Multicolor : c64::TextCharMode::Hires;
}

c64::TextMode MapEditor::textModeRef() const { return m_project.mode; }

QVector<c64::TextMode> MapEditor::editableModes() const {
  using M = c64::TextMode;
  // as the screen editor: the machines VICE emulates (the PET uses C64 hires with its own ROM)
  return {M::C64Hires, M::C64Multicolor, M::C64ECM, M::VIC20_8x8,     M::VIC20_8x16,
          M::TEDHires, M::TEDMulticolor, M::TEDECM, M::C128VDC_80x25, M::CBM7x0_80x25};
}

void MapEditor::setTextModeRef(c64::TextMode mode) {
  m_project.mode = mode;
  m_project.charset.mode = c64::charModeForTextMode(mode);
  // the characters need as many bytes as the mode draws (8x16 on the VIC-20)
  const std::size_t bytes = static_cast<std::size_t>(c64::charBytesForMode(m_project.charset.mode));
  for (auto& ch : m_project.charset.chars)
    if (ch.data.size() < bytes) ch.data.resize(bytes, 0);
}

void MapEditor::onRefresh() {
  m_tile = std::clamp(m_tile, 0, std::max(0, static_cast<int>(m_project.tiles.size()) - 1));
  QVector<QImage> images;
  int tw = 1, th = 1;
  c64::mapTileSize(m_project, tw, th);
  for (int i = 0; i < static_cast<int>(m_project.tiles.size()); ++i) {
    // every thumbnail the same size (the largest tile), smaller tiles at the top left
    const QSize cp = cellPixels();   // 8x16 on the VIC-20's tall characters
    QImage img(tw * cp.width(), th * cp.height(), QImage::Format_RGB32);
    img.fill(QColor(20, 20, 20));
    QPainter p(&img);
    p.drawImage(0, 0, tileImage(i));
    p.end();
    images.push_back(img);
  }
  m_tileGrid->setItems(images, 4, 2);
  m_tileGrid->setCurrent(m_tile);
  {
    const QSignalBlocker block(m_tileName);
    const bool has = m_tile < static_cast<int>(m_project.tiles.size());
    m_tileName->setText(has ? QString::fromStdString(m_project.tiles[static_cast<std::size_t>(m_tile)].name) : QString());
    m_tileName->setEnabled(has && !readOnly());
  }
  {
    const QSignalBlocker block(m_maps);
    m_maps->clear();
    for (std::size_t i = 0; i < m_project.maps.size(); ++i) {
      const auto& m = m_project.maps[i];
      m_maps->addItem(QString("%1: %2 (%3x%4)").arg(i).arg(QString::fromStdString(m.name)).arg(m.width).arg(m.height));
    }
    m_maps->setCurrentIndex(m_map);
  }
  if (map()) {
    m_mapWidth->setValue(map()->width);
    m_mapHeight->setValue(map()->height);
  }
  if (tile()) {
    m_tileWidth->setValue(tile()->width);
    m_tileHeight->setValue(tile()->height);
  }
  action("toolText")->setEnabled(m_target == Target::Tile);
}

// ---------------------------------------------------------------------- snapshots, export

std::shared_ptr<DocumentEditor::Snapshot> MapEditor::snapshot() const {
  auto s = std::make_shared<MapSnapshot>();
  s->project = m_project;
  s->tile = m_tile;
  s->map = m_map;
  return s;
}

void MapEditor::restore(const Snapshot& s) {
  const auto& ms = static_cast<const MapSnapshot&>(s);
  m_project = ms.project;
  m_tile = ms.tile;
  m_map = std::clamp(ms.map, 0, std::max(0, static_cast<int>(m_project.maps.size()) - 1));
}

c64::Bytes MapEditor::serializeProject() const { return m_project.serialize(); }

bool MapEditor::exportKickAsm(const QString& path, QString* error) {
  return writeFileBytes(path,
                        QByteArray::fromStdString(
                            c64::mapKickAsm(m_project, static_cast<std::size_t>(m_map), labelPrefix(path).toStdString())),
                        error);
}

bool MapEditor::exportMapRaw(const QString& path, QString* error) {
  return writeFileBytes(path, toQByteArray(m_project.mapData(static_cast<std::size_t>(m_map))), error);
}

bool MapEditor::exportTilesRaw(const QString& path, QString* error) {
  return writeFileBytes(path, toQByteArray(m_project.tileData()), error);
}

bool MapEditor::exportCharset(const QString& path, QString* error) {
  return writeFileBytes(path, toQByteArray(m_project.charset.bitmapData(0, static_cast<int>(m_project.charset.chars.size()))),
                        error);
}

bool MapEditor::exportPng(const QString& path, QString* error) {
  int w = 0, h = 0;
  const auto cells = c64::mapCells(m_project, static_cast<std::size_t>(m_map), w, h);
  if (!renderCells(cells, w, h).save(path, "PNG")) {
    if (error) *error = tr("Could not write %1").arg(path);
    return false;
  }
  return true;
}

void MapEditor::writeExportTarget(const QString& path, QString* error) {
  const QString ext = QFileInfo(path).suffix().toLower();
  if (ext == "asm" || ext == "s" || ext == "inc") exportKickAsm(path, error);
  else if (ext == "png") exportPng(path, error);
  else exportMapRaw(path, error);
}

void MapEditor::showExportMenu() {
  QMenu menu(this);
  const QString base = QFileInfo(filePath()).absolutePath() + "/" + QFileInfo(filePath()).completeBaseName();
  auto run = [this](const QString& suggested, const QString& filter, auto fn) {
    const ExportChoice choice = askExportFile(tr("Export"), suggested, filter);
    const QString path = choice.path;
    if (path.isEmpty()) return;
    QString e;
    if (!fn(path, &e)) {
      QMessageBox::warning(this, tr("Export"), e);
      return;
    }
    emit message(tr("Exported %1").arg(path));
    includeExported(choice, {path});
  };
  menu.addAction(tr("Kick Assembler source (map and tiles)…"), this, [=, this] {
    run(base + ".asm", tr("Assembler source (*.asm)"), [this](const QString& p, QString* e) { return exportKickAsm(p, e); });
  });
  menu.addAction(tr("Raw map (a byte per tile)…"), this, [=, this] {
    run(base + "-map.bin", tr("Binary (*.bin)"), [this](const QString& p, QString* e) { return exportMapRaw(p, e); });
  });
  menu.addAction(tr("Raw tiles…"), this, [=, this] {
    run(base + "-tiles.bin", tr("Binary (*.bin)"), [this](const QString& p, QString* e) { return exportTilesRaw(p, e); });
  });
  menu.addAction(tr("Raw charset (2048 bytes)…"), this, [=, this] {
    run(base + "-charset.bin", tr("Binary (*.bin)"), [this](const QString& p, QString* e) { return exportCharset(p, e); });
  });
  menu.addAction(tr("PNG image of the map…"), this, [=, this] {
    run(base + ".png", tr("PNG image (*.png)"), [this](const QString& p, QString* e) { return exportPng(p, e); });
  });
  menu.exec(gfx::menuPosition(sender()));
}

void MapEditor::showImportMenu() {
  QMenu menu(this);
  menu.addAction(tr("Charset from a charset project or raw file…"), this, [this] {
    const QString path = QFileDialog::getOpenFileName(this, tr("Import Charset"), QFileInfo(filePath()).absolutePath(),
                                                      tr("Charsets (*.charsetproject *.bin *.chr *.64c);;All files (*)"));
    QString e;
    if (!path.isEmpty() && !importCharset(path, &e)) QMessageBox::warning(this, tr("Import Charset"), e);
  });
  menu.exec(gfx::menuPosition(sender()));
}

void MapEditor::showCharsetMenu() {
  QMenu menu(this);
  auto load = [this](bool lower) {
    if (!loadRomCharset(lower)) QMessageBox::warning(this, tr("Load ROM Charset"), tr("No character ROM could be read."));
  };
  menu.addAction(tr("Uppercase / graphics"), this, [=] { load(false); });
  menu.addAction(tr("Lowercase / uppercase"), this, [=] { load(true); });
  menu.exec(gfx::menuPosition(sender()));
}
