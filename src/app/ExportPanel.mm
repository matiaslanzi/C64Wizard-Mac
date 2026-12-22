// The export save window (see ExportPanel.hpp). Qt has no way to add controls to the native
// save panel, so once Qt has opened it the checkboxes go in as the panel's accessory view.
// Where there is no native panel (the offscreen tests) they are Qt checkboxes in Qt's dialog.
#include "ExportPanel.hpp"

#include <QApplication>
#include <QCheckBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QGridLayout>
#include <QTimer>

#import <AppKit/AppKit.h>

namespace {

struct Option {
  QString text;
  const char* name;
  bool checked;
  bool* result;
};

NSView* accessoryWith(NSArray<NSButton*>* boxes) {
  NSStackView* stack = [NSStackView stackViewWithViews:boxes];
  stack.orientation = NSUserInterfaceLayoutOrientationVertical;
  stack.alignment = NSLayoutAttributeLeading;
  stack.spacing = 8;
  stack.edgeInsets = NSEdgeInsetsMake(12, 20, 12, 20);
  const NSSize size = stack.fittingSize;
  stack.frame = NSMakeRect(0, 0, size.width, size.height);
  return stack;
}

ExportChoice run(QFileDialog& dialog, const ExportOffer& offer) {
  ExportChoice choice;
  QList<Option> options;
  if (offer.project)
    options << Option{dialog.fileMode() == QFileDialog::Directory ? QObject::tr("Include the files in the project")
                                                                  : QObject::tr("Include the file in the project"),
                      "checkAddToProject", true, &choice.addToProject};
  if (offer.everySave)
    options << Option{QObject::tr("Export to this file again on every save"), "checkEverySave", offer.everySaveChecked,
                      &choice.everySave};

  if (QGuiApplication::platformName() != QLatin1String("cocoa")) {
    dialog.setOption(QFileDialog::DontUseNativeDialog);
    QList<QCheckBox*> boxes;
    auto* grid = qobject_cast<QGridLayout*>(dialog.layout());
    for (const Option& o : options) {
      auto* box = new QCheckBox(o.text, &dialog);
      box->setObjectName(o.name);
      box->setChecked(o.checked);
      if (grid) grid->addWidget(box, grid->rowCount(), 0, 1, -1);
      boxes << box;
    }
    if (dialog.exec() != QDialog::Accepted) return {};
    for (qsizetype i = 0; i < options.size(); ++i) *options[i].result = boxes[i]->isChecked();
  } else {
    NSMutableArray<NSButton*>* boxes = [NSMutableArray array];
    for (const Option& o : options) {
      NSButton* box = [NSButton checkboxWithTitle:o.text.toNSString() target:nil action:nil];
      box.state = o.checked ? NSControlStateValueOn : NSControlStateValueOff;
      [boxes addObject:box];
    }
    // Qt makes the panel inside exec(): put the checkboxes in as soon as it is there
    QTimer attach;
    QObject::connect(&attach, &QTimer::timeout, &attach, [&attach, boxes] {
      if (![NSApp.modalWindow isKindOfClass:[NSSavePanel class]]) return;
      attach.stop();
      auto* panel = static_cast<NSSavePanel*>(NSApp.modalWindow);
      panel.accessoryView = accessoryWith(boxes);
      if ([panel isKindOfClass:[NSOpenPanel class]]) static_cast<NSOpenPanel*>(panel).accessoryViewDisclosed = YES;
    });
    if (!options.isEmpty()) attach.start(0);
    if (dialog.exec() != QDialog::Accepted) return {};
    for (qsizetype i = 0; i < options.size(); ++i)
      *options[i].result = boxes[static_cast<NSUInteger>(i)].state == NSControlStateValueOn;
  }
  choice.path = dialog.selectedFiles().value(0);
  return choice;
}

// an export can start in a dialog of the editor (the REL records): open on top of it
QWidget* topmost(QWidget* parent) {
  QWidget* modal = QApplication::activeModalWidget();
  return modal ? modal : parent;
}

}  // namespace

ExportChoice chooseExportFile(QWidget* parent, const QString& title, const QString& suggested, const QString& filter,
                              const ExportOffer& offer) {
  const QFileInfo file(suggested);
  QFileDialog dialog(topmost(parent), title, file.absolutePath(), filter);
  dialog.setAcceptMode(QFileDialog::AcceptSave);
  dialog.setFileMode(QFileDialog::AnyFile);
  dialog.selectFile(file.fileName());
  return run(dialog, offer);
}

ExportChoice chooseExportFolder(QWidget* parent, const QString& title, const QString& start, const ExportOffer& offer) {
  QFileDialog dialog(topmost(parent), title, start);
  dialog.setFileMode(QFileDialog::Directory);
  dialog.setOption(QFileDialog::ShowDirsOnly);
  return run(dialog, offer);
}
