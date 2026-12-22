// The media manager for disk and tape images (see MediaEditor.hpp).

#include "MediaEditor.hpp"

#include "CharsetEditor.hpp"
#include "GraphicsWidgets.hpp"
#include "TapeView.hpp"

#include <QAction>
#include <QApplication>
#include <QDrag>
#include <QDragEnterEvent>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFontDatabase>
#include <QFormLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QHelpEvent>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QMimeData>
#include <QPainter>
#include <QScrollArea>
#include <QScrollBar>
#include <QTemporaryDir>
#include <QToolButton>
#include <QToolTip>
#include <QUrl>
#include <QVBoxLayout>

namespace {

constexpr int kZoom = 2;           // C64 pixels -> screen pixels in the listing
constexpr int kCharPx = 8 * kZoom;
const QColor kBlue(0x35, 0x28, 0x79);        // C64 blue (6)
const QColor kLightBlue(0x6C, 0x5E, 0xB5);   // C64 light blue (14)

c64::Bytes toBytes(const QByteArray& b) { return c64::Bytes(b.begin(), b.end()); }
QByteArray toQBytes(const c64::Bytes& b) {
  return QByteArray(reinterpret_cast<const char*>(b.data()), static_cast<qsizetype>(b.size()));
}
c64::Bytes ascii(const std::string& s) { return c64::Bytes(s.begin(), s.end()); }

bool readBytes(const QString& path, c64::Bytes& out) {
  QFile f(path);
  if (!f.open(QIODevice::ReadOnly)) return false;
  out = toBytes(f.readAll());
  return true;
}

// "PRG", "SEQ<", "*PRG" as the drive lists them
c64::Bytes typeText(c64::CbmFileType t, bool locked, bool closed) {
  c64::Bytes out;
  if (!closed) out.push_back('*');
  for (const char* c = c64::toString(t); *c; ++c) out.push_back(static_cast<std::uint8_t>(*c));
  if (locked) out.push_back('<');
  return out;
}

QString asciiOf(const c64::Bytes& b) { return QString::fromStdString(c64::petsciiNameToAscii(b)); }

std::vector<std::vector<int>> noMap;

}  // namespace

// ====================================================================== PetsciiFont

namespace {
std::optional<c64::Bytes>& romOverride() {
  static std::optional<c64::Bytes> rom;
  return rom;
}
}  // namespace

PetsciiFont::PetsciiFont() {
  if (romOverride()) {
    m_rom = *romOverride();
    return;
  }
  const QString path = CharsetEditor::characterRomPath();
  if (!path.isEmpty()) readBytes(path, m_rom);
  if (m_rom.size() != 4096) m_rom.clear();
}

const PetsciiFont& PetsciiFont::instance() {
  static std::unique_ptr<PetsciiFont> font;
  static std::optional<c64::Bytes> loadedWith;
  if (!font || loadedWith != romOverride()) {
    font.reset(new PetsciiFont);
    loadedWith = romOverride();
  }
  return *font;
}

void PetsciiFont::overrideRom(const c64::Bytes& rom) { romOverride() = rom; }

std::uint8_t PetsciiFont::screenCode(std::uint8_t c) {
  if (c < 0x20) return static_cast<std::uint8_t>((c + 0x40) | 0x80);   // control codes: reversed letters
  if (c < 0x40) return c;
  if (c < 0x60) return static_cast<std::uint8_t>(c - 0x40);
  if (c < 0x80) return static_cast<std::uint8_t>(c - 0x20);
  if (c < 0xA0) return static_cast<std::uint8_t>((c - 0x40) | 0x80);
  if (c < 0xC0) return static_cast<std::uint8_t>(c - 0x40);
  if (c < 0xFF) return static_cast<std::uint8_t>(c - 0x80);
  return 0x5E;
}

QImage PetsciiFont::render(const c64::Bytes& petscii, QColor fg, QColor bg, bool reverse) const {
  QImage img(static_cast<int>(petscii.size()) * 8, 8, QImage::Format_RGB32);
  img.fill(bg);
  if (!isValid()) return img;
  for (std::size_t i = 0; i < petscii.size(); ++i) {
    const int code = screenCode(petscii[i]) ^ (reverse ? 0x80 : 0);
    for (int y = 0; y < 8; ++y) {
      const std::uint8_t bits = m_rom[static_cast<std::size_t>(code * 8 + y)];
      auto* line = reinterpret_cast<QRgb*>(img.scanLine(y));
      for (int x = 0; x < 8; ++x)
        if (bits & (0x80 >> x)) line[i * 8 + static_cast<std::size_t>(x)] = fg.rgb();
    }
  }
  return img;
}

// ====================================================================== listing

void PetsciiDelegate::paint(QPainter* p, const QStyleOptionViewItem& option, const QModelIndex& index) const {
  const bool selected = option.state & QStyle::State_Selected;
  const auto& font = PetsciiFont::instance();
  const QByteArray raw = index.data(DirectoryList::kPetsciiRole).toByteArray();
  p->save();
  p->fillRect(option.rect, selected ? kLightBlue : kBlue);
  if (font.isValid()) {
    const QImage img = font.render(toBytes(raw), selected ? kBlue : kLightBlue, selected ? kLightBlue : kBlue);
    const int y = option.rect.top() + (option.rect.height() - kCharPx) / 2;
    p->drawImage(QRect(option.rect.left() + 4, y, img.width() * kZoom, kCharPx), img);
  } else {   // no ROM: plain text
    p->setPen(selected ? kBlue : kLightBlue);
    QFont f = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    p->setFont(f);
    p->drawText(option.rect.adjusted(4, 0, 0, 0), Qt::AlignVCenter | Qt::AlignLeft, index.data().toString());
  }
  p->restore();
}

QSize PetsciiDelegate::sizeHint(const QStyleOptionViewItem&, const QModelIndex&) const { return {kCharPx, kCharPx + 4}; }

DirectoryList::DirectoryList(QWidget* parent) : QTreeWidget(parent) {
  setColumnCount(3);
  setHeaderLabels({tr("Blocks"), tr("Name"), tr("Type")});
  setRootIsDecorated(false);
  setUniformRowHeights(true);
  setSelectionMode(QAbstractItemView::ExtendedSelection);
  setItemDelegate(new PetsciiDelegate(this));
  setDragEnabled(true);
  setAcceptDrops(true);
  setDropIndicatorShown(false);
  setDragDropMode(QAbstractItemView::DragDrop);
  setDefaultDropAction(Qt::CopyAction);
  // fixed columns and scroll bars: the layout never moves
  header()->setSectionResizeMode(QHeaderView::Fixed);
  header()->setStretchLastSection(false);
  header()->setSectionsMovable(false);
  setColumnWidth(0, 6 * kCharPx);
  setColumnWidth(1, 19 * kCharPx);
  setColumnWidth(2, 6 * kCharPx);
  setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOn);
  setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
  QPalette pal = palette();
  pal.setColor(QPalette::Base, kBlue);
  pal.setColor(QPalette::Window, kBlue);
  setPalette(pal);
  setAutoFillBackground(true);
  setMinimumWidth(31 * kCharPx + verticalScrollBar()->sizeHint().width() + 4);
}

void DirectoryList::startDrag(Qt::DropActions) {
  if (!exportForDrag) return;
  QList<int> rows;
  for (auto* item : selectedItems()) rows << indexOfTopLevelItem(item);
  std::sort(rows.begin(), rows.end());
  const QStringList files = exportForDrag(rows);
  if (files.isEmpty()) return;
  auto* mime = new QMimeData;
  QList<QUrl> urls;
  for (const auto& f : files) urls << QUrl::fromLocalFile(f);
  mime->setUrls(urls);
  auto* drag = new QDrag(this);
  drag->setMimeData(mime);
  drag->exec(Qt::CopyAction);
}

namespace {
QStringList localFiles(const QMimeData* mime) {
  QStringList out;
  if (!mime || !mime->hasUrls()) return out;
  for (const auto& u : mime->urls())
    if (u.isLocalFile() && QFileInfo(u.toLocalFile()).isFile()) out << u.toLocalFile();
  return out;
}
}  // namespace

void DirectoryList::dragEnterEvent(QDragEnterEvent* e) {
  if (e->source() == this || localFiles(e->mimeData()).isEmpty()) {
    e->ignore();
    return;
  }
  e->setDropAction(Qt::CopyAction);
  e->accept();
}

void DirectoryList::dragMoveEvent(QDragMoveEvent* e) {
  if (e->source() == this || localFiles(e->mimeData()).isEmpty()) {
    e->ignore();
    return;
  }
  e->setDropAction(Qt::CopyAction);
  e->accept();
}

void DirectoryList::dropEvent(QDropEvent* e) {
  const QStringList files = localFiles(e->mimeData());
  if (e->source() == this || files.isEmpty()) {
    e->ignore();
    return;
  }
  e->setDropAction(Qt::CopyAction);
  e->accept();
  emit filesDropped(files);
}

// ====================================================================== SectorMap

SectorMap::SectorMap(QWidget* parent) : QWidget(parent) {
  setMouseTracking(true);
  setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
}

void SectorMap::setMap(const std::vector<std::vector<int>>& map, int maxSectors) {
  const bool resized = map.size() != m_map.size() || maxSectors != m_maxSectors;
  m_map = map;
  m_maxSectors = std::max(1, maxSectors);
  m_cell = m_maxSectors > 21 ? 6 : 8;
  if (resized) {
    updateGeometry();
    resize(sizeHint());   // it sits in a scroll area that does not resize it
  }
  update();
}

void SectorMap::setStatus(const std::vector<std::vector<c64::GcrStatus>>& status) {
  m_status = status;
  update();
}

void SectorMap::setHighlight(const QList<int>& entries) {
  m_highlight = entries;
  update();
}

QSize SectorMap::sizeHint() const {
  const int labels = 22;   // track numbers
  return {labels + m_maxSectors * m_cell + 1, static_cast<int>(std::max<std::size_t>(1, m_map.size())) * m_cell + 1};
}

QSize SectorMap::minimumSizeHint() const { return sizeHint(); }

QPoint SectorMap::cellCenter(int track, int sector) const {
  return {22 + sector * m_cell + m_cell / 2, (track - 1) * m_cell + m_cell / 2};
}

QColor SectorMap::colorFor(int use) const {
  switch (use) {
    case c64::sectoruse::Free:
      return QColor(0x40, 0x40, 0x40);
    case c64::sectoruse::System:
      return QColor(0xEE, 0xDD, 0x55);
    case c64::sectoruse::Orphan:
      return QColor(0xDD, 0x88, 0x33);
    case c64::sectoruse::Unallocated:
      return QColor(0xFF, 0x30, 0x30);
    case c64::sectoruse::CrossLinked:
      return QColor(0xFF, 0x00, 0xFF);
    default:
      break;
  }
  static const QColor files[] = {QColor(0x55, 0xA0, 0xFF), QColor(0x66, 0xCC, 0x66), QColor(0x30, 0xC0, 0xC0),
                                 QColor(0xA0, 0x80, 0xFF), QColor(0x80, 0xB0, 0x40), QColor(0x50, 0x80, 0xC0)};
  QColor c = files[use % 6];
  return m_highlight.isEmpty() || m_highlight.contains(use) ? c : c.darker(220);
}

QString SectorMap::describe(int track, int sector) const {
  if (track < 1 || track > static_cast<int>(m_map.size())) return {};
  const auto& row = m_map[static_cast<std::size_t>(track - 1)];
  if (sector < 0 || sector >= static_cast<int>(row.size())) return {};
  const int use = row[static_cast<std::size_t>(sector)];
  QString what;
  switch (use) {
    case c64::sectoruse::Free:
      what = tr("free");
      break;
    case c64::sectoruse::System:
      what = tr("header, BAM or directory");
      break;
    case c64::sectoruse::Orphan:
      what = tr("allocated, but used by no file");
      break;
    case c64::sectoruse::Unallocated:
      what = tr("used, but free in the BAM");
      break;
    case c64::sectoruse::CrossLinked:
      what = tr("used by more than one file");
      break;
    default:
      what = use < m_names.size() ? QString("\"%1\"").arg(m_names[use]) : tr("file %1").arg(use);
      break;
  }
  QString text = tr("Track %1, sector %2: %3").arg(track).arg(sector).arg(what);
  if (track <= static_cast<int>(m_status.size()) &&
      sector < static_cast<int>(m_status[static_cast<std::size_t>(track - 1)].size())) {
    const auto st = m_status[static_cast<std::size_t>(track - 1)][static_cast<std::size_t>(sector)];
    text += st == c64::GcrStatus::Ok ? tr(" (GCR ok)") : tr(" - GCR: %1").arg(QString::fromLatin1(c64::toString(st)));
  }
  return text;
}

void SectorMap::paintEvent(QPaintEvent*) {
  QPainter p(this);
  p.fillRect(rect(), palette().window());
  QFont f = font();
  f.setPixelSize(std::max(6, m_cell));
  p.setFont(f);
  for (std::size_t t = 0; t < m_map.size(); ++t) {
    const int y = static_cast<int>(t) * m_cell;
    if ((t + 1) % 5 == 0 || t == 0) {
      p.setPen(palette().color(QPalette::WindowText));
      p.drawText(QRect(0, y - 2, 20, m_cell + 4), Qt::AlignRight | Qt::AlignVCenter, QString::number(t + 1));
    }
    for (std::size_t s = 0; s < m_map[t].size(); ++s) {
      const QRect cell(22 + static_cast<int>(s) * m_cell, y, m_cell - 1, m_cell - 1);
      p.fillRect(cell, colorFor(m_map[t][s]));
      if (t < m_status.size() && s < m_status[t].size() && m_status[t][s] != c64::GcrStatus::Ok) {
        p.fillRect(cell, errorColor());   // the sector could not be read from the GCR
        p.setPen(Qt::white);
        p.drawLine(cell.topLeft(), cell.bottomRight());
        p.drawLine(cell.topRight(), cell.bottomLeft());
      }
    }
  }
}

bool SectorMap::event(QEvent* e) {
  if (e->type() == QEvent::ToolTip) {
    auto* he = static_cast<QHelpEvent*>(e);
    const int s = (he->pos().x() - 22) / m_cell, t = he->pos().y() / m_cell + 1;
    const QString text = he->pos().x() >= 22 ? describe(t, s) : QString();
    if (text.isEmpty()) QToolTip::hideText();
    else QToolTip::showText(he->globalPos(), text, this);
    return true;
  }
  return QWidget::event(e);
}

// ====================================================================== MediaEditor

namespace {
struct MediaSnapshot : DocumentEditor::Snapshot {
  std::optional<c64::CbmDisk> disk;
  std::optional<c64::T64> tape;
};
}  // namespace

MediaEditor::MediaEditor(QWidget* parent) : DocumentEditor(parent) {
  auto* root = new QVBoxLayout(this);

  auto* tools = new gfx::ToolRow(this);
  tools->setObjectName("MediaToolRow");
  auto add = [&](const char* name, const QString& text, const QString& tip, QKeySequence key = {}) {
    QAction* a = tools->addAction(text);
    a->setObjectName(name);
    a->setToolTip(tip);
    if (!key.isEmpty()) {
      a->setShortcut(key);
      a->setShortcutContext(Qt::WidgetWithChildrenShortcut);
      addAction(a);
    }
    return a;
  };
  connect(add("actionAddFiles", tr("Add Files…"), tr("Copy files from your Mac onto the image (or drag them in)")),
          &QAction::triggered, this, [this] { addFiles(chooseFilesToAdd()); });
  connect(add("actionExtract", tr("Extract…"), tr("Copy the selected files to a folder (or drag them to Finder)")),
          &QAction::triggered, this, [this] {
            const ExportChoice choice = chooseExtractDirectory();
            if (!choice.path.isEmpty()) includeExported(choice, extractTo(choice.path));
          });
  connect(add("actionDelete", tr("Delete"), tr("Scratch the selected files"), QKeySequence::Delete), &QAction::triggered, this,
          [this] { deleteSelected(); });
  connect(add("actionRename", tr("Rename…"), tr("Rename the selected file")), &QAction::triggered, this, [this] {
    const auto sel = selectedRows();
    if (sel.size() != 1) return;
    const QString name = askNewName(entryName(sel[0]));
    if (!name.isEmpty()) renameSelected(name);
  });
  connect(add("actionEditBytes", tr("Edit Bytes…"),
              tr("Open the selected file in the byte editor; saving there writes it back here")),
          &QAction::triggered, this, [this] {
            const auto sel = selectedRows();
            if (sel.size() == 1) emit editBytesRequested(sel[0]);
          });
  tools->addSeparator();
  connect(add("actionMoveUp", tr("Move Up"), tr("Move the selected file up in the directory")), &QAction::triggered, this,
          [this] { moveSelected(true); });
  connect(add("actionMoveDown", tr("Move Down"), tr("Move the selected file down in the directory")), &QAction::triggered, this,
          [this] { moveSelected(false); });
  auto* typeButton = new QToolButton;
  typeButton->setObjectName("buttonFileType");
  typeButton->setText(tr("Type ▾"));
  typeButton->setToolTip(tr("File type, locked and closed flags of the selected files"));
  typeButton->setAutoRaise(true);
  tools->addWidget(typeButton);
  connect(typeButton, &QToolButton::clicked, this, &MediaEditor::showTypeMenu);
  connect(add("actionValidate", tr("Validate…"), tr("Check every file against the BAM, and repair it")), &QAction::triggered,
          this, [this] {
            const QStringList problems = validateDisk(false);
            if (problems.isEmpty()) {
              emit message(tr("%1: no problems found").arg(QFileInfo(filePath()).fileName()));
              return;
            }
            if (askRepair(problems.join('\n'))) validateDisk(true);
          });
  connect(add("actionNewRel", tr("New REL File…"),
              tr("Make a relative file: records of a fixed length the C64 can read and write in any order")),
          &QAction::triggered, this, [this] {
            if (auto spec = askNewRel()) {
              QString error;
              if (!createRelFile(*spec, &error)) emit message(error);
            }
          });
  connect(add("actionRecords", tr("Records…"), tr("Show and edit the records of the selected REL file")), &QAction::triggered,
          this, [this] {
            const auto sel = selectedRows();
            if (sel.size() != 1 || !entryRecordLength(sel[0])) return;
            const auto data = readRow(sel[0]);
            if (!data) return;
            if (auto records = editRecords(entryName(sel[0]), entryRecordLength(sel[0]), *data)) {
              QString error;
              if (*records != *data && !setRelRecords(sel[0], *records, &error)) emit message(error);
            }
          });
  tools->addSeparator();
  connect(add("actionRunFile", tr("Run File"), tr("Start VICE and load the selected file from this disk")), &QAction::triggered,
          this, [this] { runSelected(false); });
  connect(add("actionRunDisk", tr("Run Disk"), tr("Start VICE and autostart this disk (its first file)")), &QAction::triggered,
          this, [this] { runSelected(true); });
  connect(add("actionRunOnUltimate", tr("Run on Ultimate"),
              tr("Run the selected program, or mount this disk and run its first program, on the Ultimate "
                 "(Preferences > Ultimate)")),
          &QAction::triggered, this, [this] { runSelectedOnUltimate(); });
  tools->addSeparator();
  connect(add("actionConvert", tr("Save as Tape…"), tr("Write the files of this image to a tape image (.tap)")),
          &QAction::triggered, this, [this] {
            const QString suggested = QFileInfo(filePath()).absolutePath() + "/" + QFileInfo(filePath()).completeBaseName() +
                                      (m_isTap ? ".t64" : ".tap");
            const QString path = chooseConvertPath(suggested);
            if (path.isEmpty()) return;
            QString error;
            if (!convertTo(path, &error)) emit message(error);
          });
  connect(add("actionSaveDisk", tr("Save as D64…"), tr("Write this disk as a D64 image")), &QAction::triggered, this, [this] {
    const QString suggested =
        QFileInfo(filePath()).absolutePath() + "/" + QFileInfo(filePath()).completeBaseName() + (m_isG64 ? ".d64" : ".g64");
    const QString path = chooseConvertPath(suggested);
    if (path.isEmpty()) return;
    QString error;
    if (!convertTo(path, &error) && !error.isEmpty()) emit message(error);
  });
  root->addWidget(tools);

  auto* body = new QHBoxLayout;
  root->addLayout(body, 1);

  // left: the directory as the C64 lists it
  auto* listBox = new QWidget;
  listBox->setObjectName("DirectoryBox");
  auto* left = new QVBoxLayout(listBox);
  left->setContentsMargins(0, 0, 0, 0);
  left->setSpacing(0);
  QPalette blue = palette();
  blue.setColor(QPalette::Window, kBlue);
  m_header = new QLabel;
  m_header->setObjectName("DiskHeader");
  m_footer = new QLabel;
  m_footer->setObjectName("BlocksFree");
  for (QLabel* l : {m_header, m_footer}) {
    l->setAutoFillBackground(true);
    l->setPalette(blue);
    l->setFixedHeight(kCharPx + 8);
    l->setContentsMargins(4, 0, 0, 0);
  }
  m_list = new DirectoryList;
  m_list->setObjectName("DirectoryList");
  left->addWidget(m_header);
  left->addWidget(m_list, 1);
  left->addWidget(m_footer);
  body->addWidget(listBox, 1);

  // right: disk name / ID, format, sector map
  auto* right = new QVBoxLayout;
  auto* diskBox = new QGroupBox(tr("Disk"));
  m_diskBox = diskBox;
  auto* form = new QFormLayout(diskBox);
  m_name = new QLineEdit;
  m_name->setObjectName("editDiskName");
  m_name->setMaxLength(16);
  m_id = new QLineEdit;
  m_id->setObjectName("editDiskId");
  m_id->setMaxLength(2);
  m_id->setFixedWidth(60);
  m_format = new QLabel;
  m_format->setObjectName("labelFormat");
  form->addRow(tr("Name:"), m_name);
  form->addRow(tr("ID:"), m_id);
  form->addRow(tr("Format:"), m_format);
  connect(m_name, &QLineEdit::editingFinished, this, [this] { setDiskName(m_name->text()); });
  connect(m_id, &QLineEdit::editingFinished, this, [this] { setDiskId(m_id->text()); });
  right->addWidget(diskBox);

  m_mapBox = new QGroupBox(tr("Sectors"));
  auto* mapLayout = new QVBoxLayout(m_mapBox);
  m_map = new SectorMap;
  m_map->setObjectName("SectorMap");
  auto* scroll = new QScrollArea;
  scroll->setWidget(m_map);
  scroll->setWidgetResizable(false);
  scroll->setFrameShape(QFrame::NoFrame);
  scroll->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOn);
  scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  scroll->setFixedWidth(22 + 40 * 6 + 1 + scroll->verticalScrollBar()->sizeHint().width() + 4);
  mapLayout->addWidget(scroll, 1);
  m_legend = new QLabel;
  m_legend->setObjectName("labelLegend");
  m_legend->setWordWrap(true);
  auto swatch = [this](int use, const QString& text) {
    return QString("<span style='background:%1'>&nbsp;&nbsp;&nbsp;</span>&nbsp;%2").arg(m_map->colorFor(use).name(), text);
  };
  m_legend->setProperty("baseText", swatch(c64::sectoruse::Free, tr("free")) + "&nbsp; " +
                                        swatch(c64::sectoruse::System, tr("BAM, directory")) + "&nbsp; " +
                                        swatch(0, tr("files")) + "<br>" + swatch(c64::sectoruse::Orphan, tr("orphaned")) +
                                        "&nbsp; " + swatch(c64::sectoruse::Unallocated, tr("not in BAM")) + "&nbsp; " +
                                        swatch(c64::sectoruse::CrossLinked, tr("cross-linked")));
  m_legend->setProperty("g64Text", QString("<br><span style='background:%1;color:white'>&nbsp;x&nbsp;</span>&nbsp;%2")
                                       .arg(SectorMap::errorColor().name(), tr("can't be read from the GCR")));
  m_legend->setText(m_legend->property("baseText").toString());
  mapLayout->addWidget(m_legend);
  right->addWidget(m_mapBox, 1);

  // TAP images: timeline and pulse histogram, and the list of blocks
  m_tapeBox = new QGroupBox(tr("Recording"));
  m_tapeBox->setObjectName("TapeBox");
  auto* tapeLayout = new QVBoxLayout(m_tapeBox);
  m_tapeMap = new TapeMap;
  m_tapeMap->setObjectName("TapeMap");
  tapeLayout->addWidget(m_tapeMap);
  m_tapeLegend = new QLabel;
  m_tapeLegend->setObjectName("labelTapeLegend");
  m_tapeLegend->setWordWrap(true);
  auto tapeSwatch = [](c64::TapeBlock::Kind kind, bool damaged, const QString& text) {
    c64::TapeBlock b;
    b.kind = kind;
    b.checksumOk = !damaged;
    return QString("<span style='background:%1'>&nbsp;&nbsp;&nbsp;</span>&nbsp;%2").arg(TapeMap::colorFor(b).name(), text);
  };
  m_tapeLegend->setText(tapeSwatch(c64::TapeBlock::Kind::Header, false, tr("header")) + "&nbsp; " +
                        tapeSwatch(c64::TapeBlock::Kind::Data, false, tr("data")) + "&nbsp; " +
                        tapeSwatch(c64::TapeBlock::Kind::Pause, false, tr("pause")) + "<br>" +
                        tapeSwatch(c64::TapeBlock::Kind::Unknown, false, tr("unknown (turbo)")) + "&nbsp; " +
                        tapeSwatch(c64::TapeBlock::Kind::Data, true, tr("checksum error")));
  tapeLayout->addWidget(m_tapeLegend);
  m_blocks = new QTreeWidget;
  m_blocks->setObjectName("tapeBlocks");
  m_blocks->setHeaderLabels({tr("Time"), tr("Block")});
  m_blocks->setRootIsDecorated(false);
  m_blocks->setUniformRowHeights(true);
  m_blocks->setSelectionMode(QAbstractItemView::SingleSelection);
  m_blocks->header()->setStretchLastSection(true);
  m_blocks->setColumnWidth(0, 46);
  m_blocks->setFixedWidth(m_tapeMap->sizeHint().width());
  tapeLayout->addWidget(m_blocks, 1);
  right->addWidget(m_tapeBox, 1);
  connect(m_blocks, &QTreeWidget::itemSelectionChanged, this, [this] {
    QList<int> blocks;
    for (auto* item : m_blocks->selectedItems()) blocks << item->data(0, Qt::UserRole).toInt();
    if (!blocks.isEmpty()) m_tapeMap->setHighlight(blocks);
  });
  connect(m_tapeMap, &TapeMap::blockClicked, this, [this](int block) {
    if (auto* item = m_blocks->topLevelItem(block)) {
      m_blocks->setCurrentItem(item);
      m_blocks->scrollToItem(item);
    }
  });
  // G64 images: the tracks as recorded
  m_g64Box = new QGroupBox(tr("GCR Tracks"));
  m_g64Box->setObjectName("G64Box");
  auto* g64Layout = new QVBoxLayout(m_g64Box);
  m_tracks = new QTreeWidget;
  m_tracks->setObjectName("g64Tracks");
  m_tracks->setHeaderLabels({tr("Track"), tr("Zone"), tr("Bytes"), tr("Sectors"), tr("Notes")});
  m_tracks->setRootIsDecorated(false);
  m_tracks->setUniformRowHeights(true);
  m_tracks->setSelectionMode(QAbstractItemView::NoSelection);
  m_tracks->header()->setStretchLastSection(true);
  m_tracks->setColumnWidth(0, 50);
  m_tracks->setColumnWidth(1, 40);
  m_tracks->setColumnWidth(2, 50);
  m_tracks->setColumnWidth(3, 55);
  m_tracks->setFixedHeight(150);
  m_tracks->setColumnWidth(4, 200);
  m_tracks->setToolTip(tr("Speed zone 3 (tracks 1-17) holds 21 sectors, 2 (18-24) 19, 1 (25-30) 18, 0 (31-) 17"));
  g64Layout->addWidget(m_tracks);
  left->addWidget(m_g64Box);   // under the directory: the sector map keeps its room
  body->addLayout(right);

  connect(m_list, &QTreeWidget::itemSelectionChanged, this, [this] {
    m_map->setHighlight(selectedRows());
    if (m_isTap) {
      QList<int> blocks;
      for (int r : selectedRows()) blocks += blocksOfRow(r);
      const QSignalBlocker b(m_blocks);
      m_blocks->clearSelection();
      m_tapeMap->setHighlight(blocks);
    }
    updateActions();
  });
  connect(m_list, &QTreeWidget::itemDoubleClicked, this, [this] { action("actionRename")->trigger(); });
  connect(m_list, &DirectoryList::filesDropped, this, [this](const QStringList& files) { addFiles(files); });
  m_list->exportForDrag = [this](const QList<int>& rowsToExport) {
    m_dragDir = std::make_unique<QTemporaryDir>();
    if (!m_dragDir->isValid()) return QStringList();
    const auto keep = selectedRows();
    selectRows(rowsToExport);
    QStringList files = extractTo(m_dragDir->path());
    selectRows(keep);
    return files;
  };

  chooseFilesToAdd = [this] {
    return QFileDialog::getOpenFileNames(this, tr("Add Files to %1").arg(QFileInfo(filePath()).fileName()),
                                         QFileInfo(filePath()).absolutePath(),
                                         tr("C64 files (*.prg *.seq *.usr *.bin);;All files (*)"));
  };
  chooseExtractDirectory = [this] { return askExportFolder(tr("Extract to"), QFileInfo(filePath()).absolutePath()); };
  askNewName = [this](const QString& current) {
    bool ok = false;
    const QString name =
        QInputDialog::getText(this, tr("Rename"), tr("New name (up to 16 characters):"), QLineEdit::Normal, current, &ok);
    return ok ? name : QString();
  };
  confirmLossySave = [this](const QString& what) {
    const QString tail = m_isTap
                             ? tr("Saving writes a clean standard tape with the files listed here; these blocks are not kept.")
                             : tr("A standard disk image keeps only the sectors as they could be read; the rest is not kept.");
    return QMessageBox::warning(this, m_isTap ? tr("Save Tape") : tr("Save Disk"), tr("%1\n\n%2 Save anyway?").arg(what, tail),
                                QMessageBox::Save | QMessageBox::Cancel, QMessageBox::Cancel) == QMessageBox::Save;
  };
  chooseConvertPath = [this](const QString& suggested) {
    const QString suffix = QFileInfo(suggested).suffix();
    const QString title = suffix == "t64"   ? tr("Save as T64")
                          : suffix == "tap" ? tr("Save as Tape")
                          : suffix == "g64" ? tr("Save as G64")
                                            : tr("Save as D64");
    const QString filter = suffix == "t64"   ? tr("Tape image (*.t64)")
                           : suffix == "tap" ? tr("Tape image (*.tap)")
                           : suffix == "g64" ? tr("GCR disk image (*.g64)")
                                             : tr("Disk image (*.d64)");
    return QFileDialog::getSaveFileName(this, title, suggested, filter);
  };
  askNewRel = [this]() -> std::optional<RelSpec> {
    NewRelDialog dialog(m_disk ? m_disk->maxRelDataBlocks() : 720, m_disk ? m_disk->freeBlocks() : 0, this);
    if (dialog.exec() != QDialog::Accepted) return std::nullopt;
    return dialog.spec();
  };
  editRecords = [this](const QString& name, int length, const c64::Bytes& records) -> std::optional<c64::Bytes> {
    RelRecordDialog dialog(name, length, records, this);
    dialog.chooseExportFile = [this, name] {
      return askExportFile(tr("Export Records"), QFileInfo(filePath()).dir().filePath(name.toLower() + ".bin"),
                           tr("Binary files (*.bin *.rel);;All files (*)"));
    };
    dialog.exported = [this](const ExportChoice& choice) { includeExported(choice, {choice.path}); };
    if (dialog.exec() != QDialog::Accepted) return std::nullopt;
    return dialog.records();
  };
  askRepair = [this](const QString& report) {
    return QMessageBox::question(this, tr("Validate"),
                                 tr("These problems were found:\n\n%1\n\nRepair the disk? Open (\"splat\") files are "
                                    "deleted and the BAM is rebuilt from the directory, like the drive's VALIDATE.")
                                     .arg(report),
                                 QMessageBox::Yes | QMessageBox::No) == QMessageBox::Yes;
  };
  updateActions();
}

MediaEditor::~MediaEditor() = default;

QAction* MediaEditor::action(const char* name) const { return findChild<QAction*>(name); }

bool MediaEditor::loadFile(const QString& path, QString* error) {
  c64::Bytes bytes;
  const QString suffix = QFileInfo(path).suffix().toLower();
  if (!readBytes(path, bytes)) {
    if (error) *error = tr("Could not read %1").arg(path);
    return false;
  }
  std::string why;
  m_disk.reset();
  m_tape.reset();
  m_isTap = false;
  m_isG64 = false;
  const bool g64Magic = bytes.size() >= 8 && std::equal(bytes.begin(), bytes.begin() + 8, "GCR-1541");
  const bool tapMagic = bytes.size() >= 12 && std::equal(bytes.begin(), bytes.begin() + 12, "C64-TAPE-RAW");
  if (suffix == "tap" || tapMagic) {
    if (auto tap = c64::Tap::parse(bytes, &why)) {
      m_isTap = true;
      m_tapVersion = tap->version == 0 ? 0 : 1;
      loadTap(*tap);
      m_tape = c64::tapeToT64(m_tapLoadedContents, QFileInfo(path).completeBaseName().toUpper().left(24).toStdString());
    }
  } else if (suffix == "g64" || g64Magic) {
    if (auto g = c64::G64::parse(bytes, &why)) {
      m_g64Loaded = c64::decodeG64(*g);
      if (m_g64Loaded.disk) {
        m_isG64 = true;
        m_disk = m_g64Loaded.disk;
      } else {
        why = "no sectors could be read";
      }
    }
  } else if (suffix == "t64") {
    m_tape = c64::T64::parse(bytes, &why);
  } else {
    m_disk = c64::CbmDisk::parse(bytes, &why);
  }
  if (!m_disk && !m_tape) {
    if (error) *error = tr("%1: %2").arg(QFileInfo(path).fileName(), QString::fromStdString(why));
    return false;
  }
  setFilePath(path);
  refreshAll();
  resetUndo();
  return true;
}

std::shared_ptr<DocumentEditor::Snapshot> MediaEditor::snapshot() const {
  auto s = std::make_shared<MediaSnapshot>();
  s->disk = m_disk;
  s->tape = m_tape;
  return s;
}

void MediaEditor::restore(const Snapshot& s) {
  const auto& m = static_cast<const MediaSnapshot&>(s);
  m_disk = m.disk;
  m_tape = m.tape;
}

c64::Bytes MediaEditor::serializeProject() const {
  if (m_isTap) return c64::encodeTape(tapeFiles(), m_tapVersion).serialize();
  if (m_isG64 && m_disk)
    if (auto g = c64::encodeG64(*m_disk)) return g->serialize();
  return m_disk ? m_disk->serialize() : m_tape ? m_tape->serialize() : c64::Bytes{};
}

std::vector<c64::TapeProgram> MediaEditor::tapeFiles() const {
  std::vector<c64::TapeProgram> out;
  if (!m_tape) return out;
  for (const auto& e : m_tape->entries)   // a tape knows programs and data files
    out.push_back(
        {e.name, e.fileType == c64::CbmFileType::SEQ ? c64::CbmFileType::SEQ : c64::CbmFileType::PRG, e.startAddress, e.data});
  return out;
}

void MediaEditor::loadTap(const c64::Tap& tap) {
  m_tapLoaded = tap;
  m_tapLoadedContents = c64::decodeTape(tap);
}

bool MediaEditor::writeDocument(const QByteArray& bytes, QString* error) {
  if (m_isTap && !m_tapLoadedContents.standardOnly()) {
    QStringList lost;
    if (m_tapLoadedContents.unknownBlocks)
      lost << tr("This tape has %n block(s) the KERNAL can't read (a turbo loader or noise)", nullptr,
                 m_tapLoadedContents.unknownBlocks);
    if (m_tapLoadedContents.damagedBlocks)
      lost << tr("%n block(s) have checksum errors", nullptr, m_tapLoadedContents.damagedBlocks);
    if (confirmLossySave && !confirmLossySave(lost.join(".\n") + ".")) {
      if (error) *error = tr("%1 was not saved").arg(QFileInfo(filePath()).fileName());
      return false;
    }
  }
  if (m_isG64 && !m_g64Loaded.standard()) {
    QStringList lost;
    for (const auto& p : m_g64Loaded.problems) lost << QString::fromStdString(p);
    if (confirmLossySave && !confirmLossySave(tr("This disk has data a standard G64 does not keep:") + "\n" + lost.join("\n"))) {
      if (error) *error = tr("%1 was not saved").arg(QFileInfo(filePath()).fileName());
      return false;
    }
  }
  if (!DocumentEditor::writeDocument(bytes, error)) return false;
  if (m_isG64)   // what is on disk now
    if (auto g = c64::G64::parse(c64::Bytes(bytes.begin(), bytes.end()))) m_g64Loaded = c64::decodeG64(*g);
  if (m_isTap)   // what is on disk now
    if (auto tap = c64::Tap::parse(c64::Bytes(bytes.begin(), bytes.end()))) loadTap(*tap);
  return true;
}

QList<int> MediaEditor::blocksOfRow(int row) const {
  QList<int> out;
  const auto& files = m_tapShownContents.files;
  if (row < 0 || row >= static_cast<int>(files.size())) return out;
  const int first = files[static_cast<std::size_t>(row)].headerBlock;
  if (first < 0) return out;
  int last = static_cast<int>(m_tapShownContents.blocks.size()) - 1;
  if (row + 1 < static_cast<int>(files.size()) && files[static_cast<std::size_t>(row) + 1].headerBlock > 0)
    last = files[static_cast<std::size_t>(row) + 1].headerBlock - 1;
  for (int b = first; b <= last; ++b) {
    const auto kind = m_tapShownContents.blocks[static_cast<std::size_t>(b)].kind;
    if (kind == c64::TapeBlock::Kind::Header || kind == c64::TapeBlock::Kind::Data) out << b;
  }
  return out;
}

void MediaEditor::refreshTape() {
  if (!m_isTap) return;
  if (isDirty()) {   // as it will be written
    m_tapShown = c64::encodeTape(tapeFiles(), m_tapVersion);
    m_tapShownContents = c64::decodeTape(m_tapShown);
  } else {
    m_tapShown = m_tapLoaded;
    m_tapShownContents = m_tapLoadedContents;
  }
  const auto& t = m_tapShownContents;
  m_tapeMap->setTape(m_tapShown, t);
  const QSignalBlocker block(m_blocks);
  m_blocks->clear();
  for (int i = 0; i < static_cast<int>(t.blocks.size()); ++i) {
    const auto& b = t.blocks[static_cast<std::size_t>(i)];
    std::uint64_t before = 0;
    for (int q = 0; q < i; ++q) before += t.blocks[static_cast<std::size_t>(q)].cycles;
    const int sec = static_cast<int>(before / c64::tapetiming::kPalClock);
    auto* item = new QTreeWidgetItem(m_blocks, {QString("%1:%2").arg(sec / 60).arg(sec % 60, 2, 10, QChar('0')),
                                                QString::fromStdString(b.describe())});
    item->setData(0, Qt::UserRole, i);
    item->setToolTip(1, tr("%1 at byte %2 of the file, %n pulse(s)", nullptr, static_cast<int>(b.pulseCount))
                            .arg(QString::fromStdString(b.describe()))
                            .arg(b.fileOffset));
    if (!b.ok()) item->setForeground(1, QColor(0xe0, 0x3a, 0x3a));
  }
  // files with problems are red in the directory
  for (int r = 0; r < m_list->topLevelItemCount() && r < static_cast<int>(t.files.size()); ++r) {
    const auto& f = t.files[static_cast<std::size_t>(r)];
    if (f.ok()) continue;
    QStringList problems;
    for (const auto& pr : f.problems) problems << QString::fromStdString(pr);
    for (int c = 0; c < 3; ++c) {
      m_list->topLevelItem(r)->setToolTip(c, problems.join('\n'));
      m_list->topLevelItem(r)->setForeground(c, QColor(0xe0, 0x3a, 0x3a));
    }
  }
  QStringList status;
  int bad = 0;
  for (const auto& f : t.files) bad += !f.ok();
  status << tr("TAP version %1, %2").arg(m_tapShown.version).arg(m_tapShown.video ? "NTSC" : "PAL");
  status << tr("%n file(s)", nullptr, static_cast<int>(t.files.size()));
  const int sec = static_cast<int>(std::lround(m_tapShown.seconds()));
  status << QString("%1:%2").arg(sec / 60).arg(sec % 60, 2, 10, QChar('0'));
  QString summary = status.join(", ");
  if (bad) summary += "\n" + tr("%n file(s) damaged", nullptr, bad);
  if (t.damagedBlocks) summary += "\n" + tr("%n block(s) with checksum errors", nullptr, t.damagedBlocks);
  else summary += "\n" + tr("all checksums ok");
  if (t.unknownBlocks)
    summary += "\n" + tr("%n unknown (turbo) block(s), %1 pulses", nullptr, t.unknownBlocks).arg(t.unknownPulses);
  m_format->setText(summary);
}

bool MediaEditor::convertTo(const QString& path, QString* error) {
  c64::Bytes out;
  const QString suffix = QFileInfo(path).suffix().toLower();
  if (suffix == "d64" || suffix == "g64") {
    if (!m_disk || m_disk->format() != c64::DiskFormat::D64) {
      if (error) *error = tr("Only 1541 disks can be written as %1").arg(suffix.toUpper());
      return false;
    }
    if (suffix == "d64") {
      if (m_isG64 && !m_g64Shown.standard() && confirmLossySave) {
        QStringList lost;
        for (const auto& p : m_g64Shown.problems) lost << QString::fromStdString(p);
        if (!confirmLossySave(tr("This disk has data a D64 does not keep:") + "\n" + lost.join("\n"))) {
          if (error) error->clear();
          return false;
        }
      }
      out = m_disk->serialize();   // sectors that failed to read keep their error codes
    } else {
      out = c64::encodeG64(*m_disk)->serialize();
    }
    if (!writeFileBytes(path, toQBytes(out), error)) return false;
    emit message(tr("Wrote %1").arg(path));
    return true;
  }
  if (path.endsWith(".t64", Qt::CaseInsensitive)) {
    if (!m_tape) {
      if (error) *error = tr("Only tapes can be written as T64 here");
      return false;
    }
    c64::T64 t = *m_tape;
    t.tapeName = QFileInfo(path).completeBaseName().toUpper().left(24).toStdString();
    out = t.serialize();
  } else {
    std::vector<c64::TapeProgram> files;
    if (m_disk) files = c64::tapePrograms(*m_disk);
    else files = tapeFiles();
    out = c64::encodeTape(files).serialize();
  }
  if (!writeFileBytes(path, toQBytes(out), error)) return false;
  emit message(tr("Wrote %1").arg(path));
  return true;
}

std::vector<MediaEditor::Row> MediaEditor::rows() const {
  std::vector<Row> out;
  if (m_disk)
    for (const auto& e : m_disk->directory()) out.push_back({e.name, e.type, e.locked, e.closed, e.blocks});
  if (m_tape)
    for (const auto& e : m_tape->entries)
      out.push_back({e.name, e.fileType, false, true, static_cast<int>((e.data.size() + 2 + 253) / 254)});
  return out;
}

c64::Bytes MediaEditor::entryPetsciiName(int row) const {
  const auto r = rows();
  return row >= 0 && row < static_cast<int>(r.size()) ? r[static_cast<std::size_t>(row)].name : c64::Bytes{};
}

c64::CbmFileType MediaEditor::entryType(int row) const {
  const auto r = rows();
  return row >= 0 && row < static_cast<int>(r.size()) ? r[static_cast<std::size_t>(row)].type : c64::CbmFileType::PRG;
}

bool MediaEditor::replaceEntryData(const c64::Bytes& name, const c64::Bytes& contents, QString* error) {
  auto fail = [&](const QString& e) {
    if (error) *error = e;
    return false;
  };
  if (m_disk) {
    c64::CbmDisk copy = *m_disk;
    const auto dir = copy.directory();
    int index = -1;
    for (int i = 0; i < static_cast<int>(dir.size()); ++i)
      if (dir[static_cast<std::size_t>(i)].name == name) index = i;
    if (index < 0) return fail(tr("\"%1\" is no longer on the disk").arg(asciiOf(name)));
    const c64::DirEntry e = dir[static_cast<std::size_t>(index)];
    copy.deleteEntry(e);
    std::string err;
    const bool written = e.type == c64::CbmFileType::REL ? copy.writeRelFile(name, e.recordLength, contents, &err)
                                                         : copy.writeFilePetscii(name, contents, e.type, &err);
    if (!written) return fail(tr("\"%1\" does not fit on the disk: %2").arg(asciiOf(name), QString::fromStdString(err)));
    // back to its place in the directory, with its flags
    auto now = copy.directory();
    int at = -1;
    for (int i = 0; i < static_cast<int>(now.size()); ++i)
      if (now[static_cast<std::size_t>(i)].name == name) at = i;
    while (at > index && copy.moveEntry(at, true)) --at;
    while (at >= 0 && at < index && copy.moveEntry(at, false)) ++at;
    if (auto moved = copy.findPetscii(name)) copy.setFlags(*moved, e.type, e.locked, e.closed);
    modify(tr("Edit bytes of \"%1\"").arg(asciiOf(name)), [&] { m_disk = copy; });
    return true;
  }
  if (m_tape) {
    for (auto& entry : m_tape->entries) {
      if (entry.name != name) continue;
      if (entry.fileType == c64::CbmFileType::PRG && contents.size() < 2)
        return fail(tr("A program needs its 2-byte load address"));
      modify(tr("Edit bytes of \"%1\"").arg(asciiOf(name)), [&] {
        if (entry.fileType == c64::CbmFileType::PRG) {
          entry.startAddress = static_cast<std::uint16_t>(contents[0] | contents[1] << 8);
          entry.data.assign(contents.begin() + 2, contents.end());
        } else {
          entry.data = contents;
        }
      });
      return true;
    }
    return fail(tr("\"%1\" is no longer on the tape").arg(asciiOf(name)));
  }
  return fail(tr("No image"));
}

void MediaEditor::refreshG64() {
  if (!m_isG64) {
    m_map->setStatus({});
    return;
  }
  if (isDirty() && m_disk) {   // as it will be written
    if (auto g = c64::encodeG64(*m_disk)) m_g64Shown = c64::decodeG64(*g);
  } else {
    m_g64Shown = m_g64Loaded;
  }
  const auto& c = m_g64Shown;
  m_map->setStatus(c.status);
  m_tracks->clear();
  for (const auto& t : c.tracks) {
    const QString number = t.halfTrack % 2 ? QString("%1.5").arg(t.halfTrack / 2 + 1) : QString::number(t.halfTrack / 2 + 1);
    QStringList notes;
    if (!t.note.empty()) notes << QString::fromStdString(t.note);
    if (t.halfTrack % 2 == 0 && t.halfTrack / 2 < static_cast<int>(c.status.size())) {
      int bad = 0;
      for (auto st : c.status[static_cast<std::size_t>(t.halfTrack / 2)]) bad += st != c64::GcrStatus::Ok;
      if (bad) notes << tr("%n bad sector(s)", nullptr, bad);
    }
    auto* item = new QTreeWidgetItem(m_tracks, {number, QString::number(t.speedZone), QString::number(t.length),
                                                QString::number(t.sectorsFound), notes.join(", ")});
    for (int col = 1; col < 4; ++col) item->setTextAlignment(col, Qt::AlignRight | Qt::AlignVCenter);
    if (!notes.isEmpty())
      for (int col = 0; col < 5; ++col) item->setForeground(col, SectorMap::errorColor());
  }
  QString summary = m_format->text();
  if (c.standard()) summary += "\n" + tr("standard GCR, every sector reads");
  for (const auto& p : c.problems) summary += "\n" + QString::fromStdString(p);
  m_format->setText(summary);
}

int MediaEditor::entryRecordLength(int row) const {
  if (!m_disk) return 0;
  const auto dir = m_disk->directory();
  if (row < 0 || row >= static_cast<int>(dir.size())) return 0;
  const auto& e = dir[static_cast<std::size_t>(row)];
  return e.type == c64::CbmFileType::REL ? e.recordLength : 0;
}

bool MediaEditor::createRelFile(const RelSpec& spec, QString* error) {
  auto fail = [&](const QString& e) {
    if (error) *error = e;
    return false;
  };
  if (!m_disk) return fail(tr("REL files live on disks"));
  const c64::Bytes name = c64::asciiToPetsciiName(spec.name.trimmed().toStdString());
  if (hasName(name)) return fail(tr("There already is a file named \"%1\"").arg(asciiOf(name)));
  c64::CbmDisk copy = *m_disk;
  std::string why;
  if (!copy.writeRelFile(name, spec.recordLength,
                         c64::CbmDisk::emptyRecords(spec.recordLength, static_cast<std::size_t>(std::max(1, spec.records))),
                         &why))
    return fail(QString::fromStdString(why));
  modify(tr("New REL file \"%1\"").arg(asciiOf(name)), [&] { m_disk = copy; });
  selectRows({entryCount() - 1});
  emit message(tr("Made \"%1\": %2 records of %3 bytes").arg(asciiOf(name)).arg(spec.records).arg(spec.recordLength));
  return true;
}

bool MediaEditor::setRelRecords(int row, const c64::Bytes& records, QString* error) {
  const int length = entryRecordLength(row);
  if (!length) {
    if (error) *error = tr("Not a REL file");
    return false;
  }
  return replaceEntryData(entryPetsciiName(row), records, error);
}

int MediaEditor::entryCount() const { return static_cast<int>(rows().size()); }

QString MediaEditor::entryName(int row) const {
  const auto r = rows();
  return row >= 0 && row < static_cast<int>(r.size()) ? asciiOf(r[static_cast<std::size_t>(row)].name) : QString();
}

QList<int> MediaEditor::selectedRows() const {
  QList<int> out;
  for (auto* item : m_list->selectedItems()) out << m_list->indexOfTopLevelItem(item);
  std::sort(out.begin(), out.end());
  return out;
}

void MediaEditor::selectRows(const QList<int>& list) {
  m_list->clearSelection();
  for (int r : list)
    if (auto* item = m_list->topLevelItem(r)) item->setSelected(true);
  if (!list.isEmpty())
    if (auto* item = m_list->topLevelItem(list.first())) m_list->setCurrentItem(item, 0, QItemSelectionModel::NoUpdate);
}

void MediaEditor::refreshAll() {
  const QList<int> keep = selectedRows();
  const auto all = rows();
  const QSignalBlocker block(m_list);
  m_list->clear();
  QStringList names;
  for (const auto& r : all) {
    const std::string blocks = std::to_string(r.blocks);
    c64::Bytes quoted{'"'};
    quoted.insert(quoted.end(), r.name.begin(), r.name.end());
    quoted.push_back('"');
    const c64::Bytes type = typeText(r.type, r.locked, r.closed);
    auto* item = new QTreeWidgetItem(m_list, {QString::fromStdString(blocks), "\"" + asciiOf(r.name) + "\"",
                                              QString::fromLatin1(reinterpret_cast<const char*>(type.data()),
                                                                  static_cast<qsizetype>(type.size()))});
    item->setData(0, DirectoryList::kPetsciiRole, toQBytes(ascii(blocks)));
    item->setData(1, DirectoryList::kPetsciiRole, toQBytes(quoted));
    item->setData(2, DirectoryList::kPetsciiRole, toQBytes(type));
    names << asciiOf(r.name);
  }
  for (int r : keep)
    if (auto* item = m_list->topLevelItem(r)) item->setSelected(true);

  // header and footer lines, as the drive lists them
  c64::Bytes header{'0', ' ', '"'};
  c64::Bytes footer;
  QString headerText, footerText;
  if (m_disk) {
    c64::Bytes name = m_disk->diskNamePetscii();
    name.resize(16, ' ');
    c64::Bytes id = m_disk->diskIdPetscii();
    id.resize(2, ' ');
    header.insert(header.end(), name.begin(), name.end());
    header.push_back('"');
    header.push_back(' ');
    header.insert(header.end(), id.begin(), id.end());
    header.push_back(' ');
    for (char c : m_disk->dosType()) header.push_back(static_cast<std::uint8_t>(c));
    footer = ascii(std::to_string(m_disk->freeBlocks()) + " BLOCKS FREE.");
    headerText =
        QString("0 \"%1\" %2 %3")
            .arg(asciiOf(m_disk->diskNamePetscii()), asciiOf(m_disk->diskIdPetscii()), QString::fromStdString(m_disk->dosType()));
  } else if (m_tape) {
    c64::Bytes name = c64::asciiToPetsciiName(m_tape->tapeName);
    name.resize(16, ' ');
    header.insert(header.end(), name.begin(), name.end());
    header.push_back('"');
    footer = ascii(std::to_string(all.size()) + " FILES.");
    headerText = QString("0 \"%1\"").arg(QString::fromStdString(m_tape->tapeName));
  }
  footerText = QString::fromLatin1(reinterpret_cast<const char*>(footer.data()), static_cast<qsizetype>(footer.size()));
  const auto& font = PetsciiFont::instance();
  auto setLine = [&](QLabel* label, const c64::Bytes& line, const QString& text, bool reverse) {
    label->setAccessibleName(text);
    label->setToolTip(text);
    if (font.isValid()) {
      const QImage img = font.render(line, kLightBlue, kBlue, reverse);
      label->setPixmap(QPixmap::fromImage(img.scaled(img.width() * kZoom, kCharPx)));
    } else {
      label->setText(text);
      QPalette p = label->palette();
      p.setColor(QPalette::WindowText, kLightBlue);
      label->setPalette(p);
    }
  };
  setLine(m_header, header, headerText, true);
  setLine(m_footer, footer, footerText, false);

  const QSignalBlocker b1(m_name), b2(m_id);
  if (m_disk) {
    m_name->setText(asciiOf(m_disk->diskNamePetscii()));
    m_id->setText(asciiOf(m_disk->diskIdPetscii()));
    m_name->setMaxLength(16);
    m_format->setText(tr("%1, %2 tracks, %3 blocks")
                          .arg(m_isG64 ? "G64 (1541 GCR)" : c64::toString(m_disk->format()))
                          .arg(m_disk->trackCount())
                          .arg(m_disk->totalBlocks()));
    int maxSectors = 0;
    for (int t = 1; t <= m_disk->trackCount(); ++t) maxSectors = std::max(maxSectors, m_disk->sectorsOn(t));
    m_map->setNames(names);
    m_map->setMap(m_disk->sectorMap(), maxSectors);
    m_map->setHighlight(selectedRows());
  } else if (m_tape) {
    m_name->setText(QString::fromStdString(m_tape->tapeName));
    m_name->setMaxLength(24);
    m_id->clear();
    m_format->setText(tr("T64 tape, %n file(s)", nullptr, static_cast<int>(all.size())));
    m_map->setMap(noMap, 21);
  }
  m_id->setEnabled(m_disk.has_value());
  m_name->setEnabled(!m_isTap);   // a TAP file has no tape name
  if (m_isTap) m_name->setText(QFileInfo(filePath()).completeBaseName());
  m_diskBox->setTitle(m_disk ? tr("Disk") : tr("Tape"));
  if (auto* form = qobject_cast<QFormLayout*>(m_diskBox->layout())) form->setRowVisible(m_id, m_disk.has_value());
  m_mapBox->setVisible(m_disk.has_value());
  m_tapeBox->setVisible(m_isTap);
  m_g64Box->setVisible(m_isG64);
  m_legend->setText(m_legend->property("baseText").toString() + (m_isG64 ? m_legend->property("g64Text").toString() : QString()));
  refreshTape();
  refreshG64();
  updateActions();
}

void MediaEditor::updateActions() {
  const auto sel = selectedRows();
  const auto all = rows();
  const bool any = !sel.isEmpty();
  bool hasRel = false;
  for (int r : sel) hasRel = hasRel || all[static_cast<std::size_t>(r)].type == c64::CbmFileType::REL;
  action("actionExtract")->setEnabled(any);
  action("actionDelete")->setEnabled(any);
  action("actionRename")->setEnabled(sel.size() == 1);
  action("actionEditBytes")->setEnabled(sel.size() == 1);
  action("actionNewRel")->setVisible(m_disk.has_value());
  action("actionRecords")->setVisible(m_disk.has_value());
  action("actionRecords")->setEnabled(sel.size() == 1 && hasRel);
  const bool d64 = m_disk && m_disk->format() == c64::DiskFormat::D64;
  action("actionSaveDisk")->setVisible(d64);
  action("actionSaveDisk")->setText(m_isG64 ? tr("Save as D64…") : tr("Save as G64…"));
  action("actionSaveDisk")
      ->setToolTip(m_isG64 ? tr("Write the sectors of this disk to a D64 image")
                           : tr("Write this disk as a G64 image (the GCR stream a 1541 reads)"));
  action("actionMoveUp")->setEnabled(sel.size() == 1 && sel[0] > 0);
  action("actionMoveDown")->setEnabled(sel.size() == 1 && sel[0] + 1 < static_cast<int>(all.size()));
  action("actionValidate")->setEnabled(m_disk.has_value());
  action("actionRunFile")->setEnabled(sel.size() == 1 && !hasRel);
  action("actionRunDisk")->setEnabled(!all.empty());
  action("actionRunDisk")->setText(m_disk ? tr("Run Disk") : tr("Run Tape"));
  action("actionRunDisk")
      ->setToolTip(m_disk ? tr("Start VICE and autostart this disk (its first file)")
                          : tr("Start VICE and autostart this tape (its first file)"));
  action("actionRunFile")
      ->setToolTip(m_disk ? tr("Start VICE and load the selected file from this disk")
                          : tr("Start VICE and load the selected file from this tape"));
  {
    // a single PRG file, or a whole disk (not a whole tape: the Ultimate's API has no tape)
    const bool prg = sel.size() == 1 && entryType(sel[0]) == c64::CbmFileType::PRG;
    QAction* u = action("actionRunOnUltimate");
    u->setEnabled(prg || (m_disk && !all.empty() && sel.size() != 1));
    u->setToolTip(prg      ? tr("Run the selected program on the Ultimate (Preferences > Ultimate)")
                  : m_disk ? tr("Mount this disk on the Ultimate and run its first program (select one PRG file to "
                                "run only it)")
                           : tr("Select one PRG file: the Ultimate's REST API can't play tapes"));
  }
  action("actionConvert")->setText(m_isTap ? tr("Save as T64…") : tr("Save as Tape…"));
  action("actionConvert")
      ->setToolTip(m_isTap ? tr("Write the files of this tape to a T64 image")
                           : tr("Write the files of this image to a tape image (.tap), recorded "
                                "like the KERNAL's SAVE"));
  action("actionConvert")->setEnabled(!all.empty());
  if (auto* b = findChild<QToolButton*>("buttonFileType")) b->setEnabled(any);
}

std::optional<c64::Bytes> MediaEditor::readRow(int row) const {
  if (m_disk) {
    const auto dir = m_disk->directory();
    if (row < 0 || row >= static_cast<int>(dir.size())) return std::nullopt;
    return m_disk->readFile(dir[static_cast<std::size_t>(row)]);
  }
  if (m_tape) {
    if (row < 0 || row >= static_cast<int>(m_tape->entries.size())) return std::nullopt;
    const auto& e = m_tape->entries[static_cast<std::size_t>(row)];
    if (e.fileType != c64::CbmFileType::PRG) return e.data;
    return c64::Prg{e.startAddress, e.data}.serialize();
  }
  return std::nullopt;
}

bool MediaEditor::hasName(const c64::Bytes& name, int except) const {
  const auto all = rows();
  for (std::size_t i = 0; i < all.size(); ++i)
    if (static_cast<int>(i) != except && all[i].name == name) return true;
  return false;
}

c64::Bytes MediaEditor::uniqueName(const c64::Bytes& wanted) const {
  if (!hasName(wanted)) return wanted;
  for (int n = 2;; ++n) {
    const std::string suffix = "-" + std::to_string(n);   // PETSCII has no tilde
    c64::Bytes name(wanted.begin(), wanted.begin() + static_cast<std::ptrdiff_t>(std::min(wanted.size(), 16 - suffix.size())));
    name.insert(name.end(), suffix.begin(), suffix.end());
    if (!hasName(name)) return name;
  }
}

QString MediaEditor::hostFileName(const c64::Bytes& petsciiName, c64::CbmFileType type) {
  QString base = asciiOf(petsciiName).toLower();
  for (QChar& c : base)
    if (c == '/' || c == ':' || c == '\\' || c == '?' || c == '*' || c == '"') c = '_';
  base = base.trimmed();
  if (base.isEmpty() || base.startsWith('.')) base.prepend("file");
  return base + "." + QString(c64::toString(type)).toLower();
}

int MediaEditor::addFiles(const QStringList& paths) {
  if (paths.isEmpty()) return 0;
  int added = 0;
  QStringList problems;
  const QString text = paths.size() == 1 ? tr("Add %1").arg(QFileInfo(paths[0]).fileName())
                                         : tr("Add %n file(s)", nullptr, static_cast<int>(paths.size()));
  auto before = snapshot();
  // a file that fails leaves the image as it was (writeFile rolls back)
  for (const QString& path : paths) {
    c64::Bytes contents;
    if (!readBytes(path, contents)) {
      problems << tr("Could not read %1").arg(path);
      continue;
    }
    const QString suffix = QFileInfo(path).suffix().toLower();
    const c64::CbmFileType type = suffix == "seq"   ? c64::CbmFileType::SEQ
                                  : suffix == "usr" ? c64::CbmFileType::USR
                                                    : c64::CbmFileType::PRG;
    const c64::Bytes name = uniqueName(c64::asciiToPetsciiName(c64::diskNameForFile(path.toStdString())));
    std::string why;
    if (m_disk) {
      if (!m_disk->writeFilePetscii(name, contents, type, &why)) {
        problems << QString("%1: %2").arg(QFileInfo(path).fileName(), QString::fromStdString(why));
        continue;
      }
    } else if (m_tape) {
      c64::T64Entry e{name, type, 0, contents};
      if (type == c64::CbmFileType::PRG) {
        if (auto prg = c64::Prg::parse(contents)) {
          e.startAddress = prg->loadAddress;
          e.data = prg->data;
        }
      }
      m_tape->entries.push_back(std::move(e));
    }
    ++added;
  }
  if (added) {
    pushApplied(text, before);
    refreshAll();
  }
  for (const auto& p : problems) emit message(p);
  if (added) {
    selectRows({entryCount() - 1});
    emit message(tr("Added %n file(s) to %1", nullptr, added).arg(QFileInfo(filePath()).fileName()));
  }
  return added;
}

QStringList MediaEditor::extractTo(const QString& directory) {
  QStringList written;
  const auto all = rows();
  for (int r : selectedRows()) {
    const auto contents = readRow(r);
    const Row& row = all[static_cast<std::size_t>(r)];
    if (!contents) {
      emit message(tr("\"%1\" could not be read (broken chain)").arg(asciiOf(row.name)));
      continue;
    }
    QString name = hostFileName(row.name, row.type);
    QString path = QDir(directory).filePath(name);
    for (int n = 2; QFileInfo::exists(path); ++n)   // never overwrite
      path = QDir(directory).filePath(QFileInfo(name).completeBaseName() + QString(" (%1).").arg(n) + QFileInfo(name).suffix());
    QString error;
    if (!writeFileBytes(path, toQBytes(*contents), &error)) {
      emit message(error);
      continue;
    }
    written << path;
  }
  if (!written.isEmpty() && !m_dragDir)
    emit message(tr("Extracted %n file(s) to %1", nullptr, static_cast<int>(written.size())).arg(directory));
  return written;
}

bool MediaEditor::deleteSelected() {
  const auto sel = selectedRows();
  if (sel.isEmpty()) return false;
  const QString what = sel.size() == 1 ? tr("Delete \"%1\"").arg(entryName(sel[0]))
                                       : tr("Delete %n file(s)", nullptr, static_cast<int>(sel.size()));
  modify(what, [&] {
    if (m_disk) {
      const auto dir = m_disk->directory();
      for (int r : sel) m_disk->deleteEntry(dir[static_cast<std::size_t>(r)]);
    } else if (m_tape) {
      for (auto it = sel.rbegin(); it != sel.rend(); ++it) m_tape->entries.erase(m_tape->entries.begin() + *it);
    }
  });
  const int next = std::min(sel.first(), entryCount() - 1);
  selectRows(next >= 0 ? QList<int>{next} : QList<int>{});
  return true;
}

bool MediaEditor::renameSelected(const QString& asciiName) {
  const auto sel = selectedRows();
  if (sel.size() != 1) return false;
  const c64::Bytes name = c64::asciiToPetsciiName(asciiName.trimmed().toStdString());
  if (name.empty()) return false;
  if (hasName(name, sel[0])) {
    emit message(tr("There already is a file named \"%1\"").arg(asciiOf(name)));
    return false;
  }
  if (rows()[static_cast<std::size_t>(sel[0])].name == name) return false;
  modify(tr("Rename to \"%1\"").arg(asciiOf(name)), [&] {
    if (m_disk) m_disk->rename(m_disk->directory()[static_cast<std::size_t>(sel[0])], name);
    else if (m_tape) m_tape->entries[static_cast<std::size_t>(sel[0])].name = name;
  });
  return true;
}

bool MediaEditor::moveSelected(bool up) {
  const auto sel = selectedRows();
  if (sel.size() != 1) return false;
  const int r = sel[0], other = up ? r - 1 : r + 1;
  if (other < 0 || other >= entryCount()) return false;
  modify(up ? tr("Move up") : tr("Move down"), [&] {
    if (m_disk) m_disk->moveEntry(r, up);
    else if (m_tape) std::swap(m_tape->entries[static_cast<std::size_t>(r)], m_tape->entries[static_cast<std::size_t>(other)]);
  });
  selectRows({other});
  return true;
}

bool MediaEditor::setSelectedType(c64::CbmFileType type) {
  const auto sel = selectedRows();
  if (sel.isEmpty()) return false;
  modify(tr("Change type to %1").arg(c64::toString(type)), [&] {
    if (m_disk) {
      const auto dir = m_disk->directory();
      for (int r : sel) {
        const auto& e = dir[static_cast<std::size_t>(r)];
        if (e.type != c64::CbmFileType::REL) m_disk->setFlags(e, type, e.locked, e.closed);
      }
    } else if (m_tape) {
      for (int r : sel) m_tape->entries[static_cast<std::size_t>(r)].fileType = type;
    }
  });
  return true;
}

bool MediaEditor::setSelectedFlag(bool locked, bool value) {
  const auto sel = selectedRows();
  if (sel.isEmpty() || !m_disk) return false;
  modify(locked ? (value ? tr("Lock") : tr("Unlock")) : (value ? tr("Mark closed") : tr("Mark open (splat)")), [&] {
    const auto dir = m_disk->directory();
    for (int r : sel) {
      const auto& e = dir[static_cast<std::size_t>(r)];
      m_disk->setFlags(e, e.type, locked ? value : e.locked, locked ? e.closed : value);
    }
  });
  return true;
}

void MediaEditor::showTypeMenu() {
  const auto sel = selectedRows();
  if (sel.isEmpty()) return;
  const auto all = rows();
  const Row& first = all[static_cast<std::size_t>(sel[0])];
  QMenu menu(this);
  menu.setObjectName("menuFileType");
  for (auto t : {c64::CbmFileType::PRG, c64::CbmFileType::SEQ, c64::CbmFileType::USR, c64::CbmFileType::DEL}) {
    if (m_isTap && t != c64::CbmFileType::PRG && t != c64::CbmFileType::SEQ) continue;   // all a tape knows
    QAction* a = menu.addAction(c64::toString(t));
    a->setCheckable(true);
    a->setChecked(first.type == t);
    a->setEnabled(first.type != c64::CbmFileType::REL);
    connect(a, &QAction::triggered, this, [this, t] { setSelectedType(t); });
  }
  if (first.type == c64::CbmFileType::REL) menu.addAction(tr("REL files can't change type"))->setEnabled(false);
  if (m_disk) {
    menu.addSeparator();
    QAction* lock = menu.addAction(tr("Locked (<)"));
    lock->setCheckable(true);
    lock->setChecked(first.locked);
    connect(lock, &QAction::triggered, this, [this](bool on) { setSelectedFlag(true, on); });
    QAction* closed = menu.addAction(tr("Closed (no *)"));
    closed->setCheckable(true);
    closed->setChecked(first.closed);
    connect(closed, &QAction::triggered, this, [this](bool on) { setSelectedFlag(false, on); });
  }
  menu.exec(gfx::menuPosition(sender()));
}

bool MediaEditor::setDiskName(const QString& name) {
  if (m_disk) {
    const c64::Bytes n = c64::asciiToPetsciiName(name.toStdString());
    if (n == m_disk->diskNamePetscii()) return false;
    modify(tr("Rename disk"), [&] { m_disk->setDiskNamePetscii(n); });
    return true;
  }
  if (m_tape) {
    const std::string n = name.toUpper().left(24).toStdString();
    if (n == m_tape->tapeName) return false;
    modify(tr("Rename tape"), [&] { m_tape->tapeName = n; });
    return true;
  }
  return false;
}

bool MediaEditor::setDiskId(const QString& id) {
  if (!m_disk) return false;
  const c64::Bytes n = c64::asciiToPetsciiName(id.left(2).toStdString());
  if (n == m_disk->diskIdPetscii()) return false;
  modify(tr("Change disk ID"), [&] { m_disk->setDiskIdPetscii(n); });
  return true;
}

QStringList MediaEditor::validateDisk(bool repair) {
  QStringList out;
  if (!m_disk) return out;
  c64::CbmDisk copy = *m_disk;
  for (const auto& p : copy.validate(false)) out << QString::fromStdString(p.message);
  if (repair && !out.isEmpty()) {
    modify(tr("Validate"), [&] { m_disk->validate(true); });
    emit message(tr("Repaired %1: %n problem(s)", nullptr, static_cast<int>(out.size())).arg(QFileInfo(filePath()).fileName()));
  }
  return out;
}

void MediaEditor::runSelectedOnUltimate() {
  const auto sel = selectedRows();
  if (sel.size() == 1 && entryType(sel[0]) == c64::CbmFileType::PRG) {
    const auto data = readRow(sel[0]);
    if (!data || data->size() < 3) {
      emit message(tr("Could not read %1").arg(entryName(sel[0])));
      return;
    }
    emit runOnUltimateRequested(filePath(),
                                QByteArray(reinterpret_cast<const char*>(data->data()), static_cast<qsizetype>(data->size())),
                                entryName(sel[0]));
    return;
  }
  if (!m_disk) {
    emit message(tr("Select one PRG file to run it on the Ultimate: its REST API can't play tapes."));
    return;
  }
  emit runOnUltimateRequested(filePath(), {}, {});
}

void MediaEditor::runSelected(bool wholeDisk) {
  QString name;
  if (!wholeDisk) {
    const auto sel = selectedRows();
    if (sel.size() != 1) return;
    name = entryName(sel[0]).toLower();   // VICE matches names in lower case ASCII
    if (m_isTap) {
      // a tape is played from its start: run another file from a tape holding only that file
      if (sel[0] == 0) {
        name.clear();
      } else {
        m_runDir = std::make_unique<QTemporaryDir>();
        const auto files = tapeFiles();
        const QString temp = m_runDir->filePath(
            QFileInfo(hostFileName(entryPetsciiName(sel[0]), c64::CbmFileType::PRG)).completeBaseName() + ".tap");
        QString error;
        if (!m_runDir->isValid() ||
            !writeFileBytes(temp, toQBytes(c64::encodeTape({files[static_cast<std::size_t>(sel[0])]}).serialize()), &error)) {
          emit message(error.isEmpty() ? tr("Could not write a temporary tape") : error);
          return;
        }
        emit runRequested(temp, {});
        return;
      }
    }
  }
  emit runRequested(filePath(), name);
}
