#pragma once
// The first-run setup: finds (or asks for) Java, Kick Assembler and VICE, checks that they work
// and says where to get what is missing. Shown at the first launch when a tool is missing or does
// not work, and from Help > Setup Wizard… or Preferences at any time. It never downloads or
// installs anything: "Download Page" opens the browser.

#include <QString>
#include <QWizard>

#include <functional>

class QLabel;
class QLineEdit;

struct ToolPaths;
class UltimatePage;

namespace setup {

struct Check {
  bool ok = false;
  QString message;   // what was found, or what is wrong
};

// Runs `java -version`; Kick Assembler needs Java 8 or newer (its manual, 2.1). macOS has a
// /usr/bin/java stub even without Java installed, so the file existing is not enough.
Check checkJava(const QString& java);
// The Java major version in `java -version` output (1.8.0 -> 8, 21.0.1 -> 21); 0 if unknown.
int javaMajorVersion(const QString& versionOutput);
// KickAss.jar exists, and assembles a two-line program in a temporary folder with `java`.
Check checkKickAss(const QString& jar, const QString& java);
// x64sc can be found (the program, a VICE folder or a VICE .app), with petcat and c1541 next to it.
Check checkVice(const QString& path);
// The x64sc program for a path that may be a VICE folder or .app; empty if none was found.
QString resolveVice(const QString& path);

// Retro Debugger / C64 65XE NES Debugger (optional): the .app or its program, with its version.
Check checkC64Debugger(const QString& path);
// VICE's emulator of another machine ("xvic", "x128" ...): the one set in Preferences, else the
// one next to x64sc (optional: only that machine's projects need it).
Check checkViceEmulator(const ToolPaths& tools, const QString& name);

// True at the first launch when a tool is missing or does not work.
bool needed();
bool done();
void markDone();

inline const char* kJavaUrl = "https://adoptium.net/";
inline const char* kKickAssUrl = "http://theweb.dk/KickAssembler/";
inline const char* kViceUrl = "https://vice-emu.sourceforge.io/";

// One page per tool: what it is for, where to get it, its path with Browse…, and the check.
class ToolPage : public QWizardPage {
  Q_OBJECT
public:
  ToolPage(const QString& title, const QString& intro, const QString& url, const QString& value, const QString& browseFilter,
           const QString& missingWarning, std::function<Check(const QString&)> check, QWidget* parent = nullptr);
  QString value() const;
  void setValue(const QString& v);
  Check lastCheck() const { return m_last; }
  QLineEdit* edit() const { return m_edit; }
  QLabel* status() const { return m_status; }

public slots:
  void recheck();

protected:
  void initializePage() override { recheck(); }

private:
  QLineEdit* m_edit = nullptr;
  QLabel* m_status = nullptr;
  QString m_missing;
  std::function<Check(const QString&)> m_check;
  Check m_last;
};

class SetupWizard : public QWizard {
  Q_OBJECT
public:
  explicit SetupWizard(QWidget* parent = nullptr);
  void accept() override;   // Finish: saves the paths (as Preferences does) and marks the setup done
  void reject() override;   // Skip: marks it done, saves nothing

  ToolPage* javaPage() const { return m_java; }
  ToolPage* kickAssPage() const { return m_kick; }
  ToolPage* vicePage() const { return m_vice; }
  ToolPage* c64DebuggerPage() const { return m_c64Debugger; }
  QWizardPage* viceMachinesPage() const { return m_viceMachines; }
  QWizardPage* ultimateWizardPage() const { return m_ultimatePage; }
  ::UltimatePage* ultimateSettings() const { return m_ultimate; }
  QString viceMachinesText() const;
  QString summaryText() const;

private:
  QWizardPage* createWelcomePage();
  void addToolPages(const ToolPaths& tools);
  QWizardPage* createViceMachinesPage();
  QWizardPage* createUltimatePage();
  QWizardPage* createSummaryPage();

  ToolPage* m_java = nullptr;
  ToolPage* m_kick = nullptr;
  ToolPage* m_vice = nullptr;
  ToolPage* m_c64Debugger = nullptr;
  QWizardPage* m_viceMachines = nullptr;
  QWizardPage* m_ultimatePage = nullptr;   // optional: a real C64 through the Ultimate's web remote
  ::UltimatePage* m_ultimate = nullptr;
  QLabel* m_viceMachinesList = nullptr;
  void updateViceMachines();
  QLabel* m_summary = nullptr;
  void updateSummary();
};

}  // namespace setup
