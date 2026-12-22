// The directory listing of the media manager (see DirectoryList.hpp).

#include "DirectoryList.hpp"

#include "PetsciiFont.hpp"
#include "QtConversions.hpp"

#include <QDrag>
#include <QDragEnterEvent>
#include <QFileInfo>
#include <QFontDatabase>
#include <QHeaderView>
#include <QMimeData>
#include <QPainter>
#include <QScrollBar>
#include <QUrl>

#include <algorithm>

void PetsciiDelegate::paint(QPainter* p, const QStyleOptionViewItem& option, const QModelIndex& index) const {
  const bool selected = option.state & QStyle::State_Selected;
  const auto& font = PetsciiFont::instance();
  const QByteArray raw = index.data(DirectoryList::kPetsciiRole).toByteArray();
  p->save();
  p->fillRect(option.rect, selected ? c64listing::kText : c64listing::kBackground);
  if (font.isValid()) {
    const QImage img = font.render(toBytes(raw), selected ? c64listing::kBackground : c64listing::kText,
                                   selected ? c64listing::kText : c64listing::kBackground);
    const int y = option.rect.top() + (option.rect.height() - DirectoryList::kCharSize) / 2;
    p->drawImage(QRect(option.rect.left() + 4, y, img.width() * DirectoryList::kZoom, DirectoryList::kCharSize), img);
  } else {   // no ROM: plain text
    p->setPen(selected ? c64listing::kBackground : c64listing::kText);
    QFont f = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    p->setFont(f);
    p->drawText(option.rect.adjusted(4, 0, 0, 0), Qt::AlignVCenter | Qt::AlignLeft, index.data().toString());
  }
  p->restore();
}

QSize PetsciiDelegate::sizeHint(const QStyleOptionViewItem&, const QModelIndex&) const {
  return {DirectoryList::kCharSize, DirectoryList::kCharSize + 4};
}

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
  setColumnWidth(0, 6 * kCharSize);
  setColumnWidth(1, 19 * kCharSize);
  setColumnWidth(2, 6 * kCharSize);
  setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOn);
  setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
  QPalette pal = palette();
  pal.setColor(QPalette::Base, c64listing::kBackground);
  pal.setColor(QPalette::Window, c64listing::kBackground);
  setPalette(pal);
  setAutoFillBackground(true);
  setMinimumWidth(31 * kCharSize + verticalScrollBar()->sizeHint().width() + 4);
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
