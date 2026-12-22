#pragma once
// The in-app help: Markdown pages bundled in the app's resources (src/app/help), a contents
// tree, full-text search, back/forward, and context help (F1 opens the page for the editor
// or dock that has the focus).

#include <QList>
#include <QPointer>
#include <QString>
#include <QStringList>
#include <QUrl>
#include <QWidget>

class QLineEdit;
class QListWidget;
class QStackedWidget;
class QTextBrowser;
class QToolButton;
class QTreeWidget;
class QTreeWidgetItem;
class QLabel;

namespace help {

struct Page {
  QString id;        // file name without .md, e.g. "debugger"
  QString title;     // from the contents file
  QString section;   // the contents heading it is listed under
  QString markdown;
  QString plainText; // the Markdown rendered to text, for search and snippets
};

struct SearchHit {
  QString id;
  QString title;
  QString snippet;   // a line of the page around the first match
  int score = 0;
};

// The pages and the search over them. Needs no widgets, so it is tested on its own.
class HelpIndex {
public:
  // Reads `contents.txt` and every page it lists from `root` (a directory or ":/help").
  // contents.txt: a line without "|" starts a section; "id | Title" lists a page.
  bool load(const QString& root = QStringLiteral(":/help"));

  const QList<Page>& pages() const { return m_pages; }
  const Page* page(const QString& id) const;
  QString root() const { return m_root; }
  // Ids listed in contents.txt whose page file is missing (for the tests).
  QStringList missing() const { return m_missing; }

  // Every word of `query` must appear (case-insensitive) in the title or text. Title matches
  // and many matches rank first.
  QList<SearchHit> search(const QString& query) const;

  // The help page for a widget class name (the editors and docks), or an empty string.
  static QString topicForClass(const QString& className);
  // The help page for a dock by its object name ("Registers", "Watches", ...).
  static QString topicForDock(const QString& objectName);

private:
  QString m_root;
  QList<Page> m_pages;
  QStringList m_missing;
};

// The page for whatever has the focus in `window` (its focus widget and the parents of it,
// then the current tab of the first QTabWidget). "index" when nothing matches.
QString contextTopic(QWidget* window);

class HelpWindow : public QWidget {
  Q_OBJECT
public:
  explicit HelpWindow(QWidget* parent = nullptr);

  // The one help window, made on first use (a child window of `parent`), raised and shown.
  static HelpWindow* showHelp(QWidget* parent, const QString& topic = QStringLiteral("index"));
  static HelpWindow* instance();

  void showTopic(const QString& id);
  void setSearchText(const QString& text);

  QString currentTopic() const { return m_current; }
  const HelpIndex& index() const { return m_index; }
  QTextBrowser* browser() const { return m_browser; }
  QListWidget* resultsList() const { return m_results; }
  QTreeWidget* contentsTree() const { return m_contents; }
  QLineEdit* searchField() const { return m_search; }

private:
  QWidget* createTopicList();
  QWidget* createPageView();
  void connectTopicList();
  void addShortcuts();
  void buildContents();
  void runSearch();
  void onSourceChanged(const QUrl& url);
  void highlightSearchTerms();
  void selectInContents(const QString& id);

  HelpIndex m_index;
  QString m_current;
  QLineEdit* m_search = nullptr;
  QStackedWidget* m_leftStack = nullptr;
  QTreeWidget* m_contents = nullptr;
  QListWidget* m_results = nullptr;
  QTextBrowser* m_browser = nullptr;
  QToolButton* m_back = nullptr;
  QToolButton* m_forward = nullptr;
  QLabel* m_title = nullptr;
  static QPointer<HelpWindow> s_instance;
};

}  // namespace help
