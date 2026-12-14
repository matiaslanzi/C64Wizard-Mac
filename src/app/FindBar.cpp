// The find and replace bar of the source editors (see FindBar.hpp).

#include "FindBar.hpp"
#include "ThemeManager.hpp"

#include "CodeEditor.hpp"

#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QTextBlock>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

namespace {
constexpr int kMaxHighlighted = 20000;   // beyond this only the count is shown

QToolButton* toggle(const QString& text, const QString& tip, const char* name) {
  auto* b = new QToolButton;
  b->setText(text);
  b->setToolTip(tip);
  b->setCheckable(true);
  b->setObjectName(name);
  b->setAutoRaise(true);
  b->setFixedWidth(30);
  b->setFocusPolicy(Qt::NoFocus);
  return b;
}

QToolButton* button(const QString& text, const QString& tip, const char* name) {
  auto* b = new QToolButton;
  b->setText(text);
  b->setToolTip(tip);
  b->setObjectName(name);
  b->setAutoRaise(true);
  b->setFocusPolicy(Qt::NoFocus);
  return b;
}
}  // namespace

FindBar::FindBar(CodeEditor* editor) : QWidget(editor), m_editor(editor) {
  setObjectName("FindBar");
  setAutoFillBackground(true);
  setBackgroundRole(QPalette::Window);
  auto* outer = new QVBoxLayout(this);
  outer->setContentsMargins(6, 4, 6, 4);
  outer->setSpacing(3);

  auto* row = new QHBoxLayout;
  row->setSpacing(4);
  m_toggleReplace = button(QString::fromUtf8("▸"), tr("Show Replace (⌥⌘F)"), "buttonToggleReplace");
  m_toggleReplace->setFixedWidth(20);
  m_find = new QLineEdit;
  m_find->setObjectName("findEdit");
  m_find->setPlaceholderText(tr("Find"));
  m_find->setClearButtonEnabled(true);
  m_case = toggle("Aa", tr("Match Case"), "buttonMatchCase");
  m_word = toggle("W", tr("Whole Word"), "buttonWholeWord");
  m_regex = toggle(".*", tr("Regular Expression"), "buttonRegex");
  m_status = new QLabel;
  m_status->setObjectName("findStatus");
  // fixed width: the count changing never moves the buttons
  m_status->setFixedWidth(fontMetrics().horizontalAdvance("99999 of 99999") + 8);
  m_status->setAlignment(Qt::AlignCenter);
  auto* prev = button(QString::fromUtf8("↑"), tr("Previous Match (⇧⌘G)"), "buttonFindPrevious");
  auto* next = button(QString::fromUtf8("↓"), tr("Next Match (⌘G)"), "buttonFindNext");
  auto* done = button(QString::fromUtf8("✕"), tr("Close (Esc)"), "buttonCloseFind");
  row->addWidget(m_toggleReplace);
  row->addWidget(m_find, 1);
  row->addWidget(m_case);
  row->addWidget(m_word);
  row->addWidget(m_regex);
  row->addWidget(m_status);
  row->addWidget(prev);
  row->addWidget(next);
  row->addWidget(done);
  outer->addLayout(row);

  m_replaceRow = new QWidget;
  auto* rrow = new QHBoxLayout(m_replaceRow);
  rrow->setContentsMargins(24, 0, 0, 0);
  rrow->setSpacing(4);
  m_replace = new QLineEdit;
  m_replace->setObjectName("replaceEdit");
  m_replace->setPlaceholderText(tr("Replace (\\1 or $1 for regex groups)"));
  auto* one = new QPushButton(tr("Replace"));
  one->setObjectName("buttonReplace");
  one->setFocusPolicy(Qt::NoFocus);
  auto* all = new QPushButton(tr("Replace All"));
  all->setObjectName("buttonReplaceAll");
  all->setFocusPolicy(Qt::NoFocus);
  rrow->addWidget(m_replace, 1);
  rrow->addWidget(one);
  rrow->addWidget(all);
  outer->addWidget(m_replaceRow);
  m_replaceRow->hide();

  m_refreshTimer = new QTimer(this);
  m_refreshTimer->setSingleShot(true);
  m_refreshTimer->setInterval(120);
  connect(m_refreshTimer, &QTimer::timeout, this, &FindBar::refresh);

  connect(m_find, &QLineEdit::textChanged, this, [this] {
    refresh();
    // typing searches from where the cursor is (incremental)
    if (!m_matches.isEmpty()) {
      QTextCursor c = m_editor->textCursor();
      c.setPosition(c.selectionStart());
      m_editor->setTextCursor(c);
      findNext();
    }
  });
  for (QToolButton* b : {m_case, m_word, m_regex}) connect(b, &QToolButton::toggled, this, &FindBar::refresh);
  connect(prev, &QToolButton::clicked, this, &FindBar::findPrevious);
  connect(next, &QToolButton::clicked, this, &FindBar::findNext);
  connect(done, &QToolButton::clicked, this, &FindBar::close);
  connect(m_toggleReplace, &QToolButton::clicked, this, [this] { setReplaceMode(!m_replaceMode); });
  connect(one, &QPushButton::clicked, this, &FindBar::replaceCurrent);
  connect(all, &QPushButton::clicked, this, &FindBar::replaceAll);
  connect(m_editor->document(), &QTextDocument::contentsChanged, this, [this] {
    if (isVisible()) m_refreshTimer->start();
  });
  connect(m_editor, &QPlainTextEdit::cursorPositionChanged, this, &FindBar::updateStatus);
  m_find->installEventFilter(this);
  m_replace->installEventFilter(this);
  hide();
}

void FindBar::open(bool replace) {
  const QString sel = m_editor->textCursor().selectedText();
  if (!sel.isEmpty() && !sel.contains(QChar::ParagraphSeparator)) {
    const QSignalBlocker b(m_find);
    m_find->setText(sel);
  }
  setReplaceMode(replace);
  show();
  m_editor->findBarShown(true);
  refresh();
  if (replace && !m_find->text().isEmpty()) m_replace->setFocus();
  else m_find->setFocus();
  m_find->selectAll();
}

void FindBar::close() {
  if (!isVisible()) return;
  hide();
  m_matches.clear();
  m_editor->setSearchMatches({});
  m_editor->findBarShown(false);
  m_editor->setFocus();
  emit closed();
}

void FindBar::setReplaceMode(bool on) {
  m_replaceMode = on;
  m_replaceRow->setVisible(on);
  m_toggleReplace->setText(QString::fromUtf8(on ? "▾" : "▸"));
  m_toggleReplace->setToolTip(on ? tr("Hide Replace") : tr("Show Replace (⌥⌘F)"));
  if (isVisible()) m_editor->findBarShown(true);   // height changed
}

QString FindBar::query() const { return m_find->text(); }
void FindBar::setQuery(const QString& q) { m_find->setText(q); }
QString FindBar::replacement() const { return m_replace->text(); }
void FindBar::setReplacement(const QString& r) { m_replace->setText(r); }

search::Options FindBar::options() const { return {m_case->isChecked(), m_word->isChecked(), m_regex->isChecked()}; }
void FindBar::setOptions(const search::Options& o) {
  m_case->setChecked(o.matchCase);
  m_word->setChecked(o.wholeWord);
  m_regex->setChecked(o.regex);
}

void FindBar::refresh() {
  m_error.clear();
  const QRegularExpression re = search::compile(query(), options(), &m_error);
  m_matches = m_error.isEmpty() ? search::findAll(m_editor->document()->toPlainText(), re) : QList<search::Match>{};
  m_find->setStyleSheet(
      m_error.isEmpty() ? QString()
                        : QStringLiteral("QLineEdit { border: 1px solid %1; }").arg(ThemeManager::instance().errorText().name()));
  QList<QPair<int, int>> ranges;
  const int n = std::min<int>(m_matches.size(), kMaxHighlighted);
  ranges.reserve(n);
  for (int i = 0; i < n; ++i) ranges.append({m_matches[i].start, m_matches[i].length});
  m_editor->setSearchMatches(ranges);
  updateStatus();
}

int FindBar::currentIndex() const {
  const QTextCursor c = m_editor->textCursor();
  if (!c.hasSelection()) return -1;
  for (int i = 0; i < m_matches.size(); ++i)
    if (m_matches[i].start == c.selectionStart() && m_matches[i].start + m_matches[i].length == c.selectionEnd()) return i;
  return -1;
}

QString FindBar::statusText() const { return m_status->text(); }

void FindBar::updateStatus() {
  if (!m_error.isEmpty()) {
    m_status->setText(tr("Bad pattern"));
    m_status->setToolTip(m_error);
    m_status->setStyleSheet(QStringLiteral("color: %1").arg(ThemeManager::instance().errorText().name()));
    return;
  }
  m_status->setStyleSheet({});
  m_status->setToolTip({});
  if (query().isEmpty()) m_status->setText(QString());
  else if (m_matches.isEmpty()) m_status->setText(tr("No matches"));
  else if (const int i = currentIndex(); i >= 0) m_status->setText(tr("%1 of %2").arg(i + 1).arg(m_matches.size()));
  else m_status->setText(m_matches.size() == 1 ? tr("1 match") : tr("%1 matches").arg(m_matches.size()));
}

bool FindBar::select(int index) {
  if (index < 0 || index >= m_matches.size()) return false;
  QTextCursor c(m_editor->document());
  c.setPosition(m_matches[index].start);
  c.setPosition(m_matches[index].start + m_matches[index].length, QTextCursor::KeepAnchor);
  m_editor->setTextCursor(c);
  m_editor->centerCursor();
  updateStatus();
  return true;
}

bool FindBar::findNext() {
  if (m_refreshTimer->isActive()) refresh();
  if (m_matches.isEmpty()) return false;
  const int from = m_editor->textCursor().selectionEnd();
  for (int i = 0; i < m_matches.size(); ++i)
    if (m_matches[i].start >= from) return select(i);
  return select(0);   // wrap
}

bool FindBar::findPrevious() {
  if (m_refreshTimer->isActive()) refresh();
  if (m_matches.isEmpty()) return false;
  const int from = m_editor->textCursor().selectionStart();
  for (int i = static_cast<int>(m_matches.size()) - 1; i >= 0; --i)
    if (m_matches[i].start < from) return select(i);
  return select(static_cast<int>(m_matches.size()) - 1);   // wrap
}

bool FindBar::replaceCurrent() {
  if (m_refreshTimer->isActive()) refresh();
  const int i = currentIndex();
  if (i < 0) return findNext();   // first select one, as Xcode does
  QTextCursor c = m_editor->textCursor();
  c.insertText(search::expandReplacement(replacement(), m_matches[i], options()));
  m_editor->setTextCursor(c);
  refresh();
  findNext();
  return true;
}

int FindBar::replaceAll() {
  refresh();
  if (m_matches.isEmpty()) return 0;
  const int count = static_cast<int>(m_matches.size());
  QTextCursor c(m_editor->document());
  c.beginEditBlock();   // one undo step
  for (int i = count - 1; i >= 0; --i) {
    const search::Match& m = m_matches[i];
    c.setPosition(m.start);
    c.setPosition(m.start + m.length, QTextCursor::KeepAnchor);
    c.insertText(search::expandReplacement(replacement(), m, options()));
  }
  c.endEditBlock();
  refresh();
  m_status->setText(tr("Replaced %1").arg(count));
  return count;
}

bool FindBar::eventFilter(QObject* watched, QEvent* event) {
  if (event->type() == QEvent::KeyPress) {
    auto* k = static_cast<QKeyEvent*>(event);
    if (k->key() == Qt::Key_Escape) {
      close();
      return true;
    }
    if (k->key() == Qt::Key_Return || k->key() == Qt::Key_Enter) {
      if (watched == m_replace && !(k->modifiers() & Qt::ShiftModifier)) replaceCurrent();
      else if (k->modifiers() & Qt::ShiftModifier) findPrevious();
      else findNext();
      return true;
    }
  }
  return QWidget::eventFilter(watched, event);
}
