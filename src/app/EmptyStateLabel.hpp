#pragma once
// A hint over an empty area of the main window, such as "Create or load project" over the
// editor tabs when no project is open. It covers its parent, follows its size, and its links
// ("create", "load") are reported by linkActivated.

#include <QLabel>

class EmptyStateLabel : public QLabel {
  Q_OBJECT
public:
  // over is the widget it covers (the tab widget, a tree's viewport)
  EmptyStateLabel(const QString& html, QWidget* over);
  // leaves the top of the parent free (a tree's project item stays clickable above the hint)
  void setTop(int top);

protected:
  bool eventFilter(QObject* watched, QEvent* event) override;

private:
  void follow();
  int m_top = 0;
};
