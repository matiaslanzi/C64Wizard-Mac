#pragma once
// Preferences > Ultimate: where the Ultimate is, its network password and what Run does with
// it. Qt Core only (the c64w-build CLI reads them too).
//
// The password is kept in the macOS Keychain (generic password, service
// "C64Wizard Ultimate", account = the host). Where the Keychain can't be used it goes to the
// app's settings file instead, and passwordStore() says so. C64W_ULTIMATE_PASSWORD_STORE=settings
// forces the settings file (the tests use it so they never touch the Keychain).

#include <QString>

namespace ultimate {

class Client;

enum class DiskAction { MountAndRun, MountOnly };

struct Settings {
  QString host;          // "http://192.168.1.64" (normalized); empty = not set up
  QString deviceName;    // what the last Test Connection found ("Ultimate 64 (firmware 3.12)")
  DiskAction diskAction = DiskAction::MountAndRun;
  QChar drive = 'a';
  int timeoutMs = 5000;
  int writesPerSecond = 20;   // rate limit for memory writes (live editing, the memory dock)
  int pollMs = 500;           // Watches / Memory auto refresh on the Ultimate
  QString watchLog;           // CSV file the watch values are appended to; empty = off

  static Settings load();
  void save() const;
  bool configured() const { return !host.isEmpty(); }
  // Sets up a client: host, password, timeout and rate limit.
  void apply(Client& client) const;
};

// The password for a host ("" when none is stored).
QString password(const QString& host);
// Stores (or, when empty, removes) it. False if neither the Keychain nor the settings took it.
bool setPassword(const QString& host, const QString& password);
enum class PasswordStore { Keychain, Settings };
PasswordStore passwordStore();
QString passwordStoreNote();   // for Preferences: where it is kept

}  // namespace ultimate
