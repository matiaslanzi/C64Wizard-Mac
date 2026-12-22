// The in-app help window and its page index (see HelpWindow.hpp).

#include "HelpWindow.hpp"

#include <QAction>
#include <QApplication>
#include <QDir>
#include <QDockWidget>
#include <QFile>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QKeySequence>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPainter>
#include <QRegularExpression>
#include <QScrollBar>
#include <QSignalBlocker>
#include <QSplitter>
#include <QStackedWidget>
#include <QStyle>
#include <QStyledItemDelegate>
#include <QTabWidget>
#include <QTextBlock>
#include <QTextBrowser>
#include <QTextDocument>
#include <QToolButton>
#include <QTreeWidget>
#include <QTreeWidgetItemIterator>
#include <QVBoxLayout>

#include <algorithm>
#include <climits>

namespace help {

namespace {

QString readText(const QString& path) {
  QFile f(path);
  if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) return {};
  return QString::fromUtf8(f.readAll());
}

QString markdownToPlain(const QString& md) {
  QTextDocument doc;
  doc.setMarkdown(md);
  return doc.toPlainText();
}

QStringList queryWords(const QString& query) {
  QStringList words = query.simplified().toLower().split(' ', Qt::SkipEmptyParts);
  words.removeDuplicates();
  return words;
}

// The first line of `text` holding `word`, shortened around the match.
QString snippetFor(const QString& text, const QString& word) {
  const int at = text.indexOf(word, 0, Qt::CaseInsensitive);
  if (at < 0) return {};
  int start = text.lastIndexOf('\n', at) + 1;
  int end = text.indexOf('\n', at);
  if (end < 0) end = text.size();
  QString line = text.mid(start, end - start).simplified();
  const int pos = line.indexOf(word, 0, Qt::CaseInsensitive);
  const int width = 90;
  if (line.size() > width) {
    const int from = std::clamp(pos - width / 3, 0, int(line.size()) - width);
    line = (from > 0 ? QStringLiteral("…") : QString()) + line.mid(from, width) +
           (from + width < line.size() ? QStringLiteral("…") : QString());
  }
  return line;
}

}  // namespace

bool HelpIndex::load(const QString& root) {
  m_root = root;
  m_pages.clear();
  m_missing.clear();
  const QString contents = readText(root + QStringLiteral("/contents.txt"));
  if (contents.isEmpty()) return false;
  QString section;
  for (const QString& raw : contents.split('\n')) {
    const QString line = raw.trimmed();
    if (line.isEmpty() || line.startsWith('#')) continue;
    const int bar = line.indexOf('|');
    if (bar < 0) {
      section = line;
      continue;
    }
    Page p;
    p.id = line.left(bar).trimmed();
    p.title = line.mid(bar + 1).trimmed();
    p.section = section;
    p.markdown = readText(root + '/' + p.id + QStringLiteral(".md"));
    if (p.markdown.isEmpty()) {
      m_missing << p.id;
      continue;
    }
    p.plainText = markdownToPlain(p.markdown);
    m_pages << p;
  }
  return !m_pages.isEmpty();
}

const Page* HelpIndex::page(const QString& id) const {
  for (const Page& p : m_pages)
    if (p.id == id) return &p;
  return nullptr;
}

QList<SearchHit> HelpIndex::search(const QString& query) const {
  QList<SearchHit> hits;
  const QStringList words = queryWords(query);
  if (words.isEmpty()) return hits;
  for (const Page& p : m_pages) {
    int score = 0;
    bool all = true;
    for (const QString& w : words) {
      const int inTitle = p.title.count(w, Qt::CaseInsensitive);
      const int inText = p.plainText.count(w, Qt::CaseInsensitive);
      if (inTitle + inText == 0) {
        all = false;
        break;
      }
      score += inTitle * 50 + std::min(inText, 40);
    }
    if (!all) continue;
    SearchHit h;
    h.id = p.id;
    h.title = p.title;
    h.score = score;
    // the snippet shows the rarest word of the query, which says most about the match
    QString best = words.first();
    int bestCount = INT_MAX;
    for (const QString& w : words) {
      const int c = p.plainText.count(w, Qt::CaseInsensitive);
      if (c > 0 && c < bestCount) {
        bestCount = c;
        best = w;
      }
    }
    h.snippet = snippetFor(p.plainText, best);
    hits << h;
  }
  std::stable_sort(hits.begin(), hits.end(), [](const SearchHit& a, const SearchHit& b) { return a.score > b.score; });
  return hits;
}

QString HelpIndex::topicForClass(const QString& className) {
  const QString name = className.section(QStringLiteral("::"), -1);
  static const QList<QPair<QString, QString>> map = {
      {"CodeEditor", "source-editor"},
      {"SpriteEditor", "sprite-editor"},
      {"CharsetEditor", "charset-editor"},
      {"CharScreenEditor", "screen-editor"},
      {"MapEditor", "map-editor"},
      {"BitmapEditor", "bitmap-editor"},
      {"ImportImageDialog", "bitmap-editor"},
      {"TapeMap", "tapes"},
      {"RelRecordDialog", "rel-files"},
      {"NewRelDialog", "rel-files"},
      {"RenumberDialog", "editing-tools"},
      {"LineNumbersDialog", "editing-tools"},
      {"MediaEditor", "media-manager"},
      {"ByteEditor", "byte-editor"},
      {"HexView", "byte-editor"},
      {"RegistersView", "debugger"},
      {"MemoryView", "debugger"},
      {"WatchView", "debugger"},
      {"BreakpointsView", "debugger"},
      {"BreakpointDialog", "debugger"},
      {"DisassemblyView", "debugger"},
      {"ThemesPage", "appearance"},
      {"UltimatePage", "ultimate"},
      {"UltimatePanel", "ultimate"},
      {"LiveBar", "ultimate"},
      {"HardwareTestsPanel", "hardware-tests"},
      {"PreferencesDialog", "getting-started"},
      {"SetupWizard", "getting-started"},
      {"AboutDialog", "credits"},
      {"FindBar", "find-replace"},
      {"FindInProject", "find-replace"},
  };
  for (const auto& [cls, topic] : map)
    if (cls == name) return topic;
  return {};
}

QString HelpIndex::topicForDock(const QString& objectName) {
  static const QList<QPair<QString, QString>> map = {
      {"ProjectExplorer", "projects"},
      {"Problems", "building"},
      {"Output", "building"},
      {"Registers", "debugger"},
      {"Memory", "debugger"},
      {"Watches", "debugger"},
      {"Breakpoints", "debugger"},
      {"Disassembly", "debugger"},
      {"FindInProjectDock", "find-replace"},
      {"UltimateDock", "ultimate"},
      {"HardwareTestsDock", "hardware-tests"},
  };
  for (const auto& [dock, topic] : map)
    if (dock == objectName) return topic;
  return {};
}

namespace {

QString topicForWidget(QWidget* w) {
  for (; w; w = w->parentWidget()) {
    // the machine choice: New Project, Project Settings, Preferences > Machines
    if (w->objectName() == QLatin1String("newProjectDialog") || w->objectName() == QLatin1String("projectSettingsDialog") ||
        w->objectName() == QLatin1String("machinesPage"))
      return QStringLiteral("machines");
    for (const QMetaObject* mo = w->metaObject(); mo; mo = mo->superClass()) {
      const QString t = HelpIndex::topicForClass(QString::fromLatin1(mo->className()));
      if (!t.isEmpty()) return t;
    }
    if (auto* dock = qobject_cast<QDockWidget*>(w)) {
      const QString t = HelpIndex::topicForDock(dock->objectName());
      if (!t.isEmpty()) return t;
    }
  }
  return {};
}

// A search result: the page title in bold, the matching line under it in the secondary color.
class ResultDelegate : public QStyledItemDelegate {
public:
  using QStyledItemDelegate::QStyledItemDelegate;
  static constexpr int kSnippet = Qt::UserRole + 1;

  void paint(QPainter* p, const QStyleOptionViewItem& option, const QModelIndex& index) const override {
    QStyleOptionViewItem opt(option);
    initStyleOption(&opt, index);
    const QString title = opt.text;
    const QString snippet = index.data(kSnippet).toString();
    opt.text.clear();
    QStyle* style = opt.widget ? opt.widget->style() : QApplication::style();
    style->drawControl(QStyle::CE_ItemViewItem, &opt, p, opt.widget);
    const QRect r = opt.rect.adjusted(6, 4, -6, -4);
    const bool selected = opt.state & QStyle::State_Selected;
    const QPalette::ColorGroup cg = (opt.state & QStyle::State_Enabled) ? QPalette::Normal : QPalette::Disabled;
    p->save();
    QFont bold = opt.font;
    bold.setBold(true);
    p->setFont(bold);
    p->setPen(opt.palette.color(cg, selected ? QPalette::HighlightedText : QPalette::Text));
    const int titleHeight = QFontMetrics(bold).height();
    p->drawText(QRect(r.left(), r.top(), r.width(), titleHeight), Qt::AlignLeft | Qt::AlignVCenter,
                QFontMetrics(bold).elidedText(title, Qt::ElideRight, r.width()));
    if (!snippet.isEmpty()) {
      p->setFont(opt.font);
      QColor c = opt.palette.color(cg, selected ? QPalette::HighlightedText : QPalette::Text);
      c.setAlphaF(selected ? 0.85f : 0.6f);
      p->setPen(c);
      p->drawText(QRect(r.left(), r.top() + titleHeight + 2, r.width(), r.height() - titleHeight - 2),
                  Qt::AlignLeft | Qt::AlignTop | Qt::TextWordWrap, snippet);
    }
    p->restore();
  }

  QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const override {
    const QString snippet = index.data(kSnippet).toString();
    QFont bold = option.font;
    bold.setBold(true);
    const int width = std::max(80, (option.widget ? option.widget->width() - 30 : 220) - 12);
    int h = QFontMetrics(bold).height() + 8;
    if (!snippet.isEmpty())
      h += 2 + QFontMetrics(option.font).boundingRect(QRect(0, 0, width, 1000), Qt::TextWordWrap, snippet).height();
    return {width, h};
  }
};

}  // namespace

QString contextTopic(QWidget* window) {
  if (!window) return QStringLiteral("index");
  QWidget* focus = window->focusWidget();
  if (!focus) focus = QApplication::focusWidget();
  if (focus && focus->window() == window->window()) {
    const QString t = topicForWidget(focus);
    if (!t.isEmpty()) return t;
  }
  if (auto* tabs = window->findChild<QTabWidget*>()) {
    const QString t = topicForWidget(tabs->currentWidget());
    if (!t.isEmpty()) return t;
  }
  return QStringLiteral("index");
}

// ---------------------------------------------------------------------------------------

QPointer<HelpWindow> HelpWindow::s_instance;

HelpWindow* HelpWindow::instance() { return s_instance.data(); }

HelpWindow* HelpWindow::showHelp(QWidget* parent, const QString& topic) {
  if (!s_instance) s_instance = new HelpWindow(parent);
  s_instance->showTopic(topic.isEmpty() ? QStringLiteral("index") : topic);
  s_instance->show();
  s_instance->raise();
  s_instance->activateWindow();
  return s_instance.data();
}

HelpWindow::HelpWindow(QWidget* parent) : QWidget(parent, Qt::Window) {
  setObjectName("HelpWindow");
  setAttribute(Qt::WA_DeleteOnClose, false);
  setWindowTitle(tr("C64Wizard Help"));
  m_index.load();

  auto* split = new QSplitter(this);
  split->addWidget(createTopicList());
  split->addWidget(createPageView());
  split->setStretchFactor(0, 0);
  split->setStretchFactor(1, 1);
  split->setSizes({240, 640});
  split->setChildrenCollapsible(false);

  auto* layout = new QVBoxLayout(this);
  layout->setContentsMargins(0, 0, 0, 0);
  layout->addWidget(split);
  resize(960, 680);

  buildContents();
  connectTopicList();
  addShortcuts();
}

// Left: the search field over the contents tree or the search results.
QWidget* HelpWindow::createTopicList() {
  m_search = new QLineEdit(this);
  m_search->setObjectName("helpSearch");
  m_search->setPlaceholderText(tr("Search help"));
  m_search->setClearButtonEnabled(true);

  m_contents = new QTreeWidget(this);
  m_contents->setObjectName("helpContents");
  m_contents->setHeaderHidden(true);
  m_contents->setRootIsDecorated(true);

  m_results = new QListWidget(this);
  m_results->setObjectName("helpResults");
  m_results->setWordWrap(true);
  m_results->setSpacing(1);
  m_results->setItemDelegate(new ResultDelegate(m_results));
  m_results->setUniformItemSizes(false);

  m_leftStack = new QStackedWidget(this);
  m_leftStack->addWidget(m_contents);
  m_leftStack->addWidget(m_results);

  auto* left = new QWidget(this);
  auto* leftLayout = new QVBoxLayout(left);
  leftLayout->setContentsMargins(8, 8, 0, 8);
  leftLayout->addWidget(m_search);
  leftLayout->addWidget(m_leftStack, 1);
  return left;
}

// Right: back / forward / contents, the page title, the page.
QWidget* HelpWindow::createPageView() {
  m_back = new QToolButton(this);
  m_back->setIcon(style()->standardIcon(QStyle::SP_ArrowBack));
  m_back->setToolTip(tr("Back (%1)").arg(QKeySequence(QKeySequence::Back).toString(QKeySequence::NativeText)));
  m_back->setAutoRaise(true);
  m_back->setEnabled(false);
  m_forward = new QToolButton(this);
  m_forward->setIcon(style()->standardIcon(QStyle::SP_ArrowForward));
  m_forward->setToolTip(tr("Forward (%1)").arg(QKeySequence(QKeySequence::Forward).toString(QKeySequence::NativeText)));
  m_forward->setAutoRaise(true);
  m_forward->setEnabled(false);
  auto* home = new QToolButton(this);
  home->setText(tr("Contents"));
  home->setToolTip(tr("The welcome page with every topic"));
  home->setAutoRaise(true);
  m_title = new QLabel(this);
  m_title->setObjectName("helpTitle");
  QFont tf = m_title->font();
  tf.setBold(true);
  m_title->setFont(tf);

  auto* bar = new QHBoxLayout;
  bar->setContentsMargins(4, 0, 8, 0);
  bar->addWidget(m_back);
  bar->addWidget(m_forward);
  bar->addWidget(home);
  bar->addSpacing(8);
  bar->addWidget(m_title, 1);

  m_browser = new QTextBrowser(this);
  m_browser->setObjectName("helpBrowser");
  m_browser->setOpenExternalLinks(true);
  m_browser->setFrameShape(QFrame::NoFrame);
  m_browser->document()->setDocumentMargin(18);
  m_browser->setSearchPaths({m_index.root()});

  auto* right = new QWidget(this);
  auto* rightLayout = new QVBoxLayout(right);
  rightLayout->setContentsMargins(0, 8, 0, 0);
  rightLayout->addLayout(bar);
  rightLayout->addWidget(m_browser, 1);

  connect(m_back, &QToolButton::clicked, m_browser, &QTextBrowser::backward);
  connect(m_forward, &QToolButton::clicked, m_browser, &QTextBrowser::forward);
  connect(home, &QToolButton::clicked, this, [this] { showTopic(QStringLiteral("index")); });
  connect(m_browser, &QTextBrowser::backwardAvailable, m_back, &QToolButton::setEnabled);
  connect(m_browser, &QTextBrowser::forwardAvailable, m_forward, &QToolButton::setEnabled);
  connect(m_browser, &QTextBrowser::sourceChanged, this, &HelpWindow::onSourceChanged);
  return right;
}

void HelpWindow::connectTopicList() {
  connect(m_search, &QLineEdit::textChanged, this, &HelpWindow::runSearch);
  connect(m_search, &QLineEdit::returnPressed, this, [this] {
    if (m_results->count() > 0) {
      m_results->setCurrentRow(0);
      showTopic(m_results->item(0)->data(Qt::UserRole).toString());
    }
  });
  connect(m_contents, &QTreeWidget::itemClicked, this, [this](QTreeWidgetItem* item) {
    const QString id = item->data(0, Qt::UserRole).toString();
    if (!id.isEmpty()) showTopic(id);
  });
  connect(m_contents, &QTreeWidget::itemActivated, this, [this](QTreeWidgetItem* item) {
    const QString id = item->data(0, Qt::UserRole).toString();
    if (!id.isEmpty()) showTopic(id);
  });
  connect(m_results, &QListWidget::itemClicked, this,
          [this](QListWidgetItem* item) { showTopic(item->data(Qt::UserRole).toString()); });
  connect(m_results, &QListWidget::itemActivated, this,
          [this](QListWidgetItem* item) { showTopic(item->data(Qt::UserRole).toString()); });
}

void HelpWindow::addShortcuts() {
  auto* find = new QAction(this);
  find->setShortcuts(QKeySequence::Find);
  connect(find, &QAction::triggered, this, [this] {
    m_search->setFocus();
    m_search->selectAll();
  });
  addAction(find);
  auto* back = new QAction(this);
  back->setShortcuts(QKeySequence::Back);
  connect(back, &QAction::triggered, m_browser, &QTextBrowser::backward);
  addAction(back);
  auto* forward = new QAction(this);
  forward->setShortcuts(QKeySequence::Forward);
  connect(forward, &QAction::triggered, m_browser, &QTextBrowser::forward);
  addAction(forward);
  auto* close = new QAction(this);
  close->setShortcuts({QKeySequence::Close, QKeySequence(Qt::Key_Escape)});
  connect(close, &QAction::triggered, this, &QWidget::close);
  addAction(close);
}

void HelpWindow::buildContents() {
  m_contents->clear();
  QTreeWidgetItem* sectionItem = nullptr;
  QString section;
  for (const Page& p : m_index.pages()) {
    if (!sectionItem || p.section != section) {
      section = p.section;
      sectionItem = new QTreeWidgetItem(m_contents, {section.isEmpty() ? tr("Help") : section});
      QFont f = sectionItem->font(0);
      f.setBold(true);
      sectionItem->setFont(0, f);
      sectionItem->setFlags(Qt::ItemIsEnabled);
    }
    auto* item = new QTreeWidgetItem(sectionItem, {p.title});
    item->setData(0, Qt::UserRole, p.id);
  }
  m_contents->expandAll();
}

void HelpWindow::showTopic(const QString& id) {
  const Page* p = m_index.page(id);
  if (!p) p = m_index.page(QStringLiteral("index"));
  if (!p) return;
  const QUrl url(m_index.root().startsWith(':') ? QStringLiteral("qrc") + m_index.root() + '/' + p->id + ".md"
                                                : QUrl::fromLocalFile(m_index.root() + '/' + p->id + ".md").toString());
  if (m_browser->source() == url) {
    onSourceChanged(url);  // same page: still highlight a new search
    return;
  }
  m_browser->setSource(url, QTextDocument::MarkdownResource);
}

void HelpWindow::setSearchText(const QString& text) { m_search->setText(text); }

void HelpWindow::onSourceChanged(const QUrl& url) {
  const QString id = QFileInfo(url.path()).completeBaseName();
  m_current = id;
  const Page* p = m_index.page(id);
  m_title->setText(p ? p->title : QString());
  setWindowTitle(p ? tr("%1 — C64Wizard Help").arg(p->title) : tr("C64Wizard Help"));
  selectInContents(id);
  highlightSearchTerms();
}

void HelpWindow::selectInContents(const QString& id) {
  const QSignalBlocker block(m_contents);
  for (QTreeWidgetItemIterator it(m_contents); *it; ++it) {
    if ((*it)->data(0, Qt::UserRole).toString() == id) {
      m_contents->setCurrentItem(*it);
      return;
    }
  }
  m_contents->setCurrentItem(nullptr);
}

void HelpWindow::runSearch() {
  const QString query = m_search->text();
  if (query.trimmed().isEmpty()) {
    m_leftStack->setCurrentWidget(m_contents);
    m_browser->setExtraSelections({});
    return;
  }
  m_leftStack->setCurrentWidget(m_results);
  m_results->clear();
  const QList<SearchHit> hits = m_index.search(query);
  for (const SearchHit& h : hits) {
    auto* item = new QListWidgetItem(h.title, m_results);
    item->setData(Qt::UserRole, h.id);
    item->setData(ResultDelegate::kSnippet, h.snippet);
    item->setToolTip(h.snippet);
  }
  if (hits.isEmpty()) {
    auto* none = new QListWidgetItem(tr("No pages match \"%1\".").arg(query.trimmed()), m_results);
    none->setFlags(Qt::NoItemFlags);
  }
  highlightSearchTerms();
}

void HelpWindow::highlightSearchTerms() {
  QList<QTextEdit::ExtraSelection> marks;
  const QStringList words = queryWords(m_search->text());
  if (!words.isEmpty()) {
    QTextCharFormat fmt;
    fmt.setBackground(QColor(255, 214, 10, 150));
    for (const QString& w : words) {
      QTextCursor c(m_browser->document());
      while (true) {
        c = m_browser->document()->find(w, c);
        if (c.isNull()) break;
        QTextEdit::ExtraSelection sel;
        sel.cursor = c;
        sel.format = fmt;
        marks << sel;
        if (marks.size() > 500) break;
      }
    }
    // scroll to the first match
    if (!marks.isEmpty()) {
      QTextCursor first = marks.first().cursor;
      for (const auto& m : marks)
        if (m.cursor.position() < first.position()) first = m.cursor;
      m_browser->setTextCursor(QTextCursor(first.block()));
      m_browser->ensureCursorVisible();
    }
  }
  m_browser->setExtraSelections(marks);
}

}  // namespace help
