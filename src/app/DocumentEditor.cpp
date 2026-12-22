// The shared base of the graphics editors (see DocumentEditor.hpp).

#include "DocumentEditor.hpp"

#include <QFileInfo>
#include <QSaveFile>
#include <QUndoStack>
#include <QVBoxLayout>

namespace {

// PNG and GIF exports are for viewing: a program can't use them.
bool isPicture(const QString& path) {
  const QString suffix = QFileInfo(path).suffix().toLower();
  return suffix == "png" || suffix == "gif";
}

class SnapshotCommand : public QUndoCommand {
public:
  SnapshotCommand(const QString& text, std::shared_ptr<DocumentEditor::Snapshot> before,
                  std::shared_ptr<DocumentEditor::Snapshot> after, std::function<void(const DocumentEditor::Snapshot&)> apply)
      : QUndoCommand(text), m_before(std::move(before)), m_after(std::move(after)), m_apply(std::move(apply)) {}
  void undo() override { m_apply(*m_before); }
  void redo() override {
    if (m_first) {   // the change is already in place when the command is pushed
      m_first = false;
      return;
    }
    m_apply(*m_after);
  }

private:
  std::shared_ptr<DocumentEditor::Snapshot> m_before, m_after;
  std::function<void(const DocumentEditor::Snapshot&)> m_apply;
  bool m_first = true;
};

}  // namespace

bool writeFileBytes(const QString& path, const QByteArray& bytes, QString* error) {
  QSaveFile f(path);
  if (!f.open(QIODevice::WriteOnly) || f.write(bytes) != bytes.size() || !f.commit()) {
    if (error) *error = QObject::tr("Could not write %1").arg(path);
    return false;
  }
  return true;
}

DocumentEditor::DocumentEditor(QWidget* parent) : QWidget(parent) {
  m_undo = new QUndoStack(this);
  connect(m_undo, &QUndoStack::cleanChanged, this, [this](bool clean) { emit dirtyChanged(!clean); });
}

DocumentEditor::~DocumentEditor() {
  // QUndoStack::clear() in its destructor emits cleanChanged: nobody may hear it now
  disconnect(m_undo, nullptr, this, nullptr);
  m_undo->blockSignals(true);
}

void DocumentEditor::addTopBar(QWidget* bar) {
  if (!m_topBars) return;
  m_topBars->insertWidget(m_topBarCount++, bar);
}

bool DocumentEditor::isDirty() const { return !m_undo->isClean(); }

void DocumentEditor::writeExportTarget(const QString&, QString*) {}

bool DocumentEditor::isExportTarget(const QString& path) const {
  const QString target = exportTarget();
  return !target.isEmpty() && QFileInfo(target).absoluteFilePath() == QFileInfo(path).absoluteFilePath();
}

ExportChoice DocumentEditor::askExportFile(const QString& title, const QString& suggested, const QString& filter,
                                           bool offerEverySave) {
  ExportOffer offer;
  if (!isPicture(suggested)) {
    offer.project = hasProject && addToProject && hasProject();
    offer.everySave = offerEverySave;
    offer.everySaveChecked = isExportTarget(suggested);
  }
  return chooseExportFile(this, title, suggested, filter, offer);
}

ExportChoice DocumentEditor::askExportFolder(const QString& title, const QString& start) {
  ExportOffer offer;
  offer.project = hasProject && addToProject && hasProject();
  return chooseExportFolder(this, title, start, offer);
}

void DocumentEditor::includeExported(const ExportChoice& choice, const QStringList& paths) {
  if (choice.addToProject && addToProject && !paths.isEmpty()) addToProject(paths);
}

bool DocumentEditor::writeDocument(const QByteArray& bytes, QString* error) { return writeFileBytes(m_path, bytes, error); }

bool DocumentEditor::save(QString* error) {
  if (readOnly()) return true;   // nothing can change: the file stays exactly as it is
  finishGesture();
  const c64::Bytes bytes = serializeProject();
  if (!writeDocument(QByteArray(reinterpret_cast<const char*>(bytes.data()), static_cast<qsizetype>(bytes.size())), error))
    return false;
  if (const QString target = exportTarget(); !target.isEmpty()) {
    QString exportError;
    writeExportTarget(target, &exportError);
    emit message(exportError.isEmpty() ? tr("Exported %1").arg(target) : exportError);
  }
  m_undo->setClean();
  return true;
}

void DocumentEditor::modify(const QString& text, const std::function<void()>& change) {
  if (readOnly()) {
    emit message(tr("This file is read-only here: its mode can't be edited in C64Wizard."));
    return;
  }
  finishGesture();
  auto before = snapshot();
  change();
  pushApplied(text, before);
  refreshAll();
}

void DocumentEditor::pushApplied(const QString& text, std::shared_ptr<Snapshot> before) {
  if (readOnly()) return;
  m_undo->push(new SnapshotCommand(text, std::move(before), snapshot(), [this](const Snapshot& s) {
    restore(s);
    refreshAll();
  }));
}

void DocumentEditor::resetUndo() {
  m_undo->clear();
  m_undo->setClean();
}
