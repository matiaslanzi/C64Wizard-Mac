#pragma once
// The Ultimate dock (View > Ultimate): the connection, Run File… (PRG, disk image, CRT, SID),
// Reset, Reboot, Pause / Resume, and text typed into the C64's keyboard buffer.

#include <QWidget>

#include <functional>

class QLabel;
class QLineEdit;
class QPushButton;

namespace ultimate {
class Client;
}

class UltimatePanel : public QWidget {
  Q_OBJECT
public:
  explicit UltimatePanel(ultimate::Client* client, QWidget* parent = nullptr);

  // set by MainWindow
  std::function<void(const QString& path)> runFile;      // runs a file as Build & Run would
  std::function<bool()> allowWrites;                     // typing writes memory: asks once
  std::function<QString()> chooseFile;                   // tests: instead of the file dialog
  std::function<void(const QString&)> log;

  void refreshConnection();   // after Preferences changed
  QLabel* statusLabel() const { return m_status; }
  QLineEdit* typeEdit() const { return m_type; }
  void setStatus(bool ok, const QString& text);

private:
  ultimate::Client* m_client;
  QLabel* m_status = nullptr;
  QLineEdit* m_type = nullptr;
};
