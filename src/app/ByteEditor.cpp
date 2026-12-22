// The byte editor tab (see ByteEditor.hpp): the toolbar, file handling and the hex view around it.

#include "ByteEditor.hpp"

#include "QtConversions.hpp"
#include "ThemeManager.hpp"
#include "UiStyle.hpp"

#include <QCheckBox>
#include <QComboBox>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QToolButton>
#include <QUndoStack>
#include <QVBoxLayout>

namespace {
struct BytesSnapshot : DocumentEditor::Snapshot {
  QByteArray data;
};

QToolButton* toolButton(const QString& text, const QString& tip, const char* name) {
  auto* b = new QToolButton;
  b->setText(text);
  b->setToolTip(tip);
  b->setObjectName(name);
  b->setAutoRaise(true);
  b->setFocusPolicy(Qt::NoFocus);
  return b;
}

// Esc / Return / Shift+Return in the find field
class FindKeys : public QObject {
public:
  FindKeys(ByteEditor* e) : QObject(e), m_editor(e) {}
  bool eventFilter(QObject* o, QEvent* ev) override {
    if (ev->type() == QEvent::KeyPress) {
      auto* k = static_cast<QKeyEvent*>(ev);
      if (k->key() == Qt::Key_Escape) {
        m_editor->closeFind();
        return true;
      }
      if (k->key() == Qt::Key_Return || k->key() == Qt::Key_Enter) {
        if (k->modifiers() & Qt::ShiftModifier) m_editor->findPrevious();
        else m_editor->findNext();
        return true;
      }
    }
    return QObject::eventFilter(o, ev);
  }

private:
  ByteEditor* m_editor;
};
}  // namespace

ByteEditor::ByteEditor(QWidget* parent) : DocumentEditor(parent) {
  setObjectName("ByteEditor");
  askText = [this](const QString& label, const QString& value) {
    bool ok = false;
    const QString t = QInputDialog::getText(this, tr("Byte Editor"), label, QLineEdit::Normal, value, &ok);
    return ok ? t : QString();
  };
  chooseSavePath = [this](const QString& suggested, const QString& filter) {
    return askExportFile(tr("Export"), suggested, filter);
  };
  buildUi();
}

void ByteEditor::buildUi() {
  auto* layout = new QVBoxLayout(this);
  layout->setContentsMargins(0, 0, 0, 0);
  layout->setSpacing(0);
  m_view = new HexView;
  m_view->setUndoStack(undoStack());
  layout->addWidget(createToolbar());
  layout->addWidget(createFindBar());
  layout->addWidget(m_view, 1);

  m_status = new QLabel;
  m_status->setObjectName("byteStatus");
  m_status->setContentsMargins(8, 3, 8, 3);
  m_status->setTextInteractionFlags(Qt::TextSelectableByMouse);
  const QFont mono = uistyle::monospace();
  m_status->setFont(mono);
  layout->addWidget(m_status);

  connect(m_view, &HexView::cursorMoved, this, &ByteEditor::updateStatus);
  connect(m_view, &HexView::dataChanged, this, [this] {
    updateToolbar();
    if (findVisible()) runFind(true);
  });
  connect(m_view, &HexView::contextMenuWanted, this, &ByteEditor::showContextMenu);
  setFocusProxy(m_view);
}

QWidget* ByteEditor::createToolbar() {
  auto* bar = new QWidget;
  bar->setObjectName("byteToolbar");
  auto* row = new QHBoxLayout(bar);
  row->setContentsMargins(6, 4, 6, 4);
  row->setSpacing(6);
  m_rowWidth = new QComboBox;
  m_rowWidth->setObjectName("bytesPerRow");
  m_rowWidth->addItems({tr("8 bytes"), tr("16 bytes"), tr("32 bytes")});
  m_rowWidth->setCurrentIndex(1);
  m_rowWidth->setFocusPolicy(Qt::NoFocus);
  m_textMode = new QComboBox;
  m_textMode->setObjectName("textMode");
  m_textMode->addItems({tr("PETSCII upper case"), tr("PETSCII lower case"), tr("ASCII")});
  m_textMode->setFocusPolicy(Qt::NoFocus);
  m_insert = toolButton(tr("Insert"), tr("Insert mode: typing inserts bytes, Delete removes them (Insert key)"), "buttonInsert");
  m_insert->setCheckable(true);
  m_prg = new QCheckBox(tr("C64 addresses (PRG)"));
  m_prg->setObjectName("checkPrg");
  m_prg->setToolTip(tr("Show addresses from the load address in the first two bytes"));
  m_prg->setFocusPolicy(Qt::NoFocus);
  m_load = new QLineEdit;
  m_load->setObjectName("loadAddress");
  m_load->setToolTip(tr("Load address (bytes 0-1); Return changes it"));
  m_load->setFixedWidth(fontMetrics().horizontalAdvance("$FFFF") + 20);
  auto* goTo = toolButton(tr("Go to…"), tr("Go to an address or offset (⌘L)"), "buttonGoTo");
  auto* fill = toolButton(tr("Fill…"), tr("Fill the selection with a value"), "buttonFill");
  auto* exportButton = toolButton(tr("Export ▾"), tr("Export the selection (or the whole file)"), "buttonExport");
  exportButton->setPopupMode(QToolButton::InstantPopup);
  exportButton->setStyleSheet("QToolButton::menu-indicator { image: none; width: 0; }");
  auto* exportMenu = new QMenu(exportButton);
  exportMenu->addAction(tr("Kick Assembler Source (.byte)…"), this, [this] { exportInteractive(ExportFormat::KickSource); });
  exportMenu->addAction(tr("Raw Binary (.bin)…"), this, [this] { exportInteractive(ExportFormat::Raw); });
  exportMenu->addAction(tr("Program (.prg) with Load Address…"), this, [this] { exportInteractive(ExportFormat::Prg); });
  exportButton->setMenu(exportMenu);
  row->addWidget(m_rowWidth);
  row->addWidget(m_textMode);
  row->addWidget(m_insert);
  row->addSpacing(8);
  row->addWidget(m_prg);
  row->addWidget(m_load);
  row->addStretch(1);
  row->addWidget(goTo);
  row->addWidget(fill);
  row->addWidget(exportButton);

  connect(m_rowWidth, &QComboBox::currentIndexChanged, this, [this](int i) { m_view->setBytesPerRow(8 << i); });
  connect(m_textMode, &QComboBox::currentIndexChanged, this,
          [this](int i) { m_view->setTextMode(static_cast<HexView::TextMode>(i)); });
  connect(m_insert, &QToolButton::toggled, m_view, &HexView::setInsertMode);
  connect(m_view, &HexView::insertModeChanged, this, [this](bool on) {
    const QSignalBlocker b(m_insert);
    m_insert->setChecked(on);
  });
  connect(m_prg, &QCheckBox::toggled, this, [this](bool on) {
    m_view->setPrgAddresses(on);
    updateToolbar();
  });
  connect(m_load, &QLineEdit::editingFinished, this, [this] {
    bool ok = false;
    const qint64 v = bytes::parseNumber(m_load->text().startsWith('$') ? m_load->text() : "$" + m_load->text(), &ok);
    if (ok && v >= 0 && v <= 0xffff) m_view->setLoadAddress(static_cast<quint16>(v));
    updateToolbar();
  });
  connect(goTo, &QToolButton::clicked, this, &ByteEditor::goToInteractive);
  connect(fill, &QToolButton::clicked, this, &ByteEditor::fillInteractive);
  return bar;
}

QWidget* ByteEditor::createFindBar() {
  m_findBar = new QWidget;
  m_findBar->setObjectName("byteFindBar");
  auto* frow = new QHBoxLayout(m_findBar);
  frow->setContentsMargins(6, 2, 6, 4);
  frow->setSpacing(4);
  m_findEdit = new QLineEdit;
  m_findEdit->setObjectName("byteFindEdit");
  m_findEdit->setPlaceholderText(tr("Find bytes: A9 ?? 8D"));
  m_findEdit->setClearButtonEnabled(true);
  m_findMode = new QComboBox;
  m_findMode->setObjectName("byteFindMode");
  m_findMode->addItems({tr("Hex bytes"), tr("Text (ASCII)"), tr("PETSCII")});
  m_findMode->setFocusPolicy(Qt::NoFocus);
  m_findLabel = new QLabel;
  m_findLabel->setObjectName("byteFindStatus");
  m_findLabel->setFixedWidth(fontMetrics().horizontalAdvance("99999 of 99999") + 8);
  m_findLabel->setAlignment(Qt::AlignCenter);
  auto* prev = toolButton(QString::fromUtf8("↑"), tr("Previous (⇧⌘G)"), "buttonFindPrevious");
  auto* next = toolButton(QString::fromUtf8("↓"), tr("Next (⌘G)"), "buttonFindNext");
  auto* close = toolButton(QString::fromUtf8("✕"), tr("Close (Esc)"), "buttonCloseFind");
  frow->addWidget(m_findEdit, 1);
  frow->addWidget(m_findMode);
  frow->addWidget(m_findLabel);
  frow->addWidget(prev);
  frow->addWidget(next);
  frow->addWidget(close);
  m_findBar->hide();

  connect(m_findEdit, &QLineEdit::textChanged, this, [this] {
    if (!m_findEdit->text().isEmpty()) {
      m_view->select(m_view->selectionStart(), 0);
      findNext();
    } else {
      m_findLabel->clear();
    }
  });
  connect(m_findMode, &QComboBox::currentIndexChanged, this, [this] { findNext(); });
  connect(prev, &QToolButton::clicked, this, &ByteEditor::findPrevious);
  connect(next, &QToolButton::clicked, this, &ByteEditor::findNext);
  connect(close, &QToolButton::clicked, this, &ByteEditor::closeFind);
  m_findEdit->installEventFilter(new FindKeys(this));
  return m_findBar;
}

bool ByteEditor::loadFile(const QString& path, QString* error) {
  QFile f(path);
  if (!f.open(QIODevice::ReadOnly)) {
    if (error) *error = tr("Could not read %1").arg(path);
    return false;
  }
  setFilePath(QFileInfo(path).absoluteFilePath());
  m_view->setData(f.readAll());
  const bool prg = QFileInfo(path).suffix().compare("prg", Qt::CaseInsensitive) == 0;
  {
    const QSignalBlocker b(m_prg);
    m_prg->setChecked(prg);
  }
  m_view->setPrgAddresses(prg);
  resetUndo();
  updateToolbar();
  updateStatus();
  return true;
}

void ByteEditor::loadBytes(const QString& title, const QByteArray& data, bool prg,
                           std::function<bool(const QByteArray&, QString*)> writer) {
  setFilePath(title);
  m_writer = std::move(writer);
  m_view->setData(data);
  {
    const QSignalBlocker b(m_prg);
    m_prg->setChecked(prg);
  }
  m_view->setPrgAddresses(prg);
  resetUndo();
  updateToolbar();
  updateStatus();
}

bool ByteEditor::writeDocument(const QByteArray& b, QString* error) {
  const bool ok = m_writer ? m_writer(b, error) : DocumentEditor::writeDocument(b, error);
  if (ok) {
    m_view->buffer().markSaved();
    m_view->viewport()->update();
  }
  return ok;
}

std::shared_ptr<DocumentEditor::Snapshot> ByteEditor::snapshot() const {
  auto s = std::make_shared<BytesSnapshot>();
  s->data = m_view->data();
  return s;
}

void ByteEditor::restore(const Snapshot& s) { m_view->buffer().setData(static_cast<const BytesSnapshot&>(s).data); }

c64::Bytes ByteEditor::serializeProject() const {
  const QByteArray d = m_view->data();
  return c64::Bytes(reinterpret_cast<const std::uint8_t*>(d.constData()),
                    reinterpret_cast<const std::uint8_t*>(d.constData()) + d.size());
}

void ByteEditor::refreshAll() { m_view->afterChange(); }

void ByteEditor::updateToolbar() {
  const bool header = m_view->hasPrgHeader();
  m_load->setEnabled(header);
  if (!m_load->hasFocus())
    m_load->setText(header ? "$" + QString("%1").arg(m_view->loadAddress(), 4, 16, QChar('0')).toUpper() : QString());
}

QString ByteEditor::statusText() const { return m_status->text(); }

void ByteEditor::updateStatus() {
  const int cur = m_view->cursor();
  const int size = m_view->buffer().size();
  QString s;
  if (m_view->hasPrgHeader() && cur >= 2) s = tr("Address %1  (offset %2)").arg(m_view->addressText(cur)).arg(cur);
  else if (m_view->hasPrgHeader()) s = tr("Load address byte %1  (offset %1)").arg(cur);
  else s = tr("Offset $%1  (%2)").arg(cur, 4, 16, QChar('0')).arg(cur);
  if (m_view->hasSelection()) s += tr("   Selected %n byte(s)", nullptr, m_view->selectionLength());
  if (cur < size) {
    const quint8 b = m_view->buffer().at(cur);
    s +=
        QString("   $%1  %2  ").arg(b, 2, 16, QChar('0')).arg(b) + "%" + QString("%1  %2").arg(b, 8, 2, QChar('0')).arg(qint8(b));
    if (cur + 1 < size) {
      const int w = b | m_view->buffer().at(cur + 1) << 8;
      s += tr("   word $%1 (%2)").arg(w, 4, 16, QChar('0')).arg(w);
    }
  } else {
    s += tr("   end of file");
  }
  s += tr("   %n byte(s)", nullptr, size);
  if (m_view->insertMode()) s += tr("   INSERT");
  m_status->setText(s);
}

// ------------------------------------------------------------------ find

void ByteEditor::openFind() {
  if (m_view->hasSelection() && m_view->selectionLength() <= 64) {
    const QSignalBlocker b(m_findEdit);
    m_findEdit->setText(bytes::toHex(m_view->selectedBytes()));
    m_findMode->setCurrentIndex(0);
  }
  m_findBar->show();
  m_findEdit->setFocus();
  m_findEdit->selectAll();
  runFind(true);
}

void ByteEditor::closeFind() {
  m_findBar->hide();
  m_view->setFocus();
}

bool ByteEditor::findVisible() const { return m_findBar->isVisible(); }

void ByteEditor::setFindText(const QString& text, FindMode mode) {
  {
    const QSignalBlocker b(m_findMode);
    m_findMode->setCurrentIndex(static_cast<int>(mode));
  }
  m_findEdit->setText(text);
}

void ByteEditor::useSelectionForFind() {
  if (!m_view->hasSelection()) return;
  setFindText(bytes::toHex(m_view->selectedBytes()), FindMode::Hex);
}

bytes::Pattern ByteEditor::findPattern(bool* ok) const {
  const QString t = m_findEdit->text();
  switch (static_cast<FindMode>(m_findMode->currentIndex())) {
    case FindMode::Hex:
      return bytes::parsePattern(t, ok);
    case FindMode::Text:
      if (ok) *ok = !t.isEmpty();
      return bytes::textPattern(t.toLatin1());
    case FindMode::Petscii:
      if (ok) *ok = !t.isEmpty();
      return bytes::textPattern(bytes::asciiToPetscii(t));
  }
  return {};
}

void ByteEditor::runFind(bool) {
  bool ok = false;
  const bytes::Pattern p = findPattern(&ok);
  m_findCount = 0;
  if (m_findEdit->text().isEmpty()) {
    m_findLabel->clear();
    m_findLabel->setStyleSheet({});
    return;
  }
  if (!ok) {
    m_findLabel->setText(tr("Bad hex"));
    m_findLabel->setStyleSheet(QStringLiteral("color: %1").arg(ThemeManager::instance().errorText().name()));
    return;
  }
  m_findLabel->setStyleSheet({});
  const QList<int> all = bytes::findAll(m_view->data(), p);
  m_findCount = static_cast<int>(all.size());
  int index = -1;
  if (m_view->hasSelection() && m_view->selectionLength() == p.bytes.size())
    index = static_cast<int>(all.indexOf(m_view->selectionStart()));
  if (all.isEmpty()) m_findLabel->setText(tr("No matches"));
  else if (index >= 0) m_findLabel->setText(tr("%1 of %2").arg(index + 1).arg(all.size()));
  else m_findLabel->setText(tr("%n match(es)", nullptr, static_cast<int>(all.size())));
}

bool ByteEditor::findNext() {
  bool ok = false;
  const bytes::Pattern p = findPattern(&ok);
  const bool found = ok && m_view->findNext(p, true) >= 0;
  runFind(true);
  return found;
}

bool ByteEditor::findPrevious() {
  bool ok = false;
  const bytes::Pattern p = findPattern(&ok);
  const bool found = ok && m_view->findNext(p, false) >= 0;
  runFind(false);
  return found;
}

QString ByteEditor::findStatus() const { return m_findLabel->text(); }

// ------------------------------------------------------------------ go to, fill, export

bool ByteEditor::goTo(const QString& where) {
  QString t = where.trimmed();
  bool offset = !m_view->hasPrgHeader();
  if (t.startsWith('+')) {
    offset = true;
    t = t.mid(1);
  }
  bool ok = false;
  const qint64 v = bytes::parseNumber(t, &ok);
  if (!ok) return false;
  const int target = offset ? static_cast<int>(v) : m_view->offsetOfAddress(v);
  if (target < 0 || target > m_view->buffer().size()) return false;
  m_view->setCursor(target);
  m_view->setFocus();
  return true;
}

void ByteEditor::goToInteractive() {
  const QString label =
      m_view->hasPrgHeader() ? tr("Go to address ($c000, 49152; +n for an offset):") : tr("Go to offset ($100, 256):");
  const QString t = askText(label, {});
  if (!t.isEmpty() && !goTo(t)) emit message(tr("Byte Editor: no such address or offset: %1").arg(t));
}

void ByteEditor::fillInteractive() {
  if (!m_view->hasSelection()) {
    emit message(tr("Byte Editor: select the bytes to fill first"));
    return;
  }
  const QString t = askText(tr("Fill %n byte(s) with:", nullptr, m_view->selectionLength()), "$00");
  if (t.isEmpty()) return;
  bool ok = false;
  const qint64 v = bytes::parseNumber(t, &ok);
  if (!ok || v < 0 || v > 255) {
    emit message(tr("Byte Editor: %1 is not a byte value").arg(t));
    return;
  }
  fill(static_cast<quint8>(v));
}

bool ByteEditor::exportBytes(const QString& path, ExportFormat format, quint16 loadAddress, QString* error) const {
  const QByteArray b = m_view->hasSelection() ? m_view->selectedBytes() : m_view->data();
  QByteArray out;
  switch (format) {
    case ExportFormat::KickSource: {
      const int start = m_view->hasSelection() ? m_view->selectionStart() : 0;
      QString src = QString("// %1: %2 bytes").arg(QFileInfo(filePath()).fileName()).arg(b.size());
      if (m_view->hasPrgHeader() && start >= 2)
        src += QString(" from $%1").arg(m_view->addressOf(start) & 0xffff, 4, 16, QChar('0'));
      else src += QString(" from offset %1").arg(start);
      out = (src + "\n" + bytes::toKickBytes(b)).toUtf8();
      break;
    }
    case ExportFormat::Raw:
      out = b;
      break;
    case ExportFormat::Prg:
      out = bytes::makePrg(loadAddress, b);
      break;
  }
  return writeFileBytes(path, out, error);
}

void ByteEditor::exportInteractive(ExportFormat format) {
  const QString base = QFileInfo(filePath()).completeBaseName();
  const QString dir = QFileInfo(filePath()).absolutePath();
  quint16 load = 0xc000;
  if (format == ExportFormat::Prg) {
    if (m_view->hasPrgHeader()) {
      const int start = m_view->hasSelection() ? m_view->selectionStart() : 2;
      load = static_cast<quint16>(m_view->addressOf(std::max(2, start)));
    }
    const QString t = askText(tr("Load address of the program:"), "$" + QString("%1").arg(load, 4, 16, QChar('0')));
    if (t.isEmpty()) return;
    bool ok = false;
    const qint64 v = bytes::parseNumber(t, &ok);
    if (!ok || v < 0 || v > 0xffff) return;
    load = static_cast<quint16>(v);
  }
  const char* suffix = format == ExportFormat::KickSource ? ".asm" : format == ExportFormat::Raw ? ".bin" : ".prg";
  const QString filter = format == ExportFormat::KickSource ? tr("Kick Assembler source (*.asm)")
                         : format == ExportFormat::Raw      ? tr("Binary (*.bin)")
                                                            : tr("Program (*.prg)");
  const ExportChoice choice = chooseSavePath(dir + "/" + base + "-export" + suffix, filter);
  const QString path = choice.path;
  if (path.isEmpty()) return;
  QString error;
  if (!exportBytes(path, format, load, &error)) {
    emit message(error);
    return;
  }
  emit message(tr("Exported %1").arg(path));
  includeExported(choice, {path});
}

void ByteEditor::showContextMenu(const QPoint& globalPos) {
  QMenu menu(this);
  const bool sel = m_view->hasSelection();
  menu.addAction(tr("Copy as Hex"), m_view, &HexView::copyHex)->setEnabled(sel);
  menu.addAction(tr("Copy as .byte Lines"), m_view, &HexView::copyKickBytes)->setEnabled(sel);
  menu.addAction(tr("Copy Raw Bytes"), m_view, &HexView::copyRaw)->setEnabled(sel);
  menu.addAction(tr("Paste"), m_view, [this] { m_view->paste(); });
  menu.addSeparator();
  menu.addAction(tr("Fill Selection…"), this, &ByteEditor::fillInteractive)->setEnabled(sel);
  menu.addAction(tr("Delete Bytes"), m_view, &HexView::deleteSelection)->setEnabled(sel);
  menu.addAction(tr("Select All"), m_view, &HexView::selectAll);
  menu.addSeparator();
  menu.addAction(tr("Go to…"), this, &ByteEditor::goToInteractive);
  menu.addAction(tr("Find…"), this, &ByteEditor::openFind);
  menu.exec(globalPos);
}
