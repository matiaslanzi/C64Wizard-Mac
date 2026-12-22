#pragma once
// Preferences > Ultimate: the Ultimate's address and password, Test Connection, what Run does
// with a disk, the rate limit and the polling of Watches and Memory.

#include <QStringList>
#include <QWidget>

class QComboBox;
class QLabel;
class QLineEdit;
class QSpinBox;
namespace ultimate {
class Client;
}  // namespace ultimate

class UltimatePage : public QWidget {
  Q_OBJECT
public:
  explicit UltimatePage(QWidget* parent = nullptr);
  void save() const;
  void testConnection();   // with what is typed (not saved yet)
  void findDevice();       // tries ultimate.local and other usual names
  QLineEdit* hostEdit() const { return m_host; }
  QLineEdit* passwordEdit() const { return m_password; }
  QLabel* resultLabel() const { return m_result; }
  QComboBox* diskActionBox() const { return m_diskAction; }
  // tests: the hosts findDevice() tries
  QStringList candidates{"ultimate.local", "c64u.local", "ultimate64.local", "u64.local", "c64ultimate.local"};

private:
  void tryCandidate(int index);
  QLineEdit* m_host = nullptr;
  QLineEdit* m_password = nullptr;
  QLabel* m_result = nullptr;
  QComboBox* m_diskAction = nullptr;
  QComboBox* m_drive = nullptr;
  QSpinBox* m_timeout = nullptr;
  QSpinBox* m_rate = nullptr;
  QSpinBox* m_poll = nullptr;
  QLineEdit* m_watchLog = nullptr;
  QString m_deviceName;
  ultimate::Client* m_client = nullptr;
};
