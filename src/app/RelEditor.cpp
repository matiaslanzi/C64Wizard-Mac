// REL files in the media manager (see RelEditor.hpp).

#include "RelEditor.hpp"

#include "HexView.hpp"
#include "MediaEditor.hpp"

#include "c64core/Media.hpp"

#include <QDialogButtonBox>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFontDatabase>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QPixmap>
#include <QPushButton>
#include <QSpinBox>
#include <QTreeWidget>
#include <QVBoxLayout>

namespace {
QByteArray toQBytes(const c64::Bytes& b) {
  return QByteArray(reinterpret_cast<const char*>(b.data()), static_cast<qsizetype>(b.size()));
}
constexpr int kPreview = 16;   // bytes shown in the list
}  // namespace

// ====================================================================== NewRelDialog

NewRelDialog::NewRelDialog(int maxDataBlocks, int freeBlocks, QWidget* parent) : QDialog(parent), m_freeBlocks(freeBlocks) {
  setWindowTitle(tr("New REL File"));
  auto* form = new QFormLayout(this);
  m_name = new QLineEdit;
  m_name->setObjectName("editRelName");
  m_name->setMaxLength(16);
  m_name->setText("RECORDS");
  m_length = new QSpinBox;
  m_length->setObjectName("spinRecordLength");
  m_length->setRange(1, 254);
  m_length->setValue(64);
  m_length->setSuffix(tr(" bytes"));
  m_count = new QSpinBox;
  m_count->setObjectName("spinRecordCount");
  m_count->setRange(1, std::max(1, maxDataBlocks * 254));
  m_count->setValue(10);
  m_size = new QLabel;
  m_size->setObjectName("labelRelSize");
  form->addRow(tr("Name:"), m_name);
  form->addRow(tr("Record length:"), m_length);
  form->addRow(tr("Records:"), m_count);
  form->addRow(QString(), m_size);
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
  connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
  connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
  form->addRow(buttons);
  connect(m_length, &QSpinBox::valueChanged, this, &NewRelDialog::updateSize);
  connect(m_count, &QSpinBox::valueChanged, this, &NewRelDialog::updateSize);
  connect(m_name, &QLineEdit::textChanged, this, &NewRelDialog::updateSize);
  updateSize();
}

void NewRelDialog::updateSize() {
  const RelSpec s = spec();
  const int data = (s.recordLength * s.records + 253) / 254;
  const int sides = (data + 119) / 120;
  const int blocks = data + sides;
  const bool fits = blocks <= m_freeBlocks;
  m_size->setText(tr("%1 blocks (%2 data, %3 side sectors); %4 free").arg(blocks).arg(data).arg(sides).arg(m_freeBlocks));
  if (auto* box = findChild<QDialogButtonBox*>())
    box->button(QDialogButtonBox::Ok)->setEnabled(fits && !s.name.trimmed().isEmpty());
}

RelSpec NewRelDialog::spec() const { return {m_name->text(), m_length->value(), m_count->value()}; }

// ====================================================================== RelRecordDialog

RelRecordDialog::RelRecordDialog(const QString& fileName, int recordLength, const c64::Bytes& records, QWidget* parent)
    : QDialog(parent), m_length(std::clamp(recordLength, 1, 254)), m_records(records) {
  setWindowTitle(tr("Records of \"%1\"").arg(fileName));
  if (const std::size_t rest = m_records.size() % static_cast<std::size_t>(m_length))
    m_records.resize(m_records.size() + static_cast<std::size_t>(m_length) - rest, 0);
  auto* root = new QVBoxLayout(this);
  auto* body = new QHBoxLayout;
  root->addLayout(body, 1);

  m_list = new QTreeWidget;
  m_list->setObjectName("relRecords");
  m_list->setHeaderLabels({tr("#"), tr("Bytes"), tr("PETSCII")});
  m_list->setRootIsDecorated(false);
  m_list->setUniformRowHeights(true);
  m_list->setSelectionMode(QAbstractItemView::SingleSelection);
  m_list->setIconSize(QSize(kPreview * 8, 8));   // the PETSCII, in the C64 font
  const QFontMetrics fm(QFontDatabase::systemFont(QFontDatabase::FixedFont));
  m_list->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
  m_list->setColumnWidth(0, fm.horizontalAdvance("00000") + 12);
  m_list->setColumnWidth(1, fm.horizontalAdvance(QString(kPreview * 3 + 1, 'X')) + 8);
  m_list->setColumnWidth(2, kPreview * 8 + 16);
  m_list->header()->setStretchLastSection(true);
  m_list->setMinimumWidth(m_list->columnWidth(0) + m_list->columnWidth(1) + m_list->columnWidth(2) + 24);
  body->addWidget(m_list, 1);

  auto* right = new QVBoxLayout;
  m_view = new HexView;
  m_view->setObjectName("relRecordView");
  m_view->setBytesPerRow(8);
  m_view->setInsertMode(false);
  m_view->setMinimumWidth(m_view->contentWidth() + 24);
  right->addWidget(new QLabel(tr("Selected record (typing overwrites; it keeps its length):")));
  right->addWidget(m_view, 1);
  body->addLayout(right);

  m_status = new QLabel;
  m_status->setObjectName("labelRelStatus");
  root->addWidget(m_status);

  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
  auto* append = buttons->addButton(tr("Append Records…"), QDialogButtonBox::ActionRole);
  append->setObjectName("buttonAppendRecords");
  auto* import = buttons->addButton(tr("Import…"), QDialogButtonBox::ActionRole);
  import->setObjectName("buttonImportRecords");
  import->setToolTip(tr("Replace the records with a binary file of %n-byte records", nullptr, m_length));
  auto* exp = buttons->addButton(tr("Export…"), QDialogButtonBox::ActionRole);
  exp->setObjectName("buttonExportRecords");
  exp->setToolTip(tr("Write the records to a binary file, one after another"));
  root->addWidget(buttons);
  connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
  connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
  connect(append, &QPushButton::clicked, this, [this] {
    if (const int n = askAppendCount()) appendRecords(n);
  });
  connect(import, &QPushButton::clicked, this, [this] {
    const QString path = chooseImportFile();
    QString error;
    if (!path.isEmpty() && !importFile(path, &error)) m_status->setText(error);
  });
  connect(exp, &QPushButton::clicked, this, [this] {
    const ExportChoice choice = chooseExportFile();
    QString error;
    if (choice.path.isEmpty()) return;
    if (!exportFile(choice.path, &error)) m_status->setText(error);
    else if (exported) exported(choice);
  });

  askAppendCount = [this] {
    bool ok = false;
    const int n = QInputDialog::getInt(this, tr("Append Records"), tr("Empty records to append:"), 10, 1, 65535, 1, &ok);
    return ok ? n : 0;
  };
  chooseImportFile = [this] {
    return QFileDialog::getOpenFileName(this, tr("Import Records"), QString(), tr("Binary files (*.bin *.rel);;All files (*)"));
  };
  chooseExportFile = [this, fileName] {
    return ::chooseExportFile(this, tr("Export Records"), fileName.toLower() + ".bin",
                              tr("Binary files (*.bin *.rel);;All files (*)"), {});
  };

  connect(m_list, &QTreeWidget::currentItemChanged, this, [this] { showRecord(currentRecord()); });
  connect(m_view, &HexView::dataChanged, this, [this] {
    if (m_loading) return;
    const int index = currentRecord();
    if (index < 0) return;
    const QByteArray d = m_view->data();
    setRecord(index, c64::Bytes(d.begin(), d.end()));
    if (d.size() != m_length) showRecord(index);   // keep it at its length
  });
  resize(940, 520);
  refreshList();
  selectRecord(0);
}

c64::Bytes RelRecordDialog::record(int index) const {
  if (index < 0 || index >= recordCount()) return {};
  const auto from = m_records.begin() + static_cast<std::ptrdiff_t>(index) * m_length;
  return c64::Bytes(from, from + m_length);
}

bool RelRecordDialog::setRecord(int index, const c64::Bytes& bytes) {
  if (index < 0 || index >= recordCount()) return false;
  c64::Bytes r = bytes;
  r.resize(static_cast<std::size_t>(m_length), 0);
  std::copy(r.begin(), r.end(), m_records.begin() + static_cast<std::ptrdiff_t>(index) * m_length);
  refreshRow(index);
  return true;
}

void RelRecordDialog::appendRecords(int count) {
  const c64::Bytes empty = c64::CbmDisk::emptyRecords(m_length, static_cast<std::size_t>(std::max(0, count)));
  m_records.insert(m_records.end(), empty.begin(), empty.end());
  refreshList();
  selectRecord(recordCount() - count);
}

bool RelRecordDialog::importFile(const QString& path, QString* error) {
  QFile f(path);
  if (!f.open(QIODevice::ReadOnly)) {
    if (error) *error = tr("Could not read %1").arg(path);
    return false;
  }
  const QByteArray d = f.readAll();
  if (d.isEmpty()) {
    if (error) *error = tr("%1 is empty").arg(QFileInfo(path).fileName());
    return false;
  }
  m_records.assign(d.begin(), d.end());
  if (const std::size_t rest = m_records.size() % static_cast<std::size_t>(m_length))
    m_records.resize(m_records.size() + static_cast<std::size_t>(m_length) - rest, 0);
  refreshList();
  selectRecord(0);
  m_status->setText(tr("Imported %n record(s) from %1", nullptr, recordCount()).arg(QFileInfo(path).fileName()));
  return true;
}

bool RelRecordDialog::exportFile(const QString& path, QString* error) const {
  QFile f(path);
  if (!f.open(QIODevice::WriteOnly) || f.write(toQBytes(m_records)) != static_cast<qint64>(m_records.size())) {
    if (error) *error = tr("Could not write %1").arg(path);
    return false;
  }
  m_status->setText(tr("Exported %n record(s) to %1", nullptr, recordCount()).arg(QFileInfo(path).fileName()));
  return true;
}

void RelRecordDialog::selectRecord(int index) {
  if (auto* item = m_list->topLevelItem(index)) {
    m_list->setCurrentItem(item);
    m_list->scrollToItem(item);
  }
}

int RelRecordDialog::currentRecord() const {
  return m_list->currentItem() ? m_list->indexOfTopLevelItem(m_list->currentItem()) : -1;
}

void RelRecordDialog::refreshList() {
  const QSignalBlocker block(m_list);
  m_list->clear();
  for (int i = 0; i < recordCount(); ++i) {
    auto* item = new QTreeWidgetItem(m_list);
    item->setText(0, QString::number(i + 1));   // the DOS counts records from 1
    item->setTextAlignment(0, Qt::AlignRight | Qt::AlignVCenter);
  }
  for (int i = 0; i < recordCount(); ++i) refreshRow(i);
  m_status->setText(tr("%n record(s) of %1 bytes", nullptr, recordCount()).arg(m_length));
}

void RelRecordDialog::refreshRow(int index) {
  auto* item = m_list->topLevelItem(index);
  if (!item) return;
  const c64::Bytes r = record(index);
  const c64::Bytes head(r.begin(), r.begin() + std::min<std::ptrdiff_t>(kPreview, static_cast<std::ptrdiff_t>(r.size())));
  QString hex;
  for (std::uint8_t b : head) hex += QString("%1 ").arg(b, 2, 16, QChar('0')).toUpper();
  if (r.size() > head.size()) hex += "…";
  item->setText(1, hex.trimmed());
  QString text;
  for (std::uint8_t b : head)
    text += (b >= 0x20 && b < 0x60) ? QChar(b) : (b >= 0xc1 && b <= 0xda) ? QChar(b - 0x80) : QChar('.');
  const auto& font = PetsciiFont::instance();
  if (font.isValid()) {
    item->setData(2, Qt::DecorationRole,
                  QPixmap::fromImage(font.render(head, QColor(0x6C, 0x5E, 0xB5), QColor(0x35, 0x28, 0x79))));
    item->setData(2, Qt::AccessibleTextRole, text);
  } else {
    item->setText(2, text);
  }
  item->setData(2, Qt::UserRole, text);
  item->setToolTip(1, tr("Record %1, %2 bytes").arg(index + 1).arg(m_length));
}

void RelRecordDialog::showRecord(int index) {
  m_loading = true;
  m_view->setData(toQBytes(record(index)));
  m_loading = false;
}
