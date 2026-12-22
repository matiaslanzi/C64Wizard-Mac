#pragma once
// Editor for sprite sets (*.spriteproject): C64 24x21 hires/multicolor, MEGA65
// 64x21 hires/multicolor and 16x21 in 16 colors, Commander X16 8-64 x 8-64 in 16 or 256
// colors (the set's sprite mode; the colored modes paint palette indexes).

#include "GraphicsEditor.hpp"

#include "c64core/Graphics.hpp"

class QCheckBox;
class QLayout;
class QLineEdit;
class QListWidget;
class QComboBox;
class QSpinBox;
class QPushButton;
class QTimer;
class QToolButton;

class SpriteEditor : public GraphicsEditor {
  Q_OBJECT
public:
  // MEGA65 and Commander X16 sprite sets (imported files) are shown, not edited
  bool readOnly() const override { return m_project.projectMode != 0; }
  explicit SpriteEditor(QWidget* parent = nullptr);

  bool loadFile(const QString& path, QString* error = nullptr) override;
  const c64::SpriteProject& project() const { return m_project; }

  int itemCount() const override { return static_cast<int>(m_project.sprites.size()); }
  c64::Bytes itemData(int index) const override;
  c64::BitmapLayout itemLayout(int index) const override;

  // sprite list operations (each one undo step)
  void addSprite();
  void duplicateSprite();
  void deleteSprite();
  void moveSprite(int from, int to);
  void setMulticolor(bool on);   // current sprite
  void setProjectMode(int projectMode);   // the whole set (one undo step)

  // exports/imports of all sprites; false with a message on failure
  bool exportKickAsm(const QString& path, QString* error = nullptr);
  bool exportRaw(const QString& path, QString* error = nullptr);
  bool exportPng(const QString& path, QString* error = nullptr);
  // The animation (sprites From..To at its speed) as a looping GIF, each pixel scale x scale.
  bool exportGif(const QString& path, int scale = 4, QString* error = nullptr);
  int importRaw(const QString& path, QString* error = nullptr);   // at the current sprite

  QString exportTarget() const override;
  QCheckBox* multicolorCheck() const { return m_multicolor; }
  QComboBox* modeCombo() const { return m_mode; }
  bool isAnimating() const;

  // layers (each change one undo step)
  int currentLayer() const { return m_layer; }
  void setCurrentLayer(int index);
  void addLayer();
  void deleteLayer();
  void addSpriteToLayer(int sprite);   // makes a layer if there is none
  void removeLayerEntry(int entry);
  void setLayerEntry(int entry, const c64::SpriteLayerEntry& e);
  QImage layerImage(int index) const;   // at 1x, the size that holds every layer's sprites
  // Every layer as a frame (its frame time, or the animation speed), looping.
  bool exportLayersGif(const QString& path, int scale = 2, QString* error = nullptr);
  QLabel* layerPreview() const { return m_layerPreview; }

protected:
  std::shared_ptr<Snapshot> snapshot() const override;
  void restore(const Snapshot& s) override;
  void setItemDataRaw(int index, const c64::Bytes& data) override;
  QVector<QColor> itemColors(int index) const override;
  QVector<QColor> paletteColors() const override;
  bool directColor(int index) const override;
  int maxSlotColor(int pixelValue) const override;
  QVector<gfx::ColorSlots::Slot> slotsFor(int index) const override;
  void setSlotColor(int pixelValue, int color) override;
  QString itemName(int index) const override;
  QString mimeType() const override { return "application/x-c64wizard-sprite"; }
  QByteArray encodeItem(int index) const override;
  bool decodeItem(int index, const QByteArray& bytes) override;
  c64::Bytes serializeProject() const override { return m_project.serialize(); }
  QString extraStatus(int index) const override;
  void onCurrentItemChanged() override;
  bool eventFilter(QObject* watched, QEvent* event) override;
  void writeExportTarget(const QString& path, QString* error) override;
  int gridColumns() const override { return 4; }
  int gridScale() const override { return 2; }

private:
  void showExportMenu();
  void showImport();
  void updatePreview();
  // the Layers panel (SpriteLayers.cpp)
  void buildLayersPanel();
  QLayout* createLayerRow();
  QLayout* createLayerForm();
  QLayout* createEntryButtons();
  QLayout* createEntryForm();
  void connectLayerEntries();
  void updateLayers();
  bool hasLayer() const;
  c64::SpriteLayer& layer();
  QSize layerCanvasSize() const;
  QRect layerEntryRect(const c64::SpriteLayerEntry& e) const;
  void syncCount();

  c64::SpriteProject m_project;
  QCheckBox* m_multicolor = nullptr;
  QComboBox* m_mode = nullptr;
  QLabel* m_preview1x = nullptr;
  QLabel* m_preview2x = nullptr;
  QLabel* m_animLabel = nullptr;
  QSpinBox* m_animFrom = nullptr;
  QSpinBox* m_animTo = nullptr;
  QSpinBox* m_animDelay = nullptr;
  QPushButton* m_animPlay = nullptr;
  QTimer* m_animTimer = nullptr;
  int m_animFrame = 0;

  QToolButton* m_layersToggle = nullptr;
  QWidget* m_layersBody = nullptr;
  QComboBox* m_layerCombo = nullptr;
  QPushButton* m_layerDelete = nullptr;
  QLineEdit* m_layerName = nullptr;
  QSpinBox* m_layerBackground = nullptr;
  QSpinBox* m_layerDelay = nullptr;
  QLabel* m_layerPreview = nullptr;
  QListWidget* m_layerEntries = nullptr;
  QPushButton* m_layerAddSprite = nullptr;
  QPushButton* m_layerRemoveSprite = nullptr;
  QSpinBox* m_entryX = nullptr;
  QSpinBox* m_entryY = nullptr;
  QSpinBox* m_entryColor = nullptr;
  QCheckBox* m_entryExpandX = nullptr;
  QCheckBox* m_entryExpandY = nullptr;
  int m_layer = 0;
  int m_layerEntry = -1;
  bool m_updatingLayers = false;
  QPoint m_dragFrom, m_dragStart;
  std::shared_ptr<Snapshot> m_dragBefore;   // a sprite being dragged in the layer picture
};
