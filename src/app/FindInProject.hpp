#pragma once
// Find in Project (Shift+Cmd+F) and Replace in Project: searches the project's text sources,
// the open files or the current folder on a worker thread (cancellable), with the editors'
// unsaved text for open files. Results: files, then lines with the match highlighted;
// double-click opens the match. Replace previews every change with a checkbox per match and
// file, then changes open files in their editors (undoable) and, after a confirmation with the
// count, closed files on disk. Only text sources are read or written (no graphics, disk
// images or binaries).

#include "TextSearch.hpp"

#include <QHash>
#include <QPointer>
#include <QWidget>

#include <atomic>
#include <functional>
#include <memory>

class CodeEditor;
class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QThread;
class QToolButton;
class QTreeWidget;
class QTreeWidgetItem;

class FindInProject : public QWidget {
  Q_OBJECT
public:
  enum class Scope { Project, OpenFiles, CurrentFolder };

  explicit FindInProject(QWidget* parent = nullptr);
  ~FindInProject() override;

  // where the files come from (set by the main window)
  std::function<QStringList()> projectFiles;
  std::function<QStringList()> openFiles;
  std::function<QString()> currentFolder;
  std::function<CodeEditor*(const QString&)> openEditor;   // the editor of an open file, or null
  // asks before files on disk are changed; tests replace it
  static std::function<bool(QWidget*, const QString&)>& confirm();

  void setQuery(const QString& q);
  QString query() const;
  void setReplacement(const QString& r);
  QString replacement() const;
  void setOptions(const search::Options& o);
  search::Options options() const;
  void setScope(Scope s);
  Scope scope() const;
  void setFilter(const QString& patterns);   // "*.asm, *.inc"; empty = every text source
  void setReplaceMode(bool on);              // shows the replace field and the preview column
  bool replaceMode() const { return m_replaceMode; }
  void focusQuery();

  void startSearch();
  void stop();
  bool isSearching() const { return m_searching; }
  bool wasStopped() const { return m_stopped; }

  // results
  int fileCount() const;
  int matchCount() const;
  QTreeWidget* results() const { return m_tree; }
  static constexpr int kMaxShown = 10000;
  int shownCount() const { return m_shown; }
  QString statusText() const;
  // Replace in the checked matches: open files in their editors (one undo step each), closed
  // files on disk after confirm(). Returns the number of matches replaced (-1 if cancelled).
  int replaceChecked();
  QStringList filesFor(Scope s) const;   // the files a search would read

signals:
  void openRequested(const QString& path, int line, int column, int length);
  void searchFinished();

private:
  struct FileResult {
    QString path;
    QList<search::Match> matches;
    QList<search::LineHit> hits;
  };
  void addResult(const FileResult& r);
  void finish(bool stopped);
  void updateStatus();
  void updatePreview();
  QToolButton* makeToggle(const QString& text, const QString& tip, const char* name);

  QLineEdit* m_find = nullptr;
  QLineEdit* m_replace = nullptr;
  QWidget* m_replaceRow = nullptr;
  QToolButton* m_case = nullptr;
  QToolButton* m_word = nullptr;
  QToolButton* m_regex = nullptr;
  QComboBox* m_scope = nullptr;
  QLineEdit* m_filter = nullptr;
  QPushButton* m_findButton = nullptr;
  QPushButton* m_stopButton = nullptr;
  QPushButton* m_replaceButton = nullptr;
  QTreeWidget* m_tree = nullptr;
  QLabel* m_status = nullptr;
  QHash<QString, FileResult> m_results;
  QString m_searchQuery;
  search::Options m_searchOptions;
  std::shared_ptr<std::atomic<bool>> m_cancel;
  QPointer<QThread> m_thread;
  quint64 m_generation = 0;
  int m_filesSearched = 0;
  int m_filesTotal = 0;
  bool m_searching = false;
  bool m_stopped = false;
  bool m_replaceMode = false;
  bool m_filling = false;
  QString m_note;
  int m_shown = 0;   // result lines in the tree (capped; every match is still counted)
  void openItem(QTreeWidgetItem* item);
  bool eventFilter(QObject* watched, QEvent* event) override;   // shown after the counts (what a replace skipped)
};
