#pragma once
// Debugger docks: CPU registers (editable while paused) and a hex + PETSCII memory view.

#include <QWidget>
#include <functional>
#include <optional>

class DebugSession;
class HexView;
class QComboBox;
class QUndoStack;
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QTableWidget;
class QCheckBox;
class QTimer;
namespace c64 {
class DebugInfo;
}
namespace ultimate {
class Client;
}

class RegistersView : public QWidget {
  Q_OBJECT
public:
  explicit RegistersView(DebugSession* session, QWidget* parent = nullptr);
  void refresh();

private:
  DebugSession* m_session;
  QTableWidget* m_table = nullptr;
  QLabel* m_flags = nullptr;
  bool m_filling = false;
};

// Hex + PETSCII memory, editable while paused: typing in the hex or the text column writes the
// bytes into the machine (VICE's memory set), each change one undo step (undo writes the old
// bytes back). The bank box shows another of VICE's banks (RAM under the ROMs, the C128's VDC).
class MemoryView : public QWidget {
  Q_OBJECT
public:
  explicit MemoryView(DebugSession* session, QWidget* parent = nullptr);
  void refresh();   // reads memory if the machine is paused
  void clear();
  void updateBanks();   // after debugging starts: the banks VICE offers
  QLineEdit* addressEdit() const { return m_address; }
  HexView* hexView() const { return m_hex; }
  QComboBox* bankBox() const { return m_bank; }
  QUndoStack* undoStack() const { return m_undo; }
  quint16 shownStart() const { return m_start; }
  QString bank() const;   // empty for the CPU's view

  // The Ultimate as a second target: its memory is read and written through the REST API
  // while the program runs (no pause needed). Labels come from labels() (the last build).
  enum class Target { Vice, Ultimate };
  void setUltimate(ultimate::Client* client, std::function<bool()> allowWrites, std::function<const c64::DebugInfo*()> labels);
  Target target() const;
  void setTarget(Target t);
  QComboBox* targetBox() const { return m_target; }
  QCheckBox* autoRefreshBox() const { return m_auto; }
  void setPollInterval(int ms);
  QLabel* statusLabel() const { return m_status; }

signals:
  void watchpointRequested(const QString& expression);   // break on write to the address shown
  void memoryWritten();   // the user changed memory (refresh the other docks)

private:
  void show(quint16 start, const QByteArray& bytes);
  void writeChanges();
  std::optional<quint16> parseAddress() const;

  DebugSession* m_session;
  QLineEdit* m_address = nullptr;
  QComboBox* m_bank = nullptr;
  HexView* m_hex = nullptr;
  QLabel* m_status = nullptr;
  QUndoStack* m_undo = nullptr;
  QComboBox* m_target = nullptr;
  QCheckBox* m_auto = nullptr;
  QTimer* m_poll = nullptr;
  ultimate::Client* m_ultimate = nullptr;
  std::function<bool()> m_allowWrites;
  std::function<const c64::DebugInfo*()> m_labels;
  bool m_reading = false;   // an Ultimate read is on its way (auto refresh doesn't pile up)
  QByteArray m_shown;   // what the machine holds (as last read or written)
  quint16 m_start = 0;
  bool m_filling = false;
};
