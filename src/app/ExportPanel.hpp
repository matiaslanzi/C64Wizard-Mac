// The save window of the exports, with options of its own below the file name: "Include in the
// project" and, for some, "Export to this file again on every save". It is Qt's file dialog,
// so macOS shows its own save panel; ExportPanel.mm puts the checkboxes in that panel.
#pragma once

#include <QString>

class QWidget;

// What was chosen. An empty path means canceled.
struct ExportChoice {
  ExportChoice(const QString& file = {}) : path(file) {}   // a path alone: no options
  QString path;
  bool addToProject = false;
  bool everySave = false;   // write the file again whenever the document is saved
};

// Which options the window shows, and how they start.
struct ExportOffer {
  bool project = false;   // starts checked
  bool everySave = false;
  bool everySaveChecked = false;
};

ExportChoice chooseExportFile(QWidget* parent, const QString& title, const QString& suggested, const QString& filter,
                              const ExportOffer& offer);
// The folder files are extracted to.
ExportChoice chooseExportFolder(QWidget* parent, const QString& title, const QString& start, const ExportOffer& offer);
