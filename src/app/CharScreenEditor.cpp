// The character screen editor (see CharScreenEditor.hpp).

#include "CharScreenEditor.hpp"

#include "CharsetEditor.hpp"

#include <QComboBox>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QInputDialog>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QSpinBox>
#include <QToolButton>
#include <QVBoxLayout>

namespace {

struct ScreenSnapshot : DocumentEditor::Snapshot {
  c64::CharScreenProject project;
  int screen = 0;
};

QByteArray toQByteArray(const c64::Bytes& b) {
  return QByteArray(reinterpret_cast<const char*>(b.data()), static_cast<qsizetype>(b.size()));
}

QString labelPrefix(const QString& path) {
  QString base = QFileInfo(path).completeBaseName();
  for (QChar& c : base)
    if (!c.isLetterOrNumber()) c = '_';
  if (base.isEmpty() || base.at(0).isDigit()) base.prepend("screen_");
  return base;
}

QToolButton* menuButton(const QString& name, const QString& text, const QString& tip) {
  auto* b = new QToolButton;
  b->setObjectName(name);
  b->setText(text);
  b->setToolTip(tip);
  b->setAutoRaise(true);
  return b;
}

}  // namespace

CharScreenEditor::CharScreenEditor(QWidget* parent) : CellEditor(parent) {
  setObjectName("CharScreenEditor");
  auto* exportButton = menuButton("buttonExport", tr("Export…"), tr("Export this screen"));
  connect(exportButton, &QToolButton::clicked, this, &CharScreenEditor::showExportMenu);
  m_actions->addWidget(exportButton);
  auto* importButton = menuButton("buttonImport", tr("Import…"), tr("Import a charset or screen data"));
  connect(importButton, &QToolButton::clicked, this, &CharScreenEditor::showImportMenu);
  m_actions->addWidget(importButton);
  auto* charsetButton = menuButton("buttonLoadRom", tr("Load ROM Charset…"),
                                   tr("Use the project machine's own characters (read from VICE, © Commodore)"));
  connect(charsetButton, &QToolButton::clicked, this, &CharScreenEditor::showCharsetMenu);
  m_actions->addWidget(charsetButton);

  // right column: screens and size
  auto* box = new QWidget;
  auto* grid = new QGridLayout(box);
  grid->setContentsMargins(0, 8, 0, 0);
  grid->addWidget(new QLabel(tr("Screen:")), 0, 0);
  m_screens = new QComboBox;
  m_screens->setObjectName("comboScreen");
  grid->addWidget(m_screens, 0, 1, 1, 2);
  connect(m_screens, &QComboBox::currentIndexChanged, this, [this](int i) {
    if (i >= 0 && i != m_screen) setCurrentScreen(i);
  });
  auto* add = new QPushButton(tr("Add"));
  add->setObjectName("buttonAddScreen");
  connect(add, &QPushButton::clicked, this, &CharScreenEditor::addScreen);
  auto* del = new QPushButton(tr("Delete"));
  del->setObjectName("buttonDeleteScreen");
  connect(del, &QPushButton::clicked, this, &CharScreenEditor::deleteScreen);
  grid->addWidget(add, 1, 1);
  grid->addWidget(del, 1, 2);
  grid->addWidget(new QLabel(tr("Size:")), 2, 0);
  m_width = new QSpinBox;
  m_width->setObjectName("spinWidth");
  m_width->setRange(1, 1024);
  m_width->setSuffix(tr(" wide"));
  m_height = new QSpinBox;
  m_height->setObjectName("spinHeight");
  m_height->setRange(1, 1024);
  m_height->setSuffix(tr(" high"));
  grid->addWidget(m_width, 2, 1);
  grid->addWidget(m_height, 2, 2);
  auto* apply = new QPushButton(tr("Apply size"));
  apply->setObjectName("buttonApplySize");
  connect(apply, &QPushButton::clicked, this, [this] { resizeScreen(m_width->value(), m_height->value()); });
  grid->addWidget(apply, 3, 1, 1, 2);
  m_rightColumn->addWidget(box);
  m_rightColumn->addStretch(1);
}

bool CharScreenEditor::loadFile(const QString& path, QString* error) {
  setFilePath(QFileInfo(path).absoluteFilePath());
  QFile f(path);
  if (f.exists()) {
    if (!f.open(QIODevice::ReadOnly)) {
      if (error) *error = tr("Could not read %1").arg(path);
      return false;
    }
    const QByteArray raw = f.readAll();
    std::string err;
    auto p = c64::CharScreenProject::parse(c64::Bytes(raw.begin(), raw.end()), &err);
    if (!p || p->screens.empty()) {
      if (error) *error = tr("%1 is not a character screen file: %2").arg(path, QString::fromStdString(err));
      return false;
    }
    m_project = std::move(*p);
  } else {
    m_project = c64::CharScreenProject{};
  }
  if (m_project.charset.chars.size() < 256) m_project.charset.chars.resize(256, c64::CharsetChar{c64::Bytes(8, 0), 1, 0, {}});
  fillEmptyCharsetFromRom();
  m_screen = 0;
  setSelectedColor(1);
  resetUndo();
  refreshAll();
  if (readOnly())
    emit message(tr("%1 is in %2 mode, which C64Wizard can't edit (it supports only machines VICE emulates). It "
                    "opens read-only; its data is kept unchanged.")
                     .arg(QFileInfo(path).fileName(), tr(c64::textModeName(textModeRef()))));
  return true;
}

void CharScreenEditor::setCurrentScreen(int index) {
  if (index < 0 || index >= static_cast<int>(m_project.screens.size())) return;
  m_screen = index;
  setSelection({});
  refreshAll();
}

void CharScreenEditor::addScreen() {
  modify(tr("Add screen"), [this] {
    c64::CharScreen s;
    s.mode = screen().mode;
    s.name = tr("Screen %1").arg(m_project.screens.size() + 1).toStdString();
    c64::resizeScreen(s, screen().width, screen().height);
    std::fill(s.cells.begin(), s.cells.end(), c64::makeCell(32, 1));
    m_project.screens.push_back(s);
    m_screen = static_cast<int>(m_project.screens.size()) - 1;
  });
}

void CharScreenEditor::deleteScreen() {
  if (m_project.screens.size() <= 1) {
    emit message(tr("A character screen keeps at least one screen"));
    return;
  }
  modify(tr("Delete screen"), [this] {
    m_project.screens.erase(m_project.screens.begin() + m_screen);
    m_screen = std::min(m_screen, static_cast<int>(m_project.screens.size()) - 1);
  });
}

void CharScreenEditor::resizeScreen(int width, int height) {
  if (width == screen().width && height == screen().height) return;
  modify(tr("Resize screen"), [this, width, height] { c64::resizeScreen(screen(), width, height); });
  setSelection({});
}

int CharScreenEditor::gridWidth() const { return screen().width; }
int CharScreenEditor::gridHeight() const { return screen().height; }
std::vector<std::uint32_t> CharScreenEditor::gridCells() const { return screen().cells; }

void CharScreenEditor::setGridCells(const std::vector<std::uint32_t>& cells) {
  if (cells.size() == screen().cells.size()) screen().cells = cells;
}

int CharScreenEditor::colorRef(int which) const {
  switch (which) {
    case 1:
      return m_project.multicolor1;
    case 2:
      return m_project.multicolor2;
    case 3:
      return m_project.charset.colors.bgColor4;
    default:
      return m_project.background;
  }
}

void CharScreenEditor::setColorRef(int which, int color) {
  // the screen colors, and the charset's (as the file format defines them)
  switch (which) {
    case 1:
      m_project.multicolor1 = m_project.charset.colors.multicolor1 = color;
      break;
    case 2:
      m_project.multicolor2 = m_project.charset.colors.multicolor2 = color;
      break;
    case 3:
      m_project.charset.colors.bgColor4 = color;
      break;
    default:
      m_project.background = m_project.charset.colors.background = color;
      break;
  }
}

bool CharScreenEditor::multicolorRef() const { return screen().mode == c64::TextMode::C64Multicolor; }

void CharScreenEditor::setMulticolorRef(bool on) {
  const auto mode = on ? c64::TextMode::C64Multicolor : c64::TextMode::C64Hires;
  screen().mode = mode;
  m_project.mode = mode;
  m_project.charset.mode = on ? c64::TextCharMode::Multicolor : c64::TextCharMode::Hires;
}

c64::TextMode CharScreenEditor::textModeRef() const { return screen().mode; }

void CharScreenEditor::setTextModeRef(c64::TextMode mode) {
  screen().mode = mode;
  m_project.mode = mode;
  m_project.charset.mode = c64::charModeForTextMode(mode);
  // the characters need as many bytes as the mode draws
  const std::size_t bytes = static_cast<std::size_t>(c64::charBytesForMode(m_project.charset.mode));
  for (auto& ch : m_project.charset.chars)
    if (ch.data.size() < bytes) ch.data.resize(bytes, 0);
}

QVector<c64::TextMode> CharScreenEditor::editableModes() const {
  using M = c64::TextMode;
  // the machines VICE emulates; other modes (MEGA65, X16 ...) open read-only
  return {M::C64Hires, M::C64Multicolor, M::C64ECM, M::VIC20_8x8,     M::VIC20_8x16,
          M::TEDHires, M::TEDMulticolor, M::TEDECM, M::C128VDC_80x25, M::CBM7x0_80x25};
}

void CharScreenEditor::onRefresh() {
  {
    const QSignalBlocker block(m_screens);
    m_screens->clear();
    for (std::size_t i = 0; i < m_project.screens.size(); ++i) {
      const auto& s = m_project.screens[i];
      m_screens->addItem(QString("%1: %2 (%3x%4)").arg(i).arg(QString::fromStdString(s.name)).arg(s.width).arg(s.height));
    }
    m_screens->setCurrentIndex(m_screen);
  }
  m_width->setValue(screen().width);
  m_height->setValue(screen().height);
}

std::shared_ptr<DocumentEditor::Snapshot> CharScreenEditor::snapshot() const {
  auto s = std::make_shared<ScreenSnapshot>();
  s->project = m_project;
  s->screen = m_screen;
  return s;
}

void CharScreenEditor::restore(const Snapshot& s) {
  const auto& ss = static_cast<const ScreenSnapshot&>(s);
  m_project = ss.project;
  m_screen = std::clamp(ss.screen, 0, static_cast<int>(m_project.screens.size()) - 1);
}

c64::Bytes CharScreenEditor::serializeProject() const { return m_project.serialize(); }

// ---------------------------------------------------------------------- export / import

bool CharScreenEditor::exportKickAsm(const QString& path, bool withCharset, QString* error) {
  const std::string src =
      c64::charScreenKickAsm(m_project, static_cast<std::size_t>(m_screen), labelPrefix(path).toStdString(), withCharset);
  return writeFileBytes(path, QByteArray::fromStdString(src), error);
}

bool CharScreenEditor::exportRaw(const QString& path, QString* error) {
  return writeFileBytes(path, toQByteArray(c64::charScreenRaw(m_project, static_cast<std::size_t>(m_screen))), error);
}

bool CharScreenEditor::exportCharset(const QString& path, QString* error) {
  return writeFileBytes(path, toQByteArray(m_project.charset.bitmapData(0, static_cast<int>(m_project.charset.chars.size()))),
                        error);
}

bool CharScreenEditor::exportPng(const QString& path, QString* error) {
  if (!renderGrid().save(path, "PNG")) {
    if (error) *error = tr("Could not write %1").arg(path);
    return false;
  }
  return true;
}

bool CharScreenEditor::exportGif(const QString& path, bool allScreens, int delayMs, QString* error) {
  QList<QImage> frames;
  if (!allScreens) {
    frames << renderGrid();
  } else {
    const int keep = m_screen;
    for (int i = 0; i < static_cast<int>(m_project.screens.size()); ++i) {
      m_screen = i;
      frames << renderGrid();
    }
    m_screen = keep;
  }
  return gfx::writeGif(path, frames, {delayMs}, 2, error);
}

bool CharScreenEditor::importScreenRaw(const QString& path, QString* error) {
  QFile f(path);
  if (!f.open(QIODevice::ReadOnly)) {
    if (error) *error = tr("Could not read %1").arg(path);
    return false;
  }
  const QByteArray raw = f.readAll();
  const int n = gridWidth() * gridHeight();
  modify(tr("Import screen"), [this, &raw, n] {
    auto& cells = screen().cells;
    for (int i = 0; i < n && i < raw.size(); ++i)
      cells[static_cast<std::size_t>(i)] =
          c64::makeCell(static_cast<std::uint8_t>(raw[i]), c64::cellColor(cells[static_cast<std::size_t>(i)]));
    for (int i = 0; i < n && n + i < raw.size(); ++i)   // color RAM, if the file has it
      cells[static_cast<std::size_t>(i)] =
          c64::makeCell(c64::cellChar(cells[static_cast<std::size_t>(i)]), static_cast<std::uint8_t>(raw[n + i]) & 15);
  });
  emit message(tr("Imported %1 bytes from %2").arg(raw.size()).arg(path));
  return true;
}

void CharScreenEditor::writeExportTarget(const QString& path, QString* error) {
  const QString ext = QFileInfo(path).suffix().toLower();
  if (ext == "asm" || ext == "s" || ext == "inc") exportKickAsm(path, true, error);
  else if (ext == "png") exportPng(path, error);
  else exportRaw(path, error);
}

void CharScreenEditor::showExportMenu() {
  QMenu menu(this);
  const QString base = QFileInfo(filePath()).absolutePath() + "/" + QFileInfo(filePath()).completeBaseName();
  auto run = [this](const QString& title, const QString& suggested, const QString& filter, auto fn) {
    const ExportChoice choice = askExportFile(title, suggested, filter);
    const QString path = choice.path;
    if (path.isEmpty()) return;
    QString e;
    if (!fn(path, &e)) {
      QMessageBox::warning(this, title, e);
      return;
    }
    emit message(tr("Exported %1").arg(path));
    includeExported(choice, {path});
  };
  menu.addAction(tr("Kick Assembler source with charset…"), this, [=, this] {
    run(tr("Export Screen"), base + ".asm", tr("Assembler source (*.asm)"),
        [this](const QString& p, QString* e) { return exportKickAsm(p, true, e); });
  });
  menu.addAction(tr("Kick Assembler source (screen only)…"), this, [=, this] {
    run(tr("Export Screen"), base + ".asm", tr("Assembler source (*.asm)"),
        [this](const QString& p, QString* e) { return exportKickAsm(p, false, e); });
  });
  menu.addAction(tr("Raw screen and color data…"), this, [=, this] {
    run(tr("Export Screen"), base + ".bin", tr("Binary (*.bin)"),
        [this](const QString& p, QString* e) { return exportRaw(p, e); });
  });
  menu.addAction(tr("Raw charset (2048 bytes)…"), this, [=, this] {
    run(tr("Export Charset"), base + "-charset.bin", tr("Binary (*.bin)"),
        [this](const QString& p, QString* e) { return exportCharset(p, e); });
  });
  menu.addAction(tr("PNG image…"), this, [=, this] {
    run(tr("Export Screen"), base + ".png", tr("PNG image (*.png)"),
        [this](const QString& p, QString* e) { return exportPng(p, e); });
  });
  menu.addAction(tr("GIF image…"), this, [=, this] {
    run(tr("Export Screen"), base + ".gif", tr("GIF image (*.gif)"),
        [this](const QString& p, QString* e) { return exportGif(p, false, 0, e); });
  });
  if (m_project.screens.size() > 1)
    menu.addAction(tr("Animated GIF of all %1 screens…").arg(m_project.screens.size()), this, [=, this] {
      bool ok = false;
      const int ms = QInputDialog::getInt(this, tr("Animated GIF"), tr("Time per screen (ms):"), 500, 20, 10000, 10, &ok);
      if (!ok) return;
      run(tr("Export Screens"), base + ".gif", tr("GIF image (*.gif)"),
          [this, ms](const QString& p, QString* e) { return exportGif(p, true, ms, e); });
    });
  menu.exec(gfx::menuPosition(sender()));
}

void CharScreenEditor::showImportMenu() {
  QMenu menu(this);
  menu.addAction(tr("Charset from a charset project or raw file…"), this, [this] {
    const QString path = QFileDialog::getOpenFileName(this, tr("Import Charset"), QFileInfo(filePath()).absolutePath(),
                                                      tr("Charsets (*.charsetproject *.bin *.chr *.64c);;All files (*)"));
    QString e;
    if (!path.isEmpty() && !importCharset(path, &e)) QMessageBox::warning(this, tr("Import Charset"), e);
  });
  menu.addAction(tr("Raw screen data (screen, then colors)…"), this, [this] {
    const QString path = QFileDialog::getOpenFileName(this, tr("Import Screen"), QFileInfo(filePath()).absolutePath(),
                                                      tr("Binary (*.bin);;All files (*)"));
    QString e;
    if (!path.isEmpty() && !importScreenRaw(path, &e)) QMessageBox::warning(this, tr("Import Screen"), e);
  });
  menu.exec(gfx::menuPosition(sender()));
}

void CharScreenEditor::showCharsetMenu() {
  QMenu menu(this);
  auto load = [this](bool lower) {
    if (!loadRomCharset(lower)) QMessageBox::warning(this, tr("Load ROM Charset"), tr("No character ROM could be read."));
  };
  menu.addAction(tr("Uppercase / graphics"), this, [=] { load(false); });
  menu.addAction(tr("Lowercase / uppercase"), this, [=] { load(true); });
  menu.exec(gfx::menuPosition(sender()));
}
