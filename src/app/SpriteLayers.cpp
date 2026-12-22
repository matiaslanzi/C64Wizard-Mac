// Sprite layers of the sprite editor: arrangements of sprites (position, color, expansion)
// over a background. Each layer can be a frame of a GIF.

#include "SpriteEditor.hpp"

#include <QCheckBox>
#include <QComboBox>
#include <QEvent>
#include <QFormLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QToolButton>
#include <QVBoxLayout>

namespace {
constexpr int kPreviewScale = 2;
}

void SpriteEditor::buildLayersPanel() {
  auto* box = new QGroupBox(tr("Layers"), this);
  box->setObjectName("layersBox");
  box->setToolTip(
      tr("Arrange sprites over a background to see them together. The first sprite in the list is in "
         "front, like sprite 0. Drag them in the picture to move them."));
  auto* outer = new QVBoxLayout(box);
  // folded away until it's wanted (a set that has layers opens with it shown)
  m_layersToggle = new QToolButton(box);
  m_layersToggle->setObjectName("buttonShowLayers");
  m_layersToggle->setText(tr("Show Layers"));
  m_layersToggle->setCheckable(true);
  m_layersToggle->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
  m_layersToggle->setArrowType(Qt::RightArrow);
  outer->addWidget(m_layersToggle);
  m_layersBody = new QWidget(box);
  m_layersBody->setVisible(false);
  outer->addWidget(m_layersBody);
  connect(m_layersToggle, &QToolButton::toggled, this, [this](bool on) {
    m_layersBody->setVisible(on);
    m_layersToggle->setArrowType(on ? Qt::DownArrow : Qt::RightArrow);
    m_layersToggle->setText(on ? tr("Hide Layers") : tr("Show Layers"));
  });
  auto* v = new QVBoxLayout(m_layersBody);
  v->setContentsMargins(0, 0, 0, 0);
  v->addLayout(createLayerRow());
  v->addLayout(createLayerForm());

  m_layerPreview = new QLabel(box);
  m_layerPreview->setObjectName("layerPreview");
  m_layerPreview->setAlignment(Qt::AlignLeft | Qt::AlignTop);
  m_layerPreview->setMouseTracking(false);
  m_layerPreview->installEventFilter(this);
  v->addWidget(m_layerPreview);

  m_layerEntries = new QListWidget(box);
  m_layerEntries->setObjectName("layerEntries");
  m_layerEntries->setMaximumHeight(90);
  v->addWidget(m_layerEntries);
  v->addLayout(createEntryButtons());
  v->addLayout(createEntryForm());
  m_rightColumn->addWidget(box);
  connectLayerEntries();
}

// The layer shown, Add and Delete.
QLayout* SpriteEditor::createLayerRow() {
  auto* top = new QHBoxLayout;
  m_layerCombo = new QComboBox;
  m_layerCombo->setObjectName("comboLayer");
  auto* add = new QPushButton(tr("Add"));
  add->setObjectName("buttonAddLayer");
  add->setToolTip(tr("Add a layer"));
  m_layerDelete = new QPushButton(tr("Delete"));
  m_layerDelete->setObjectName("buttonDeleteLayer");
  m_layerDelete->setToolTip(tr("Delete this layer"));
  top->addWidget(m_layerCombo, 1);
  top->addWidget(add);
  top->addWidget(m_layerDelete);

  connect(m_layerCombo, &QComboBox::currentIndexChanged, this, [this](int i) {
    if (i >= 0) setCurrentLayer(i);
  });
  connect(add, &QPushButton::clicked, this, &SpriteEditor::addLayer);
  connect(m_layerDelete, &QPushButton::clicked, this, &SpriteEditor::deleteLayer);
  return top;
}

QLayout* SpriteEditor::createLayerForm() {
  auto* form = new QFormLayout;
  m_layerName = new QLineEdit;
  m_layerName->setObjectName("layerName");
  m_layerBackground = new QSpinBox;
  m_layerBackground->setObjectName("spinLayerBackground");
  m_layerBackground->setRange(0, 15);
  m_layerDelay = new QSpinBox;
  m_layerDelay->setObjectName("spinLayerDelay");
  m_layerDelay->setRange(0, 60000);
  m_layerDelay->setSingleStep(10);
  m_layerDelay->setSuffix(tr(" ms"));
  m_layerDelay->setToolTip(tr("How long this layer shows as a frame of an animated GIF (0: the animation speed)"));
  form->addRow(tr("Name"), m_layerName);
  form->addRow(tr("Background"), m_layerBackground);
  form->addRow(tr("Frame time"), m_layerDelay);

  connect(m_layerName, &QLineEdit::editingFinished, this, [this] {
    if (!hasLayer() || m_layerName->text().toStdString() == layer().name) return;
    const std::string name = m_layerName->text().toStdString();
    modify(tr("Rename layer"), [this, name] { layer().name = name; });
  });
  connect(m_layerBackground, &QSpinBox::valueChanged, this, [this](int c) {
    if (m_updatingLayers || !hasLayer() || layer().background == c) return;
    modify(tr("Layer background"), [this, c] { layer().background = c; });
  });
  connect(m_layerDelay, &QSpinBox::valueChanged, this, [this](int ms) {
    if (m_updatingLayers || !hasLayer() || layer().delayMs == ms) return;
    modify(tr("Layer frame time"), [this, ms] { layer().delayMs = ms; });
  });
  return form;
}

QLayout* SpriteEditor::createEntryButtons() {
  auto* entryButtons = new QHBoxLayout;
  m_layerAddSprite = new QPushButton(tr("Add Sprite"));
  m_layerAddSprite->setObjectName("buttonAddToLayer");
  m_layerAddSprite->setToolTip(tr("Put the selected sprite on this layer"));
  m_layerRemoveSprite = new QPushButton(tr("Remove"));
  m_layerRemoveSprite->setObjectName("buttonRemoveFromLayer");
  entryButtons->addWidget(m_layerAddSprite);
  entryButtons->addWidget(m_layerRemoveSprite);
  return entryButtons;
}

// Where the chosen sprite of the layer is, its color and size.
QLayout* SpriteEditor::createEntryForm() {
  auto* grid = new QGridLayout;
  m_entryX = new QSpinBox;
  m_entryX->setObjectName("spinEntryX");
  m_entryX->setRange(-64, 511);
  m_entryY = new QSpinBox;
  m_entryY->setObjectName("spinEntryY");
  m_entryY->setRange(-64, 255);
  m_entryColor = new QSpinBox;
  m_entryColor->setObjectName("spinEntryColor");
  m_entryColor->setRange(0, 15);
  m_entryExpandX = new QCheckBox(tr("Wide"));
  m_entryExpandX->setObjectName("checkEntryExpandX");
  m_entryExpandY = new QCheckBox(tr("Tall"));
  m_entryExpandY->setObjectName("checkEntryExpandY");
  grid->addWidget(new QLabel(tr("X")), 0, 0);
  grid->addWidget(m_entryX, 0, 1);
  grid->addWidget(new QLabel(tr("Y")), 0, 2);
  grid->addWidget(m_entryY, 0, 3);
  grid->addWidget(new QLabel(tr("Color")), 1, 0);
  grid->addWidget(m_entryColor, 1, 1);
  grid->addWidget(m_entryExpandX, 1, 2);
  grid->addWidget(m_entryExpandY, 1, 3);
  return grid;
}

void SpriteEditor::connectLayerEntries() {
  connect(m_layerEntries, &QListWidget::currentRowChanged, this, [this](int row) {
    if (m_updatingLayers) return;
    m_layerEntry = row;
    updateLayers();
  });
  connect(m_layerAddSprite, &QPushButton::clicked, this, [this] { addSpriteToLayer(currentItem()); });
  connect(m_layerRemoveSprite, &QPushButton::clicked, this, [this] { removeLayerEntry(m_layerEntry); });
  auto entryEdit = [this](auto change) {
    return [this, change](auto value) {
      if (m_updatingLayers || !hasLayer() || m_layerEntry < 0 || m_layerEntry >= static_cast<int>(layer().sprites.size())) return;
      c64::SpriteLayerEntry e = layer().sprites[static_cast<std::size_t>(m_layerEntry)];
      change(e, value);
      setLayerEntry(m_layerEntry, e);
    };
  };
  connect(m_entryX, &QSpinBox::valueChanged, this, entryEdit([](c64::SpriteLayerEntry& e, int v) { e.x = v; }));
  connect(m_entryY, &QSpinBox::valueChanged, this, entryEdit([](c64::SpriteLayerEntry& e, int v) { e.y = v; }));
  connect(m_entryColor, &QSpinBox::valueChanged, this, entryEdit([](c64::SpriteLayerEntry& e, int v) { e.color = v; }));
  connect(m_entryExpandX, &QCheckBox::toggled, this, entryEdit([](c64::SpriteLayerEntry& e, bool v) { e.expandX = v; }));
  connect(m_entryExpandY, &QCheckBox::toggled, this, entryEdit([](c64::SpriteLayerEntry& e, bool v) { e.expandY = v; }));
}

bool SpriteEditor::hasLayer() const { return m_layer >= 0 && m_layer < static_cast<int>(m_project.layers.size()); }
c64::SpriteLayer& SpriteEditor::layer() { return m_project.layers[static_cast<std::size_t>(m_layer)]; }

void SpriteEditor::setCurrentLayer(int index) {
  if (index < 0 || index >= static_cast<int>(m_project.layers.size())) return;
  if (index != m_layer) m_layerEntry = -1;
  m_layer = index;
  updateLayers();
}

void SpriteEditor::addLayer() {
  modify(tr("Add layer"), [this] {
    c64::SpriteLayer l;
    l.name = tr("Layer %1").arg(m_project.layers.size() + 1).toStdString();
    l.background = m_project.background;
    m_project.layers.push_back(l);
    m_layer = static_cast<int>(m_project.layers.size()) - 1;
    m_layerEntry = -1;
  });
}

void SpriteEditor::deleteLayer() {
  if (!hasLayer()) return;
  modify(tr("Delete layer"), [this] {
    m_project.layers.erase(m_project.layers.begin() + m_layer);
    m_layer = std::min(m_layer, static_cast<int>(m_project.layers.size()) - 1);
    m_layerEntry = -1;
  });
}

void SpriteEditor::addSpriteToLayer(int sprite) {
  if (sprite < 0 || sprite >= itemCount()) return;
  modify(tr("Add sprite to layer"), [this, sprite] {
    if (!hasLayer()) {   // the first one: a layer for it
      c64::SpriteLayer l;
      l.background = m_project.background;
      m_project.layers.push_back(l);
      m_layer = static_cast<int>(m_project.layers.size()) - 1;
    }
    c64::SpriteLayerEntry e;
    e.index = sprite;
    e.color = m_project.sprites[static_cast<std::size_t>(sprite)].color;
    // next to the last one, so it doesn't hide it
    if (!layer().sprites.empty()) {
      const auto& last = layer().sprites.back();
      e.x = last.x + (last.expandX ? 48 : 24) + 4;
      e.y = last.y;
    }
    layer().sprites.push_back(e);
    m_layerEntry = static_cast<int>(layer().sprites.size()) - 1;
  });
}

void SpriteEditor::removeLayerEntry(int entry) {
  if (!hasLayer() || entry < 0 || entry >= static_cast<int>(layer().sprites.size())) return;
  modify(tr("Remove sprite from layer"), [this, entry] {
    layer().sprites.erase(layer().sprites.begin() + entry);
    m_layerEntry = std::min(entry, static_cast<int>(layer().sprites.size()) - 1);
  });
}

void SpriteEditor::setLayerEntry(int entry, const c64::SpriteLayerEntry& e) {
  if (!hasLayer() || entry < 0 || entry >= static_cast<int>(layer().sprites.size())) return;
  if (layer().sprites[static_cast<std::size_t>(entry)] == e) return;
  modify(tr("Change layer sprite"), [this, entry, e] { layer().sprites[static_cast<std::size_t>(entry)] = e; });
}

QSize SpriteEditor::layerCanvasSize() const {
  int w = 48, h = 42;
  for (const auto& l : m_project.layers)
    for (const auto& e : l.sprites) {
      if (e.index < 0 || e.index >= itemCount()) continue;
      const c64::BitmapLayout lay = itemLayout(e.index);
      w = std::max(w, e.x + lay.widthBits * (e.expandX ? 2 : 1));
      h = std::max(h, e.y + lay.height * (e.expandY ? 2 : 1));
    }
  return {std::min(w, 512), std::min(h, 320)};
}

QRect SpriteEditor::layerEntryRect(const c64::SpriteLayerEntry& e) const {
  if (e.index < 0 || e.index >= itemCount()) return {};
  const c64::BitmapLayout lay = itemLayout(e.index);
  return {e.x, e.y, lay.widthBits * (e.expandX ? 2 : 1), lay.height * (e.expandY ? 2 : 1)};
}

QImage SpriteEditor::layerImage(int index) const {
  QImage img(layerCanvasSize(), QImage::Format_RGB32);
  const QVector<QColor> pal = paletteColors();
  auto at = [&pal](int i) { return i >= 0 && i < pal.size() ? pal[i] : QColor(Qt::black); };
  if (index < 0 || index >= static_cast<int>(m_project.layers.size())) {
    img.fill(at(m_project.background));
    return img;
  }
  const c64::SpriteLayer& l = m_project.layers[static_cast<std::size_t>(index)];
  img.fill(at(l.background));
  QPainter p(&img);
  // the first entry in front: draw from the last
  for (auto it = l.sprites.rbegin(); it != l.sprites.rend(); ++it) {
    const auto& e = *it;
    if (e.index < 0 || e.index >= itemCount()) continue;
    const c64::BitmapLayout lay = itemLayout(e.index);
    QVector<QColor> colors =
        lay.multicolor ? QVector<QColor>{at(l.background), at(m_project.multicolor1), at(e.color), at(m_project.multicolor2)}
                       : QVector<QColor>{at(l.background), at(e.color)};
    if (directColor(e.index)) colors = pal;
    const QImage s = gfx::renderBitmap(itemData(e.index), lay, colors, true);
    p.drawImage(layerEntryRect(e), s);
  }
  return img;
}

void SpriteEditor::updateLayers() {
  if (!m_layerCombo) return;
  m_updatingLayers = true;
  const int count = static_cast<int>(m_project.layers.size());
  m_layer = std::clamp(m_layer, count ? 0 : -1, count - 1);
  {
    const QSignalBlocker b(m_layerCombo);
    m_layerCombo->clear();
    for (int i = 0; i < count; ++i)
      m_layerCombo->addItem(QString::fromStdString(m_project.layers[static_cast<std::size_t>(i)].name));
    m_layerCombo->setCurrentIndex(m_layer);
  }
  const bool has = hasLayer();
  const bool editable = !readOnly();
  m_layerDelete->setEnabled(has && editable);
  m_layerName->setEnabled(has && editable);
  m_layerBackground->setEnabled(has && editable);
  m_layerDelay->setEnabled(has && editable);
  m_layerAddSprite->setEnabled(editable);
  m_layerName->setText(has ? QString::fromStdString(layer().name) : QString());
  m_layerBackground->setValue(has ? layer().background : m_project.background);
  m_layerDelay->setValue(has ? layer().delayMs : 0);
  m_layerEntries->clear();
  if (has)
    for (const auto& e : layer().sprites)
      m_layerEntries->addItem(tr("Sprite %1 at %2, %3, color %4%5")
                                  .arg(e.index)
                                  .arg(e.x)
                                  .arg(e.y)
                                  .arg(e.color)
                                  .arg(e.expandX || e.expandY ? tr(" (expanded)") : QString()));
  const int entries = has ? static_cast<int>(layer().sprites.size()) : 0;
  if (m_layerEntry >= entries) m_layerEntry = entries - 1;
  m_layerEntries->setCurrentRow(m_layerEntry);
  const bool entry = m_layerEntry >= 0;
  for (QWidget* w :
       std::initializer_list<QWidget*>{m_entryX, m_entryY, m_entryColor, m_entryExpandX, m_entryExpandY, m_layerRemoveSprite})
    w->setEnabled(entry && editable);
  if (entry) {
    const auto& e = layer().sprites[static_cast<std::size_t>(m_layerEntry)];
    m_entryX->setValue(e.x);
    m_entryY->setValue(e.y);
    m_entryColor->setValue(e.color);
    m_entryExpandX->setChecked(e.expandX);
    m_entryExpandY->setChecked(e.expandY);
  }
  QImage img = layerImage(m_layer).scaled(layerCanvasSize() * kPreviewScale);
  if (entry) {   // outline the selected sprite
    QPainter p(&img);
    p.setPen(QPen(QColor(255, 255, 255, 200), 1, Qt::DashLine));
    const QRect r = layerEntryRect(layer().sprites[static_cast<std::size_t>(m_layerEntry)]);
    p.drawRect(QRect(r.topLeft() * kPreviewScale, r.size() * kPreviewScale).adjusted(0, 0, -1, -1));
  }
  m_layerPreview->setPixmap(QPixmap::fromImage(img));
  m_updatingLayers = false;
}

bool SpriteEditor::eventFilter(QObject* watched, QEvent* event) {
  if (watched == m_layerPreview && hasLayer() && !readOnly()) {
    if (event->type() == QEvent::MouseButtonPress) {
      const QPoint at = static_cast<QMouseEvent*>(event)->position().toPoint() / kPreviewScale;
      for (int i = 0; i < static_cast<int>(layer().sprites.size()); ++i)   // the front one first
        if (layerEntryRect(layer().sprites[static_cast<std::size_t>(i)]).contains(at)) {
          m_layerEntry = i;
          m_dragFrom = at;
          m_dragStart = {layer().sprites[static_cast<std::size_t>(i)].x, layer().sprites[static_cast<std::size_t>(i)].y};
          m_dragBefore = snapshot();
          updateLayers();
          return true;
        }
    } else if (event->type() == QEvent::MouseMove && m_dragBefore) {
      const QPoint at = static_cast<QMouseEvent*>(event)->position().toPoint() / kPreviewScale;
      auto& e = layer().sprites[static_cast<std::size_t>(m_layerEntry)];
      e.x = std::clamp(m_dragStart.x() + at.x() - m_dragFrom.x(), -64, 511);
      e.y = std::clamp(m_dragStart.y() + at.y() - m_dragFrom.y(), -64, 255);
      updateLayers();
      return true;
    } else if (event->type() == QEvent::MouseButtonRelease && m_dragBefore) {
      auto before = std::move(m_dragBefore);
      const auto& e = layer().sprites[static_cast<std::size_t>(m_layerEntry)];
      if (e.x != m_dragStart.x() || e.y != m_dragStart.y()) pushApplied(tr("Move layer sprite"), before);
      return true;
    }
  }
  return GraphicsEditor::eventFilter(watched, event);
}

bool SpriteEditor::exportLayersGif(const QString& path, int scale, QString* error) {
  QList<QImage> frames;
  QList<int> delays;
  for (int i = 0; i < static_cast<int>(m_project.layers.size()); ++i) {
    frames << layerImage(i);
    const int ms = m_project.layers[static_cast<std::size_t>(i)].delayMs;
    delays << (ms > 0 ? ms : m_animDelay->value());
  }
  if (frames.isEmpty()) {
    if (error) *error = tr("This sprite set has no layers");
    return false;
  }
  return gfx::writeGif(path, frames, delays, scale, error);
}
