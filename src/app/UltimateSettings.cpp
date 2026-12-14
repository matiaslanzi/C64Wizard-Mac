// The Ultimate's settings and its password in the Keychain (see UltimateSettings.hpp).

#include "UltimateSettings.hpp"

#include "UltimateClient.hpp"

#include <QCoreApplication>
#include <QSettings>

#include <Security/Security.h>

namespace ultimate {

namespace {

const char* kService = "C64Wizard Ultimate";

bool g_keychainFailed = false;   // a write to the Keychain failed: the settings file holds it

bool forceSettings() { return qEnvironmentVariable("C64W_ULTIMATE_PASSWORD_STORE") == "settings"; }

QString settingsKey(const QString& host) {
  QString k = host;
  k.replace('/', '_').replace(':', '_');
  return "ultimate/password/" + k;
}

CFStringRef cf(const QString& s) {
  return CFStringCreateWithCharacters(nullptr, reinterpret_cast<const UniChar*>(s.utf16()), s.size());
}

CFMutableDictionaryRef query(const QString& host) {
  CFMutableDictionaryRef q =
      CFDictionaryCreateMutable(nullptr, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
  CFDictionarySetValue(q, kSecClass, kSecClassGenericPassword);
  CFStringRef service = cf(kService);
  CFStringRef account = cf(host);
  CFDictionarySetValue(q, kSecAttrService, service);
  CFDictionarySetValue(q, kSecAttrAccount, account);
  CFRelease(service);
  CFRelease(account);
  return q;
}

std::optional<QString> keychainRead(const QString& host) {
  CFMutableDictionaryRef q = query(host);
  CFDictionarySetValue(q, kSecReturnData, kCFBooleanTrue);
  CFDictionarySetValue(q, kSecMatchLimit, kSecMatchLimitOne);
  CFTypeRef result = nullptr;
  const OSStatus st = SecItemCopyMatching(q, &result);
  CFRelease(q);
  if (st == errSecItemNotFound) return QString();
  if (st != errSecSuccess || !result) return std::nullopt;
  const auto* data = static_cast<CFDataRef>(result);
  const QString pw = QString::fromUtf8(reinterpret_cast<const char*>(CFDataGetBytePtr(data)), CFDataGetLength(data));
  CFRelease(result);
  return pw;
}

bool keychainWrite(const QString& host, const QString& password) {
  CFMutableDictionaryRef q = query(host);
  if (password.isEmpty()) {
    const OSStatus st = SecItemDelete(q);
    CFRelease(q);
    return st == errSecSuccess || st == errSecItemNotFound;
  }
  const QByteArray utf8 = password.toUtf8();
  CFDataRef data = CFDataCreate(nullptr, reinterpret_cast<const UInt8*>(utf8.constData()), utf8.size());
  CFMutableDictionaryRef update =
      CFDictionaryCreateMutable(nullptr, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
  CFDictionarySetValue(update, kSecValueData, data);
  OSStatus st = SecItemUpdate(q, update);
  if (st == errSecItemNotFound) {
    CFDictionarySetValue(q, kSecValueData, data);
    CFStringRef label = cf(QString("%1 (%2)").arg(kService, host));
    CFDictionarySetValue(q, kSecAttrLabel, label);
    CFRelease(label);
    st = SecItemAdd(q, nullptr);
  }
  CFRelease(update);
  CFRelease(data);
  CFRelease(q);
  return st == errSecSuccess;
}

}  // namespace

Settings Settings::load() {
  QSettings s;
  Settings out;
  out.host = normalizeHost(s.value("ultimate/host").toString());
  out.deviceName = s.value("ultimate/deviceName").toString();
  out.diskAction = s.value("ultimate/diskAction").toString() == "mount" ? DiskAction::MountOnly : DiskAction::MountAndRun;
  const QString drive = s.value("ultimate/drive", "a").toString();
  out.drive = drive == "b" ? QChar('b') : QChar('a');
  out.timeoutMs = std::clamp(s.value("ultimate/timeoutMs", 5000).toInt(), 500, 60000);
  out.writesPerSecond = std::clamp(s.value("ultimate/writesPerSecond", 20).toInt(), 1, 200);
  out.pollMs = std::clamp(s.value("ultimate/pollMs", 500).toInt(), 100, 10000);
  out.watchLog = s.value("ultimate/watchLog").toString();
  return out;
}

void Settings::save() const {
  QSettings s;
  s.setValue("ultimate/host", normalizeHost(host));
  s.setValue("ultimate/deviceName", deviceName);
  s.setValue("ultimate/diskAction", diskAction == DiskAction::MountOnly ? "mount" : "run");
  s.setValue("ultimate/drive", QString(drive));
  s.setValue("ultimate/timeoutMs", timeoutMs);
  s.setValue("ultimate/writesPerSecond", writesPerSecond);
  s.setValue("ultimate/pollMs", pollMs);
  s.setValue("ultimate/watchLog", watchLog);
}

void Settings::apply(Client& client) const {
  client.setHost(host);
  client.setPassword(password(host));
  client.setTimeoutMs(timeoutMs);
  client.setMinWriteIntervalMs(1000 / std::max(1, writesPerSecond));
}

PasswordStore passwordStore() { return forceSettings() || g_keychainFailed ? PasswordStore::Settings : PasswordStore::Keychain; }

QString passwordStoreNote() {
  return passwordStore() == PasswordStore::Keychain
             ? QCoreApplication::translate("ultimate", "Kept in your macOS Keychain (\"C64Wizard Ultimate\").")
             : QCoreApplication::translate("ultimate", "Kept in C64Wizard's settings file, not encrypted.");
}

QString password(const QString& host) {
  const QString h = normalizeHost(host);
  if (h.isEmpty()) return {};
  if (!forceSettings())
    if (auto pw = keychainRead(h)) {
      if (!pw->isEmpty()) return *pw;
    }
  return QSettings().value(settingsKey(h)).toString();   // the fallback, or a test
}

bool setPassword(const QString& host, const QString& pw) {
  const QString h = normalizeHost(host);
  if (h.isEmpty()) return false;
  if (!forceSettings() && keychainWrite(h, pw)) {
    QSettings().remove(settingsKey(h));
    return true;
  }
  if (!forceSettings()) g_keychainFailed = true;
  if (pw.isEmpty()) QSettings().remove(settingsKey(h));
  else QSettings().setValue(settingsKey(h), pw);
  return true;
}

}  // namespace ultimate
