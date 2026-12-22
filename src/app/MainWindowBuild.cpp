// The main window's builds: Kick Assembler, BASIC through petcat, disk and tape targets, and the
// Problems list (see MainWindow.hpp).

#include "CodeEditor.hpp"
#include "FileTypes.hpp"
#include "MainWindow.hpp"
#include "MediaEditor.hpp"
#include "Preferences.hpp"
#include "QtConversions.hpp"
#include "ThemeManager.hpp"
#include "ToolPaths.hpp"

#include "c64core/Media.hpp"
#include "c64core/Tape.hpp"

#include <QDir>
#include <QDockWidget>
#include <QFile>
#include <QFileInfo>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QProcess>
#include <QRegularExpression>
#include <QStatusBar>
#include <QTreeWidget>

#include <algorithm>
#include <map>

namespace {
constexpr const char* kBuildFolder = "build";   // next to the source
constexpr int kPetcatStartMs = 5000;
constexpr int kPetcatRunMs = 30000;
constexpr int kResultMessageMs = 5000;

// Makes <source's folder>/build and returns its path.
QString makeBuildFolder(const QFileInfo& source) {
  const QString dir = QDir(source.absolutePath()).filePath(kBuildFolder);
  QDir().mkpath(dir);
  return dir;
}

QStringList argumentsOf(const std::vector<std::string>& commandLine) {
  QStringList args;
  for (std::size_t i = 1; i < commandLine.size(); ++i) args << qs(commandLine[i]);
  return args;
}

int errorCount(const std::vector<c64::Diagnostic>& diagnostics) {
  return static_cast<int>(std::count_if(diagnostics.begin(), diagnostics.end(),
                                        [](const c64::Diagnostic& d) { return d.severity == c64::Diagnostic::Severity::Error; }));
}

// petcat names BASIC line numbers: finds the lines of the file they are on.
void addFileLines(std::vector<c64::Diagnostic>& diagnostics, const QString& source) {
  QFile f(source);
  if (diagnostics.empty() || !f.open(QIODevice::ReadOnly)) return;
  static const QRegularExpression leadingNumber("^\\s*(\\d+)");
  std::map<int, int> fileLineFor;
  int n = 0;
  for (const QString& line : QString::fromUtf8(f.readAll()).split('\n')) {
    ++n;
    if (const auto m = leadingNumber.match(line); m.hasMatch()) fileLineFor.emplace(m.captured(1).toInt(), n);
  }
  for (auto& d : diagnostics)
    if (d.line == 0 && d.basicLine > 0)
      if (const auto it = fileLineFor.find(d.basicLine); it != fileLineFor.end()) d.line = it->second;
}

// The extension of a disk or tape target; empty for the others (PRG ...).
QString imageExtension(c64::CompileTarget target) {
  switch (target) {
    case c64::CompileTarget::D64:
      return ".d64";
    case c64::CompileTarget::D81:
      return ".d81";
    case c64::CompileTarget::TAP:
      return ".tap";
    case c64::CompileTarget::T64:
      return ".t64";
    default:
      return {};
  }
}

// The files of a disk (names like "DATA,s" for a sequential file) as a tape, in order.
c64::T64 makeTape(const std::string& tapeName, const std::vector<c64::DiskFile>& files) {
  c64::T64 tape;
  tape.tapeName = tapeName;
  for (const auto& f : files) {
    c64::T64Entry e;
    std::string name = f.name;
    e.fileType = c64::CbmFileType::PRG;
    if (name.size() > 2 && (name.ends_with(",s") || name.ends_with(",u"))) {
      e.fileType = name.ends_with(",s") ? c64::CbmFileType::SEQ : c64::CbmFileType::USR;
      name.resize(name.size() - 2);
    }
    e.name = c64::asciiToPetsciiName(name);
    e.data = f.contents;
    if (e.fileType == c64::CbmFileType::PRG) {
      if (auto prg = c64::Prg::parse(f.contents)) {
        e.startAddress = prg->loadAddress;
        e.data = prg->data;
      }
    }
    tape.entries.push_back(std::move(e));
  }
  return tape;
}
}  // namespace

QString MainWindow::buildSource() const {
  // a BASIC listing in front is built on its own; otherwise the project's main document
  if (auto* ed = currentEditor(); ed && filetypes::isBasic(ed->filePath())) return ed->filePath();
  if (m_project && !m_project->mainDocument.empty()) return resolve(m_project->mainDocument);
  if (auto* ed = currentEditor()) return ed->filePath();
  return {};
}

void MainWindow::build(BuildDone done) {
  if (m_buildProcess) return;   // already building
  const QString source = buildSource();
  if (source.isEmpty()) {
    const auto r =
        QMessageBox::question(this, tr("Nothing to build"),
                              tr("There is no project or source file open. Create a new project with a starter program?"),
                              QMessageBox::Yes | QMessageBox::No);
    if (r == QMessageBox::Yes) onNewProject();
    return;
  }
  if (!QFileInfo::exists(source)) {
    QMessageBox::warning(this, tr("Build"), tr("The file to build does not exist:\n%1").arg(source));
    return;
  }
  if (filetypes::isBasic(source)) {
    buildBasic(source, std::move(done));
    return;
  }
  if (!confirmAssembler(source)) return;
  const ToolPaths tools = ToolPaths::load();
  if (tools.kickAssJar.isEmpty() || !QFileInfo::exists(tools.kickAssJar)) {
    QMessageBox::warning(this, tr("Kick Assembler not found"), tr("Set the location of KickAss.jar in Preferences."));
    PreferencesDialog(this).exec();
    return;
  }
  saveAll();

  const QFileInfo src(source);
  const QString outDir = makeBuildFolder(src);

  c64::KickAssBuild b;
  b.java = tools.java.toStdString();
  b.jar = tools.kickAssJar.toStdString();
  b.source = src.absoluteFilePath().toStdString();
  b.outputDir = outDir.toStdString();
  b.asmInfoFile = QDir(outDir).filePath(src.completeBaseName() + ".info").toStdString();
  if (m_project) {
    for (const auto& cfg : m_project->configs)
      if (cfg.name == m_project->currentConfig) b.defines = c64::splitDefines(cfg.defines);
  }
  QFile::remove(qs(b.asmInfoFile));
  QFile::remove(qs(b.programPath()));   // never mistake a stale program for a fresh build

  const auto argv = b.commandLine();
  const QStringList args = argumentsOf(argv);
  clearBuildResults();
  log(qs(argv[0]) + " " + args.join(' '));
  statusBar()->showMessage(tr("Building %1…").arg(src.fileName()));
  setBuilding(true);

  m_buildProcess = new QProcess(this);
  m_buildProcess->setWorkingDirectory(src.absolutePath());
  m_buildProcess->setProcessChannelMode(QProcess::MergedChannels);
  connect(m_buildProcess, &QProcess::readyRead, this, [this] {
    m_output->moveCursor(QTextCursor::End);
    m_output->insertPlainText(QString::fromLocal8Bit(m_buildProcess->readAll()));
    m_output->moveCursor(QTextCursor::End);
  });
  auto finish = [this, b, done, source](bool started, int exitCode) {
    const QString rest = QString::fromLocal8Bit(m_buildProcess->readAll());
    if (!rest.isEmpty()) m_output->insertPlainText(rest);
    m_buildProcess->deleteLater();
    m_buildProcess = nullptr;
    setBuilding(false);
    finishKickAssBuild(b, source, started, exitCode, done);
  };
  connect(m_buildProcess, &QProcess::finished, this, [finish](int code, QProcess::ExitStatus) { finish(true, code); });
  connect(m_buildProcess, &QProcess::errorOccurred, this, [this, finish](QProcess::ProcessError e) {
    if (e == QProcess::FailedToStart && m_buildProcess) finish(false, -1);
  });
  m_buildProcess->start(qs(argv[0]), args);
}

// A source written for another assembler probably won't build: asks first.
bool MainWindow::confirmAssembler(const QString& source) {
  if (!m_project) return true;
  for (const auto& el : m_project->elements) {
    if (resolve(el.file) != source) continue;
    if (el.assembler == c64::AssemblerType::KickAssembler || el.assembler == c64::AssemblerType::Auto) continue;
    const auto r =
        QMessageBox::question(this, tr("Different assembler"),
                              tr("%1 is written for %2, but this app builds with Kick Assembler, so it will probably fail.\n\n"
                                 "Build anyway?")
                                  .arg(QFileInfo(source).fileName(), qs(c64::toString(el.assembler))),
                              QMessageBox::Yes | QMessageBox::No);
    if (r != QMessageBox::Yes) return false;
  }
  return true;
}

void MainWindow::clearBuildResults() {
  m_output->clear();
  m_problems->clear();
  for (CodeEditor* ed : openTabs<CodeEditor>()) ed->setErrorLines({});
}

void MainWindow::setBuilding(bool on) {
  m_buildAction->setEnabled(!on);
  m_runAction->setEnabled(!on);
  updateUltimateActions();
}

// Kick Assembler ended: shows its errors, writes the disk or tape and reports the result.
void MainWindow::finishKickAssBuild(const c64::KickAssBuild& b, const QString& source, bool started, int exitCode,
                                    const BuildDone& done) {
  std::vector<c64::Diagnostic> diags;
  QFile info(qs(b.asmInfoFile));
  if (info.open(QIODevice::ReadOnly)) diags = c64::parseKickAssAsmInfo(info.readAll().toStdString());
  if (diags.empty()) diags = c64::parseKickAssOutput(m_output->toPlainText().toStdString());
  showDiagnostics(diags, QFileInfo(source).absolutePath());

  const int errors = errorCount(diags);
  if (!started) log(tr("Could not start Java (%1). Check Preferences.").arg(qs(b.java)));
  QString product = qs(b.programPath());
  const bool built = started && exitCode == 0 && errors == 0 && QFileInfo::exists(product);
  const bool ok = built && putOnTarget(source, product);
  log(ok ? tr("Build succeeded: %1").arg(product) : tr("Build failed."));
  statusBar()->showMessage(ok ? tr("Build succeeded") : tr("Build failed (%n error(s))", nullptr, errors), kResultMessageMs);
  const QString symbols = qs(b.viceSymbolPath());
  if (ok) remapBreakpoints(qs(b.debugDumpPath()), symbols);
  if (done) done(ok, product, QFileInfo::exists(symbols) ? symbols : QString());
}

void MainWindow::buildBasic(const QString& source, const BuildDone& done) {
  const ToolPaths tools = ToolPaths::load();
  c64::PetcatBuild b;
  b.petcat = c64::PetcatBuild::petcatNextTo(tools.vice.toStdString());
  b.version = c64::machines::petcatVersion(machine(), model());
  if (machine() != c64::MachineType::C64) b.loadAddress = c64::machines::basicStart(machine(), model());
  if (tools.vice.isEmpty() || !QFileInfo::exists(qs(b.petcat))) {
    QMessageBox::warning(this, tr("petcat not found"),
                         tr("BASIC programs are converted with VICE's petcat tool, which sits next to x64sc. "
                            "Set the location of x64sc in Preferences."));
    return;
  }
  saveAll();
  const QFileInfo src(source);
  const QString outDir = makeBuildFolder(src);
  b.source = src.absoluteFilePath().toStdString();
  b.output = QDir(outDir).filePath(src.completeBaseName() + ".prg").toStdString();
  QFile::remove(qs(b.output));

  const auto argv = b.commandLine();
  const QStringList args = argumentsOf(argv);
  clearBuildResults();
  log(qs(argv[0]) + " " + args.join(' '));
  statusBar()->showMessage(tr("Converting %1…").arg(src.fileName()));

  QProcess p;
  p.setWorkingDirectory(src.absolutePath());
  p.setProcessChannelMode(QProcess::MergedChannels);
  p.start(qs(argv[0]), args);
  const bool started = p.waitForStarted(kPetcatStartMs);
  if (started) p.waitForFinished(kPetcatRunMs);
  const QString console = QString::fromLocal8Bit(p.readAll());
  if (!console.isEmpty()) log(console.trimmed());

  auto diags = c64::parsePetcatOutput(console.toStdString(), b.source);
  addFileLines(diags, source);
  showDiagnostics(diags, src.absolutePath());

  if (!started) log(tr("Could not start petcat (%1).").arg(qs(b.petcat)));
  QString product = qs(b.output);
  const bool built = started && p.exitStatus() == QProcess::NormalExit && p.exitCode() == 0 && errorCount(diags) == 0 &&
                     QFileInfo(product).size() > 2;
  const bool ok = built && putOnTarget(source, product);
  log(ok ? tr("Build succeeded: %1").arg(product) : tr("Build failed."));
  statusBar()->showMessage(ok ? tr("Build succeeded") : tr("Build failed"), kResultMessageMs);
  if (done) done(ok, product, QString());
}

// ====================================================================== disk and tape targets

// A D64/D81/T64/TAP target: puts the program (and its extra files) onto it, and product becomes the
// disk or tape. False (and logged) when that failed.
bool MainWindow::putOnTarget(const QString& source, QString& product) {
  QString error;
  const QString image = writeImageTarget(source, product, &error);
  if (!error.isEmpty()) {
    log(error);
    return false;
  }
  if (!image.isEmpty()) product = image;
  return true;
}

QString MainWindow::writeImageTarget(const QString& source, const QString& program, QString* error) {
  if (!m_project) return {};
  const c64::ProjectElement* el = nullptr;
  for (const auto& e : m_project->elements)
    if (resolve(e.file) == QDir::cleanPath(source)) el = &e;
  if (!el) return {};
  const auto type = el->targetType;
  const QString extension = imageExtension(type);
  if (extension.isEmpty()) return {};
  QString target = el->targetFile.empty() ? QString() : resolve(el->targetFile);
  if (target.isEmpty() || QFileInfo(target).suffix().isEmpty())
    target = QDir(QFileInfo(program).absolutePath()).filePath(QFileInfo(program).completeBaseName() + extension);
  const std::string diskName = c64::diskNameForFile(target.toStdString());
  std::vector<c64::DiskFile> files(1);
  files[0].name = diskName;   // the program is named like the disk, so LOAD"*" and RUN start it
  if (!readFileBytes(program, files[0].contents)) {
    *error = tr("Could not read %1").arg(program);
    return {};
  }
  QStringList names{qs(diskName)};
  for (const auto& extra : el->diskFiles) {
    c64::DiskFile f;
    const QString path = resolve(extra);
    f.name = c64::diskNameForFile(path.toStdString());
    const QString suffix = filetypes::suffixOf(path);
    if (suffix == "seq") f.name += ",s";
    else if (suffix == "usr") f.name += ",u";
    if (!readFileBytes(path, f.contents)) {
      *error = tr("The disk needs %1, which does not exist (target.diskFiles in the project)").arg(path);
      return {};
    }
    names << qs(c64::diskNameForFile(path.toStdString()));
    files.push_back(std::move(f));
  }
  c64::Bytes bytes;
  QString wrote = tr("Wrote %1 (%2)").arg(target, names.join(", "));
  if (type == c64::CompileTarget::TAP || type == c64::CompileTarget::T64) {
    const c64::T64 tape = makeTape(diskName, files);
    bytes = type == c64::CompileTarget::TAP ? c64::encodeTape(c64::tapePrograms(tape)).serialize() : tape.serialize();
  } else {
    std::string why;
    const auto disk = c64::makeDisk(c64::diskFormatForPath(target.toStdString()), diskName, "01", files, &why);
    if (!disk) {
      *error = tr("Could not write the disk %1: %2").arg(target, qs(why));
      return {};
    }
    bytes = disk->serialize();
    wrote += tr(", %1 blocks free").arg(disk->freeBlocks());
  }
  if (!writeFileBytes(target, toQByteArray(bytes), error)) return {};
  log(wrote);
  refreshTree();   // the image may be in the project, shown gray until it existed
  reloadMediaTabs(target);
  return target;
}

// An open tab of a disk or tape just written shows the new contents (unless it has unsaved changes).
void MainWindow::reloadMediaTabs(const QString& image) {
  const QString path = QFileInfo(image).absoluteFilePath();
  for (MediaEditor* m : openTabs<MediaEditor>()) {
    if (QFileInfo(m->filePath()).absoluteFilePath() != path) continue;
    if (m->isDirty()) log(tr("%1 is open with unsaved changes; it was not reloaded").arg(QFileInfo(image).fileName()));
    else m->loadFile(m->filePath());
  }
}

// ====================================================================== the Problems list

void MainWindow::showDiagnostics(const std::vector<c64::Diagnostic>& diags, const QString& sourceDir) {
  m_problems->clear();
  std::map<QString, QList<int>> errorLines;
  for (const auto& d : diags) {
    QString file = qs(d.file);
    if (c64::isKickAssInclude(d.file)) file.clear();
    if (!file.isEmpty() && QDir::isRelativePath(file)) file = QDir(sourceDir).filePath(file);
    auto* item = new QTreeWidgetItem(m_problems,
                                     {qs(d.message), QFileInfo(file).fileName(), d.line ? QString::number(d.line) : QString()});
    item->setData(0, kPathRole, file);
    item->setData(0, kLineRole, d.line);
    item->setData(0, kColumnRole, d.column);
    item->setToolTip(1, file);
    item->setForeground(0, d.severity == c64::Diagnostic::Severity::Error ? ThemeManager::instance().errorText()
                                                                          : ThemeManager::instance().warningText());
    if (!file.isEmpty() && d.line > 0 && d.severity == c64::Diagnostic::Severity::Error)
      errorLines[QFileInfo(file).absoluteFilePath()].append(d.line);
  }
  for (CodeEditor* ed : openTabs<CodeEditor>()) {
    auto it = errorLines.find(ed->filePath());
    ed->setErrorLines(it == errorLines.end() ? QList<int>{} : it->second);
  }
  if (!diags.empty()) {
    m_problemsDock->raise();
    m_problems->setCurrentItem(m_problems->topLevelItem(0));
    jumpToDiagnostic(m_problems->topLevelItem(0));
  }
}

void MainWindow::jumpToDiagnostic(QTreeWidgetItem* item) {
  if (!item) return;
  const QString file = item->data(0, kPathRole).toString();
  if (file.isEmpty()) return;
  if (auto* ed = openFile(file)) {
    ed->goToLine(item->data(0, kLineRole).toInt(), item->data(0, kColumnRole).toInt());
    // errors may come from a file opened only now
    QList<int> lines;
    for (int i = 0; i < m_problems->topLevelItemCount(); ++i) {
      auto* it = m_problems->topLevelItem(i);
      if (QFileInfo(it->data(0, kPathRole).toString()).absoluteFilePath() == ed->filePath())
        lines.append(it->data(0, kLineRole).toInt());
    }
    ed->setErrorLines(lines);
  }
}
