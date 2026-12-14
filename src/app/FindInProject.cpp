// Find and Replace in Project (see FindInProject.hpp).

#include "FindInProject.hpp"

#include "CodeEditor.hpp"

#include <QApplication>
#include <QComboBox>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPainter>
#include <QPushButton>
#include <QSaveFile>
#include <QStyledItemDelegate>
#include <QTextBlock>
#include <QTextCursor>
#include <QThread>
#include <QToolButton>
#include <QTreeWidget>
#include <QVBoxLayout>

#include <map>

namespace {
enum Roles { PathRole = Qt::UserRole + 1, IndexRole, ColumnRole, LengthRole, LineRole };
constexpr qint64 kMaxFileSize = 8 * 1024 * 1024;
constexpr int kMaxFolderFiles = 5000;

// Draws a result line with the match highlighted (column 0: the line, column 1: the line with
// the replacement).
class HitDelegate : public QStyledItemDelegate {
public:
  using QStyledItemDelegate::QStyledItemDelegate;
  void paint(QPainter* p, const QStyleOptionViewItem& option, const QModelIndex& index) const override {
    const int len = index.data(LengthRole).toInt();
    if (len <= 0 || !index.parent().isValid()) {
      QStyledItemDelegate::paint(p, option, index);
      return;
    }
    QStyleOptionViewItem opt(option);
    initStyleOption(&opt, index);
    const QString text = opt.text;
    opt.text.clear();
    const QWidget* w = option.widget;
    QStyle* style = w ? w->style() : QApplication::style();
    style->drawControl(QStyle::CE_ItemViewItem, &opt, p, w);
    const QRect r = style->subElementRect(QStyle::SE_ItemViewItemText, &opt, w).adjusted(2, 0, -2, 0);
    // the prefix "123: " plus the line; the match starts at ColumnRole within `text`
    const int col = index.data(ColumnRole).toInt();
    const QFontMetrics fm(opt.font);
    const int x0 = r.left() + fm.horizontalAdvance(text.left(col));
    const int x1 = x0 + fm.horizontalAdvance(text.mid(col, len));
    p->save();
    if (x0 < r.right())
      p->fillRect(QRect(x0, r.top() + 2, std::min(x1, r.right()) - x0, r.height() - 4),
                  index.column() == 1 ? QColor(60, 170, 90, 110) : QColor(255, 180, 0, 120));
    p->setPen(opt.palette.color(opt.state & QStyle::State_Selected ? QPalette::HighlightedText : QPalette::Text));
    p->drawText(r, Qt::AlignVCenter | Qt::AlignLeft, fm.elidedText(text, Qt::ElideRight, r.width()));
    p->restore();
  }
};

bool matchesFilter(const QString& path, const QList<QRegularExpression>& filters) {
  if (filters.isEmpty()) return true;
  const QString name = QFileInfo(path).fileName();
  for (const auto& f : filters)
    if (f.match(name).hasMatch()) return true;
  return false;
}
}  // namespace

std::function<bool(QWidget*, const QString&)>& FindInProject::confirm() {
  static std::function<bool(QWidget*, const QString&)> ask = [](QWidget* parent, const QString& text) {
    return QMessageBox::question(parent, QObject::tr("Replace in Project"), text, QMessageBox::Yes | QMessageBox::Cancel,
                                 QMessageBox::Cancel) == QMessageBox::Yes;
  };
  return ask;
}

QToolButton* FindInProject::makeToggle(const QString& text, const QString& tip, const char* name) {
  auto* b = new QToolButton;
  b->setText(text);
  b->setToolTip(tip);
  b->setCheckable(true);
  b->setAutoRaise(true);
  b->setObjectName(name);
  b->setFixedWidth(30);
  return b;
}

FindInProject::FindInProject(QWidget* parent) : QWidget(parent) {
  setObjectName("FindInProject");
  auto* layout = new QVBoxLayout(this);
  layout->setContentsMargins(6, 6, 6, 6);
  layout->setSpacing(4);

  auto* row = new QHBoxLayout;
  m_find = new QLineEdit;
  m_find->setObjectName("projectFindEdit");
  m_find->setPlaceholderText(tr("Find in project"));
  m_find->setClearButtonEnabled(true);
  m_case = makeToggle("Aa", tr("Match Case"), "buttonMatchCase");
  m_word = makeToggle("W", tr("Whole Word"), "buttonWholeWord");
  m_regex = makeToggle(".*", tr("Regular Expression"), "buttonRegex");
  m_scope = new QComboBox;
  m_scope->setObjectName("scope");
  m_scope->addItems({tr("Whole Project"), tr("Open Files"), tr("Current Folder")});
  m_filter = new QLineEdit;
  m_filter->setObjectName("filter");
  m_filter->setPlaceholderText(tr("Files: *.asm, *.inc (all sources)"));
  m_filter->setFixedWidth(170);
  m_findButton = new QPushButton(tr("Find"));
  m_findButton->setObjectName("buttonFind");
  m_stopButton = new QPushButton(tr("Stop"));
  m_stopButton->setObjectName("buttonStop");
  m_stopButton->setEnabled(false);
  row->addWidget(m_find, 1);
  row->addWidget(m_case);
  row->addWidget(m_word);
  row->addWidget(m_regex);
  row->addWidget(m_scope);
  row->addWidget(m_filter);
  row->addWidget(m_findButton);
  row->addWidget(m_stopButton);
  layout->addLayout(row);

  m_replaceRow = new QWidget;
  auto* rrow = new QHBoxLayout(m_replaceRow);
  rrow->setContentsMargins(0, 0, 0, 0);
  m_replace = new QLineEdit;
  m_replace->setObjectName("projectReplaceEdit");
  m_replace->setPlaceholderText(tr("Replace with (\\1 or $1 for regex groups)"));
  m_replaceButton = new QPushButton(tr("Replace Checked…"));
  m_replaceButton->setObjectName("buttonReplaceChecked");
  rrow->addWidget(m_replace, 1);
  rrow->addWidget(m_replaceButton);
  layout->addWidget(m_replaceRow);
  m_replaceRow->hide();

  m_tree = new QTreeWidget;
  m_tree->setObjectName("findResults");
  m_tree->setColumnCount(2);
  m_tree->setHeaderLabels({tr("Match"), tr("After Replace")});
  m_tree->setColumnHidden(1, true);
  m_tree->setUniformRowHeights(true);
  m_tree->setItemDelegate(new HitDelegate(m_tree));
  m_tree->header()->setStretchLastSection(true);
  layout->addWidget(m_tree, 1);
  m_status = new QLabel;
  m_status->setObjectName("findProjectStatus");
  layout->addWidget(m_status);

  connect(m_findButton, &QPushButton::clicked, this, &FindInProject::startSearch);
  connect(m_find, &QLineEdit::returnPressed, this, &FindInProject::startSearch);
  connect(m_filter, &QLineEdit::returnPressed, this, &FindInProject::startSearch);
  connect(m_stopButton, &QPushButton::clicked, this, &FindInProject::stop);
  connect(m_replace, &QLineEdit::textChanged, this, &FindInProject::updatePreview);
  connect(m_replaceButton, &QPushButton::clicked, this, &FindInProject::replaceChecked);
  connect(m_tree, &QTreeWidget::itemActivated, this, [this](QTreeWidgetItem* item, int) { openItem(item); });
  m_tree->installEventFilter(this);
}

void FindInProject::openItem(QTreeWidgetItem* item) {
  if (!item || !item->parent() || item->data(0, IndexRole).toInt() < 0) return;
  emit openRequested(item->data(0, PathRole).toString(), item->data(0, LineRole).toInt(), item->data(0, IndexRole + 100).toInt(),
                     item->data(0, LengthRole + 100).toInt());
}

bool FindInProject::eventFilter(QObject* watched, QEvent* event) {
  // Return opens the selected match (item views on macOS don't activate on Return)
  if (watched == m_tree && event->type() == QEvent::KeyPress) {
    const int key = static_cast<QKeyEvent*>(event)->key();
    if ((key == Qt::Key_Return || key == Qt::Key_Enter) && m_tree->currentItem() && m_tree->currentItem()->parent()) {
      openItem(m_tree->currentItem());
      return true;
    }
  }
  return QWidget::eventFilter(watched, event);
}

FindInProject::~FindInProject() {
  if (m_cancel) *m_cancel = true;
  if (m_thread) m_thread->wait();
}

void FindInProject::setQuery(const QString& q) { m_find->setText(q); }
QString FindInProject::query() const { return m_find->text(); }
void FindInProject::setReplacement(const QString& r) { m_replace->setText(r); }
QString FindInProject::replacement() const { return m_replace->text(); }
void FindInProject::setOptions(const search::Options& o) {
  m_case->setChecked(o.matchCase);
  m_word->setChecked(o.wholeWord);
  m_regex->setChecked(o.regex);
}
search::Options FindInProject::options() const { return {m_case->isChecked(), m_word->isChecked(), m_regex->isChecked()}; }
void FindInProject::setScope(Scope s) { m_scope->setCurrentIndex(static_cast<int>(s)); }
FindInProject::Scope FindInProject::scope() const { return static_cast<Scope>(m_scope->currentIndex()); }
void FindInProject::setFilter(const QString& patterns) { m_filter->setText(patterns); }
void FindInProject::focusQuery() {
  m_find->setFocus();
  m_find->selectAll();
}

void FindInProject::setReplaceMode(bool on) {
  m_replaceMode = on;
  m_replaceRow->setVisible(on);
  updatePreview();
}

QStringList FindInProject::filesFor(Scope s) const {
  QStringList raw;
  if (s == Scope::Project && projectFiles) raw = projectFiles();
  else if (s == Scope::OpenFiles && openFiles) raw = openFiles();
  else if (s == Scope::CurrentFolder && currentFolder) {
    const QString dir = currentFolder();
    if (!dir.isEmpty()) {
      QDirIterator it(dir, QDir::Files | QDir::NoDotAndDotDot, QDirIterator::Subdirectories);
      while (it.hasNext() && raw.size() < kMaxFolderFiles) raw << it.next();
    }
  }
  QList<QRegularExpression> filters;
  for (QString f : m_filter->text().split(QRegularExpression("[,;\\s]+"), Qt::SkipEmptyParts))
    filters << QRegularExpression(QRegularExpression::wildcardToRegularExpression(f.trimmed()),
                                  QRegularExpression::CaseInsensitiveOption);
  QStringList out;
  for (const QString& f : raw) {
    const QString abs = QFileInfo(f).absoluteFilePath();
    if (!search::isSearchableSuffix(abs) || !matchesFilter(abs, filters) || out.contains(abs)) continue;
    out << abs;
  }
  std::sort(out.begin(), out.end());
  return out;
}

void FindInProject::startSearch() {
  stop();
  m_results.clear();
  m_tree->clear();
  m_shown = 0;
  m_stopped = false;
  m_note.clear();
  QString error;
  const search::Options opts = options();
  search::compile(query(), opts, &error);
  if (query().isEmpty() || !error.isEmpty()) {
    m_status->setText(error.isEmpty() ? QString() : tr("Bad pattern: %1").arg(error));
    return;
  }
  m_searchQuery = query();
  m_searchOptions = opts;

  // open files: their (maybe unsaved) text, taken now on the UI thread
  struct Job {
    QString path;
    QString text;
    bool hasText = false;
  };
  auto jobs = std::make_shared<std::vector<Job>>();
  for (const QString& f : filesFor(scope())) {
    Job j{f, {}, false};
    if (openEditor)
      if (CodeEditor* ed = openEditor(f)) {
        j.text = ed->document()->toPlainText();
        j.hasText = true;
      }
    jobs->push_back(std::move(j));
  }
  m_filesTotal = static_cast<int>(jobs->size());
  m_filesSearched = 0;
  m_searching = true;
  m_findButton->setEnabled(false);
  m_stopButton->setEnabled(true);
  m_cancel = std::make_shared<std::atomic<bool>>(false);
  const quint64 gen = ++m_generation;
  updateStatus();

  QPointer<FindInProject> self(this);
  auto cancel = m_cancel;
  const QString q = m_searchQuery;
  m_thread = QThread::create([self, jobs, cancel, gen, q, opts] {
    const QRegularExpression re = search::compile(q, opts);
    for (const Job& j : *jobs) {
      if (*cancel) break;
      QString text = j.text;
      if (!j.hasText) {
        QFile f(j.path);
        if (f.size() > kMaxFileSize || !f.open(QIODevice::ReadOnly)) continue;
        const QByteArray bytes = f.readAll();
        if (search::looksBinary(bytes)) continue;
        text = QString::fromUtf8(bytes);
      }
      FileResult r{j.path, search::findAll(text, re), {}};
      r.hits = search::lineHits(text, r.matches);
      QMetaObject::invokeMethod(
          qApp,
          [self, r, gen] {
            if (self && self->m_generation == gen) self->addResult(r);
          },
          Qt::QueuedConnection);
    }
    const bool stopped = *cancel;
    QMetaObject::invokeMethod(
        qApp,
        [self, gen, stopped] {
          if (self && self->m_generation == gen) self->finish(stopped);
        },
        Qt::QueuedConnection);
  });
  connect(m_thread, &QThread::finished, m_thread, &QObject::deleteLater);
  m_thread->start();
}

void FindInProject::stop() {
  if (!m_searching) return;
  if (m_cancel) *m_cancel = true;
  if (m_thread) m_thread->wait();
  ++m_generation;   // drop what is still queued
  finish(true);
}

void FindInProject::finish(bool stopped) {
  if (!m_searching) return;
  m_searching = false;
  m_stopped = stopped;
  m_findButton->setEnabled(true);
  m_stopButton->setEnabled(false);
  updateStatus();
  updatePreview();
  emit searchFinished();
}

void FindInProject::addResult(const FileResult& r) {
  ++m_filesSearched;
  if (!r.matches.isEmpty()) {
    m_results.insert(r.path, r);
    m_filling = true;
    auto* file = new QTreeWidgetItem(m_tree);
    file->setText(0, QString("%1  (%2)").arg(QFileInfo(r.path).fileName()).arg(r.matches.size()));
    file->setToolTip(0, r.path);
    file->setData(0, PathRole, r.path);
    file->setFlags(file->flags() | Qt::ItemIsUserCheckable | Qt::ItemIsAutoTristate);
    file->setCheckState(0, Qt::Checked);
    QFont bold = file->font(0);
    bold.setBold(true);
    file->setFont(0, bold);
    for (int i = 0; i < r.hits.size(); ++i) {
      if (m_shown >= kMaxShown) {   // a huge result: count it, but don't fill the tree
        auto* more = new QTreeWidgetItem(file);
        more->setText(0, tr("… %n more match(es) not shown: narrow the search", nullptr, static_cast<int>(r.hits.size()) - i));
        more->setData(0, IndexRole, -1);
        more->setFlags(Qt::ItemIsEnabled);
        break;
      }
      ++m_shown;
      const search::LineHit& h = r.hits[i];
      // leading blanks are dropped; the highlight column follows
      int lead = 0;
      while (lead < h.lineText.size() && lead < h.column && h.lineText.at(lead).isSpace()) ++lead;
      const QString prefix = QString::number(h.line) + ": ";
      auto* item = new QTreeWidgetItem(file);
      item->setText(0, prefix + h.lineText.mid(lead));
      item->setData(0, PathRole, r.path);
      item->setData(0, IndexRole, i);
      item->setData(0, LineRole, h.line);
      item->setData(0, ColumnRole, static_cast<int>(prefix.size()) + h.column - lead);
      item->setData(0, LengthRole, h.length);
      item->setData(0, IndexRole + 100, h.column);        // for opening: column and length in the file
      item->setData(0, LengthRole + 100, h.matchLength);
      item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
      item->setCheckState(0, Qt::Checked);
    }
    file->setExpanded(true);
    file->setFirstColumnSpanned(true);   // the file name runs across the preview column
    m_filling = false;
  }
  updateStatus();
}

int FindInProject::fileCount() const { return static_cast<int>(m_results.size()); }

int FindInProject::matchCount() const {
  int n = 0;
  for (const auto& r : m_results) n += static_cast<int>(r.matches.size());
  return n;
}

QString FindInProject::statusText() const { return m_status->text(); }

void FindInProject::updateStatus() {
  if (m_searching) {
    m_status->setText(tr("Searching… %1 of %2 files, %3 matches").arg(m_filesSearched).arg(m_filesTotal).arg(matchCount()));
    return;
  }
  QString s = matchCount() == 0 ? tr("No matches in %1 files").arg(m_filesSearched)
                                : tr("%1 matches in %2 of %3 files").arg(matchCount()).arg(fileCount()).arg(m_filesSearched);
  if (m_stopped) s += tr(" (stopped)");
  if (!m_note.isEmpty()) s += " — " + m_note;
  m_status->setText(s);
}

void FindInProject::updatePreview() {
  const bool show = m_replaceMode;
  if (m_tree->isColumnHidden(1) == show) {
    m_tree->setColumnHidden(1, !show);
    if (show) m_tree->header()->resizeSection(0, std::max(200, m_tree->viewport()->width() / 2));
  }
  m_replaceButton->setEnabled(show && !m_searching && matchCount() > 0);
  if (!show) return;
  for (int f = 0; f < m_tree->topLevelItemCount(); ++f) {
    QTreeWidgetItem* file = m_tree->topLevelItem(f);
    const FileResult& r = m_results[file->data(0, PathRole).toString()];
    for (int c = 0; c < file->childCount(); ++c) {
      QTreeWidgetItem* item = file->child(c);
      const int i = item->data(0, IndexRole).toInt();
      if (i < 0) continue;
      const search::LineHit& h = r.hits[i];
      const QString rep =
          search::expandReplacement(replacement(), r.matches[i], m_searchOptions).replace('\n', QStringLiteral("⏎"));
      int lead = 0;
      while (lead < h.lineText.size() && lead < h.column && h.lineText.at(lead).isSpace()) ++lead;
      const QString prefix = QString::number(h.line) + ": ";
      const QString after = h.lineText.mid(lead, h.column - lead) + rep + h.lineText.mid(h.column + h.length);
      item->setText(1, prefix + after);
      item->setData(1, ColumnRole, static_cast<int>(prefix.size()) + h.column - lead);
      item->setData(1, LengthRole, static_cast<int>(rep.size()));
    }
  }
}

int FindInProject::replaceChecked() {
  if (m_searching) return 0;
  // the checked matches per file
  std::map<QString, QList<int>> checked;
  for (int f = 0; f < m_tree->topLevelItemCount(); ++f) {
    QTreeWidgetItem* file = m_tree->topLevelItem(f);
    for (int c = 0; c < file->childCount(); ++c)
      if (file->child(c)->data(0, IndexRole).toInt() >= 0 && file->child(c)->checkState(0) == Qt::Checked)
        checked[file->data(0, PathRole).toString()].append(file->child(c)->data(0, IndexRole).toInt());
  }
  int closedFiles = 0, closedMatches = 0;
  for (const auto& [path, list] : checked)
    if (!(openEditor && openEditor(path))) {
      ++closedFiles;
      closedMatches += static_cast<int>(list.size());
    }
  if (closedFiles > 0 && !confirm()(this, tr("Replace %n match(es) in %1 that are not open? These files are changed on disk "
                                             "and cannot be undone in the editor.",
                                             nullptr, closedMatches)
                                              .arg(tr("%n file(s)", nullptr, closedFiles))))
    return -1;

  int replaced = 0;
  QStringList skipped;
  for (const auto& [path, list] : checked) {
    const FileResult& r = m_results[path];
    QList<int> order = list;
    std::sort(order.begin(), order.end(), std::greater<int>());   // from the end: offsets stay valid
    if (CodeEditor* ed = openEditor ? openEditor(path) : nullptr) {
      QTextDocument* doc = ed->document();
      const QString text = doc->toPlainText();
      bool same = true;
      for (int i : order) same = same && text.mid(r.matches[i].start, r.matches[i].length) == r.matches[i].captures.value(0);
      if (!same) {
        skipped << QFileInfo(path).fileName();
        continue;
      }
      QTextCursor c(doc);
      c.beginEditBlock();   // one undo step per file
      for (int i : order) {
        c.setPosition(r.matches[i].start);
        c.setPosition(r.matches[i].start + r.matches[i].length, QTextCursor::KeepAnchor);
        c.insertText(search::expandReplacement(replacement(), r.matches[i], m_searchOptions));
      }
      c.endEditBlock();
      replaced += static_cast<int>(order.size());
    } else {
      QFile in(path);
      if (!in.open(QIODevice::ReadOnly)) {
        skipped << QFileInfo(path).fileName();
        continue;
      }
      const QByteArray bytes = in.readAll();
      in.close();
      if (search::looksBinary(bytes)) continue;
      QString text = QString::fromUtf8(bytes);
      bool same = true;
      for (int i : order) same = same && text.mid(r.matches[i].start, r.matches[i].length) == r.matches[i].captures.value(0);
      if (!same) {
        skipped << QFileInfo(path).fileName();
        continue;
      }
      for (int i : order)
        text.replace(r.matches[i].start, r.matches[i].length,
                     search::expandReplacement(replacement(), r.matches[i], m_searchOptions));
      QSaveFile out(path);
      if (!out.open(QIODevice::WriteOnly) || out.write(text.toUtf8()) < 0 || !out.commit()) {
        skipped << QFileInfo(path).fileName();
        continue;
      }
      replaced += static_cast<int>(order.size());
    }
  }
  startSearch();   // show what is left
  m_note = skipped.isEmpty() ? tr("replaced %1").arg(replaced)
                             : tr("replaced %1; skipped %2 (changed since the search)").arg(replaced).arg(skipped.join(", "));
  updateStatus();
  return replaced;
}
