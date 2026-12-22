#pragma once
// Tool locations (Java, Kick Assembler, VICE, Retro Debugger, the C64 character ROM) stored in
// QSettings, and the Preferences dialog with its Tools, Machines, Appearance, Keybindings and Ultimate
// pages.

#include <QDialog>
#include <functional>
#include <QMap>
#include <QStringList>
#include <QString>

class QCheckBox;
class QComboBox;
class QLineEdit;
class QSpinBox;
class QTabWidget;
class ThemesPage;
class KeybindingsPage;
namespace samplelibrary {
class OptionsWidget;
}

// Tool locations, stored in QSettings. Defaults are auto-detected on first use.
struct ToolPaths {
  QString java;
  QString kickAssJar;
  QString vice;
  QString c64Debugger;   // Retro Debugger / C64 65XE NES Debugger (.app or its program), optional
  // the C64 character ROM (4096 bytes) when not VICE's; optional. C64Wizard ships no ROMs.
  QString characterRom;
  // VICE's other emulators (xvic, x128 ...) set by hand; the ones not set are next to x64sc
  QMap<QString, QString> emulators;

  static ToolPaths load();
  void save() const;
  static QString detectJava();
  static QString detectKickAss();
  static QString detectVice();
  static QString detectC64Debugger();
  // VICE's emulators other than x64sc, in the order of the machines.
  static QStringList viceEmulators();
  static QString viceEmulatorMachine(const QString& name);   // "VIC-20", "C64 DTV" ...
  // The VICE emulator to use ("x64sc", "xvic", "x128" ...): the one set, else the one next to
  // x64sc (VICE ships them together); empty if there is none.
  QString emulatorProgram(const QString& name) const;
  QString xvicProgram() const { return emulatorProgram("xvic"); }
  // VICE's data folder (ROMs, palettes): share/vice of the VICE x64sc belongs to; empty if unknown.
  QString viceDataDir() const;

  // What Start Debugging (F5) and Build and Run (Cmd+R) use: VICE (default) or the external debugger.
  enum class Emulator { Vice, C64Debugger };
  static Emulator debugWith();
  static Emulator runWith();
  static void setDebugWith(Emulator e);
  static void setRunWith(Emulator e);
  // Debugging in the C64 65XE NES Debugger drives C64Wizard's panels through its WebSocket
  // server (turned on in its settings when it starts). Default on.
  static bool c64DebuggerRemote();
  static void setC64DebuggerRemote(bool on);
};

// Retro Debugger / "C64 65XE NES Debugger" by Marcin Skoczylas (Slajerek).
// The program inside an .app (Contents/MacOS/<name>, or its only program), or the path itself
// if it is a program; empty if there is none.
QString bundleExecutable(const QString& path);

namespace c64debugger {
inline const char* kDownloadUrl = "https://github.com/slajerek/RetroDebugger/releases";
// The program to start for an .app (Contents/MacOS/...) or a program path; empty if there is none.
QString executable(const QString& path);
// Its version from the .app's Info.plist ("1.0.0"), empty if unknown.
QString version(const QString& path);
}  // namespace c64debugger

class PreferencesDialog : public QDialog {
  Q_OBJECT
public:
  explicit PreferencesDialog(QWidget* parent = nullptr);
  void accept() override;
  void reject() override;   // puts back the appearance, scheme and font shown while it was open
  ThemesPage* themesPage() const { return m_themes; }
  void showAppearance();
  void showUltimate();
  void showKeybindings();
  KeybindingsPage* keybindingsPage() const { return m_keybindings; }
  class UltimatePage* ultimatePage() const { return m_ultimate; }
  // Asks before Reset Templates puts the default templates back over the user's edits (tests
  // replace it).
  std::function<bool()> confirmResetTemplates;

private:
  QLineEdit* m_java = nullptr;
  QLineEdit* m_kickAss = nullptr;
  QLineEdit* m_vice = nullptr;
  QLineEdit* m_c64Debugger = nullptr;
  QLineEdit* m_characterRom = nullptr;
  QMap<QString, QLineEdit*> m_emulatorEdits;
  QComboBox* m_debugWith = nullptr;
  QComboBox* m_runWith = nullptr;
  QCheckBox* m_c64DebuggerRemote = nullptr;
  QCheckBox* m_splash = nullptr;
  QCheckBox* m_minimap = nullptr;
  QCheckBox* m_basicUppercase = nullptr;
  // where samples and lessons open (SampleLibrary.hpp)
  samplelibrary::OptionsWidget* m_library = nullptr;
  // assembler formatting (Edit > Re-indent)
  QCheckBox* m_fmtTabs = nullptr;
  QSpinBox* m_fmtCode = nullptr;
  QSpinBox* m_fmtBlock = nullptr;
  QSpinBox* m_fmtComment = nullptr;
  QComboBox* m_fmtCase = nullptr;
  QCheckBox* m_fmtOnSave = nullptr;
  QTabWidget* m_tabs = nullptr;
  ThemesPage* m_themes = nullptr;
  KeybindingsPage* m_keybindings = nullptr;
  class UltimatePage* m_ultimate = nullptr;
};

// Preferences > Ultimate: the Ultimate's address and password, Test Connection, what Run does
// with a disk, the rate limit and the polling of Watches and Memory.
namespace ultimate {
class Client;
struct DeviceInfo;
}  // namespace ultimate
class QLabel;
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
