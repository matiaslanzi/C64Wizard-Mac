// The main window's editor tabs: opening files in their editors, saving and closing them (see
// MainWindow.hpp).

#include "BitmapEditor.hpp"
#include "ByteEditor.hpp"
#include "CharScreenEditor.hpp"
#include "CharsetEditor.hpp"
#include "CodeEditor.hpp"
#include "EditTools.hpp"
#include "FileTypes.hpp"
#include "Keybindings.hpp"
#include "MainWindow.hpp"
#include "MapEditor.hpp"
#include "MediaEditor.hpp"
#include "QtConversions.hpp"
#include "SpriteEditor.hpp"

#include <QDir>
#include <QFileInfo>
#include <QMessageBox>
#include <QPointer>
#include <QTabWidget>

CodeEditor* MainWindow::currentEditor() const { return qobject_cast<CodeEditor*>(m_tabs->currentWidget()); }

DocumentEditor* MainWindow::currentGraphicsEditor() const { return qobject_cast<DocumentEditor*>(m_tabs->currentWidget()); }

ByteEditor* MainWindow::currentByteEditor() const { return qobject_cast<ByteEditor*>(m_tabs->currentWidget()); }

// File path, dirty state and save of any editor tab (code or graphics).
QString MainWindow::tabPath(QWidget* w) {
  if (auto* ed = qobject_cast<CodeEditor*>(w)) return ed->filePath();
  if (auto* g = qobject_cast<DocumentEditor*>(w)) return g->filePath();
  return {};
}

bool MainWindow::tabDirty(QWidget* w) {
  if (auto* ed = qobject_cast<CodeEditor*>(w)) return ed->isDirty();
  if (auto* g = qobject_cast<DocumentEditor*>(w)) return g->isDirty();
  return false;
}

bool MainWindow::saveTab(QWidget* w) {
  bool ok = true;
  if (auto* ed = qobject_cast<CodeEditor*>(w)) {
    m_editTools->formatOnSave(ed);   // Preferences: format assembler sources on save
    ok = ed->saveFile();
  }
  if (auto* g = qobject_cast<DocumentEditor*>(w)) {
    QString error;
    ok = g->save(&error);
    if (!ok) log(error);
  }
  updateTabTitle(w);
  return ok;
}

void MainWindow::closeTab(int index) {
  QWidget* w = m_tabs->widget(index);
  auto* ed = qobject_cast<CodeEditor*>(w);
  if (tabDirty(w)) {
    const auto r =
        QMessageBox::question(this, tr("Unsaved changes"), tr("Save changes to %1?").arg(QFileInfo(tabPath(w)).fileName()),
                              QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel);
    if (r == QMessageBox::Cancel) return;
    if (r == QMessageBox::Save && !saveTab(w)) return;
  }
  if (ed) {
    collectBreakpointsFromEditors();
    storeBreakpointsInProject();
  }
  m_tabs->removeTab(index);
  if (w) w->deleteLater();
}

// ====================================================================== opening

void MainWindow::addTab(QWidget* editor, const QString& title, const QString& tip) {
  const int index = m_tabs->addTab(editor, title);
  m_tabs->setTabToolTip(index, tip);
  m_tabs->setCurrentIndex(index);
}

void MainWindow::connectDocumentEditor(DocumentEditor* editor) {
  connect(editor, &DocumentEditor::message, this, &MainWindow::log);
  connect(editor, &DocumentEditor::dirtyChanged, this, [this, editor] { updateTabTitle(editor); });
  offerProjectForExports(editor);
}

CodeEditor* MainWindow::openFile(const QString& path) {
  if (CodeEditor* ed = findTab<CodeEditor>(path)) {
    m_tabs->setCurrentWidget(ed);
    return ed;
  }
  const QString clean = QFileInfo(path).absoluteFilePath();
  if (filetypes::isGraphics(clean) || filetypes::isDiskOrTape(clean)) {
    openGraphics(clean);
    return nullptr;
  }
  if (!filetypes::isText(clean)) {
    openBytes(clean);   // programs, binaries, anything else: the byte editor
    return nullptr;
  }
  auto* ed = new CodeEditor(this);
  ed->contextTools = [this] { return m_editTools->contextActions(); };
  if (!ed->loadFile(clean)) {
    delete ed;
    QMessageBox::warning(this, tr("Open failed"), tr("Could not read %1").arg(clean));
    return nullptr;
  }
  addTab(ed, QFileInfo(clean).fileName(), clean);
  connect(ed->document(), &QTextDocument::modificationChanged, this, [this, ed] { updateTabTitle(ed); });
  applyBreakpointsToEditor(ed);
  connect(ed, &CodeEditor::breakpointToggled, this, [this, ed](int, bool) { onEditorBreakpointToggled(ed); });
  connect(ed, &CodeEditor::breakpointChanged, this, [this, ed](int) { onEditorBreakpointToggled(ed); });
  connect(ed, &CodeEditor::editBreakpointRequested, this, [this, ed](int line) { editBreakpointAtLine(ed, line); });
  connect(ed, &CodeEditor::runToCursorRequested, this, [this, ed](int line) {
    ed->goToLine(line);
    runToCursor();
  });
  connect(ed, &CodeEditor::addWatchRequested, this, &MainWindow::addWatchFromEditor);
  return ed;
}

// The editor for a graphics file, a disk or a tape, connected but not loaded; null when it can't open.
DocumentEditor* MainWindow::createGraphicsEditor(const QString& path) {
  const QString suffix = filetypes::suffixOf(path);
  if (suffix == "spriteproject") return new SpriteEditor(this);
  if (suffix == "charsetproject") return new CharsetEditor(this);
  if (suffix == "charscreen") return new CharScreenEditor(this);
  if (suffix == "mapproject") return new MapEditor(this);
  if (suffix == "graphicscreen") {
    auto* bitmap = new BitmapEditor(this);
    connect(bitmap, &BitmapEditor::openRequested, this, [this](const QString& p) {
      if (m_project) addToProject(p);
      openFile(p);
    });
    return bitmap;
  }
  return filetypes::isDiskOrTape(path) ? createMediaEditor(path) : nullptr;
}

DocumentEditor* MainWindow::createMediaEditor(const QString& path) {
  if (!QFileInfo::exists(path)) {
    QMessageBox::information(this, tr("Not built yet"),
                             tr("%1 does not exist yet. Build the project (%2) to create it.")
                                 .arg(QFileInfo(path).fileName(), keybindings::label("actionBuild")));
    return nullptr;
  }
  auto* m = new MediaEditor(this);
  connect(m, &MediaEditor::editBytesRequested, this, [this, m](int row) { openImageEntryBytes(m, row); });
  connect(m, &MediaEditor::runRequested, this, [this, m](const QString& image, const QString& name) {
    if (m->isDirty()) saveTab(m);
    launchVice(name.isEmpty() ? image : image + ":" + name, {});
  });
  connect(m, &MediaEditor::runOnUltimateRequested, this,
          [this, m](const QString& image, const QByteArray& program, const QString& name) {
            if (m->isDirty()) saveTab(m);
            if (program.isEmpty()) mountAndRunOnUltimate(image);
            else runProgramOnUltimate(program, name);
          });
  return m;
}

DocumentEditor* MainWindow::openGraphics(const QString& path) {
  if (auto* open = findTab<DocumentEditor>(path)) {
    m_tabs->setCurrentWidget(open);
    return open;
  }
  const QString clean = QFileInfo(path).absoluteFilePath();
  DocumentEditor* g = createGraphicsEditor(clean);
  if (!g) return nullptr;
  connectDocumentEditor(g);
  g->setMachine(machine(), model());
  // screens, maps and bitmaps have no export file of their own: the project element's target is it
  const QString suffix = filetypes::suffixOf(clean);
  if (m_project && (suffix == "charscreen" || suffix == "mapproject" || suffix == "graphicscreen"))
    for (const auto& el : m_project->elements)
      if (resolve(el.file) == QDir::cleanPath(clean) && !el.targetFile.empty()) g->setExportTarget(resolve(el.targetFile));
  QString error;
  if (!g->loadFile(clean, &error)) {
    delete g;
    QMessageBox::warning(this, tr("Open failed"), error);
    return nullptr;
  }
  addTab(g, QFileInfo(clean).fileName(), clean);
  addLiveBar(g);
  return g;
}

void MainWindow::addByteEditorTab(ByteEditor* editor, const QString& title, const QString& tip) {
  connectDocumentEditor(editor);
  addTab(editor, title, tip);
  editor->setFocus();
}

ByteEditor* MainWindow::openByteTab(const QString& path) {
  for (ByteEditor* b : openTabs<ByteEditor>())
    if (b->filePath() == path) {
      m_tabs->setCurrentWidget(b);
      return b;
    }
  return nullptr;
}

ByteEditor* MainWindow::openBytes(const QString& path) {
  const QString clean = QFileInfo(path).absoluteFilePath();
  if (ByteEditor* open = openByteTab(clean)) return open;
  auto* b = new ByteEditor(this);
  QString error;
  if (!b->loadFile(clean, &error)) {
    delete b;
    QMessageBox::warning(this, tr("Open failed"), error);
    return nullptr;
  }
  addByteEditorTab(b, QFileInfo(clean).fileName(), clean);
  return b;
}

ByteEditor* MainWindow::openImageEntryBytes(MediaEditor* media, int row) {
  const c64::Bytes name = media->entryPetsciiName(row);
  const QString ascii = media->entryName(row);
  const QString title = media->filePath() + "/" + ascii;   // identifies the tab
  if (ByteEditor* open = openByteTab(title)) return open;
  const auto contents = media->entryData(row);
  if (!contents) {
    log(tr("\"%1\" could not be read").arg(ascii));
    return nullptr;
  }
  auto* b = new ByteEditor(this);
  QPointer<MediaEditor> image(media);
  b->loadBytes(title, toQByteArray(*contents), media->entryType(row) == c64::CbmFileType::PRG,
               [image, name](const QByteArray& data, QString* error) {
                 if (!image) {
                   if (error) *error = tr("The disk image's tab was closed");
                   return false;
                 }
                 return image->replaceEntryData(name, c64::Bytes(data.begin(), data.end()), error);
               });
  addByteEditorTab(b, QString("%1 (%2)").arg(ascii, QFileInfo(media->filePath()).fileName()),
                   tr("%1 in %2; saving writes it into the image (save the image to keep it)").arg(ascii, media->filePath()));
  return b;
}

// ====================================================================== titles and saving

void MainWindow::updateTabTitle(QWidget* w) {
  const int idx = m_tabs->indexOf(w);
  if (idx < 0) return;
  QString title = QFileInfo(tabPath(w)).fileName();
  if (tabDirty(w)) title += " •";
  m_tabs->setTabText(idx, title);
}

bool MainWindow::saveAll() {
  collectBreakpointsFromEditors();
  storeBreakpointsInProject();
  bool ok = true;
  for (int i = 0; i < m_tabs->count(); ++i) {
    QWidget* w = m_tabs->widget(i);
    if (tabDirty(w) && !saveTab(w)) {
      ok = false;
      log(tr("Could not save %1").arg(tabPath(w)));
    }
  }
  return ok;
}

bool MainWindow::maybeSaveAll() {
  bool dirty = false;
  for (int i = 0; i < m_tabs->count(); ++i) dirty |= tabDirty(m_tabs->widget(i));
  if (!dirty) return true;
  const auto r = QMessageBox::question(this, tr("Unsaved changes"), tr("Save all changes first?"),
                                       QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel);
  if (r == QMessageBox::Cancel) return false;
  if (r == QMessageBox::Save) return saveAll();
  return true;
}
