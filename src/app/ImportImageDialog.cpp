// Import Image in the bitmap editor (see ImportImageDialog.hpp).

#include "ImportImageDialog.hpp"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QVBoxLayout>

ImportImageDialog::ImportImageDialog(const QImage& source, bool multicolor, QWidget* parent) : QDialog(parent), m_source(source) {
  setWindowTitle(tr("Import Image"));
  setObjectName("ImportImageDialog");
  auto* layout = new QHBoxLayout(this);
  auto* form = new QFormLayout;
  m_mode = new QComboBox;
  m_mode->setObjectName("comboImportMode");
  m_mode->addItems({tr("Hires (2 colors per cell)"), tr("Multicolor (4 colors per cell)")});
  m_mode->setCurrentIndex(multicolor ? 1 : 0);
  form->addRow(tr("Mode:"), m_mode);
  m_scaling = new QComboBox;
  m_scaling->setObjectName("comboScaling");
  m_scaling->addItems({tr("Fit (black borders)"), tr("Fill (crop the edges)"), tr("Stretch")});
  form->addRow(tr("Size:"), m_scaling);
  m_dither = new QCheckBox(tr("Dither (ordered)"));
  m_dither->setObjectName("checkDither");
  form->addRow(QString(), m_dither);
  m_background = new QComboBox;
  m_background->setObjectName("comboBackground");
  m_background->addItem(tr("Automatic (most used)"), -1);
  for (int i = 0; i < 16; ++i) m_background->addItem(QString("%1 %2").arg(i).arg(gfx::c64ColorName(i)), i);
  form->addRow(tr("Background:"), m_background);
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
  connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
  connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
  auto* leftBox = new QVBoxLayout;
  leftBox->addLayout(form);
  leftBox->addStretch(1);
  leftBox->addWidget(buttons);
  layout->addLayout(leftBox);
  m_preview = new QLabel;
  m_preview->setObjectName("ImportPreview");
  m_preview->setFixedSize(640, 400);
  m_preview->setScaledContents(true);
  layout->addWidget(m_preview);
  for (QComboBox* c : {m_mode, m_scaling, m_background})
    connect(c, &QComboBox::currentIndexChanged, this, &ImportImageDialog::updatePreview);
  connect(m_dither, &QCheckBox::toggled, this, &ImportImageDialog::updatePreview);
  updatePreview();
}

BitmapEditor::Scaling ImportImageDialog::scaling() const { return static_cast<BitmapEditor::Scaling>(m_scaling->currentIndex()); }
bool ImportImageDialog::multicolor() const { return m_mode->currentIndex() == 1; }
bool ImportImageDialog::dither() const { return m_dither->isChecked(); }
int ImportImageDialog::background() const { return m_background->currentData().toInt(); }

void ImportImageDialog::updatePreview() {
  const QImage scaled = BitmapEditor::scaleForImport(m_source, scaling(), {320, 200});
  const c64::Bytes px =
      c64::quantizeImage(gfx::rgbPixels(scaled), 320, 200, {multicolor(), dither(), background()}, c64::Palette::c64());
  m_preview->setPixmap(QPixmap::fromImage(gfx::indexedImage(px, 320, 200)));
}
