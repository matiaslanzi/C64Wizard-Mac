#pragma once
// The bitmap editor's dialog for turning a PNG, JPG or GIF into C64 colors.

#include "BitmapEditor.hpp"

#include <QDialog>
#include <QImage>

class QCheckBox;
class QComboBox;
class QLabel;

// Import Image: mode, scaling, dithering and background, with a preview of the result.
class ImportImageDialog : public QDialog {
  Q_OBJECT
public:
  ImportImageDialog(const QImage& source, bool multicolor, QWidget* parent = nullptr);
  BitmapEditor::Scaling scaling() const;
  bool multicolor() const;
  bool dither() const;
  int background() const;   // -1 = automatic
  QComboBox* modeCombo() const { return m_mode; }
  QComboBox* scalingCombo() const { return m_scaling; }
  QCheckBox* ditherCheck() const { return m_dither; }
  QComboBox* backgroundCombo() const { return m_background; }
  QLabel* preview() const { return m_preview; }
private:
  void updatePreview();
  QImage m_source;
  QComboBox* m_mode = nullptr;
  QComboBox* m_scaling = nullptr;
  QCheckBox* m_dither = nullptr;
  QComboBox* m_background = nullptr;
  QLabel* m_preview = nullptr;
};
