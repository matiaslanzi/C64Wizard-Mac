#pragma once
// Where the external tools are (Java, Kick Assembler, VICE, Retro Debugger, the C64 character
// ROM), how they are found, and which emulator Run and Debug use.

#include <QMap>
#include <QString>
#include <QStringList>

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
