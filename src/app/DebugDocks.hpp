#pragma once
// Debugger docks: the watch list, the breakpoint list (with memory watchpoints) and
// the disassembly around the PC. They read memory through a MemoryReader so that tests can
// feed them without VICE; MainWindow connects their signals to the debug session.

#include "DebugSession.hpp"

#include "c64core/DebugTools.hpp"
#include "c64core/Project.hpp"

#include <QDialog>
#include <QMap>
#include <QSet>
#include <QWidget>
#include <functional>
#include <vector>

class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QSpinBox;
class QTreeWidget;
class QTreeWidgetItem;

namespace c64 {
class DebugInfo;
}

// Reads [start, end] and calls done with the bytes (later, or never if it cannot).
using MemoryReader = std::function<void(quint16 start, quint16 end, std::function<void(const QByteArray&)> done)>;

// ---------------------------------------------------------------- watches

class WatchView : public QWidget {
  Q_OBJECT
public:
  explicit WatchView(QWidget* parent = nullptr);

  void setWatches(const std::vector<c64::WatchEntry>& watches);   // resets the values
  const std::vector<c64::WatchEntry>& watches() const { return m_watches; }
  bool addWatch(const QString& expression);   // label, label+1, $d020; false if empty or a duplicate

  // New values for every watch (when the machine stops). A value that differs from the one at
  // the previous stop is shown in red. info resolves labels (may be null: literal addresses only).
  void refresh(const MemoryReader& read, const c64::DebugInfo* info);
  void clearValues();   // not debugging

  QTreeWidget* tree() const { return m_tree; }
  QString valueText(int row) const;
  bool valueChanged(int row) const;   // shown in red

  void setFormat(int row, c64::WatchFormat format);
  void setSize(int row, int bytes);
  void removeWatch(int row);
  // "Poll Ultimate": shown once an Ultimate is set up; the poller reads the watches from it
  void setUltimateAvailable(bool available);
  class QCheckBox* ultimatePollBox() const { return m_ultimatePoll; }

signals:
  void ultimatePollToggled(bool on);
  void watchesChanged();   // the list or a display setting changed (store it in the project)
  void watchpointRequested(const QString& expression, int length, bool onLoad, bool onStore);

protected:
  bool eventFilter(QObject* watched, QEvent* event) override;

private:
  void rebuild();
  void showValue(int row, const QString& address, const QString& value);
  void contextMenu(const QPoint& pos);

  QLineEdit* m_input = nullptr;
  QTreeWidget* m_tree = nullptr;
  class QCheckBox* m_ultimatePoll = nullptr;
  std::vector<c64::WatchEntry> m_watches;
  QList<QString> m_previous;   // value text at the previous stop, per row
  QList<QString> m_current;
  QList<bool> m_changed;
  int m_generation = 0;
};

// ---------------------------------------------------------------- breakpoint condition / watchpoint editor

class BreakpointDialog : public QDialog {
  Q_OBJECT
public:
  // A breakpoint (location shown, condition and ignore count edited) or a watchpoint (also its
  // address expression, length and read/write).
  BreakpointDialog(const QString& location, const DebugSession::Breakpoint& bp, const c64::DebugInfo* info,
                   QWidget* parent = nullptr);
  BreakpointDialog(const DebugSession::Watchpoint& wp, const c64::DebugInfo* info, QWidget* parent = nullptr);

  DebugSession::Breakpoint breakpoint() const;
  DebugSession::Watchpoint watchpoint() const;

  QLineEdit* conditionEdit() const { return m_condition; }
  QLabel* problemLabel() const { return m_problem; }
  // the helper: left side (register or memory), operator, value -> appended to the condition
  QComboBox* helperLeft() const { return m_left; }
  QLineEdit* helperAddress() const { return m_address; }
  QComboBox* helperOp() const { return m_op; }
  QLineEdit* helperValue() const { return m_value; }
  QPushButton* helperInsert() const { return m_insert; }

private:
  void build(bool watchpoint);
  void validate();
  void insertFromHelper();

  const c64::DebugInfo* m_info = nullptr;
  DebugSession::Breakpoint m_bp;
  DebugSession::Watchpoint m_wp;
  bool m_isWatchpoint = false;
  QString m_location;
  QLineEdit* m_expression = nullptr;
  QSpinBox* m_length = nullptr;
  QCheckBox* m_read = nullptr;
  QCheckBox* m_write = nullptr;
  QLineEdit* m_condition = nullptr;
  QSpinBox* m_ignore = nullptr;
  QCheckBox* m_enabled = nullptr;
  QComboBox* m_left = nullptr;
  QLineEdit* m_address = nullptr;
  QComboBox* m_op = nullptr;
  QLineEdit* m_value = nullptr;
  QPushButton* m_insert = nullptr;
  QLabel* m_problem = nullptr;
  QPushButton* m_ok = nullptr;
};

// ---------------------------------------------------------------- breakpoints

class BreakpointsView : public QWidget {
  Q_OBJECT
public:
  explicit BreakpointsView(QWidget* parent = nullptr);

  struct Row {
    bool watchpoint = false;
    int index = 0;          // into the breakpoint or watchpoint list
  };
  // baseDir shortens file names; hits and errors are by key (DebugSession::Breakpoint::key()).
  void setItems(const QList<DebugSession::Breakpoint>& breakpoints, const QList<DebugSession::Watchpoint>& watchpoints,
                const QMap<QString, int>& hits, const QMap<QString, QString>& errors, const QMap<QString, QList<int>>& unresolved,
                const QString& baseDir);
  void setDebugInfo(const c64::DebugInfo* info) { m_info = info; }

  QTreeWidget* tree() const { return m_tree; }
  int rowCount() const;
  Row rowAt(int row) const;
  // Opens the editor for a row (also what double-click and the Condition… button do).
  void editRow(int row);

  enum Column { ColEnabled = 0, ColLocation, ColCondition, ColIgnore, ColHits, ColCount };
  // as small as the Output panel it shares the bottom area with: the editor keeps its height
  QSize sizeHint() const override { return {480, 110}; }
  QSize minimumSizeHint() const override { return {200, 80}; }

signals:
  void breakpointEdited(const QString& key, const DebugSession::Breakpoint& changed);
  void breakpointRemoved(const QString& key);
  void watchpointEdited(int index, const DebugSession::Watchpoint& changed);
  void watchpointAdded(const DebugSession::Watchpoint& wp);
  void rasterBreakpointRequested(int line, const QString& condition);
  void watchpointRemoved(int index);
  void removeAllRequested();
  void showSource(const QString& file, int line);

private:
  void onItemChanged(QTreeWidgetItem* item, int column);
  void removeSelected();
  void addWatchpoint();
  void addRasterBreakpoint();
public:
  // The machine has a raster line VICE can break on (else the button is off, with a reason).
  void setRasterAvailable(bool on);
  QPushButton* rasterButton() const { return m_rasterButton; }
private:
  QPushButton* m_rasterButton = nullptr;

  QTreeWidget* m_tree = nullptr;
  QList<DebugSession::Breakpoint> m_breakpoints;
  QList<DebugSession::Watchpoint> m_watchpoints;
  QList<Row> m_rows;
  const c64::DebugInfo* m_info = nullptr;
  bool m_filling = false;
};

// ---------------------------------------------------------------- disassembly

class DisassemblyView : public QWidget {
  Q_OBJECT
public:
  explicit DisassemblyView(QWidget* parent = nullptr);

  // Shows the code around address (reads memory; marks pc). info gives labels and source lines.
  void showAround(quint16 address, quint16 pc, const MemoryReader& read, const c64::DebugInfo* info);
  // The same from memory already read (bytes from memStart); used by showAround and tests.
  void showMemory(quint16 memStart, const QByteArray& memory, quint16 address, quint16 pc, const c64::DebugInfo* info);
  void setBreakpointAddresses(const QSet<quint16>& addresses);
  void clear();

  QTreeWidget* tree() const { return m_tree; }
  QLineEdit* goToEdit() const { return m_goTo; }
  int rowOfAddress(quint16 address) const;   // -1 if not shown
  quint16 addressOfRow(int row) const;
  int pcRow() const { return rowOfAddress(m_pc); }
  quint16 firstAddress() const;
  quint16 lastAddress() const;

  enum Column { ColMargin = 0, ColAddress, ColBytes, ColInstruction, ColWhere, ColCount };

signals:
  void goToRequested(quint16 address);            // the go-to field, the page buttons
  void followPcRequested();
  void toggleBreakpointRequested(quint16 address);
  void runToRequested(quint16 address);
  void showSourceRequested(quint16 address);

private:
  void onGoTo();
  void contextMenu(const QPoint& pos);
  void paintMarks();

  QLineEdit* m_goTo = nullptr;
  QLabel* m_problem = nullptr;
  QTreeWidget* m_tree = nullptr;
  QList<quint16> m_addresses;   // per row
  QSet<quint16> m_breakpoints;
  quint16 m_pc = 0;
  quint16 m_target = 0;
  const c64::DebugInfo* m_info = nullptr;
  int m_generation = 0;
};
