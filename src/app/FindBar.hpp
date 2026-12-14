#pragma once
// The find bar at the top of a source editor (Cmd+F; Cmd+Option+F adds the replace row):
// match case / whole word / regex toggles, "3 of 12", previous / next, Replace and Replace All.
// Every match is highlighted in the editor and marked in its minimap.

#include "TextSearch.hpp"

#include <QWidget>

class CodeEditor;
class QLabel;
class QLineEdit;
class QToolButton;
class QTimer;

class FindBar : public QWidget {
  Q_OBJECT
public:
  explicit FindBar(CodeEditor* editor);

  // Shows the bar (with the replace row if `replace`), the selection (one line) as the query.
  void open(bool replace);
  void close();
  bool replaceMode() const { return m_replaceMode; }

  QString query() const;
  void setQuery(const QString& q);
  QString replacement() const;
  void setReplacement(const QString& r);
  search::Options options() const;
  void setOptions(const search::Options& o);

  bool findNext();       // selects the next match after the cursor (wraps); false if none
  bool findPrevious();
  bool replaceCurrent(); // replaces the selected match (if it is one) and moves to the next
  int replaceAll();      // one undo step; returns the number replaced

  int matchCount() const { return static_cast<int>(m_matches.size()); }
  int currentIndex() const;   // 0-based index of the selected match, -1 if none
  QString statusText() const;
  QString errorText() const { return m_error; }
  QLineEdit* findEdit() const { return m_find; }
  QLineEdit* replaceEdit() const { return m_replace; }

  // Recomputes the matches (on edits, debounced) and the highlights.
  void refresh();

signals:
  void closed();

protected:
  bool eventFilter(QObject* watched, QEvent* event) override;

private:
  void updateStatus();
  void setReplaceMode(bool on);
  bool select(int index);

  CodeEditor* m_editor;
  QLineEdit* m_find = nullptr;
  QLineEdit* m_replace = nullptr;
  QWidget* m_replaceRow = nullptr;
  QToolButton* m_case = nullptr;
  QToolButton* m_word = nullptr;
  QToolButton* m_regex = nullptr;
  QToolButton* m_toggleReplace = nullptr;
  QLabel* m_status = nullptr;
  QTimer* m_refreshTimer = nullptr;
  QList<search::Match> m_matches;
  QString m_error;
  bool m_replaceMode = false;
};
