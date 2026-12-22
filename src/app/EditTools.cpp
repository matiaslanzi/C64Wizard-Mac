// The Edit menu's source tools (see EditTools.hpp).

#include "EditTools.hpp"
#include "Keybindings.hpp"
#include "ThemeManager.hpp"

#include "CodeEditor.hpp"

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QSettings>
#include <QSpinBox>
#include <QTextBlock>
#include <QTextCursor>

namespace {
std::string str(const QString& s) { return s.toStdString(); }
QString qs(const std::string& s) { return QString::fromStdString(s); }
}  // namespace

SourceKind sourceKind(const QString& path) {
  const QString suffix = QFileInfo(path).suffix().toLower();
  if (suffix == "bas") return SourceKind::Basic;
  if (QStringList{"asm", "s", "inc", "a", "lib", "src"}.contains(suffix)) return SourceKind::Asm;
  return SourceKind::Text;
}

// ---- dialogs --------------------------------------------------------------------------------

RenumberDialog::RenumberDialog(const QString& text, int from, int to, bool rangeOn, QWidget* parent)
    : QDialog(parent), m_text(text) {
  setWindowTitle(tr("Renumber Lines"));
  setObjectName("RenumberDialog");
  auto spin = [this](const char* name, int lo, int hi, int value) {
    auto* s = new QSpinBox(this);
    s->setObjectName(name);
    s->setRange(lo, hi);
    s->setValue(value);
    connect(s, &QSpinBox::valueChanged, this, &RenumberDialog::update);
    return s;
  };
  m_start = spin("spinRenumberStart", 0, 63999, 10);
  m_step = spin("spinRenumberStep", 1, 10000, 10);
  m_range = new QCheckBox(tr("Only lines"), this);
  m_range->setObjectName("checkRenumberRange");
  m_range->setChecked(rangeOn);
  connect(m_range, &QCheckBox::toggled, this, &RenumberDialog::update);
  m_from = spin("spinRenumberFrom", 0, 63999, from);
  m_to = spin("spinRenumberTo", 0, 63999, to);
  if (rangeOn) m_start->setValue(from);
  auto* range = new QHBoxLayout;
  range->addWidget(m_range);
  range->addWidget(m_from);
  range->addWidget(new QLabel(tr("to"), this));
  range->addWidget(m_to);
  range->addStretch();
  auto* form = new QFormLayout;
  form->addRow(tr("New first number:"), m_start);
  form->addRow(tr("Step:"), m_step);
  form->addRow(QString(), range);
  m_preview = new QLabel(this);
  m_preview->setObjectName("labelRenumberPreview");
  m_preview->setWordWrap(true);
  m_preview->setMinimumWidth(380);
  form->addRow(QString(), m_preview);
  auto* note = new QLabel(tr("GOTO, GOSUB, THEN, ON…GOTO/GOSUB, RUN, LIST and RESTORE follow their lines. "
                             "Numbers in strings, REM and DATA stay as they are."),
                          this);
  note->setWordWrap(true);
  note->setEnabled(false);
  form->addRow(QString(), note);
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
  m_ok = buttons->button(QDialogButtonBox::Ok);
  m_ok->setText(tr("Renumber"));
  connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
  connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
  auto* layout = new QVBoxLayout(this);
  layout->addLayout(form);
  layout->addWidget(buttons);
  update();
}

c64::basic::RenumberOptions RenumberDialog::options() const {
  c64::basic::RenumberOptions o;
  o.start = m_start->value();
  o.step = m_step->value();
  if (m_range->isChecked()) {
    o.from = m_from->value();
    o.to = m_to->value();
  }
  return o;
}

void RenumberDialog::update() {
  m_from->setEnabled(m_range->isChecked());
  m_to->setEnabled(m_range->isChecked());
  const auto o = options();
  const auto r = c64::basic::renumber(str(m_text), o);
  if (r.ok()) {
    int lines = 0, first = -1, last = -1;
    for (const auto& l : c64::splitLines(str(m_text))) {
      const auto info = c64::basic::lineInfo(l);
      if (info.numbered && info.number >= o.from && info.number <= o.to) {
        if (first < 0) first = info.number;
        last = info.number;
        ++lines;
      }
    }
    auto count = [](int n, const QString& one, const QString& many) { return QString::number(n) + " " + (n == 1 ? one : many); };
    QString t = tr("%1 (%2-%3) become %4-%5; %6 change%7.")
                    .arg(count(lines, tr("line"), tr("lines")))
                    .arg(first)
                    .arg(last)
                    .arg(o.start)
                    .arg(o.start + (lines - 1) * o.step)
                    .arg(count(r.referencesChanged, tr("line reference"), tr("line references")))
                    .arg(r.referencesChanged == 1 ? "s" : "");
    if (!r.problems.empty())
      t += " " + (r.problems.size() == 1
                      ? tr("1 reference goes to a line that isn't there; it stays as it is.")
                      : tr("%1 references go to lines that aren't there; they stay as they are.").arg(r.problems.size()));
    m_preview->setStyleSheet({});
    m_preview->setText(t);
  } else {
    m_preview->setStyleSheet(QStringLiteral("color: %1").arg(ThemeManager::instance().errorText().name()));
    m_preview->setText(qs(r.error));
  }
  m_ok->setEnabled(r.ok());
}

LineNumbersDialog::LineNumbersDialog(int start, int step, QWidget* parent) : QDialog(parent) {
  setWindowTitle(tr("Insert Line Numbers"));
  setObjectName("LineNumbersDialog");
  m_start = new QSpinBox(this);
  m_start->setObjectName("spinNumbersStart");
  m_start->setRange(0, 63999);
  m_start->setValue(start);
  m_step = new QSpinBox(this);
  m_step->setObjectName("spinNumbersStep");
  m_step->setRange(1, 10000);
  m_step->setValue(step);
  auto* form = new QFormLayout;
  form->addRow(tr("First number:"), m_start);
  form->addRow(tr("Step:"), m_step);
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
  connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
  connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
  auto* layout = new QVBoxLayout(this);
  layout->addLayout(form);
  layout->addWidget(buttons);
}
int LineNumbersDialog::start() const { return m_start->value(); }
int LineNumbersDialog::step() const { return m_step->value(); }

// ---- the tools --------------------------------------------------------------------------------

EditTools::EditTools(QWidget* window, std::function<CodeEditor*()> current)
    : QObject(window), m_window(window), m_current(std::move(current)) {
  askRenumber = [this](const QString& text, int from, int to, bool range) -> std::optional<c64::basic::RenumberOptions> {
    RenumberDialog d(text, from, to, range, m_window);
    if (d.exec() != QDialog::Accepted) return std::nullopt;
    return d.options();
  };
  askYesNo = [this](const QString& q) { return QMessageBox::question(m_window, tr("Renumber Lines"), q) == QMessageBox::Yes; };
  askLineNumbers = [this](int start, int step) -> std::optional<std::pair<int, int>> {
    LineNumbersDialog d(start, step, m_window);
    if (d.exec() != QDialog::Accepted) return std::nullopt;
    return std::make_pair(d.start(), d.step());
  };
  showError = [this](const QString& m) { QMessageBox::warning(m_window, tr("Edit"), m); };
  askBasicLine = [this](int current) -> std::optional<int> {
    bool ok = false;
    const int n = QInputDialog::getInt(m_window, tr("Go to BASIC Line"), tr("BASIC line number:"), current, 0, 63999, 1, &ok);
    if (!ok) return std::nullopt;
    return n;
  };

  auto make = [this](const QString& text, const char* name, QList<QAction*>& group, auto slot,
                     const QList<QKeySequence>& keys = {}) {
    auto* a = new QAction(text, this);
    a->setObjectName(name);
    a->setShortcuts(keys);
    a->setShortcutContext(Qt::WindowShortcut);
    a->setMenuRole(QAction::NoRole);
    connect(a, &QAction::triggered, this, slot);
    group.append(a);
    return a;
  };
  using c64::kickass::NumberBase;
  // BASIC
  renumber = make(tr("Renumber Lines…"), "actionRenumber", m_basic, [this] { doRenumber(); },
                  {QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_R)});
  insertNumbers = make(tr("Insert Line Numbers…"), "actionInsertLineNumbers", m_basic, [this] { doInsertNumbers(); });
  crunch = make(tr("Remove Spaces (Crunch)"), "actionCrunch", m_basic, [this] {
    applyText([](const std::string& t) { return c64::basic::crunch(t); }, tr("Removed the spaces outside strings"));
  });
  addSpaces = make(tr("Add Spaces Around Keywords"), "actionAddSpaces", m_basic, [this] {
    applyText([](const std::string& t) { return c64::basic::addSpaces(t); }, tr("Added spaces around keywords"));
  });
  lowercaseCode = make(tr("Lowercase Keywords and Names"), "actionLowercaseCode", m_basic, [this] {
    applyText([](const std::string& t) { return c64::basic::lowercase(t, false); },
              tr("Lowercased everything outside strings, REM and DATA"));
  });
  lowercaseAll = make(tr("Lowercase Everything (Typed-In Listing)"), "actionLowercaseAll", m_basic, [this] {
    applyText([](const std::string& t) { return c64::basic::lowercase(t, true); },
              tr("Lowercased the listing, strings too ({control codes} kept)"));
  });
  // shared: REM in BASIC, // elsewhere
  toggleComment = make(tr("Toggle Comment"), "actionToggleComment", m_all, [this] { doToggleComment(); },
                       {QKeySequence(Qt::CTRL | Qt::Key_Slash)});
  toggleComment->setProperty(keybindings::kTitleProperty, tr("Toggle Comment"));   // its text follows the editor
  duplicate =
      make(tr("Duplicate Line"), "actionDuplicateLine", m_all, [this] { doDuplicate(); }, {QKeySequence(Qt::CTRL | Qt::Key_D)});
  // assembler
  reindent = make(tr("Re-indent"), "actionReindent", m_asm, [this] { doReindent(); },
                  {QKeySequence(Qt::META | Qt::Key_I), QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_I)});
  lowercaseMnemonics = make(tr("Lowercase Mnemonics"), "actionLowercaseMnemonics", m_asm, [this] {
    applyText([](const std::string& t) { return c64::kickass::setMnemonicCase(t, c64::kickass::MnemonicCase::Lower); },
              tr("Lowercased the mnemonics"));
  });
  numberMenu = new QMenu(tr("Convert Number"));
  numberMenu->setObjectName("menuConvertNumber");
  numberMenu->menuAction()->setObjectName("actionConvertNumber");
  QList<QAction*> unused;
  toHex = make(tr("To Hex ($)"), "actionNumberHex", unused, [this] { doConvertNumbers(NumberBase::Hex); });
  toDecimal = make(tr("To Decimal"), "actionNumberDecimal", unused, [this] { doConvertNumbers(NumberBase::Decimal); });
  toBinary = make(tr("To Binary (%)"), "actionNumberBinary", unused, [this] { doConvertNumbers(NumberBase::Binary); });
  numberMenu->addActions({toHex, toDecimal, toBinary});
  m_asm.append(numberMenu->menuAction());
  // any text but BASIC
  indent =
      make(tr("Indent"), "actionIndent", m_text, [this] { doIndent(true); }, {QKeySequence(Qt::CTRL | Qt::Key_BracketRight)});
  outdent =
      make(tr("Outdent"), "actionOutdent", m_text, [this] { doIndent(false); }, {QKeySequence(Qt::CTRL | Qt::Key_BracketLeft)});
  sortLines = make(tr("Sort Lines"), "actionSortLines", m_text,
                   [this] { applyText([](const std::string& t) { return c64::lines::sort(t); }, tr("Sorted the lines")); });
}

void EditTools::addTo(QMenu* edit) {
  auto sep = [&] { m_separators.append(edit->addSeparator()); };
  sep();
  edit->addActions(m_basic);
  edit->addActions(m_asm);
  sep();
  edit->addActions(m_all);
  edit->addActions(m_text);
  connect(edit, &QMenu::aboutToShow, this, &EditTools::updateVisibility);
  updateVisibility();
}

QList<QAction*> EditTools::contextActions() const {
  QList<QAction*> out;
  for (const auto& group : {m_basic, m_asm, m_all, m_text})
    for (QAction* a : group)
      if (a->isVisible()) out.append(a);
  return out;
}

void EditTools::updateVisibility() {
  CodeEditor* ed = editor();
  const SourceKind k = ed ? sourceKind(ed->filePath()) : SourceKind::Text;
  for (QAction* a : m_basic) a->setVisible(ed && k == SourceKind::Basic);
  for (QAction* a : m_asm) a->setVisible(ed && k == SourceKind::Asm);
  for (QAction* a : m_all) a->setVisible(ed != nullptr);
  for (QAction* a : m_text) a->setVisible(ed && k != SourceKind::Basic);
  for (QAction* a : numberMenu->actions()) a->setEnabled(ed && k == SourceKind::Asm);
  for (QAction* s : m_separators) s->setVisible(ed != nullptr);
  toggleComment->setText(k == SourceKind::Basic ? tr("Toggle REM Comment") : tr("Toggle // Comment"));
}

// ---- helpers ---------------------------------------------------------------------------------

EditTools::Lines EditTools::selectedLines(CodeEditor* ed, bool wholeFile) {
  Lines l;
  const QTextCursor c = ed->textCursor();
  if (c.hasSelection()) {
    QTextDocument* doc = ed->document();
    const QTextBlock a = doc->findBlock(c.selectionStart());
    QTextBlock b = doc->findBlock(c.selectionEnd());
    if (b.blockNumber() > a.blockNumber() && c.selectionEnd() == b.position()) b = b.previous();
    l.first = a.blockNumber();
    l.last = b.blockNumber();
    l.selection = true;
  } else if (wholeFile) {
    l.first = 0;
    l.last = ed->blockCount() - 1;
  } else {
    l.first = l.last = c.blockNumber();
  }
  return l;
}

QString EditTools::linesText(CodeEditor* ed, int first, int last) {
  QStringList out;
  for (QTextBlock b = ed->document()->findBlockByNumber(first); b.isValid() && b.blockNumber() <= last; b = b.next())
    out << b.text();
  return out.join('\n');
}

bool EditTools::replaceLines(CodeEditor* ed, int first, int last, const QString& text) {
  if (linesText(ed, first, last) == text) return false;
  QTextDocument* doc = ed->document();
  const QTextCursor old = ed->textCursor();
  const bool hadSelection = old.hasSelection();
  const int line = old.blockNumber(), column = old.positionInBlock();
  const QTextBlock a = doc->findBlockByNumber(first), b = doc->findBlockByNumber(last);
  QTextCursor c(doc);
  c.beginEditBlock();
  c.setPosition(a.position());
  c.setPosition(b.position() + b.length() - 1, QTextCursor::KeepAnchor);
  c.insertText(text);
  c.endEditBlock();
  const int newLast = first + static_cast<int>(text.count('\n'));
  QTextCursor n(doc);
  if (hadSelection) {
    const QTextBlock na = doc->findBlockByNumber(first), nb = doc->findBlockByNumber(newLast);
    n.setPosition(na.position());
    n.setPosition(nb.position() + nb.length() - 1, QTextCursor::KeepAnchor);
  } else {
    const QTextBlock nb = doc->findBlockByNumber(std::min(line, doc->blockCount() - 1));
    n.setPosition(nb.position() + std::min(column, nb.length() - 1));
  }
  ed->setTextCursor(n);
  return true;
}

void EditTools::applyText(const std::function<std::string(const std::string&)>& tool, const QString& done, bool wholeFile) {
  CodeEditor* ed = editor();
  if (!ed) return;
  const Lines l = selectedLines(ed, wholeFile);
  const QString before = linesText(ed, l.first, l.last);
  const bool changed = replaceLines(ed, l.first, l.last, qs(tool(str(before))));
  if (showStatus) showStatus(changed ? done : tr("Nothing to change"));
}

c64::kickass::FormatOptions EditTools::formatOptions() {
  QSettings s;
  c64::kickass::FormatOptions o;
  o.useTabs = s.value("asmFormat/useTabs", false).toBool();
  o.codeColumn = s.value("asmFormat/codeColumn", 8).toInt();
  o.blockIndent = s.value("asmFormat/blockIndent", 2).toInt();
  o.commentColumn = s.value("asmFormat/commentColumn", 40).toInt();
  o.mnemonicCase = s.value("asmFormat/lowercaseMnemonics", false).toBool() ? c64::kickass::MnemonicCase::Lower
                                                                           : c64::kickass::MnemonicCase::Keep;
  o.tabWidth = 4;   // the editors' tab width
  return o;
}

bool EditTools::formatOnSaveSetting() { return QSettings().value("asmFormat/onSave", false).toBool(); }

QString EditTools::indentUnit() { return formatOptions().useTabs ? QString("\t") : QString(4, ' '); }

// ---- BASIC --------------------------------------------------------------------------------------

void EditTools::doRenumber() {
  CodeEditor* ed = editor();
  if (!ed) return;
  QString text = ed->toPlainText();
  int bad = -1;
  if (!c64::basic::inOrder(str(text), &bad)) {
    const auto lines = c64::splitLines(str(text));
    const int number = c64::basic::lineInfo(lines[static_cast<std::size_t>(bad)]).number;
    if (!askYesNo(tr("The lines are not in order: line %1 (text line %2) comes after a higher number.\n\n"
                     "Sort the lines by number first, then renumber them?")
                      .arg(number)
                      .arg(bad + 1)))
      return;
    text = qs(c64::basic::sortByNumber(str(text)));
  }
  // a selection suggests the range: its first and last numbered lines
  int from = 0, to = 63999;
  bool range = false;
  const Lines sel = selectedLines(ed, false);
  if (sel.selection) {
    int lo = -1, hi = -1;
    for (int i = sel.first; i <= sel.last; ++i) {
      const auto info = c64::basic::lineInfo(str(ed->document()->findBlockByNumber(i).text()));
      if (!info.numbered) continue;
      if (lo < 0) lo = info.number;
      hi = info.number;
    }
    if (lo >= 0) {
      from = lo;
      to = hi;
      range = true;
    }
  }
  const auto options = askRenumber(text, from, to, range);
  if (!options) return;
  const auto r = c64::basic::renumber(str(text), *options);
  if (!r.ok()) {
    showError(qs(r.error));
    return;
  }
  replaceLines(ed, 0, ed->blockCount() - 1, qs(r.text));
  if (reportProblems) {
    std::vector<c64::Diagnostic> diags;
    for (const auto& p : r.problems) {
      c64::Diagnostic d;
      d.severity = c64::Diagnostic::Severity::Warning;
      d.file = str(ed->filePath());
      d.line = p.line + 1;
      d.message = p.message;
      diags.push_back(d);
    }
    reportProblems(diags);
  }
  if (showStatus)
    showStatus(tr("Renumbered %n line(s)", nullptr, r.renumbered) + ", " +
               tr("%n reference(s) changed", nullptr, r.referencesChanged) +
               (r.problems.empty()
                    ? QString()
                    : ", " + tr("%n to lines that aren't there (see Problems)", nullptr, static_cast<int>(r.problems.size()))));
}

void EditTools::doInsertNumbers() {
  CodeEditor* ed = editor();
  if (!ed) return;
  const Lines l = selectedLines(ed, true);
  // continue from the numbered line above the selection
  int start = 10;
  for (int i = l.first - 1; i >= 0; --i) {
    const auto info = c64::basic::lineInfo(str(ed->document()->findBlockByNumber(i).text()));
    if (info.numbered) {
      start = (info.number / 10 + 1) * 10;
      break;
    }
  }
  const auto values = askLineNumbers(start, 10);
  if (!values) return;
  const auto r = c64::basic::insertLineNumbers(str(linesText(ed, l.first, l.last)), values->first, values->second);
  if (!r.ok) {
    showError(qs(r.error));
    return;
  }
  replaceLines(ed, l.first, l.last, qs(r.text));
  if (!c64::basic::inOrder(str(ed->toPlainText())) && showStatus)
    showStatus(tr("Numbered the lines; they are now out of order with the rest (Renumber Lines can sort them)"));
  else if (showStatus) showStatus(tr("Numbered the lines"));
}

void EditTools::goToBasicLineInteractive(CodeEditor* ed) {
  // starts at the number of the cursor's line (or the one above it)
  int current = 0;
  for (QTextBlock b = ed->textCursor().block(); b.isValid(); b = b.previous()) {
    const auto info = c64::basic::lineInfo(str(b.text()));
    if (info.numbered) {
      current = info.number;
      break;
    }
  }
  const auto n = askBasicLine(current);
  if (!n) return;
  if (!goToBasicLine(ed, *n) && showStatus) showStatus(tr("There is no line %1 or above").arg(*n));
}

bool EditTools::goToBasicLine(CodeEditor* ed, int number) {
  const int line = c64::basic::findLine(str(ed->toPlainText()), number);
  if (line < 0) return false;
  ed->goToLine(line + 1);
  return true;
}

// ---- both -------------------------------------------------------------------------------------

void EditTools::doToggleComment() {
  CodeEditor* ed = editor();
  if (!ed) return;
  const bool basic = sourceKind(ed->filePath()) == SourceKind::Basic;
  const Lines l = selectedLines(ed, false);
  const std::string before = str(linesText(ed, l.first, l.last));
  replaceLines(ed, l.first, l.last, qs(basic ? c64::basic::toggleRem(before) : c64::kickass::toggleLineComment(before)));
}

void EditTools::doDuplicate() {
  CodeEditor* ed = editor();
  if (!ed) return;
  const Lines l = selectedLines(ed, false);
  const QString text = linesText(ed, l.first, l.last);
  QTextCursor c(ed->document());
  const QTextBlock b = ed->document()->findBlockByNumber(l.last);
  c.beginEditBlock();
  c.setPosition(b.position() + b.length() - 1);
  c.insertText("\n" + text);
  c.endEditBlock();
  // the copy is selected (or holds the cursor), so pressing it again copies again
  const int n = l.last - l.first + 1;
  const QTextBlock na = ed->document()->findBlockByNumber(l.first + n), nb = ed->document()->findBlockByNumber(l.last + n);
  QTextCursor sel(ed->document());
  if (l.selection) {
    sel.setPosition(na.position());
    sel.setPosition(nb.position() + nb.length() - 1, QTextCursor::KeepAnchor);
  } else {
    sel.setPosition(na.position() + std::min(ed->textCursor().positionInBlock(), na.length() - 1));
  }
  ed->setTextCursor(sel);
}

// ---- assembler ----------------------------------------------------------------------------------

void EditTools::doReindent() {
  CodeEditor* ed = editor();
  if (!ed) return;
  // the whole file is formatted (blocks above the selection set its indentation); only the
  // selected lines are replaced
  const Lines l = selectedLines(ed, true);
  const auto all = c64::splitLines(c64::kickass::format(str(ed->toPlainText()), formatOptions()));
  std::vector<std::string> part(all.begin() + l.first, all.begin() + std::min<int>(l.last + 1, static_cast<int>(all.size())));
  const bool changed = replaceLines(ed, l.first, l.last, qs(c64::joinLines(part)));
  if (showStatus) showStatus(changed ? tr("Re-indented %n line(s)", nullptr, l.last - l.first + 1) : tr("Already indented"));
}

void EditTools::formatOnSave(CodeEditor* ed) {
  if (!ed || sourceKind(ed->filePath()) != SourceKind::Asm || !formatOnSaveSetting()) return;
  replaceLines(ed, 0, ed->blockCount() - 1, qs(c64::kickass::format(str(ed->toPlainText()), formatOptions())));
}

void EditTools::doConvertNumbers(c64::kickass::NumberBase base) {
  CodeEditor* ed = editor();
  if (!ed) return;
  QTextCursor c = ed->textCursor();
  if (!c.hasSelection()) {
    // the number under the cursor
    const QTextBlock b = c.block();
    const auto at = c64::kickass::numberAt(str(b.text()), c.positionInBlock());
    if (!at) {
      if (showStatus) showStatus(tr("No number at the cursor"));
      return;
    }
    const QString old = b.text().mid(at->first, at->second);
    const auto conv = c64::kickass::convertNumber(str(old), base);
    if (!conv || qs(*conv) == old) return;
    QTextCursor e(ed->document());
    e.setPosition(b.position() + at->first);
    e.setPosition(b.position() + at->first + at->second, QTextCursor::KeepAnchor);
    e.insertText(qs(*conv));
    QTextCursor after(ed->document());
    after.setPosition(b.position() + at->first + static_cast<int>(conv->size()));
    ed->setTextCursor(after);
    if (showStatus) showStatus(tr("%1 is %2").arg(old, qs(*conv)));
    return;
  }
  const Lines l = selectedLines(ed, false);
  int count = 0;
  const std::string out = c64::kickass::convertNumbers(str(linesText(ed, l.first, l.last)), base, &count);
  replaceLines(ed, l.first, l.last, qs(out));
  if (showStatus) showStatus(tr("Converted %n number(s)", nullptr, count));
}

void EditTools::doIndent(bool in) {
  CodeEditor* ed = editor();
  if (!ed) return;
  const Lines l = selectedLines(ed, false);
  const std::string before = str(linesText(ed, l.first, l.last));
  const QString unit = indentUnit();
  const std::string after = in ? c64::lines::indent(before, str(unit)) : c64::lines::outdent(before, 4);
  const QTextCursor old = ed->textCursor();
  const int column = old.positionInBlock();
  replaceLines(ed, l.first, l.last, qs(after));
  if (!l.selection) {  // the cursor moves with the text
    const QTextBlock b = ed->document()->findBlockByNumber(l.first);
    const int delta = b.text().size() - static_cast<int>(QString::fromStdString(before).size());
    QTextCursor c(ed->document());
    c.setPosition(b.position() + std::clamp(column + delta, 0, b.length() - 1));
    ed->setTextCursor(c);
  }
}
