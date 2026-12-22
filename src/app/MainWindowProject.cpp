// The main window's project: opening and saving it, its machine, its files and the Project panel
// (see MainWindow.hpp; Rename and Delete are in ProjectFiles.cpp).

#include "AppSettings.hpp"
#include "Branding.hpp"
#include "CodeEditor.hpp"
#include "DebugDocks.hpp"
#include "DocumentEditor.hpp"
#include "FileTypes.hpp"
#include "Keybindings.hpp"
#include "MainWindow.hpp"
#include "NewFile.hpp"
#include "QtConversions.hpp"
#include "TemplateFolder.hpp"

#include "c64core/ForeignProject.hpp"
#include "c64core/ProjectFile.hpp"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QSignalBlocker>
#include <QStandardPaths>
#include <QStatusBar>
#include <QTabWidget>
#include <QTreeWidget>

#include <map>

namespace {
constexpr const char* kMainDocument = "main.asm";   // a new project's source
constexpr int kMaxNewBinarySize = 16 * 1024 * 1024;

// OK and Cancel, as the last row of a dialog's form
void addDialogButtons(QDialog* dialog, QFormLayout* form) {
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, dialog);
  QObject::connect(buttons, &QDialogButtonBox::accepted, dialog, &QDialog::accept);
  QObject::connect(buttons, &QDialogButtonBox::rejected, dialog, &QDialog::reject);
  form->addRow(buttons);
}

c64::MachineType selectedMachine(const QComboBox* box) { return static_cast<c64::MachineType>(box->currentData().toUInt()); }

// The documents a project reopens with: those with an editor.
bool hasEditor(c64::ElementType type) {
  switch (type) {
    case c64::ElementType::AsmSource:
    case c64::ElementType::BasicSource:
    case c64::ElementType::SpriteSet:
    case c64::ElementType::CharacterSet:
    case c64::ElementType::CharacterScreen:
    case c64::ElementType::MapEditor:
    case c64::ElementType::GraphicScreen:
    case c64::ElementType::MediaManager:
    case c64::ElementType::BinaryFile:
      return true;
    default:
      return false;
  }
}

c64::ElementType graphicsElementType(const QString& path) {
  const QString suffix = filetypes::suffixOf(path);
  if (suffix == "spriteproject") return c64::ElementType::SpriteSet;
  if (suffix == "charsetproject") return c64::ElementType::CharacterSet;
  if (suffix == "charscreen") return c64::ElementType::CharacterScreen;
  if (suffix == "graphicscreen") return c64::ElementType::GraphicScreen;
  return c64::ElementType::MapEditor;
}

// Makes an element for a file, of the type its extension names.
c64::ProjectElement makeElement(const QString& path, const std::string& projectRelative, const c64::Project& project) {
  std::vector<std::string> configNames;
  for (const auto& c : project.configs) configNames.push_back(c.name);
  c64::ProjectElement el = c64::makeAsmElement(projectRelative, configNames);
  if (filetypes::isAssembler(path)) return el;
  el.assembler = c64::AssemblerType::Auto;
  if (filetypes::isBasic(path)) {
    el.type = c64::ElementType::BasicSource;
    el.basicDialect = "BASIC V2";
    return el;
  }
  el.targetType = c64::CompileTarget::None;
  el.type = filetypes::isDiskOrTape(path) ? c64::ElementType::MediaManager
            : filetypes::isGraphics(path) ? graphicsElementType(path)
                                          : c64::ElementType::BinaryFile;
  return el;
}
}  // namespace

QString MainWindow::resolve(const std::string& projectRelative) const {
  QString p = qs(projectRelative);
  p.replace('\\', '/');   // .c64 projects come from Windows
  if (QDir::isAbsolutePath(p)) return QDir::cleanPath(p);
  return QDir::cleanPath(QDir(m_baseDir).filePath(p));
}

QString MainWindow::relativeToProject(const QString& absolutePath) const {
  if (m_baseDir.isEmpty()) return absolutePath;
  const QString rel = QDir(m_baseDir).relativeFilePath(absolutePath);
  return rel.startsWith("../../") ? absolutePath : rel;   // keep far-away files absolute
}

// ====================================================================== open and save

bool MainWindow::openProject(const QString& path) {
  if (!maybeSaveAll()) return false;
  if (m_project && m_projectDirty && !m_projectPath.isEmpty()) saveProject();
  if (!loadProject(path)) return false;
  m_baseDir = QFileInfo(path).absolutePath();
  m_projectDirty = false;
  if (m_debug->isActive()) m_debug->stop();
  loadBreakpointsFromProject();
  m_watchView->setWatches(m_project->watches);
  m_disasmView->clear();
  while (m_tabs->count() > 0) {
    QWidget* w = m_tabs->widget(0);
    m_tabs->removeTab(0);
    w->deleteLater();
  }
  updateProjectTitle();
  settings::addRecentProject(path);
  refreshTree();
  refreshBreakpointsView();
  if (unsupportedMachine()) offerSupportedMachine();

  // reopen documents that were open when the project was saved
  for (const auto& el : m_project->elements)
    if (el.open && hasEditor(el.type)) openFile(resolve(el.file));

  logForeignAssemblers(filetypes::isForeignProject(path));
  return true;
}

// Reads the project file into m_project, or says why it can't.
bool MainWindow::loadProject(const QString& path) {
  const std::string p = path.toStdString();
  if (filetypes::isForeignProject(path)) {
    auto r = c64::importForeignProjectFile(p);
    if (!r.project) {
      QMessageBox::warning(this, tr("Import failed"), qs(r.error));
      return false;
    }
    for (const auto& w : r.warnings) log(tr("Warning: %1").arg(qs(w)));
    m_project = std::move(r.project);
    m_projectPath.clear();
    log(tr("Imported C64 Studio project %1").arg(path));
  } else {
    auto r = c64::loadProjectFile(p);
    if (!r.project) {
      QMessageBox::warning(this, tr("Open failed"), qs(r.error));
      return false;
    }
    m_project = std::move(r.project);
    m_projectPath = path;
    log(tr("Opened %1").arg(path));
  }
  return true;
}

// The project's machine isn't one VICE emulates: says so and offers to switch it to the C64.
void MainWindow::offerSupportedMachine() {
  const QString name = qs(c64::machines::displayName(m_project->machine));
  log(tr("This project is for the %1. This machine isn't supported (only machines VICE emulates): Run and Debug "
         "are off until you switch the project to the C64 (Project > Project Settings…).")
          .arg(name));
  const bool yes = askSwitchToC64 ? askSwitchToC64(name)
                                  : QMessageBox::question(this, tr("Machine not supported"),
                                                          tr("This project is for the %1. This machine isn't supported (only "
                                                             "machines VICE emulates).\n\nSwitch the project to the C64?")
                                                              .arg(name)) == QMessageBox::Yes;
  if (yes) setProjectMachine(c64::MachineType::C64, {});
}

// Kick Assembler builds everything here; sources for another assembler probably need changes.
void MainWindow::logForeignAssemblers(bool imported) {
  int foreign = 0;
  for (const auto& el : m_project->elements)
    foreign += el.type == c64::ElementType::AsmSource && el.assembler != c64::AssemblerType::KickAssembler &&
               el.assembler != c64::AssemblerType::Auto;
  // .c64 projects are mostly written for their IDE's own (ACME-like) assembler
  if (imported)
    log(
        tr("Note: this app builds with Kick Assembler. Sources written for C64 Studio's own assembler "
           "(ACME syntax) will not build until they are converted."));
  else if (foreign > 0)
    log(tr("Note: %n source(s) are set to another assembler and may not build with Kick Assembler.", nullptr, foreign));
}

bool MainWindow::saveProject() {
  if (!m_project) return false;
  if (m_projectPath.isEmpty()) {
    onSaveProjectAs();
    return !m_projectPath.isEmpty();
  }
  // remember which documents are open, in any editor: source, graphics, media, bytes
  QSet<QString> open;
  for (int i = 0; i < m_tabs->count(); ++i) open.insert(tabPath(m_tabs->widget(i)));
  for (auto& el : m_project->elements) el.open = open.contains(resolve(el.file));
  if (!c64::saveProjectFile(*m_project, m_projectPath.toStdString())) {
    QMessageBox::warning(this, tr("Save failed"), tr("Could not write %1").arg(m_projectPath));
    return false;
  }
  m_projectDirty = false;
  statusBar()->showMessage(tr("Saved project %1").arg(QFileInfo(m_projectPath).fileName()), 3000);
  return true;
}

void MainWindow::onOpen() {
  const QString path = QFileDialog::getOpenFileName(this, tr("Open Project"), m_baseDir, filetypes::openProjectFilter());
  if (!path.isEmpty()) openProjectWindow(path);
}

void MainWindow::onSaveProjectAs() {
  if (!m_project) return;
  QString suggestion = m_projectPath;
  if (suggestion.isEmpty()) suggestion = filetypes::projectFileIn(m_baseDir, qs(m_project->name));
  const QString path = QFileDialog::getSaveFileName(this, tr("Save Project"), suggestion, filetypes::projectFilter());
  if (path.isEmpty()) return;
  if (QFileInfo(path).absolutePath() != m_baseDir) log(tr("Note: element paths stay relative to %1").arg(m_baseDir));
  if (!c64::saveProjectFile(*m_project, path.toStdString())) {
    QMessageBox::warning(this, tr("Save failed"), tr("Could not write %1").arg(path));
    return;
  }
  m_projectPath = path;
  log(tr("Saved %1").arg(path));
}

void MainWindow::onExportForeignProject() {
  if (!m_project) return;
  const QString path =
      QFileDialog::getSaveFileName(this, tr("Export C64 Studio Project"), m_baseDir, filetypes::foreignProjectFilter());
  if (path.isEmpty()) return;
  if (!c64::exportForeignProjectFile(*m_project, path.toStdString())) {
    QMessageBox::warning(this, tr("Export failed"), tr("Could not write %1").arg(path));
    return;
  }
  log(tr("Exported %1").arg(path));
}

// ====================================================================== new project

void MainWindow::onNewProject() {
  QString start = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
  if (!QFileInfo::exists(start)) start = QDir::homePath();
  QString name;
  c64::MachineType machine = c64::MachineType::C64;
  QString memory;
  if (askNewProject) {
    if (!askNewProject(name, machine, memory)) return;
  } else {
    QDialog dlg(this);
    dlg.setObjectName("newProjectDialog");
    dlg.setWindowTitle(tr("New Project"));
    auto* form = new QFormLayout(&dlg);
    auto* nameEdit = new QLineEdit(tr("MyProgram"), &dlg);
    nameEdit->selectAll();
    auto* machineBox = new QComboBox(&dlg);
    auto* memoryBox = new QComboBox(&dlg);
    auto* note = new QLabel(&dlg);
    fillMachineCombos(machineBox, memoryBox, c64::MachineType::C64, {}, note);
    form->addRow(tr("Project name:"), nameEdit);
    form->addRow(tr("Machine:"), machineBox);
    form->addRow(tr("Model:"), memoryBox);
    form->addRow(note);
    addDialogButtons(&dlg, form);
    if (dlg.exec() != QDialog::Accepted) return;
    name = nameEdit->text().trimmed();
    machine = selectedMachine(machineBox);
    memory = memoryBox->currentData().toString();
  }
  if (name.isEmpty()) return;
  const QString parent = QFileDialog::getExistingDirectory(this, tr("Choose where to create the \"%1\" folder").arg(name), start);
  if (parent.isEmpty()) return;

  // a window that already has a project keeps it: the new one gets a window of its own
  MainWindow* target = m_project ? newWindow() : this;
  if (target->createProject(name, parent, machine, memory).isEmpty() && target != this) target->close();
}

QString MainWindow::createProject(const QString& name, const QString& parent, c64::MachineType machine, const QString& memory) {
  const QString dir = QDir(parent).filePath(name);
  const QString projPath = filetypes::projectFileIn(dir, name);
  const QString mainPath = QDir(dir).filePath(kMainDocument);
  if (QFileInfo::exists(projPath)) {
    QMessageBox::warning(this, tr("New Project"), tr("%1 already exists.").arg(projPath));
    return {};
  }
  if (!QDir().mkpath(dir)) {
    QMessageBox::warning(this, tr("New Project"), tr("Could not create %1").arg(dir));
    return {};
  }
  const std::string id = c64::machines::normalizedModel(machine, memory.toStdString());
  if (!QFileInfo::exists(mainPath) &&
      !writeFileBytes(mainPath, QByteArray::fromStdString(
                                    templatefolder::source(c64::templates::Kind::Project, machine, id, name.toStdString())))) {
    QMessageBox::warning(this, tr("New Project"), tr("Could not write %1").arg(mainPath));
    return {};
  }
  c64::Project p = c64::createKickAssProject(name.toStdString(), kMainDocument);
  p.machine = machine;
  if (machine == c64::MachineType::VIC20) p.memory = id;
  else p.model = id;
  if (!c64::saveProjectFile(p, projPath.toStdString())) {
    QMessageBox::warning(this, tr("New Project"), tr("Could not write %1").arg(projPath));
    return {};
  }
  if (!openProject(projPath)) return {};
  log(tr("Created project %1. Press %2 to build and run it.").arg(projPath, keybindings::label("actionBuildAndRun")));
  return projPath;
}

// ====================================================================== machine

void MainWindow::fillMachineCombos(QComboBox* machineBox, QComboBox* modelBox, c64::MachineType current, const QString& model,
                                   QLabel* note) {
  machineBox->setObjectName("comboMachine");
  modelBox->setObjectName("comboModel");
  for (auto m : c64::machines::supported()) machineBox->addItem(qs(c64::machines::displayName(m)), static_cast<unsigned>(m));
  machineBox->setCurrentIndex(std::max(0, machineBox->findData(static_cast<unsigned>(current))));
  if (note) {
    note->setObjectName("machineNote");
    note->setWordWrap(true);
  }
  // the models follow the machine; each says what VICE emulates and what it means for the code
  auto fill = [machineBox, modelBox, note](const QString& want) {
    const auto m = selectedMachine(machineBox);
    const QSignalBlocker block(modelBox);
    modelBox->clear();
    for (const auto& x : c64::machines::models(m)) modelBox->addItem(qs(x.name), qs(x.id));
    modelBox->setEnabled(modelBox->count() > 1);
    modelBox->setCurrentIndex(std::max(0, modelBox->findData(qs(c64::machines::normalizedModel(m, want.toStdString())))));
    if (note) {
      const std::string id = modelBox->currentData().toString().toStdString();
      QString text = tr("Runs in VICE's %1. BASIC: %2, programs start at $%3.")
                         .arg(qs(c64::machines::viceProgram(m, id)), qs(c64::machines::basicName(m, id)))
                         .arg(c64::machines::basicStart(m, id), 4, 16, QLatin1Char('0'));
      if (!c64::machines::kickAssSupportsFullCpu(m, id)) text += " " + tr("Kick Assembler has no 65816: write 6502 code.");
      if (m == c64::MachineType::CBM) text += " " + tr("The starter copies its code to bank 15, where the KERNAL is.");
      note->setText(text);
    }
  };
  fill(model);
  connect(machineBox, &QComboBox::currentIndexChanged, modelBox, [fill] { fill({}); });
  connect(modelBox, &QComboBox::currentIndexChanged, modelBox, [fill, modelBox] { fill(modelBox->currentData().toString()); });
}

bool MainWindow::unsupportedMachine() const { return m_project && !c64::machines::isSupported(m_project->machine); }

c64::MachineType MainWindow::machine() const {
  if (!m_project || !c64::machines::isSupported(m_project->machine)) return c64::MachineType::C64;
  // the Commodore 116 is a Plus/4 model (a C16 with another case)
  return m_project->machine == c64::MachineType::Commodore116 ? c64::MachineType::Plus4 : m_project->machine;
}

std::string MainWindow::model() const {
  if (!m_project || unsupportedMachine()) return {};
  return c64::machines::projectModel(*m_project);
}

void MainWindow::updateProjectTitle() {
  updateUltimateActions();
  if (m_breakpointsView) m_breakpointsView->setRasterAvailable(machineHasRaster());
  if (!m_project) {
    setWindowTitle(branding::appName());
    return;
  }
  QString title = qs(m_project->name);
  const QString m = machineTitle();
  if (!m.isEmpty()) title += " (" + m + ")";
  setWindowTitle(title + " — " + branding::appName());
}

QString MainWindow::machineTitle() const {
  if (!m_project) return {};
  const c64::MachineType m = machine();
  const std::string id = model();
  QString name = qs(c64::machines::displayName(m));
  switch (m) {
    case c64::MachineType::C64:
      return id == "dtv" ? tr("C64 DTV") : id == "scpu" ? tr("C64 with SuperCPU") : QString();
    case c64::MachineType::VIC20:
      return id.empty()
                 ? name
                 : name + " " +
                       qs(c64::machines::vic20MemoryName(c64::vic20MemoryFromString(id).value_or(c64::Vic20Memory::Unexpanded)));
    case c64::MachineType::C128:
      return id == "80" ? name + tr(", 80 columns") : name;
    case c64::MachineType::Plus4:
      return id == "c16" ? tr("C16") : tr("Plus/4");
    case c64::MachineType::PET:
      return tr("PET %1").arg(id.empty() ? QStringLiteral("4032") : qs(id));
    case c64::MachineType::CBM:
      return tr("CBM %1").arg(id.empty() ? QStringLiteral("610") : qs(id));
    default:
      return name;
  }
}

void MainWindow::setProjectMachine(c64::MachineType m, const QString& model) {
  if (!m_project) return;
  const std::string id = c64::machines::normalizedModel(m, model.toStdString());
  const std::string mem = m == c64::MachineType::VIC20 ? id : std::string();
  const std::string mod = m == c64::MachineType::VIC20 ? std::string() : id;
  if (m_project->machine == m && m_project->memory == mem && m_project->model == mod) return;
  m_project->machine = m;
  m_project->memory = mem;
  m_project->model = mod;
  m_projectDirty = true;
  saveProject();
  updateProjectTitle();
  log(tr("Machine: %1. Build, Run and Debug use %2.")
          .arg(machineTitle().isEmpty() ? qs(c64::machines::displayName(m)) : machineTitle(), emulatorName(m)));
}

QString MainWindow::emulatorName(c64::MachineType m) const {
  return tr("VICE (%1)").arg(qs(c64::machines::viceProgram(m, m == machine() ? model() : std::string())));
}

void MainWindow::showProjectSettings() {
  if (!m_project) {
    QMessageBox::information(this, tr("Project Settings"), tr("Open or create a project first."));
    return;
  }
  QDialog dlg(this);
  dlg.setObjectName("projectSettingsDialog");
  dlg.setWindowTitle(tr("Project Settings"));
  auto* form = new QFormLayout(&dlg);
  auto* machineBox = new QComboBox(&dlg);
  auto* memoryBox = new QComboBox(&dlg);
  auto* machineNote = new QLabel(&dlg);
  fillMachineCombos(machineBox, memoryBox, machine(), qs(model()), machineNote);
  form->addRow(tr("Machine:"), machineBox);
  form->addRow(tr("Model:"), memoryBox);
  form->addRow(machineNote);
  auto* note = new QLabel(tr("The machine sets where BASIC programs load, the BASIC version and the emulator for Run "
                             "and Debug. Your sources are not changed: a program written for another machine keeps "
                             "its own start address and CPU."),
                          &dlg);
  note->setWordWrap(true);
  form->addRow(note);
  addDialogButtons(&dlg, form);
  if (projectSettingsHook) {
    projectSettingsHook(&dlg);
    if (dlg.result() != QDialog::Accepted) return;
  } else if (dlg.exec() != QDialog::Accepted) {
    return;
  }
  setProjectMachine(selectedMachine(machineBox), memoryBox->currentData().toString());
}

// ====================================================================== files

void MainWindow::onNewFile() {
  const std::vector<newfile::Type> types = newfile::types();
  QStringList labels;
  for (const auto& t : types) labels << t.label;
  bool ok = false;
  const QString label = QInputDialog::getItem(this, tr("New File"), tr("File type:"), labels, 0, false, &ok);
  if (!ok) return;
  const newfile::Type& type = types[static_cast<std::size_t>(labels.indexOf(label))];
  const QString dir = m_baseDir.isEmpty() ? QDir::homePath() : m_baseDir;
  QString path = QFileDialog::getSaveFileName(this, tr("New File"), QDir(dir).filePath(type.fileName), type.filter);
  if (path.isEmpty()) return;
  const QString suffix = filetypes::suffixOf(type.fileName);
  if (QFileInfo(path).suffix().isEmpty()) path += "." + suffix;
  if (suffix == "bin") {
    newBinaryFile(path);
    return;
  }
  QString error;
  if (createNewFile(path, &error, type.charset).isEmpty()) {
    QMessageBox::warning(this, tr("New File"), error);
    return;
  }
  if (m_project) addToProject(path);
  openFile(path);
}

void MainWindow::newBinaryFile(const QString& path) {
  bool ok = false;
  const int size = QInputDialog::getInt(this, tr("New Binary File"), tr("Size in bytes:"), 256, 0, kMaxNewBinarySize, 1, &ok);
  if (!ok) return;
  const QString fill =
      QInputDialog::getText(this, tr("New Binary File"), tr("Fill with ($00-$ff):"), QLineEdit::Normal, "$00", &ok);
  if (!ok) return;
  QString error;
  if (!newfile::createBinary(path, size, fill, &error)) {
    QMessageBox::warning(this, tr("New File"), error);
    return;
  }
  if (m_project) addToProject(path);
  openBytes(path);
}

QString MainWindow::createNewFile(const QString& path, QString* error, newfile::CharsetStart start) {
  return newfile::create(path, machine(), model(), start, error) ? path : QString();
}

void MainWindow::onAddFiles() {
  if (!m_project) {
    QMessageBox::information(this, tr("Add Files"), tr("Create or open a project first."));
    return;
  }
  const QStringList files =
      QFileDialog::getOpenFileNames(this, tr("Add Files to Project"), m_baseDir, filetypes::sourcesFilter());
  for (const auto& f : files) addToProject(QFileInfo(f).absoluteFilePath());
}

void MainWindow::onOpenFile() {
  const QString path = QFileDialog::getOpenFileName(this, tr("Open File"), m_baseDir, filetypes::sourcesFilter());
  if (!path.isEmpty()) openFile(path);
}

bool MainWindow::projectHas(const QString& absolutePath) const {
  if (!m_project) return false;
  for (const auto& el : m_project->elements)
    if (el.type != c64::ElementType::Folder && resolve(el.file) == QDir::cleanPath(absolutePath)) return true;
  return false;
}

void MainWindow::offerProjectForExports(DocumentEditor* editor) {
  editor->hasProject = [this] { return m_project.has_value(); };
  editor->addToProject = [this](const QStringList& paths) {
    for (const QString& p : paths) addToProject(p, false);
  };
}

void MainWindow::addToProject(const QString& absolutePath, bool canBeMain) {
  if (!m_project || projectHas(absolutePath)) return;
  const std::string rel = relativeToProject(absolutePath).toStdString();
  m_project->elements.push_back(makeElement(absolutePath, rel, *m_project));
  const bool isProgram =
      !filetypes::isBasic(absolutePath) && !filetypes::isGraphics(absolutePath) && !filetypes::isDiskOrTape(absolutePath);
  if (canBeMain && m_project->mainDocument.empty() && isProgram) m_project->mainDocument = rel;
  m_projectDirty = true;
  saveProject();
  refreshTree();
}

void MainWindow::onSetMainDocument() {
  if (!m_project) return;
  QString path;
  if (auto* item = m_tree->currentItem(); item && m_tree->hasFocus()) path = item->data(0, kPathRole).toString();
  if (path.isEmpty())
    if (auto* ed = currentEditor()) path = ed->filePath();
  if (path.isEmpty()) return;
  addToProject(path);   // no-op if already in the project
  m_project->mainDocument = relativeToProject(path).toStdString();
  m_projectDirty = true;
  saveProject();
  refreshTree();
  log(tr("Main document: %1").arg(qs(m_project->mainDocument)));
}

// ====================================================================== the Project panel

void MainWindow::refreshTree() {
  m_tree->clear();
  if (!m_project) {
    updateEmptyStates();
    return;
  }
  auto* root = new QTreeWidgetItem(m_tree, {qs(m_project->name)});
  QFont bold = root->font(0);
  bold.setBold(true);
  root->setFont(0, bold);

  std::map<std::vector<std::string>, QTreeWidgetItem*> folders;
  auto parentFor = [&](const std::vector<std::string>& path) -> QTreeWidgetItem* {
    QTreeWidgetItem* parent = root;
    std::vector<std::string> prefix;
    for (const auto& part : path) {
      prefix.push_back(part);
      auto it = folders.find(prefix);
      if (it == folders.end()) it = folders.emplace(prefix, new QTreeWidgetItem(parent, {qs(part)})).first;
      parent = it->second;
    }
    return parent;
  };

  for (const auto& el : m_project->elements) {
    if (el.type == c64::ElementType::Folder) {
      auto path = el.folder;
      path.push_back(el.name);
      parentFor(path);
      continue;
    }
    const QString full = resolve(el.file);
    auto* item = new QTreeWidgetItem(parentFor(el.folder), {QFileInfo(full).fileName()});
    item->setToolTip(0, full);
    item->setData(0, kPathRole, full);
    if (!QFileInfo::exists(full)) item->setForeground(0, Qt::gray);
    if (!m_project->mainDocument.empty() && full == resolve(m_project->mainDocument)) item->setFont(0, bold);
  }
  m_tree->expandAll();
  updateEmptyStates();
}
