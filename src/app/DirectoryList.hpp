#pragma once
// The directory of a disk or tape as the C64 lists it: blocks, name and type in the C64's
// characters. Files can be dragged in from Finder and out to it.

#include <QStyledItemDelegate>
#include <QTreeWidget>

#include <functional>

// One directory line: blocks, "name", type. Text columns hold ASCII (for accessibility and
// tests); the delegate draws the PETSCII in kPetsciiRole.
class DirectoryList : public QTreeWidget {
  Q_OBJECT
public:
  static constexpr int kPetsciiRole = Qt::UserRole + 1;
  static constexpr int kZoom = 2;                // C64 pixels -> screen pixels
  static constexpr int kCharSize = 8 * kZoom;   // of a character on screen
  explicit DirectoryList(QWidget* parent = nullptr);
  std::function<QStringList(const QList<int>& rows)> exportForDrag;   // files written for a drag out
signals:
  void filesDropped(const QStringList& paths);
protected:
  void startDrag(Qt::DropActions supportedActions) override;
  void dragEnterEvent(QDragEnterEvent* e) override;
  void dragMoveEvent(QDragMoveEvent* e) override;
  void dropEvent(QDropEvent* e) override;
};

class PetsciiDelegate : public QStyledItemDelegate {
public:
  using QStyledItemDelegate::QStyledItemDelegate;
  void paint(QPainter* p, const QStyleOptionViewItem& option, const QModelIndex& index) const override;
  QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const override;
};
