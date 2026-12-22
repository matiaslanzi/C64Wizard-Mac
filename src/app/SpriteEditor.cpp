// The sprite editor (see SpriteEditor.hpp).

#include "SpriteEditor.hpp"

#include <QAction>
#include <QCheckBox>
#include <QComboBox>
#include <QSignalBlocker>
#include <QDataStream>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QMenu>
#include <QMessageBox>
#include <QPainter>
#include <QPushButton>
#include <QSpinBox>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

namespace {

struct SpriteSnapshot : GraphicsEditor::Snapshot {
  c64::SpriteProject project;
  int current = 0;
};

bool readFileBytes(const QString& path, c64::Bytes& out) {
  QFile f(path);
  if (!f.open(QIODevice::ReadOnly)) return false;
  const QByteArray b = f.readAll();
  out.assign(b.begin(), b.end());
  return true;
}

QByteArray toQByteArray(const c64::Bytes& b) {
  return QByteArray(reinterpret_cast<const char*>(b.data()), static_cast<qsizetype>(b.size()));
}

}  // namespace

SpriteEditor::SpriteEditor(QWidget* parent) : GraphicsEditor(parent) {
  setObjectName("SpriteEditor");

  // ---- left: list operations
  auto* listButtons = new QHBoxLayout;
  const struct {
    const char* name;
    QString text;
    QString tip;
    void (SpriteEditor::*fn)();
  } buttons[] = {
      {"buttonAddSprite", tr("Add"), tr("Add an empty sprite at the end"), &SpriteEditor::addSprite},
      {"buttonDuplicateSprite", tr("Duplicate"), tr("Insert a copy of this sprite after it"), &SpriteEditor::duplicateSprite},
      {"buttonDeleteSprite", tr("Delete"), tr("Delete this sprite"), &SpriteEditor::deleteSprite},
  };
  for (const auto& b : buttons) {
    auto* btn = new QPushButton(b.text);
    btn->setObjectName(b.name);
    btn->setToolTip(b.tip);
    connect(btn, &QPushButton::clicked, this, b.fn);
    listButtons->addWidget(btn);
  }
  m_leftColumn->insertWidget(0, new QLabel(tr("Sprites (drag to reorder):")));
  m_leftColumn->addLayout(listButtons);
  itemGrid()->setReorderable(true);
  connect(itemGrid(), &gfx::ItemGrid::itemMoved, this, &SpriteEditor::moveSprite);

  // ---- toolbar: import/export
  auto* exportButton = new QToolButton(this);
  exportButton->setObjectName("buttonExport");
  exportButton->setText(tr("Export…"));
  exportButton->setToolTip(tr("Export all sprites as Kick Assembler source, raw binary or a PNG sheet"));
  connect(exportButton, &QToolButton::clicked, this, &SpriteEditor::showExportMenu);
  m_toolbar->addWidget(exportButton);
  QAction* import = m_toolbar->addAction(tr("Import…"));
  import->setObjectName("actionImport");
  import->setToolTip(tr("Import raw sprite data (as Export writes it: C64 64 bytes per sprite) at the selected sprite"));
  connect(import, &QAction::triggered, this, &SpriteEditor::showImport);
  m_multicolor = new QCheckBox(tr("Multicolor"), this);
  m_multicolor->setObjectName("checkMulticolor");
  m_multicolor->setToolTip(tr("Multicolor sprites have 12x21 double-wide pixels in up to 3 colors"));
  // toggled, not clicked: keyboard and accessibility toggles must work too (no-op if unchanged)
  connect(m_multicolor, &QCheckBox::toggled, this, &SpriteEditor::setMulticolor);
  // above the colors, always visible (the slots below depend on it)
  m_mode = new QComboBox(this);
  m_mode->setObjectName("comboSpriteMode");
  m_mode->setToolTip(tr("Sprite mode of the whole set: the machine, the size and the colors"));
  // the C64's sprites only (VIC-20 has none); MEGA65 and X16 sets open read-only
  m_mode->addItem(QString::fromStdString(c64::sprites::projectModeName(0)), 0);
  connect(m_mode, &QComboBox::currentIndexChanged, this, [this](int i) { setProjectMode(m_mode->itemData(i).toInt()); });
  auto* modeRow = new QHBoxLayout;
  modeRow->addWidget(new QLabel(tr("Mode:")));
  modeRow->addWidget(m_mode, 1);
  m_rightColumn->insertLayout(0, modeRow);
  m_rightColumn->insertWidget(1, m_multicolor);

  // ---- right: previews and animation
  auto* previewBox = new QGroupBox(tr("Preview"), this);
  auto* pl = new QHBoxLayout(previewBox);
  m_preview1x = new QLabel(previewBox);
  m_preview1x->setObjectName("preview1x");
  m_preview1x->setToolTip(tr("Real size"));
  m_preview2x = new QLabel(previewBox);
  m_preview2x->setObjectName("preview2x");
  m_preview2x->setToolTip(tr("Expanded in X and Y, as with $d017/$d01d"));
  pl->addWidget(m_preview1x, 0, Qt::AlignTop);
  pl->addWidget(m_preview2x, 0, Qt::AlignTop);
  pl->addStretch();
  m_rightColumn->addWidget(previewBox);

  auto* animBox = new QGroupBox(tr("Animation"), this);
  auto* al = new QFormLayout(animBox);
  m_animFrom = new QSpinBox(animBox);
  m_animFrom->setObjectName("spinAnimFrom");
  m_animTo = new QSpinBox(animBox);
  m_animTo->setObjectName("spinAnimTo");
  m_animDelay = new QSpinBox(animBox);
  m_animDelay->setObjectName("spinAnimDelay");
  m_animDelay->setRange(20, 2000);
  m_animDelay->setSingleStep(10);
  m_animDelay->setValue(150);
  m_animDelay->setSuffix(tr(" ms per frame"));
  m_animPlay = new QPushButton(tr("Play"), animBox);
  m_animPlay->setObjectName("buttonAnimPlay");
  m_animPlay->setCheckable(true);
  m_animLabel = new QLabel(animBox);
  m_animLabel->setObjectName("animationPreview");
  m_animLabel->setMinimumSize(24 * 4 + 4, 21 * 4 + 4);
  m_animLabel->setAlignment(Qt::AlignCenter);
  al->addRow(tr("From sprite"), m_animFrom);
  al->addRow(tr("To sprite"), m_animTo);
  al->addRow(tr("Speed"), m_animDelay);
  al->addRow(m_animPlay, m_animLabel);
  m_rightColumn->addWidget(animBox);
  buildLayersPanel();
  m_rightColumn->addStretch();

  m_animTimer = new QTimer(this);
  connect(m_animDelay, &QSpinBox::valueChanged, m_animTimer, [this](int ms) { m_animTimer->setInterval(ms); });
  connect(m_animPlay, &QPushButton::toggled, this, [this](bool on) {
    m_animPlay->setText(on ? tr("Stop") : tr("Play"));
    m_animFrame = 0;
    if (on) m_animTimer->start(m_animDelay->value());
    else m_animTimer->stop();
    updatePreview();
  });
  connect(m_animTimer, &QTimer::timeout, this, [this] {
    ++m_animFrame;
    updatePreview();
  });
}

bool SpriteEditor::isAnimating() const { return m_animTimer->isActive(); }

bool SpriteEditor::loadFile(const QString& path, QString* error) {
  setFilePath(QFileInfo(path).absoluteFilePath());
  if (!QFileInfo::exists(path)) {
    m_project = c64::SpriteProject::createDefault();
    m_project.name = QFileInfo(path).completeBaseName().toStdString();
  } else {
    c64::Bytes bytes;
    if (!readFileBytes(path, bytes)) {
      if (error) *error = tr("Could not read %1").arg(path);
      return false;
    }
    std::string why;
    auto p = c64::SpriteProject::parse(bytes, &why);
    if (!p) {
      if (error) *error = tr("%1 is not a sprite project: %2").arg(path, QString::fromStdString(why));
      return false;
    }
    m_project = std::move(*p);
  }
  if (m_project.sprites.empty()) m_project.sprites.push_back({});
  if (readOnly())
    emit message(
        tr("%1 has %2 sprites, which C64Wizard can't edit (it supports only machines VICE emulates). It "
           "opens read-only; its data is kept unchanged.")
            .arg(QFileInfo(path).fileName(), QString::fromStdString(c64::sprites::projectModeName(m_project.projectMode))));
  setCurrentIndexRaw(0);
  syncCount();
  m_layer = 0;
  m_layerEntry = -1;
  m_layersToggle->setChecked(!m_project.layers.empty());
  refreshAll();
  resetUndo();
  return true;
}

c64::Bytes SpriteEditor::itemData(int index) const {
  if (index < 0 || index >= itemCount()) return {};
  return m_project.sprites[static_cast<std::size_t>(index)].data;
}

c64::BitmapLayout SpriteEditor::itemLayout(int index) const {
  if (index < 0 || index >= itemCount()) return c64::sprites::layout(c64::Sprite{});
  return c64::sprites::layout(m_project.sprites[static_cast<std::size_t>(index)]);
}

bool SpriteEditor::directColor(int index) const { return index >= 0 && index < itemCount() && itemLayout(index).packed(); }

QVector<QColor> SpriteEditor::paletteColors() const {
  const int pm = m_project.projectMode;
  const int n = c64::sprites::colors(pm);
  if (pm != 0)   // the MEGA65 and X16 sets carry their palette
    for (const auto& p : m_project.palettes)
      if (static_cast<int>(p.colors.size()) >= n) return gfx::toColors(p).mid(0, n);
  QVector<QColor> v = gfx::toColors(c64::sprites::defaultPalette(pm)).mid(0, n);
  while (v.size() < n) v.push_back(Qt::black);
  return v;
}

int SpriteEditor::maxSlotColor(int pixelValue) const {
  const int last = static_cast<int>(paletteColors().size()) - 1;
  if (directColor(currentItem()) && pixelValue != 0) return std::min(last, itemLayout(currentItem()).maxValue());
  return last;
}

std::shared_ptr<GraphicsEditor::Snapshot> SpriteEditor::snapshot() const {
  auto s = std::make_shared<SpriteSnapshot>();
  s->project = m_project;
  s->current = currentItem();
  return s;
}

void SpriteEditor::restore(const Snapshot& s) {
  const auto& ss = static_cast<const SpriteSnapshot&>(s);
  m_project = ss.project;
  setCurrentIndexRaw(ss.current);
}

void SpriteEditor::setItemDataRaw(int index, const c64::Bytes& data) {
  if (index < 0 || index >= itemCount()) return;
  c64::Bytes d = data;
  d.resize(itemLayout(index).byteCount(), 0);   // only the pixels; the pad bytes exist in exports
  m_project.sprites[static_cast<std::size_t>(index)].data = d;
}

QVector<QColor> SpriteEditor::itemColors(int index) const {
  const int color = index >= 0 && index < itemCount() ? m_project.sprites[static_cast<std::size_t>(index)].color : 1;
  const QVector<QColor> pal = paletteColors();
  auto at = [&pal](int i) { return i >= 0 && i < pal.size() ? pal[i] : QColor(Qt::black); };
  if (directColor(index)) {
    QVector<QColor> v = pal;
    if (!v.isEmpty()) v[0] = at(m_project.background);   // transparent: shown in the background color
    return v;
  }
  if (itemLayout(index).multicolor)
    return {at(m_project.background), at(m_project.multicolor1), at(color), at(m_project.multicolor2)};
  return {at(m_project.background), at(color)};
}

QVector<gfx::ColorSlots::Slot> SpriteEditor::slotsFor(int index) const {
  const int color = index >= 0 && index < itemCount() ? m_project.sprites[static_cast<std::size_t>(index)].color : 1;
  if (directColor(index))
    return {{tr("Background"), 0, m_project.background}, {tr("Color %1").arg(directPen()), directPen(), directPen()}};
  if (itemLayout(index).multicolor)
    return {{tr("Background"), 0, m_project.background},
            {tr("Multicolor 1"), 1, m_project.multicolor1},
            {tr("Sprite color"), 2, color},
            {tr("Multicolor 2"), 3, m_project.multicolor2}};
  return {{tr("Background"), 0, m_project.background}, {tr("Sprite color"), 1, color}};
}

void SpriteEditor::setSlotColor(int pixelValue, int color) {
  const bool mc = itemLayout(currentItem()).multicolor;
  if (pixelValue == 0) m_project.background = color;
  else if (directColor(currentItem())) return;
  else if (mc && pixelValue == 1) m_project.multicolor1 = color;
  else if (mc && pixelValue == 3) m_project.multicolor2 = color;
  else m_project.sprites[static_cast<std::size_t>(currentItem())].color = color;
}

QString SpriteEditor::itemName(int index) const { return tr("Sprite %1 of %2").arg(index).arg(itemCount()); }

QString SpriteEditor::extraStatus(int index) const {
  const c64::BitmapLayout l = itemLayout(index);
  if (l.packed())
    return tr("%1, pen color %2")
        .arg(QString::fromStdString(c64::sprites::projectModeName(m_project.projectMode)))
        .arg(directPen());
  return l.multicolor ? tr("multicolor (%1x%2)").arg(l.width()).arg(l.height) : tr("hires (%1x%2)").arg(l.width()).arg(l.height);
}

QByteArray SpriteEditor::encodeItem(int index) const {
  const auto& s = m_project.sprites[static_cast<std::size_t>(index)];
  QByteArray b;
  QDataStream out(&b, QIODevice::WriteOnly);
  out << qint32(s.mode) << qint32(s.color) << toQByteArray(s.data);
  return b;
}

bool SpriteEditor::decodeItem(int index, const QByteArray& bytes) {
  QDataStream in(bytes);
  qint32 mode = 0, color = 0;
  QByteArray data;
  in >> mode >> color >> data;
  auto& s = m_project.sprites[static_cast<std::size_t>(index)];
  if (in.status() != QDataStream::Ok || c64::sprites::projectModeOf(mode) != m_project.projectMode) return false;
  c64::Sprite n = s;
  n.mode = mode;
  const auto size = c64::sprites::layout(n).byteCount();
  if (static_cast<std::size_t>(data.size()) < size) return false;
  s = n;
  s.color = color & 255;
  s.data.assign(data.begin(), data.begin() + static_cast<qsizetype>(size));
  return true;
}

void SpriteEditor::syncCount() {
  m_project.totalSprites = static_cast<std::int32_t>(m_project.sprites.size());
  const int last = std::max(0, itemCount() - 1);
  m_animFrom->setRange(0, last);
  m_animTo->setRange(0, last);
}

void SpriteEditor::onCurrentItemChanged() {
  {
    const QSignalBlocker block(m_mode);
    while (m_mode->count() > 1) m_mode->removeItem(1);
    if (m_project.projectMode != 0)
      m_mode->addItem(QString::fromStdString(c64::sprites::projectModeName(m_project.projectMode)), m_project.projectMode);
    m_mode->setCurrentIndex(m_mode->findData(m_project.projectMode));
  }
  m_mode->setEnabled(!readOnly());
  m_multicolor->setEnabled(c64::sprites::supportsMulticolor(m_project.projectMode));
  {
    const QSignalBlocker block(m_multicolor);
    m_multicolor->setChecked(itemLayout(currentItem()).multicolor);
  }
  syncCount();
  updatePreview();
  updateLayers();
}

void SpriteEditor::updatePreview() {
  const QImage img = itemImage(currentItem());
  m_preview1x->setPixmap(QPixmap::fromImage(img));
  m_preview2x->setPixmap(QPixmap::fromImage(img.scaled(img.size() * 2)));
  int frame = currentItem();
  if (isAnimating()) {
    const int from = std::min(m_animFrom->value(), m_animTo->value());
    const int to = std::max(m_animFrom->value(), m_animTo->value());
    frame = from + m_animFrame % (to - from + 1);
  }
  const QImage f = itemImage(frame);
  const int zoom = std::max(1, 4 * 24 / std::max(24, std::max(f.width(), f.height())));
  m_animLabel->setPixmap(QPixmap::fromImage(f.scaled(f.size() * zoom)));
}

void SpriteEditor::addSprite() {
  if (itemCount() >= 256) {
    emit message(tr("A sprite set holds at most 256 sprites"));
    return;
  }
  modify(tr("Add sprite"), [this] {
    c64::Sprite s;
    s.color = itemCount() > 0 ? m_project.sprites[static_cast<std::size_t>(currentItem())].color : 1;
    s.mode = itemCount() > 0 ? m_project.sprites[static_cast<std::size_t>(currentItem())].mode
                             : c64::sprites::spriteModeFor(m_project.projectMode, false);
    const c64::BitmapLayout l = c64::sprites::layout(s);
    s.width = l.widthBits;
    s.height = l.height;
    s.data.assign(l.byteCount(), 0);
    m_project.sprites.push_back(s);
    syncCount();
    setCurrentIndexRaw(itemCount() - 1);
  });
}

void SpriteEditor::duplicateSprite() {
  if (itemCount() >= 256) {
    emit message(tr("A sprite set holds at most 256 sprites"));
    return;
  }
  const int i = currentItem();
  modify(tr("Duplicate sprite"), [this, i] {
    m_project.sprites.insert(m_project.sprites.begin() + i + 1, m_project.sprites[static_cast<std::size_t>(i)]);
    syncCount();
    setCurrentIndexRaw(i + 1);
  });
}

void SpriteEditor::deleteSprite() {
  if (itemCount() <= 1) {
    emit message(tr("A sprite set needs at least one sprite"));
    return;
  }
  const int i = currentItem();
  modify(tr("Delete sprite"), [this, i] {
    m_project.sprites.erase(m_project.sprites.begin() + i);
    syncCount();
    setCurrentIndexRaw(std::min(i, itemCount() - 1));
  });
}

void SpriteEditor::moveSprite(int from, int to) {
  if (from < 0 || to < 0 || from >= itemCount() || to >= itemCount() || from == to) return;
  modify(tr("Move sprite"), [this, from, to] {
    c64::Sprite s = m_project.sprites[static_cast<std::size_t>(from)];
    m_project.sprites.erase(m_project.sprites.begin() + from);
    m_project.sprites.insert(m_project.sprites.begin() + to, s);
    setCurrentIndexRaw(to);
  });
}

void SpriteEditor::setMulticolor(bool on) {
  const int i = currentItem();
  if (itemLayout(i).multicolor == on || !c64::sprites::supportsMulticolor(m_project.projectMode)) return;
  // the bitmap stays as it is: the same bytes read as bit pairs, as on the real VIC-II
  modify(on ? tr("Multicolor") : tr("Hires"), [this, i, on] {
    m_project.sprites[static_cast<std::size_t>(i)].mode = c64::sprites::spriteModeFor(m_project.projectMode, on);
  });
}

void SpriteEditor::setProjectMode(int projectMode) {
  if (projectMode == m_project.projectMode || projectMode < 0 || projectMode >= c64::sprites::kProjectModes) return;
  modify(tr("Sprite mode %1").arg(QString::fromStdString(c64::sprites::projectModeName(projectMode))), [this, projectMode] {
    const int before = m_project.projectMode;
    c64::sprites::setProjectMode(m_project, projectMode);
    // a set that changes machine gets that machine's palette in front (the old ones stay)
    if (projectMode != 0 && c64::sprites::defaultPalette(before).name != c64::sprites::defaultPalette(projectMode).name)
      m_project.palettes.insert(m_project.palettes.begin(), c64::sprites::defaultPalette(projectMode));
  });
  emit message(tr("The sprites are now %1").arg(QString::fromStdString(c64::sprites::projectModeName(projectMode))));
}

// ---------------------------------------------------------------------- export / import

bool SpriteEditor::exportKickAsm(const QString& path, QString* error) {
  const std::string label = "sprite";
  std::string src = "// Sprites from " + QFileInfo(filePath()).fileName().toStdString() + ", exported by C64Wizard\n" +
                    (m_project.projectMode <= 2
                         ? std::string("// Put them at a 64-byte boundary; pointer = address / 64.\n")
                         : std::string("// Copy them to VRAM at a 32-byte boundary; VERA's address = VRAM address / 32.\n")) +
                    c64::spritesKickAsm(m_project, 0, itemCount(), label);
  return writeFileBytes(path, QByteArray::fromStdString(src), error);
}

bool SpriteEditor::exportRaw(const QString& path, QString* error) {
  return writeFileBytes(path, toQByteArray(m_project.spriteData(0, itemCount())), error);
}

bool SpriteEditor::exportGif(const QString& path, int scale, QString* error) {
  const int from = std::min(m_animFrom->value(), m_animTo->value());
  const int to = std::max(m_animFrom->value(), m_animTo->value());
  QList<QImage> frames;
  const QColor bg = paletteColors().value(m_project.background, Qt::black);
  for (int i = from; i <= to && i < itemCount(); ++i) {
    QImage f(itemImage(i).size(), QImage::Format_RGB32);
    f.fill(bg);
    QPainter p(&f);
    p.drawImage(0, 0, itemImage(i));
    p.end();
    frames << f;
  }
  return gfx::writeGif(path, frames, {m_animDelay->value()}, scale, error);
}

bool SpriteEditor::exportPng(const QString& path, QString* error) {
  constexpr int kColumns = 8;
  const int rows = (itemCount() + kColumns - 1) / kColumns;
  const c64::BitmapLayout l = itemLayout(0);
  QImage sheet(kColumns * l.widthBits, rows * l.height, QImage::Format_ARGB32);
  sheet.fill(paletteColors().value(m_project.background, Qt::black));
  QPainter p(&sheet);
  for (int i = 0; i < itemCount(); ++i) p.drawImage((i % kColumns) * l.widthBits, (i / kColumns) * l.height, itemImage(i));
  p.end();
  if (!sheet.save(path, "PNG")) {
    if (error) *error = tr("Could not write %1").arg(path);
    return false;
  }
  return true;
}

int SpriteEditor::importRaw(const QString& path, QString* error) {
  c64::Bytes raw;
  if (!readFileBytes(path, raw) || raw.empty()) {
    if (error) *error = tr("Could not read %1").arg(path);
    return 0;
  }
  const int at = currentItem();
  const int room = 256 - at;
  const int stride = c64::sprites::stride(m_project.projectMode);
  if (static_cast<int>(raw.size()) > room * stride) raw.resize(static_cast<std::size_t>(room * stride));
  int n = 0;
  modify(tr("Import sprites"), [&] {
    n = c64::importRawSprites(m_project, raw, at);
    syncCount();
  });
  return n;
}

QString SpriteEditor::exportTarget() const {
  if (m_project.exportFilename.empty()) return {};
  return QFileInfo(filePath()).dir().filePath(QString::fromStdString(m_project.exportFilename));
}

void SpriteEditor::writeExportTarget(const QString& path, QString* error) {
  const QString suffix = QFileInfo(path).suffix().toLower();
  if (suffix == "asm" || suffix == "s" || suffix == "inc") exportKickAsm(path, error);
  else if (suffix == "png") exportPng(path, error);
  else exportRaw(path, error);
}

void SpriteEditor::showExportMenu() {
  QMenu menu(this);
  const QString dir = QFileInfo(filePath()).absolutePath();
  const QString base = QFileInfo(filePath()).completeBaseName();
  auto run = [this, dir](const QString& title, const QString& name, const QString& filter, auto fn) {
    const QString suggested = QDir(dir).filePath(name);
    const ExportChoice choice = askExportFile(title, suggested, filter, true);
    const QString path = choice.path;
    if (path.isEmpty()) return;
    QString error;
    if (!(this->*fn)(path, &error)) {
      QMessageBox::warning(this, title, error);
      return;
    }
    emit message(tr("Exported %1 sprites to %2").arg(itemCount()).arg(path));
    includeExported(choice, {path});
    if (choice.everySave && !isExportTarget(path))
      modify(tr("Set export file"),
             [this, path] { m_project.exportFilename = QFileInfo(filePath()).dir().relativeFilePath(path).toStdString(); });
    else if (!choice.everySave && path == suggested && isExportTarget(path))   // the checkbox was on
      modify(tr("Clear export file"), [this] { m_project.exportFilename.clear(); });
  };
  menu.addAction(tr("Kick Assembler source (.asm)…"), this, [=] {
    run(tr("Export as Kick Assembler source"), base + "_sprites.asm", tr("Assembler source (*.asm)"),
        &SpriteEditor::exportKickAsm);
  });
  menu.addAction(tr("Raw binary (%1 bytes per sprite)…").arg(c64::sprites::stride(m_project.projectMode)), this,
                 [=] { run(tr("Export as raw binary"), base + ".bin", tr("Binary (*.bin *.spr)"), &SpriteEditor::exportRaw); });
  menu.addAction(tr("PNG sheet…"), this,
                 [=] { run(tr("Export as PNG"), base + ".png", tr("PNG image (*.png)"), &SpriteEditor::exportPng); });
  menu.addAction(tr("Animated GIF (sprites %1 to %2)…").arg(m_animFrom->value()).arg(m_animTo->value()), this, [=, this] {
    const QString path = QFileDialog::getSaveFileName(this, tr("Export Animation as GIF"), QDir(dir).filePath(base + ".gif"),
                                                      tr("GIF image (*.gif)"));
    if (path.isEmpty()) return;
    QString error;
    if (!exportGif(path, 4, &error)) QMessageBox::warning(this, tr("Export Animation as GIF"), error);
    else emit message(tr("Exported the animation to %1").arg(path));
  });
  if (!m_project.layers.empty())
    menu.addAction(tr("Animated GIF of the layers…"), this, [=, this] {
      const QString path = QFileDialog::getSaveFileName(this, tr("Export Layers as GIF"),
                                                        QDir(dir).filePath(base + "-layers.gif"), tr("GIF image (*.gif)"));
      if (path.isEmpty()) return;
      QString error;
      if (!exportLayersGif(path, 2, &error)) QMessageBox::warning(this, tr("Export Layers as GIF"), error);
      else emit message(tr("Exported the layers to %1").arg(path));
    });
  if (!m_project.exportFilename.empty())
    menu.addAction(tr("Stop exporting on save (%1)").arg(QString::fromStdString(m_project.exportFilename)), this,
                   [this] { modify(tr("Clear export file"), [this] { m_project.exportFilename.clear(); }); });
  menu.exec(gfx::menuPosition(sender()));
}

void SpriteEditor::showImport() {
  const QString path = QFileDialog::getOpenFileName(this, tr("Import Sprites"), QFileInfo(filePath()).absolutePath(),
                                                    tr("Raw sprite data (*.bin *.spr *.raw);;All files (*)"));
  if (path.isEmpty()) return;
  QString error;
  const int n = importRaw(path, &error);
  if (n == 0) QMessageBox::warning(this, tr("Import Sprites"), error);
  else emit message(tr("Imported %1 sprites from %2 at sprite %3").arg(n).arg(path).arg(currentItem()));
}
