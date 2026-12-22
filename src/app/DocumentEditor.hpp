#pragma once
// Base of the graphics editors (sprites, charsets, character screens, maps): the file, undo
// through whole-project snapshots, saving (plus the export written on every save), and the
// item clipboard the Edit menu uses.

#include "ExportPanel.hpp"

#include "c64core/BinaryIO.hpp"
#include "c64core/Project.hpp"

#include <QStringList>
#include <QWidget>

#include <functional>
#include <memory>

class QUndoStack;

class DocumentEditor : public QWidget {
  Q_OBJECT
public:
  struct Snapshot {
    virtual ~Snapshot() = default;
  };

  explicit DocumentEditor(QWidget* parent = nullptr);
  ~DocumentEditor() override;

  // Opens the file (or starts an empty project if the file does not exist yet).
  virtual bool loadFile(const QString& path, QString* error = nullptr) = 0;
  // Shown but not edited (a mode of a machine C64Wizard doesn't support): changes are refused.
  virtual bool readOnly() const { return false; }
  bool save(QString* error = nullptr);
  QString filePath() const { return m_path; }
  void setFilePath(const QString& path) { m_path = path; }   // when loading, or renamed on disk
  bool isDirty() const;
  QUndoStack* undoStack() const { return m_undo; }

  // Edit > Copy / Paste
  virtual void copyItem() {}
  virtual bool pasteItem() { return false; }
  // A paste still floating (being moved into place): finishGesture() keeps it as one undo
  // step (done before any other change and before saving); cancelGesture() takes it away
  // and is what Undo does first. False: nothing was floating.
  virtual bool finishGesture() { return false; }
  virtual bool cancelGesture() { return false; }

  // The file written on every save (absolute path, empty for none). Sprite sets and charsets
  // keep it in their file; screens and maps get it from the project element's target file.
  virtual QString exportTarget() const { return m_exportTarget; }
  // The open project's machine and model (Load ROM Charset uses its characters).
  void setMachine(c64::MachineType machine, const std::string& model) {
    m_machine = machine;
    m_model = model;
  }
  c64::MachineType machine() const { return m_machine; }
  const std::string& machineModel() const { return m_model; }
  void setExportTarget(const QString& absolutePath) { m_exportTarget = absolutePath; }
  // A bar above the editor (Live on Ultimate); editors without a top bar layout ignore it.
  void addTopBar(QWidget* bar);

  // Set by the main window: whether a project is open, and adding exported files to it. An
  // editor without them doesn't offer it.
  std::function<bool()> hasProject;
  std::function<void(const QStringList& paths)> addToProject;

signals:
  void dirtyChanged(bool dirty);
  void message(const QString& text);

protected:
  virtual std::shared_ptr<Snapshot> snapshot() const = 0;
  virtual void restore(const Snapshot& s) = 0;
  virtual c64::Bytes serializeProject() const = 0;
  virtual void writeExportTarget(const QString& path, QString* error);
  // Stores the saved bytes; the default writes the file (the byte editor of a file inside a
  // disk image writes it into the image instead).
  virtual bool writeDocument(const QByteArray& bytes, QString* error);
  virtual void refreshAll() = 0;

  // The save window of an export. It offers to include the file in the project (not for
  // pictures, which are only for viewing) and, if the editor can, to export on every save.
  ExportChoice askExportFile(const QString& title, const QString& suggested, const QString& filter, bool offerEverySave = false);
  ExportChoice askExportFolder(const QString& title, const QString& start);
  // Call when the files are written: adds them to the project if that was chosen.
  void includeExported(const ExportChoice& choice, const QStringList& paths);
  // Whether path is the file written on every save.
  bool isExportTarget(const QString& path) const;

  // Runs change() and records it as one undo step (then refreshes everything).
  void modify(const QString& text, const std::function<void()>& change);
  // Records a change that is already in place (a stroke drawn live): before -> now.
  void pushApplied(const QString& text, std::shared_ptr<Snapshot> before);
  void resetUndo();   // after loading
  void setTopBarLayout(class QVBoxLayout* layout) { m_topBars = layout; }

private:
  QString m_path;
  QString m_exportTarget;
  QUndoStack* m_undo = nullptr;
  class QVBoxLayout* m_topBars = nullptr;
  int m_topBarCount = 0;
  c64::MachineType m_machine = c64::MachineType::C64;
  std::string m_model;
};

// Writes bytes to a file safely (QSaveFile); the error names the file.
bool writeFileBytes(const QString& path, const QByteArray& bytes, QString* error);
